// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPPlayerDataSubsystem.h"
#include <Dom/JsonObject.h>
#include <Engine/Engine.h>
#include <Engine/GameInstance.h>
#include <Engine/World.h>
#include <GenericPlatform/GenericPlatformHttp.h>
#include <HAL/IConsoleManager.h>
#include <HAL/PlatformMisc.h>
#include <HttpManager.h>
#include <HttpModule.h>
#include <Interfaces/IHttpResponse.h>
#include <Serialization/JsonReader.h>
#include <Serialization/JsonSerializer.h>
#include <Serialization/JsonWriter.h>
#include <GlobalDefines/ROPLogDefines.h>

#if !UE_BUILD_SHIPPING
namespace
{
    /* 시험용 콘솔 명령. 데디케이티드 서버 콘솔 창에서 쓴다. 실제 플레이어를 건드리지 않도록 ID 앞에 test_를 붙인다 */
    FAutoConsoleCommandWithWorldAndArgs GROPPlayerDataTestSaveCommand(
        TEXT("ROP.PlayerData.TestSave"),
        TEXT("저장소에 시험 값을 저장. 예 : ROP.PlayerData.TestSave juyeon 100"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            UROPPlayerDataSubsystem* Subsystem = UROPPlayerDataSubsystem::Get(World);
            if (!Subsystem || Args.Num() < 2)
            {
                UE_LOG(LogROPGame, Warning, TEXT("[PlayerData] TestSave : dedicated server only, args = <Id> <Ergo>"));
                return;
            }

            const FString PlayerId = TEXT("test_") + Args[0];

            const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
            Entry->SetStringField(TEXT("item_id"), TEXT("DA_RoseSword"));
            Entry->SetNumberField(TEXT("quantity"), 1);

            FROPPlayerSaveData SaveData;
            SaveData.Ergo = FCString::Atoi(*Args[1]);
            SaveData.Inventory = MakeShared<FJsonObject>();
            SaveData.Inventory->SetArrayField(TEXT("entries"), { MakeShared<FJsonValueObject>(Entry) });

            Subsystem->SavePlayerData(PlayerId, SaveData, FROPOnPlayerDataSaved::CreateLambda([PlayerId](bool bSuccess)
            {
                UE_LOG(LogROPGame, Display, TEXT("[PlayerData] TestSave %s : %s"), *PlayerId, bSuccess ? TEXT("Success") : TEXT("Failed"));
            }));
        }));

    FAutoConsoleCommandWithWorldAndArgs GROPPlayerDataTestLoadCommand(
        TEXT("ROP.PlayerData.TestLoad"),
        TEXT("저장소에서 시험 값을 불러오기. 예 : ROP.PlayerData.TestLoad juyeon"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            UROPPlayerDataSubsystem* Subsystem = UROPPlayerDataSubsystem::Get(World);
            if (!Subsystem || Args.IsEmpty())
            {
                UE_LOG(LogROPGame, Warning, TEXT("[PlayerData] TestLoad : dedicated server only, args = <Id>"));
                return;
            }

            const FString PlayerId = TEXT("test_") + Args[0];
            Subsystem->LoadPlayerData(PlayerId, FROPOnPlayerDataLoaded::CreateLambda([PlayerId](EROPPlayerDataLoadResult Result, const FROPPlayerSaveData& SaveData)
            {
                switch (Result)
                {
                    case EROPPlayerDataLoadResult::Loaded:
                    {
                        const TArray<TSharedPtr<FJsonValue>>* Entries = nullptr;
                        SaveData.Inventory->TryGetArrayField(TEXT("entries"), Entries);
                        UE_LOG(LogROPGame, Display, TEXT("[PlayerData] TestLoad %s : Loaded, Ergo[%d], Entries[%d]"),
                            *PlayerId, SaveData.Ergo, Entries ? Entries->Num() : 0);
                        break;
                    }
                    case EROPPlayerDataLoadResult::NewPlayer:
                    {
                        UE_LOG(LogROPGame, Display, TEXT("[PlayerData] TestLoad %s : NewPlayer"), *PlayerId);
                        break;
                    }
                    case EROPPlayerDataLoadResult::Failed:
                    {
                        UE_LOG(LogROPGame, Display, TEXT("[PlayerData] TestLoad %s : Failed"), *PlayerId);
                        break;
                    }
                }
            }));
        }));
}
#endif

#pragma region[Parent Functions Override]
bool UROPPlayerDataSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    /* 서버 전용. PIE의 데디케이티드 서버도 포함한다 */
    const UGameInstance* GameInstance = Cast<UGameInstance>(Outer);
    return GameInstance && GameInstance->IsDedicatedServerInstance() && Super::ShouldCreateSubsystem(Outer);
}

void UROPPlayerDataSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    ReadConnectionSettings();

    if (IsAvailable())
    {
        constexpr float RetryCheckInterval = 0.5f;
        RetryTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
        {
            RetryDueRequests();
            return true;
        }), RetryCheckInterval);
    }
}

void UROPPlayerDataSubsystem::Deinitialize()
{
    FTSTicker::RemoveTicker(RetryTickerHandle);

    /* 종료하면서 부른 저장이 끝날 때까지 기다린다 */
    FlushRequests();

    Super::Deinitialize();
}
#pragma endregion

#pragma region[Member Functions]
UROPPlayerDataSubsystem* UROPPlayerDataSubsystem::Get(const UObject* WorldContextObject)
{
    const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
    const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
    return GameInstance ? GameInstance->GetSubsystem<UROPPlayerDataSubsystem>() : nullptr;
}

void UROPPlayerDataSubsystem::LoadPlayerData(const FString& PlayerId, FROPOnPlayerDataLoaded OnLoaded)
{
    if (!IsAvailable() || PlayerId.IsEmpty())
    {
        UE_LOG(LogROPGame, Warning, TEXT("[PlayerData] Load skipped : Available[%d], PlayerId[%s]"), IsAvailable(), *PlayerId);
        OnLoaded.ExecuteIfBound(EROPPlayerDataLoadResult::Failed, FROPPlayerSaveData());
        return;
    }

    const TSharedRef<FQueuedRequest> Request = MakeShared<FQueuedRequest>();
    Request->Verb = TEXT("GET");
    Request->Url = FString::Printf(TEXT("%s?select=ergo,inventory,growth&player_id=eq.%s"), *TableUrl, *FGenericPlatformHttp::UrlEncode(PlayerId));
    Request->OnFinished = [PlayerId, OnLoaded](const FHttpResponsePtr& Response, bool bConnected)
    {
        FROPPlayerSaveData SaveData;
        EROPPlayerDataLoadResult Result = EROPPlayerDataLoadResult::Failed;
        if (CheckResponse(TEXT("Load"), PlayerId, Response, bConnected))
        {
            Result = ParseLoadResponse(Response, SaveData);
            if (Result == EROPPlayerDataLoadResult::Failed)
            {
                UE_LOG(LogROPGame, Error, TEXT("[PlayerData] Load failed : unexpected response content, PlayerId[%s]"), *PlayerId);
            }
        }

        OnLoaded.ExecuteIfBound(Result, SaveData);
    };

    EnqueueRequest(PlayerId, Request);
}

void UROPPlayerDataSubsystem::SavePlayerData(const FString& PlayerId, const FROPPlayerSaveData& SaveData, FROPOnPlayerDataSaved OnSaved)
{
    if (!IsAvailable() || PlayerId.IsEmpty() || !SaveData.Inventory.IsValid())
    {
        UE_LOG(LogROPGame, Warning, TEXT("[PlayerData] Save skipped : Available[%d], PlayerId[%s], Inventory[%d]"),
            IsAvailable(), *PlayerId, SaveData.Inventory.IsValid());
        OnSaved.ExecuteIfBound(false);
        return;
    }

    /* 부른 시점의 값을 바로 문자열로 만든다 (줄에서 기다리는 동안 값이 바뀌어도 영향 없음) */
    const TSharedRef<FJsonObject> Row = MakeShared<FJsonObject>();
    Row->SetStringField(TEXT("player_id"), PlayerId);
    Row->SetNumberField(TEXT("ergo"), SaveData.Ergo);
    Row->SetObjectField(TEXT("inventory"), SaveData.Inventory);
    if (SaveData.Growth.IsValid())
    {
        Row->SetObjectField(TEXT("growth"), SaveData.Growth);
    }

    FString Body;
    FJsonSerializer::Serialize(Row, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Body));

    const TSharedRef<FQueuedRequest> Request = MakeShared<FQueuedRequest>();
    Request->Verb = TEXT("POST");
    Request->Url = TableUrl + TEXT("?on_conflict=player_id");
    Request->Body = MoveTemp(Body);
    Request->OnFinished = [PlayerId, OnSaved](const FHttpResponsePtr& Response, bool bConnected)
    {
        OnSaved.ExecuteIfBound(CheckResponse(TEXT("Save"), PlayerId, Response, bConnected));
    };

    EnqueueRequest(PlayerId, Request);
}

void UROPPlayerDataSubsystem::PrepareLogin(const FString& PlayerId, TFunction<void()> OnReady)
{
    PreparedLogins.Remove(PlayerId);

    LoadPlayerData(PlayerId, FROPOnPlayerDataLoaded::CreateWeakLambda(this,
        [this, PlayerId, OnReady = MoveTemp(OnReady)](EROPPlayerDataLoadResult Result, const FROPPlayerSaveData& SaveData)
    {
        PreparedLogins.Add(PlayerId, { Result, SaveData });
        OnReady();
    }));
}

EROPPlayerDataLoadResult UROPPlayerDataSubsystem::TakePreparedLogin(const FString& PlayerId, FROPPlayerSaveData& OutSaveData)
{
    TPair<EROPPlayerDataLoadResult, FROPPlayerSaveData> Prepared;
    if (!PreparedLogins.RemoveAndCopyValue(PlayerId, Prepared))
    {
        return EROPPlayerDataLoadResult::Failed;
    }

    OutSaveData = Prepared.Value;
    return Prepared.Key;
}

void UROPPlayerDataSubsystem::FlushRequests()
{
    constexpr double MaxWaitSeconds = 5.0;
    constexpr float TickSeconds = 0.01f;

    /* 재시도를 기다리던 저장은 바로 보낸다 */
    bFlushing = true;
    for (TPair<FString, TArray<TSharedRef<FQueuedRequest>>>& Queue : RequestQueues)
    {
        FQueuedRequest& Front = *Queue.Value[0];
        Front.RetryTime = FMath::Min(Front.RetryTime, FPlatformTime::Seconds());
    }

    const double EndTime = FPlatformTime::Seconds() + MaxWaitSeconds;
    while (!RequestQueues.IsEmpty() && FPlatformTime::Seconds() < EndTime)
    {
        RetryDueRequests();

        /* 완료 콜백(HandleResponse)이 이 안에서 불려 다음 요청을 보낸다 */
        FHttpModule::Get().GetHttpManager().Tick(TickSeconds);
        FPlatformProcess::Sleep(TickSeconds);
    }

    for (const TPair<FString, TArray<TSharedRef<FQueuedRequest>>>& Queue : RequestQueues)
    {
        UE_LOG(LogROPGame, Error, TEXT("[PlayerData] %d request(s) not finished at shutdown : %s"), Queue.Value.Num(), *Queue.Key);
    }
    RequestQueues.Reset();
}

void UROPPlayerDataSubsystem::ReadConnectionSettings()
{
    FString ProjectUrl = FPlatformMisc::GetEnvironmentVariable(TEXT("ROP_SUPABASE_URL")).TrimStartAndEnd();
    const FString Key = FPlatformMisc::GetEnvironmentVariable(TEXT("ROP_SUPABASE_SECRET_KEY")).TrimStartAndEnd();

    if (ProjectUrl.IsEmpty() || Key.IsEmpty())
    {
        UE_LOG(LogROPGame, Log, TEXT("[PlayerData] Disabled : ROP_SUPABASE_URL or ROP_SUPABASE_SECRET_KEY is not set."));
        return;
    }

    /* 비밀키가 암호화되지 않은 통신으로 나가지 않게 한다 (같은 PC의 시험 서버만 예외) */
    if (!ProjectUrl.StartsWith(TEXT("https://")) && !ProjectUrl.StartsWith(TEXT("http://localhost:")))
    {
        UE_LOG(LogROPGame, Error, TEXT("[PlayerData] Disabled : ROP_SUPABASE_URL must start with https://"));
        return;
    }

    while (ProjectUrl.RemoveFromEnd(TEXT("/")))
    {
    }

    SecretKey = Key;
    TableUrl = ProjectUrl + TEXT("/rest/v1/player_data");

    UE_LOG(LogROPGame, Log, TEXT("[PlayerData] Enabled : %s"), *TableUrl);
}

void UROPPlayerDataSubsystem::EnqueueRequest(const FString& PlayerId, const TSharedRef<FQueuedRequest>& Request)
{
    TArray<TSharedRef<FQueuedRequest>>& Queue = RequestQueues.FindOrAdd(PlayerId);
    Queue.Add(Request);

    if (Queue.Num() == 1)
    {
        SendFrontRequest(PlayerId);
    }
    else if (Queue[0]->RetryTime > 0.0)
    {
        ResolveWaitingRequests(PlayerId);
    }
}

void UROPPlayerDataSubsystem::SendFrontRequest(const FString& PlayerId)
{
    constexpr float TimeoutSeconds = 10.0f;

    FQueuedRequest& Front = *RequestQueues.FindChecked(PlayerId)[0];
    Front.RetryTime = 0.0;

    const FHttpRequestRef HttpRequest = FHttpModule::Get().CreateRequest();
    HttpRequest->SetVerb(Front.Verb);
    HttpRequest->SetURL(Front.Url);
    HttpRequest->SetTimeout(TimeoutSeconds);
    HttpRequest->SetHeader(TEXT("User-Agent"), TEXT("RiseOfPServer/1.0"));
    HttpRequest->SetHeader(TEXT("apikey"), SecretKey);
    if (Front.IsSave())
    {
        HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json; charset=utf-8"));
        /* 같은 player_id가 있으면 덮어쓰고, 저장한 내용은 돌려받지 않는다 */
        HttpRequest->SetHeader(TEXT("Prefer"), TEXT("resolution=merge-duplicates,return=minimal"));
        HttpRequest->SetContentAsString(Front.Body);
    }

    HttpRequest->OnProcessRequestComplete().BindWeakLambda(this, [this, PlayerId](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
    {
        HandleResponse(PlayerId, Response, bConnected);
    });

    /* 보내지 못해도 완료 콜백은 불린다 → 반환값은 보지 않는다. 바로 불릴 수도 있으므로 이 뒤에서 줄을 건드리지 않는다 */
    HttpRequest->ProcessRequest();
}

void UROPPlayerDataSubsystem::HandleResponse(const FString& PlayerId, const FHttpResponsePtr& Response, bool bConnected)
{
    /* 2초, 4초, 8초, 16초 뒤. 종료 중에는 FlushRequests가 끝낼 때까지 짧은 간격으로 계속 */
    constexpr int32 MaxRetryCount = 4;
    constexpr double FirstRetryDelay = 2.0;
    constexpr double FlushRetryDelay = 0.5;

    TArray<TSharedRef<FQueuedRequest>>* Queue = RequestQueues.Find(PlayerId);
    if (!Queue || Queue->IsEmpty())
    {
        return;
    }

    const TSharedRef<FQueuedRequest> Front = (*Queue)[0];
    if (Front->IsSave() && IsTemporaryFailure(Response, bConnected) && (bFlushing || Front->RetryCount < MaxRetryCount))
    {
        const double Delay = bFlushing ? FlushRetryDelay : FirstRetryDelay * (1 << Front->RetryCount);
        ++Front->RetryCount;
        Front->RetryTime = FPlatformTime::Seconds() + Delay;

        UE_LOG(LogROPGame, Warning, TEXT("[PlayerData] Save will be retried in %.1fs (%d) : HTTP %d, PlayerId[%s]"),
            Delay, Front->RetryCount, Response.IsValid() ? Response->GetResponseCode() : 0, *PlayerId);

        ResolveWaitingRequests(PlayerId);
        return;
    }

    Queue->RemoveAt(0);
    if (Queue->IsEmpty())
    {
        RequestQueues.Remove(PlayerId);
    }
    else
    {
        SendFrontRequest(PlayerId);
    }

    Front->OnFinished(Response, bConnected);
}

void UROPPlayerDataSubsystem::ResolveWaitingRequests(const FString& PlayerId)
{
    TArray<TSharedRef<FQueuedRequest>>& Queue = RequestQueues.FindChecked(PlayerId);

    /* 콜백에서 줄이 바뀔 수 있으므로 줄을 먼저 정리하고 콜백은 마지막에 부른다 */
    TArray<TSharedRef<FQueuedRequest>> Cancelled;
    while (Queue.Num() > 1 && Queue[0]->RetryTime > 0.0)
    {
        if (Queue[1]->IsSave())
        {
            UE_LOG(LogROPGame, Log, TEXT("[PlayerData] Failed save replaced by a newer one : PlayerId[%s]"), *PlayerId);
            Cancelled.Add(Queue[0]);
            Queue.RemoveAt(0);
        }
        else
        {
            UE_LOG(LogROPGame, Warning, TEXT("[PlayerData] Load refused while a save is waiting for retry : PlayerId[%s]"), *PlayerId);
            Cancelled.Add(Queue[1]);
            Queue.RemoveAt(1);
        }
    }

    /* 새 저장으로 바뀌었으면 기다리지 않고 바로 보낸다 */
    if (Queue[0]->RetryTime <= 0.0)
    {
        SendFrontRequest(PlayerId);
    }

    for (const TSharedRef<FQueuedRequest>& Request : Cancelled)
    {
        Request->OnFinished(nullptr, false);
    }
}

void UROPPlayerDataSubsystem::RetryDueRequests()
{
    const double Now = FPlatformTime::Seconds();

    /* 보내는 동안 줄이 바뀔 수 있으므로 대상을 먼저 모은다 */
    TArray<FString> DuePlayerIds;
    for (const TPair<FString, TArray<TSharedRef<FQueuedRequest>>>& Queue : RequestQueues)
    {
        const double RetryTime = Queue.Value[0]->RetryTime;
        if (RetryTime > 0.0 && RetryTime <= Now)
        {
            DuePlayerIds.Add(Queue.Key);
        }
    }

    for (const FString& PlayerId : DuePlayerIds)
    {
        SendFrontRequest(PlayerId);
    }
}

bool UROPPlayerDataSubsystem::IsTemporaryFailure(const FHttpResponsePtr& Response, bool bConnected)
{
    if (!bConnected || !Response.IsValid())
    {
        return true;
    }

    const int32 Code = Response->GetResponseCode();
    return Code >= EHttpResponseCodes::ServerError || Code == EHttpResponseCodes::RequestTimeout || Code == EHttpResponseCodes::TooManyRequests;
}

EROPPlayerDataLoadResult UROPPlayerDataSubsystem::ParseLoadResponse(const FHttpResponsePtr& Response, FROPPlayerSaveData& OutSaveData)
{
    /* 조건에 맞는 줄의 배열이 온다. 없는 플레이어면 빈 배열 */
    TArray<TSharedPtr<FJsonValue>> Rows;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Response->GetContentAsString()), Rows))
    {
        return EROPPlayerDataLoadResult::Failed;
    }

    if (Rows.IsEmpty())
    {
        return EROPPlayerDataLoadResult::NewPlayer;
    }

    const TSharedPtr<FJsonObject>* Row = nullptr;
    const TSharedPtr<FJsonObject>* Inventory = nullptr;
    int32 Ergo = 0;
    if (!Rows[0].IsValid() || !Rows[0]->TryGetObject(Row)
        || !(*Row)->TryGetNumberField(TEXT("ergo"), Ergo)
        || !(*Row)->TryGetObjectField(TEXT("inventory"), Inventory))
    {
        return EROPPlayerDataLoadResult::Failed;
    }

    /* null은 강화한 적 없는 플레이어. 객체가 아닌 값까지 그렇게 다루면 다음 저장 때 기존 강화를 덮어쓴다 */
    const TSharedPtr<FJsonValue> GrowthValue = (*Row)->TryGetField(TEXT("growth"));
    if (GrowthValue.IsValid() && !GrowthValue->IsNull())
    {
        const TSharedPtr<FJsonObject>* Growth = nullptr;
        if (!GrowthValue->TryGetObject(Growth))
        {
            return EROPPlayerDataLoadResult::Failed;
        }
        OutSaveData.Growth = *Growth;
    }

    OutSaveData.Ergo = Ergo;
    OutSaveData.Inventory = *Inventory;
    return EROPPlayerDataLoadResult::Loaded;
}

bool UROPPlayerDataSubsystem::CheckResponse(const TCHAR* Action, const FString& PlayerId, const FHttpResponsePtr& Response, bool bConnected)
{
    if (!bConnected || !Response.IsValid())
    {
        UE_LOG(LogROPGame, Error, TEXT("[PlayerData] %s failed : no response, PlayerId[%s]"), Action, *PlayerId);
        return false;
    }

    if (!EHttpResponseCodes::IsOk(Response->GetResponseCode()))
    {
        UE_LOG(LogROPGame, Error, TEXT("[PlayerData] %s failed : HTTP %d, PlayerId[%s], %s"),
            Action, Response->GetResponseCode(), *PlayerId, *Response->GetContentAsString().Left(300));
        return false;
    }

    return true;
}
#pragma endregion
