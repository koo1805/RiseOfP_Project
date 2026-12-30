// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPHUDMainMenu.h"
#include <Engine/GameInstance.h>
#include <Kismet/KismetSystemLibrary.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/MainMenu/ROPViewModelServerBrowser.h>
#include <UI/ViewModel/ROPViewModelConfirmPopup.h>
#include <UI/Widget/MainMenu/ROPWidgetMainMenu.h>
#include <UI/Widget/MainMenu/ROPWidgetServerBrowser.h>
#include <UI/Widget/Popup/ROPWidgetConfirmPopup.h>
#include <UI/Defines/ROPUITextKeys.h>
#include <Game/Instance/ROPGameInstance.h>
#include <Sound/ROPSoundSubsystem.h>
#include <LevelSequence.h>
#include <LevelSequencePlayer.h>
#include <LevelSequenceActor.h>
#include <Internationalization/StringTable.h>
#include <GlobalDefines/ROPLogDefines.h>

/* 문구 표 키 (UI/Defines/ROPUITextKeys.h) */
namespace TextKey = ROPUITextKey::MainMenu;

void AROPHUDMainMenu::BeginPlay()
{
    Super::BeginPlay();

    /* 위젯은 만들어질 때 전역 컬렉션에서 ViewModel을 찾으므로 먼저 등록한다 */
    CreateViewModels();
    CreateWidgets();
    BindOnlineSession();

    /* 서버가 내보내서 돌아왔으면 이유를 보여 준다 */
    UROPGameInstance* GameInstance = GetGameInstance<UROPGameInstance>();
    const FText KickReason = GameInstance ? GameInstance->TakeKickReason() : FText::GetEmpty();
    if (!KickReason.IsEmpty())
    {
        OpenNoticePopup(KickReason);
    }
}

void AROPHUDMainMenu::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    UnbindOnlineSession();

    for (UUserWidget* Widget : TArray<UUserWidget*>{ PopupWidget, ServerBrowserWidget, MainMenuWidget })
    {
        if (Widget)
        {
            Widget->RemoveFromParent();
        }
    }
    PopupWidget = nullptr;
    ServerBrowserWidget = nullptr;
    MainMenuWidget = nullptr;

    RemoveViewModels();

    Super::EndPlay(EndPlayReason);
}

#pragma region [Setup]
void AROPHUDMainMenu::CreateViewModels()
{
    ServerBrowserViewModel = NewObject<UROPViewModelServerBrowser>(this);
    ServerBrowserViewModel->OnJoinRequested.AddUObject(this, &ThisClass::HandleJoinRequested);
    ServerBrowserViewModel->OnRefreshRequested.AddUObject(this, &ThisClass::HandleRefreshRequested);
    ServerBrowserViewModel->OnQuitRequested.AddUObject(this, &ThisClass::HandleQuitRequested);

    PopupViewModel = NewObject<UROPViewModelConfirmPopup>(this);

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (!Collection)
    {
        UE_LOG(LogROPGame, Warning, TEXT("[MainMenu] MVVM game subsystem not found"));
        return;
    }

    /* 전역 컬렉션은 GameInstance 단위라 맵을 옮겨도 남는다 (인게임 HUD가 같은 이름으로 등록했을 수 있다) → 이전 것을 빼고 바꾼다 */
    auto Register = [Collection](UClass* ContextClass, FName ContextName, UMVVMViewModelBase* ViewModel)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = ContextClass;
        Context.ContextName = ContextName;

        if (Collection->FindViewModelInstance(Context))
        {
            Collection->RemoveViewModel(Context);
        }
        Collection->AddViewModelInstance(Context, ViewModel);
    };

    Register(UROPViewModelServerBrowser::StaticClass(), ServerBrowserViewModelName, ServerBrowserViewModel);
    Register(UROPViewModelConfirmPopup::StaticClass(), PopupViewModelName, PopupViewModel);
}

void AROPHUDMainMenu::RemoveViewModels()
{
    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;

    auto Unregister = [Collection](UClass* ContextClass, FName ContextName, UMVVMViewModelBase* ViewModel)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = ContextClass;
        Context.ContextName = ContextName;

        /* 다른 HUD가 이미 바꿔 넣었으면 건드리지 않는다 */
        if (Collection && ViewModel && Collection->FindViewModelInstance(Context) == ViewModel)
        {
            Collection->RemoveViewModel(Context);
        }
    };

    Unregister(UROPViewModelServerBrowser::StaticClass(), ServerBrowserViewModelName, ServerBrowserViewModel);
    Unregister(UROPViewModelConfirmPopup::StaticClass(), PopupViewModelName, PopupViewModel);

    if (ServerBrowserViewModel)
    {
        ServerBrowserViewModel->OnJoinRequested.RemoveAll(this);
        ServerBrowserViewModel->OnRefreshRequested.RemoveAll(this);
        ServerBrowserViewModel->OnQuitRequested.RemoveAll(this);
    }
    ServerBrowserViewModel = nullptr;
    PopupViewModel = nullptr;
}

void AROPHUDMainMenu::CreateWidgets()
{
    APlayerController* PlayerController = GetOwningPlayerController();

    MainMenuWidget = CreateWidget<UROPWidgetMainMenu>(PlayerController, MainMenuWidgetClass);
    checkf(MainMenuWidget, TEXT("[%s] - Invalid MainMenuWidget"), LOG_CALLINFO);
    MainMenuWidget->OnPressAnyKey.AddUObject(this, &ThisClass::HandlePressAnyKey);
    MainMenuWidget->AddToViewport(0);

    if (ServerBrowserWidgetClass)
    {
        ServerBrowserWidget = CreateWidget<UROPWidgetServerBrowser>(PlayerController, ServerBrowserWidgetClass);
        ServerBrowserWidget->AddToViewport(10);
    }
    else
    {
        UE_LOG(LogROPGame, Warning, TEXT("[MainMenu] ServerBrowserWidgetClass is not set"));
    }

    if (PopupWidgetClass)
    {
        PopupWidget = CreateWidget<UROPWidgetConfirmPopup>(PlayerController, PopupWidgetClass);
        PopupWidget->AddToViewport(20);
    }
    else
    {
        UE_LOG(LogROPGame, Warning, TEXT("[MainMenu] PopupWidgetClass is not set"));
    }
}

void AROPHUDMainMenu::BindOnlineSession()
{
    OnlineSession = UROPOnlineSessionSubsystem::Get(GetWorld());
    if (!OnlineSession)
    {
        UE_LOG(LogROPGame, Warning, TEXT("[MainMenu] Online session subsystem not found"));
        return;
    }

    OnlineSession->OnLoginComplete.AddDynamic(this, &ThisClass::HandleLoginComplete);
    OnlineSession->OnSessionsFound.AddDynamic(this, &ThisClass::HandleSessionsFound);
    OnlineSession->OnJoinComplete.AddDynamic(this, &ThisClass::HandleJoinComplete);

    if (OnlineSession->IsLoggedIn())
    {
        MainMenuWidget->SetAccountName(FText::FromString(OnlineSession->GetLoggedInDisplayName()));
    }
}

void AROPHUDMainMenu::UnbindOnlineSession()
{
    if (OnlineSession)
    {
        OnlineSession->OnLoginComplete.RemoveAll(this);
        OnlineSession->OnSessionsFound.RemoveAll(this);
        OnlineSession->OnJoinComplete.RemoveAll(this);
    }
    OnlineSession = nullptr;
}
#pragma endregion

#pragma region [Flow]
void AROPHUDMainMenu::StartServerSearch()
{
    if (bSearching)
    {
        return;
    }

    if (!OnlineSession)
    {
        OpenNoticePopup(GetTableText(TextKey::SearchFailed), TEXT("Online session subsystem not found"));
        return;
    }

    bSearching = true;

    /* 실패는 서브시스템이 바로 알려 오므로(Handle~) 반환값은 보지 않는다 */
    if (OnlineSession->IsLoggedIn())
    {
        OpenPopup(GetTableText(TextKey::PopupTitleServer), GetTableText(TextKey::Searching), EROPPopupButtons::None);
        OnlineSession->FindSessions();
    }
    else
    {
        OpenPopup(GetTableText(TextKey::PopupTitleServer), GetTableText(TextKey::LoggingIn), EROPPopupButtons::None);
        OnlineSession->Login();
    }
}

void AROPHUDMainMenu::HandlePressAnyKey()
{
    if (!ServerBrowserViewModel)
    {
        return;
    }

    ServerBrowserViewModel->SetSessions({});
    ServerBrowserViewModel->SetStatusText(FText::GetEmpty());
    ServerBrowserViewModel->OpenBrowser();

    if (UROPSoundSubsystem* BGM = UROPSoundSubsystem::Get(this))
    {
        BGM->PlayBGMByName(MenuMusicName);
    }

    StartServerSearch();
}

void AROPHUDMainMenu::HandleLoginComplete(bool bWasSuccessful, const FString& Error)
{
    if (!bSearching)
    {
        return;
    }

    if (!bWasSuccessful)
    {
        bSearching = false;
        ServerBrowserViewModel->SetStatusText(GetTableText(TextKey::LoginFailed));
        OpenNoticePopup(GetTableText(TextKey::LoginFailed), Error);
        return;
    }

    if (MainMenuWidget)
    {
        MainMenuWidget->SetAccountName(FText::FromString(OnlineSession->GetLoggedInDisplayName()));
    }

    OpenPopup(GetTableText(TextKey::PopupTitleServer), GetTableText(TextKey::Searching), EROPPopupButtons::None);
    OnlineSession->FindSessions();
}

void AROPHUDMainMenu::HandleSessionsFound(bool bWasSuccessful, const TArray<FROPOnlineSessionEntry>& Sessions)
{
    if (!bSearching)
    {
        return;
    }

    bSearching = false;

    ServerBrowserViewModel->SetSessions(bWasSuccessful ? Sessions : TArray<FROPOnlineSessionEntry>());

    if (!bWasSuccessful)
    {
        ServerBrowserViewModel->SetStatusText(GetTableText(TextKey::SearchFailed));
        OpenNoticePopup(GetTableText(TextKey::SearchFailed));
        return;
    }

    ServerBrowserViewModel->SetStatusText(Sessions.Num() == 0 ? GetTableText(TextKey::NoServer) : FText::GetEmpty());
    ClosePopup();
}

void AROPHUDMainMenu::HandleJoinRequested(int32 ResultIndex)
{
    if (!OnlineSession || bSearching || PendingJoinResultIndex != INDEX_NONE)
    {
        return;
    }

    const FROPOnlineSessionEntry* Session = OnlineSession->GetFoundSessions().FindByPredicate([ResultIndex](const FROPOnlineSessionEntry& Entry)
        {
            return Entry.ResultIndex == ResultIndex;
        });
    if (!Session)
    {
        return;
    }

    FFormatNamedArguments Args;
    Args.Add(TEXT("Name"), FText::FromString(Session->ServerName));
    OpenPopup(GetTableText(TextKey::PopupTitleServer), FText::Format(GetTableText(TextKey::JoinConfirm), Args), EROPPopupButtons::ConfirmCancel);

    PopupViewModel->OnConfirmed.AddWeakLambda(this, [this, ResultIndex]()
        {
            BeginJoin(ResultIndex);
        });
    PopupViewModel->OnCanceled.AddUObject(this, &ThisClass::ClosePopup);
}

void AROPHUDMainMenu::HandleJoinComplete(bool bWasSuccessful, const FString& Error)
{
    /* 성공하면 서버로 이동하며 이 맵이 내려간다 (접속 중 팝업은 그대로 둔다) */
    if (!bWasSuccessful)
    {
        /* 박동 동안 닫았던 서버 목록을 다시 연다 */
        if (ServerBrowserViewModel)
        {
            ServerBrowserViewModel->OpenBrowser();
        }
        OpenNoticePopup(GetTableText(TextKey::JoinFailed), Error);
    }
}

void AROPHUDMainMenu::HandleRefreshRequested()
{
    StartServerSearch();
}

void AROPHUDMainMenu::HandleQuitRequested()
{
    OpenPopup(GetTableText(TextKey::PopupTitleQuit), GetTableText(TextKey::QuitConfirm), EROPPopupButtons::ConfirmCancel);

    PopupViewModel->OnConfirmed.AddWeakLambda(this, [this]()
        {
            UKismetSystemLibrary::QuitGame(this, GetOwningPlayerController(), EQuitPreference::Quit, false);
        });
    PopupViewModel->OnCanceled.AddUObject(this, &ThisClass::ClosePopup);
}
#pragma endregion

#pragma region [Join]
void AROPHUDMainMenu::BeginJoin(int32 ResultIndex)
{
    PendingJoinResultIndex = ResultIndex;

    ClosePopup();
    if (ServerBrowserViewModel)
    {
        ServerBrowserViewModel->CloseBrowser();
    }

    if (UROPSoundSubsystem* BGM = UROPSoundSubsystem::Get(this))
    {
        BGM->StopBGM(MenuMusicFadeOutTime);
    }

    if (!JoinSequence)
    {
        UE_LOG(LogROPGame, Warning, TEXT("[MainMenu] JoinSequence is not set, join without sequence"));
        JoinPendingServer();
        return;
    }

    ALevelSequenceActor* SequenceActor = nullptr;
    JoinSequencePlayer = ULevelSequencePlayer::CreateLevelSequencePlayer(this, JoinSequence, FMovieSceneSequencePlaybackSettings(), SequenceActor);
    JoinSequenceActor = SequenceActor;
    if (!JoinSequencePlayer)
    {
        JoinPendingServer();
        return;
    }

    JoinSequencePlayer->OnFinished.AddDynamic(this, &ThisClass::HandleJoinSequenceFinished);
    JoinSequencePlayer->Play();
}

void AROPHUDMainMenu::HandleJoinSequenceFinished()
{
    JoinPendingServer();
}

void AROPHUDMainMenu::JoinPendingServer()
{
    const int32 ResultIndex = PendingJoinResultIndex;
    PendingJoinResultIndex = INDEX_NONE;

    if (!OnlineSession || ResultIndex == INDEX_NONE)
    {
        return;
    }

    OpenPopup(GetTableText(TextKey::PopupTitleServer), GetTableText(TextKey::Joining), EROPPopupButtons::None);
    OnlineSession->JoinSession(ResultIndex);
}
#pragma endregion

#pragma region [Popup]
void AROPHUDMainMenu::OpenPopup(const FText& Title, const FText& Message, EROPPopupButtons Buttons)
{
    if (!PopupViewModel)
    {
        return;
    }

    /* 이전 팝업에 걸린 연결을 비우고 새로 연다 */
    if (PopupViewModel->GetIsOpen())
    {
        PopupViewModel->ClosePopup();
    }

    if (ServerBrowserViewModel)
    {
        ServerBrowserViewModel->SetInputSuspended(true);
    }

    PopupViewModel->OpenPopup(Title, Message, Buttons);
}

void AROPHUDMainMenu::ClosePopup()
{
    if (PopupViewModel && PopupViewModel->GetIsOpen())
    {
        PopupViewModel->ClosePopup();
    }

    if (ServerBrowserViewModel)
    {
        ServerBrowserViewModel->SetInputSuspended(false);
    }
}

void AROPHUDMainMenu::OpenNoticePopup(const FText& Message, const FString& Detail)
{
    if (!Detail.IsEmpty())
    {
        UE_LOG(LogROPGame, Warning, TEXT("[MainMenu] %s (%s)"), *Message.ToString(), *Detail);
    }

    OpenPopup(GetTableText(TextKey::PopupTitleServer), Message, EROPPopupButtons::ConfirmOnly);
    PopupViewModel->OnConfirmed.AddUObject(this, &ThisClass::ClosePopup);
}

FText AROPHUDMainMenu::GetTableText(const TCHAR* Key) const
{
    if (!TextTable)
    {
        UE_LOG(LogROPGame, Warning, TEXT("[MainMenu] TextTable is not set (key %s)"), Key);
        return FText::FromString(Key);
    }

    return FText::FromStringTable(TextTable->GetStringTableId(), Key);
}
#pragma endregion
