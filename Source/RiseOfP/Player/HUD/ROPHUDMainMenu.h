// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/HUD.h>
#include <UI/Defines/ROPUIEnums.h>
#include <Game/Instance/ROPOnlineSessionSubsystem.h>
#include "ROPHUDMainMenu.generated.h"

class UROPWidgetMainMenu;
class UROPWidgetServerBrowser;
class UROPWidgetConfirmPopup;
class UROPViewModelServerBrowser;
class UROPViewModelConfirmPopup;
class UMVVMViewModelBase;
class UStringTable;
class USoundBase;
class ULevelSequence;
class ULevelSequencePlayer;
class ALevelSequenceActor;

/**
 * 메인 메뉴 HUD
 *
 * 흐름
 *  1. 타이틀 화면 (원작 UIW_TitleScreen) : "계속하려면 아무 키나 누르세요"
 *  2. 아무 키 → 서버 목록 화면을 띄우고 바로 서버를 찾는다
 *       로그인이 안 돼 있으면 로그인부터 (처리 중 팝업 : 로그인 중 → 서버 목록 확인 중). 결과가 오면 팝업을 닫는다
 *  3. 서버를 고르면 확인 팝업 → 서버 목록을 닫고 접속 연출 시퀀스(스틸하트 박동 3번) → 접속 중 팝업 → 서버로 이동. 실패하면 목록을 다시 열고 알림 팝업
 *  4. 새로고침(R) : 다시 찾는다,  종료(Esc) : 확인 팝업 → 게임 종료
 *
 * 서버 목록·팝업은 MVVM : 이 HUD가 ViewModel을 전역 컬렉션에 등록하고 위젯을 만든다 (위젯은 이름으로 ViewModel을 찾는다).
 * 온라인 처리(로그인·검색·참가)는 UROPOnlineSessionSubsystem.
 */
UCLASS()
class RISEOFP_API AROPHUDMainMenu : public AHUD
{
	GENERATED_BODY()

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

#pragma region [Setup]
private:
    void CreateViewModels();
    void RemoveViewModels();
    void CreateWidgets();
    void BindOnlineSession();
    void UnbindOnlineSession();
#pragma endregion

#pragma region [Flow]
private:
    /* 로그인 → 서버 검색 (로그인돼 있으면 바로 검색) */
    void StartServerSearch();

private:
    /* 타이틀에서 아무 키 */
    void HandlePressAnyKey();
    void HandleJoinRequested(int32 ResultIndex);
    void HandleRefreshRequested();
    void HandleQuitRequested();

private:
    UFUNCTION()
    void HandleLoginComplete(bool bWasSuccessful, const FString& Error);

    UFUNCTION()
    void HandleSessionsFound(bool bWasSuccessful, const TArray<FROPOnlineSessionEntry>& Sessions);

    UFUNCTION()
    void HandleJoinComplete(bool bWasSuccessful, const FString& Error);
#pragma endregion

#pragma region [Join]
private:
    /* 접속 확인 뒤 : 서버 목록을 닫고 음악을 줄인 뒤 접속 연출 시퀀스(JoinSequence)를 튼다 (없으면 바로 접속) */
    void BeginJoin(int32 ResultIndex);

    /* 시퀀스가 끝나면 접속 중 팝업을 띄우고 서버에 접속한다 */
    UFUNCTION()
    void HandleJoinSequenceFinished();
    void JoinPendingServer();
#pragma endregion

#pragma region [Popup]
private:
    /* 팝업을 띄운다. 떠 있는 동안 서버 목록은 입력을 받지 않는다 */
    void OpenPopup(const FText& Title, const FText& Message, EROPPopupButtons Buttons);
    void ClosePopup();

    /* 알림 팝업 (확인만). 확인하면 닫힌다 */
    void OpenNoticePopup(const FText& Message, const FString& Detail = FString());

    /* 문구 표(TextTable)에서 문구를 꺼낸다. 키는 ROPUITextKey::MainMenu (UI/Defines/ROPUITextKeys.h). 표가 없으면 키를 그대로 보인다 */
    FText GetTableText(const TCHAR* Key) const;
#pragma endregion

#pragma region [Widgets]
private:
    UPROPERTY(Transient)
    TObjectPtr<UROPWidgetMainMenu> MainMenuWidget;

    UPROPERTY(Transient)
    TObjectPtr<UROPWidgetServerBrowser> ServerBrowserWidget;

    UPROPERTY(Transient)
    TObjectPtr<UROPWidgetConfirmPopup> PopupWidget;
#pragma endregion

#pragma region [ViewModels]
private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelServerBrowser> ServerBrowserViewModel;

    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelConfirmPopup> PopupViewModel;
#pragma endregion

#pragma region [OnlineSession]
    UPROPERTY(Transient)
    TObjectPtr<UROPOnlineSessionSubsystem> OnlineSession;
#pragma endregion

#pragma region [Variables]
    /* 서버를 찾는 중(로그인 포함)인지. 이 동안 새로고침을 다시 받지 않는다 */
    bool bSearching = false;

    /* 접속 연출을 기다리는 중인 접속 대상 (없으면 INDEX_NONE) */
    int32 PendingJoinResultIndex = INDEX_NONE;

    UPROPERTY(Transient)
    TObjectPtr<ULevelSequencePlayer> JoinSequencePlayer;

    UPROPERTY(Transient)
    TObjectPtr<ALevelSequenceActor> JoinSequenceActor;
#pragma endregion

private:
    /* 아무 키를 누른 뒤 트는 메뉴 음악 : BGM 표(DT_BGM)의 행 이름 (원작 행 TitleD1_P = MU_MS_Title_DLC_Cue). UROPSoundSubsystem으로 튼다 */
    UPROPERTY(EditDefaultsOnly, Category = "MainMenu|Sound")
    FName MenuMusicName = TEXT("TitleD1_P");

    /* 접속할 때 음악이 사라지는 시간 */
    UPROPERTY(EditDefaultsOnly, Category = "MainMenu|Sound", meta = (ClampMin = "0"))
    float MenuMusicFadeOutTime = 2.f;

    /* 접속 전 연출 (스틸하트 박동 3번 + 박동 소리). 끝나면 접속한다 */
    UPROPERTY(EditDefaultsOnly, Category = "MainMenu|Join")
    TObjectPtr<ULevelSequence> JoinSequence;

private:
    /* 문구 표 (ST_MainMenu). 팝업·안내 문구는 GetTableText로 꺼낸다 */
    UPROPERTY(EditDefaultsOnly, Category = "MainMenu|Text")
    TObjectPtr<UStringTable> TextTable;

private:
    /* 전역 컬렉션 이름 (각 위젯의 ViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "MainMenu|Widget")
    FName ServerBrowserViewModelName = TEXT("ServerBrowser");

    UPROPERTY(EditDefaultsOnly, Category = "MainMenu|Widget")
    FName PopupViewModelName = TEXT("ConfirmPopup");

private:
    UPROPERTY(EditAnywhere, Category = "MainMenu|Widget")
    TSubclassOf<UROPWidgetMainMenu> MainMenuWidgetClass;

    UPROPERTY(EditAnywhere, Category = "MainMenu|Widget")
    TSubclassOf<UROPWidgetServerBrowser> ServerBrowserWidgetClass;

    UPROPERTY(EditAnywhere, Category = "MainMenu|Widget")
    TSubclassOf<UROPWidgetConfirmPopup> PopupWidgetClass;
#pragma endregion
};
