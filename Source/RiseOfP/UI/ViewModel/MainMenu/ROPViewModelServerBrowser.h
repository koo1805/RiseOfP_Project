// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/ViewModel/ROPViewModelUIScreen.h>
#include <Game/Instance/ROPOnlineSessionSubsystem.h>
#include "ROPViewModelServerBrowser.generated.h"

/* 서버 목록(ListView)에 넣는 한 줄 */
UCLASS(BlueprintType)
class RISEOFP_API UROPUIServerItem : public UObject
{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadOnly, Category = "ServerBrowser")
    FROPOnlineSessionEntry Session;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnServerJoinRequested, int32 /*ResultIndex*/);
DECLARE_MULTICAST_DELEGATE(FROPOnServerBrowserRequest);

/**
 * 서버 목록 화면 ViewModel (메인 메뉴)
 *
 * 채우는 쪽 : AROPHUDMainMenu (온라인 세션 서브시스템의 검색 결과를 넣는다)
 * 보는 쪽   : 서버 목록 위젯(UROPWidgetServerBrowser)
 * 받는 쪽   : AROPHUDMainMenu가 OnJoinRequested / OnRefreshRequested / OnQuitRequested에 연결한다
 *
 *  - bIsOpen    : 화면이 떠 있는지
 *  - Items      : 검색된 서버 (검색 결과 순서)
 *  - StatusText : 목록 대신 보일 안내 (예 : 접속할 수 있는 서버가 없습니다). 비어 있으면 숨긴다
 *  - bInputSuspended(부모) : 팝업이 떠 있는 동안 입력을 받지 않는다
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelServerBrowser : public UROPViewModelUIScreen
{
    GENERATED_BODY()

#pragma region [Owner]
public:
    void OpenBrowser();
    void CloseBrowser();

    /* UROPViewModelUIScreen */
    virtual void CloseScreen() override;

    /* 검색 결과로 목록을 바꾼다 */
    void SetSessions(const TArray<FROPOnlineSessionEntry>& Sessions);

    void SetStatusText(const FText& InStatusText);

    bool GetIsOpen() const { return bIsOpen; }
    const TArray<TObjectPtr<UROPUIServerItem>>& GetItems() const { return Items; }
    const FText& GetStatusText() const { return StatusText; }
#pragma endregion

#pragma region [View]
public:
    /* 고른 서버에 접속을 요청한다 (검색 결과 번호) */
    UFUNCTION(BlueprintCallable, Category = "ServerBrowser")
    void RequestJoin(int32 ResultIndex);

    UFUNCTION(BlueprintCallable, Category = "ServerBrowser")
    void RequestRefresh();

    UFUNCTION(BlueprintCallable, Category = "ServerBrowser")
    void RequestQuit();
#pragma endregion

public:
    FROPOnServerJoinRequested OnJoinRequested;
    FROPOnServerBrowserRequest OnRefreshRequested;
    FROPOnServerBrowserRequest OnQuitRequested;

private:
    /* 화면이 떠 있고 위에 팝업이 없을 때만 요청을 받는다 */
    bool CanAcceptRequest() const { return bIsOpen && !GetInputSuspended(); }

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsOpen, meta = (AllowPrivateAccess = "true"))
    bool bIsOpen = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetItems, meta = (AllowPrivateAccess = "true"))
    TArray<TObjectPtr<UROPUIServerItem>> Items;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetStatusText, meta = (AllowPrivateAccess = "true"))
    FText StatusText;
};
