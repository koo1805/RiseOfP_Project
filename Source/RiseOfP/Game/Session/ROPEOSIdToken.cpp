// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPEOSIdToken.h"
#include <Kismet/GameplayStatics.h>
#include <Misc/CommandLine.h>
#include <Misc/Parse.h>
#include <IEOSSDKManager.h>
#include <IOnlineSubsystemEOS.h>
#include <OnlineSubsystemNames.h>
#include <OnlineSubsystemUtils.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <eos_connect.h>
#include <eos_sdk.h>

FString FROPEOSIdToken::MakeLoginOptions(const UWorld* World)
{
    IOnlineSubsystemEOS* EOSSubsystem = static_cast<IOnlineSubsystemEOS*>(Online::GetSubsystem(World, EOS_SUBSYSTEM));
    const IEOSPlatformHandlePtr Platform = EOSSubsystem ? EOSSubsystem->GetEOSPlatformHandle() : nullptr;
    const EOS_HConnect Connect = Platform ? EOS_Platform_GetConnectInterface(*Platform) : nullptr;
    if (!Connect || EOS_Connect_GetLoggedInUsersCount(Connect) <= 0)
    {
        return FString();
    }

    EOS_Connect_CopyIdTokenOptions CopyOptions = {};
    CopyOptions.ApiVersion = EOS_CONNECT_COPYIDTOKEN_API_LATEST;
    CopyOptions.LocalUserId = EOS_Connect_GetLoggedInUserByIndex(Connect, 0);

    EOS_Connect_IdToken* IdToken = nullptr;
    const EOS_EResult CopyResult = EOS_Connect_CopyIdToken(Connect, &CopyOptions, &IdToken);
    if (CopyResult != EOS_EResult::EOS_Success)
    {
        UE_LOG(LogROPGame, Warning, TEXT("[EOS] ID token not available : %s"), UTF8_TO_TCHAR(EOS_EResult_ToString(CopyResult)));
        return FString();
    }

    char UserId[EOS_PRODUCTUSERID_MAX_LENGTH + 1] = {};
    int32_t UserIdLength = sizeof(UserId);
    FString LoginOptions;
    if (EOS_ProductUserId_ToString(IdToken->ProductUserId, UserId, &UserIdLength) == EOS_EResult::EOS_Success)
    {
        LoginOptions = FString::Printf(TEXT("?%s=%s?%s=%s"), UserOption, UTF8_TO_TCHAR(UserId), TokenOption, UTF8_TO_TCHAR(IdToken->JsonWebToken));
    }
    EOS_Connect_IdToken_Release(IdToken);

    return LoginOptions;
}

bool FROPEOSIdToken::CanVerify()
{
    /* AROPGameSession::ShouldUseOnlineSession과 같은 기준 : -EpicApp으로 띄운 서버만 EOS를 쓴다 */
    FString EpicApp;
    return IsRunningDedicatedServer() && FParse::Value(FCommandLine::Get(), TEXT("EpicApp="), EpicApp) && !EpicApp.IsEmpty();
}

FString FROPEOSIdToken::GetToken(const FString& Options)
{
    return UGameplayStatics::ParseOption(Options, TokenOption);
}

void FROPEOSIdToken::VerifyLoginOptions(const UWorld* World, const FString& Options, TFunction<void(const FString&)> OnVerified)
{
    const FString UserString = UGameplayStatics::ParseOption(Options, UserOption);
    const FString TokenString = GetToken(Options);
    if (UserString.IsEmpty() || TokenString.IsEmpty())
    {
        UE_LOG(LogROPGame, Warning, TEXT("[EOS] No ID token in login options."));
        OnVerified(FString());
        return;
    }

    IOnlineSubsystemEOS* EOSSubsystem = CanVerify() ? static_cast<IOnlineSubsystemEOS*>(Online::GetSubsystem(World, EOS_SUBSYSTEM)) : nullptr;
    const IEOSPlatformHandlePtr Platform = EOSSubsystem ? EOSSubsystem->GetEOSPlatformHandle() : nullptr;
    const EOS_HConnect Connect = Platform ? EOS_Platform_GetConnectInterface(*Platform) : nullptr;
    if (!Connect)
    {
        UE_LOG(LogROPGame, Error, TEXT("[EOS] ID token verification unavailable on this server."));
        OnVerified(FString());
        return;
    }

    const FTCHARToUTF8 TokenUtf8(*TokenString);
    EOS_Connect_IdToken IdToken = {};
    IdToken.ApiVersion = EOS_CONNECT_IDTOKEN_API_LATEST;
    IdToken.ProductUserId = EOS_ProductUserId_FromString(TCHAR_TO_UTF8(*UserString));
    IdToken.JsonWebToken = TokenUtf8.Get();

    EOS_Connect_VerifyIdTokenOptions VerifyOptions = {};
    VerifyOptions.ApiVersion = EOS_CONNECT_VERIFYIDTOKEN_API_LATEST;
    VerifyOptions.IdToken = &IdToken;

    /* EOS의 콜백은 C 함수라 람다를 직접 넘길 수 없다 → 힙에 옮겨 ClientData로 넘기고 콜백에서 지운다 */
    using FOnVerified = TFunction<void(const FString&)>;
    EOS_Connect_VerifyIdToken(Connect, &VerifyOptions, new FOnVerified(MoveTemp(OnVerified)),
        [](const EOS_Connect_VerifyIdTokenCallbackInfo* Data)
    {
        /* 재시도 중 알림이면 아직 끝난 것이 아니다 */
        if (EOS_EResult_IsOperationComplete(Data->ResultCode) == EOS_FALSE)
        {
            return;
        }

        const TUniquePtr<FOnVerified> Callback(static_cast<FOnVerified*>(Data->ClientData));

        /* 클라이언트가 적어 보낸 ID가 아니라, EOS가 토큰에서 확인해 준 ID를 쓴다 */
        FString AccountId;
        char VerifiedId[EOS_PRODUCTUSERID_MAX_LENGTH + 1] = {};
        int32_t VerifiedIdLength = sizeof(VerifiedId);
        if (Data->ResultCode == EOS_EResult::EOS_Success
            && EOS_ProductUserId_ToString(Data->ProductUserId, VerifiedId, &VerifiedIdLength) == EOS_EResult::EOS_Success)
        {
            AccountId = UTF8_TO_TCHAR(VerifiedId);
            UE_LOG(LogROPGame, Log, TEXT("[EOS] ID token verified : AccountId[%s]"), *AccountId);
        }
        else
        {
            UE_LOG(LogROPGame, Warning, TEXT("[EOS] ID token rejected : %s"), UTF8_TO_TCHAR(EOS_EResult_ToString(Data->ResultCode)));
        }

        (*Callback)(AccountId);
    });
}
