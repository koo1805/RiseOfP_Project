// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPLoadingScreenSubsystem.h"
#include <Engine/Engine.h>
#include <Engine/World.h>
#include <Engine/GameViewportClient.h>
#include <GameFramework/GameStateBase.h>
#include <GameFramework/PlayerController.h>
#include <MoviePlayer.h>
#include <Engine/Texture2D.h>
#include <UObject/UObjectGlobals.h>
#include <Widgets/SWidget.h>
#include <Game/Instance/ROPGameInstance.h>
#include <Game/State/Lobby/ROPGSLobby.h>
#include <Game/State/InGame/ROPGSInGame.h>
#include <UI/Widget/Loading/ROPWidgetLoading.h>
#include <GlobalDefines/ROPLogDefines.h>

void UROPLoadingScreenSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    if (GetGameInstance()->IsDedicatedServerInstance())
    {
        return;
    }

    FCoreUObjectDelegates::PreLoadMap.AddUObject(this, &ThisClass::HandlePreLoadMap);
    FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &ThisClass::HandlePostLoadMap);

    PreloadLoadingImages();

    bInitialized = true;
}

void UROPLoadingScreenSubsystem::Deinitialize()
{
    FCoreUObjectDelegates::PreLoadMap.RemoveAll(this);
    FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);

    HideLoadingScreen();
    MoviePlayerWidget = nullptr;
    bInitialized = false;

    Super::Deinitialize();
}

ETickableTickType UROPLoadingScreenSubsystem::GetTickableTickType() const
{
    return HasAnyFlags(RF_ClassDefaultObject) ? ETickableTickType::Never : ETickableTickType::Conditional;
}

bool UROPLoadingScreenSubsystem::IsTickable() const
{
    return bInitialized;
}

UWorld* UROPLoadingScreenSubsystem::GetTickableGameObjectWorld() const
{
    UGameInstance* GameInstance = GetGameInstance();
    return GameInstance ? GameInstance->GetWorld() : nullptr;
}

TStatId UROPLoadingScreenSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UROPLoadingScreenSubsystem, STATGROUP_Tickables);
}

void UROPLoadingScreenSubsystem::Tick(float DeltaTime)
{
    /* 에디터 시뮬레이트는 조종하는 플레이어(폰)가 없어 Spawning 단계에서 끝나지 않는다 → 로딩 화면을 쓰지 않는다
       (시뮬레이트 중 빙의하면 뷰포트가 일반 플레이로 바뀌어 다시 평소대로 판정) */
    const UGameInstance* OwningGI = GetGameInstance();
    const UGameViewportClient* ViewportClient = OwningGI ? OwningGI->GetGameViewportClient() : nullptr;
    if (ViewportClient && ViewportClient->IsSimulateInEditorViewport())
    {
        if (LoadingWidget)
        {
            HideLoadingScreen();
        }
        return;
    }

    float WaitingRatio = 0.f;
    const EROPLoadingStage Stage = EvaluateStage(WaitingRatio);
    const double Now = FPlatformTime::Seconds();

    if (Stage != EROPLoadingStage::Ready)
    {
        LastNeededTime = Now;
        if (!LoadingWidget)
        {
            ShowLoadingScreen();
        }
    }

    if (!LoadingWidget)
    {
        CurrentStage = EROPLoadingStage::None;

        /* 첫 로딩이 (뷰포트 로딩 화면 없이) 끝났으면 다음부터는 일반 로딩 위젯 */
        if (Stage == EROPLoadingStage::Ready && !bLoadingMap)
        {
            bFirstLoad = false;
            MoviePlayerWidget = nullptr;
            HandoffProgress = 0.f;
        }
        return;
    }

    if (Stage != CurrentStage)
    {
        UE_LOG(LogROPGame, Log, TEXT("Loading screen stage : %s -> %s"),
            *UEnum::GetValueAsString(CurrentStage), *UEnum::GetValueAsString(Stage));
        CurrentStage = Stage;
    }

    UpdateProgress(DeltaTime, Stage, WaitingRatio);

    if (Stage == EROPLoadingStage::Ready)
    {
        const UROPGameInstance* GI = Cast<UROPGameInstance>(GetGameInstance());
        const float HoldTime = GI ? GI->GetLoadingScreenHoldTime() : 0.5f;
        const float MinimumTime = GetMinimumDisplayTime();

        /* 첫 로딩은 MoviePlayer 화면부터 이어지므로 처음 뜬 시각부터 잰다 */
        const double StartTime = (IsUsingFirstLoadingScreen() && FirstLoadStartTime > 0.0) ? FirstLoadStartTime : ShownTime;

        if (Now - LastNeededTime >= HoldTime && Now - StartTime >= MinimumTime)
        {
            HideLoadingScreen();
        }
    }
}

EROPLoadingStage UROPLoadingScreenSubsystem::EvaluateStage(float& OutWaitingRatio) const
{
    OutWaitingRatio = 0.f;

    if (bLoadingMap)
    {
        return EROPLoadingStage::LoadingMap;
    }

    UGameInstance* GI = GetGameInstance();
    UWorld* World = GI ? GI->GetWorld() : nullptr;
    if (!World)
    {
        return EROPLoadingStage::LoadingMap;
    }

    if (World->IsInSeamlessTravel())
    {
        /* 중간 맵에 도착하기 전 = 이동 시작, 도착한 뒤 = 목적지 로드 중 */
        const FSeamlessTravelHandler& Handler = GEngine->SeamlessTravelHandlerForWorld(World);
        return Handler.HasSwitchedToDefaultMap() ? EROPLoadingStage::LoadingMap : EROPLoadingStage::Traveling;
    }

    const AGameStateBase* GameState = World->GetGameState();
    if (!GameState)
    {
        /* 클라이언트는 맵 로드 뒤 GameState가 복제되어야 진행 상태를 안다 */
        return World->GetNetMode() == NM_Client ? EROPLoadingStage::PreparingWorld : EROPLoadingStage::Ready;
    }

    const bool bGameplayMap = GameState->IsA<AROPGSInGame>() || GameState->IsA<AROPGSLobby>();

    if (const AROPGSInGame* InGameGS = Cast<AROPGSInGame>(GameState))
    {
        const EROPInGamePhase Phase = InGameGS->GetInGamePhase();
        if (Phase == EROPInGamePhase::None || Phase == EROPInGamePhase::WaitingPlayers)
        {
            const int32 Expected = InGameGS->GetNumExpectedPlayers();
            OutWaitingRatio = Expected > 0 ? static_cast<float>(InGameGS->GetNumArrivedPlayers()) / Expected : 0.f;
            return EROPLoadingStage::WaitingPlayers;
        }
    }

    if (bGameplayMap)
    {
        const APlayerController* PC = GI->GetFirstLocalPlayerController(World);
        /* 조종이 시작되기(AcknowledgePossession) 전에 닫으면 맵 도착 가림막이 깔리기 전에 맵이 보인다 */
        if (!PC || !PC->GetPawn() || PC->AcknowledgedPawn != PC->GetPawn())
        {
            return EROPLoadingStage::Spawning;
        }
    }

    return EROPLoadingStage::Ready;
}

void UROPLoadingScreenSubsystem::UpdateProgress(float DeltaTime, EROPLoadingStage Stage, float WaitingRatio)
{
    float StageMin = 0.f;
    float StageMax = 1.f;
    GetStageRange(Stage, WaitingRatio, StageMin, StageMax);

    /* 단계가 바뀌면 그 단계 시작점까지 올리고, 단계 안에서는 끝의 95%까지만 다가간다(줄어들지 않음) */
    DisplayedProgress = FMath::Max(DisplayedProgress, StageMin);

    const bool bReady = Stage == EROPLoadingStage::Ready;
    const float Cap = bReady ? 1.f : StageMin + (StageMax - StageMin) * 0.95f;
    const float Speed = bReady ? 8.f : 1.5f;

    if (Cap > DisplayedProgress)
    {
        DisplayedProgress += (Cap - DisplayedProgress) * (1.f - FMath::Exp(-DeltaTime * Speed));
    }

    LoadingWidget->SetLoadingProgress(DisplayedProgress, Stage);
}

TSubclassOf<UROPWidgetLoading> UROPLoadingScreenSubsystem::GetWidgetClassToUse() const
{
    const UROPGameInstance* GI = Cast<UROPGameInstance>(GetGameInstance());
    if (!GI)
    {
        return nullptr;
    }

    if (IsUsingFirstLoadingScreen())
    {
        return GI->GetFirstLoadingScreenWidgetClass();
    }

    return GI->GetLoadingScreenWidgetClass();
}

void UROPLoadingScreenSubsystem::ShowLoadingScreen()
{
    UROPGameInstance* GI = Cast<UROPGameInstance>(GetGameInstance());
    UGameViewportClient* ViewportClient = GI ? GI->GetGameViewportClient() : nullptr;
    if (!ViewportClient)
    {
        return;
    }

    const TSubclassOf<UROPWidgetLoading> WidgetClass = GetWidgetClassToUse();
    if (!WidgetClass)
    {
        return;
    }

    /* Outer = GameInstance : 맵이 바뀌어도 위젯이 남는다 */
    LoadingWidget = CreateWidget<UROPWidgetLoading>(GI, WidgetClass);
    if (!LoadingWidget)
    {
        return;
    }

    LoadingSlateWidget = LoadingWidget->TakeWidget();
    ViewportClient->AddViewportWidgetContent(LoadingSlateWidget.ToSharedRef(), GI->GetLoadingScreenZOrder());

    DisplayedProgress = HandoffProgress;
    HandoffProgress = 0.f;
    ShownTime = FPlatformTime::Seconds();
    LastNeededTime = ShownTime;
    if (IsUsingFirstLoadingScreen() && FirstLoadStartTime <= 0.0)
    {
        FirstLoadStartTime = ShownTime;
    }

    InitWidget(LoadingWidget);

    UE_LOG(LogROPGame, Log, TEXT("Loading screen shown : Widget[%s], First[%d]"),
        *GetNameSafe(WidgetClass.Get()), bFirstLoad ? 1 : 0);
}

void UROPLoadingScreenSubsystem::HideLoadingScreen()
{
    const bool bWasShown = LoadingSlateWidget.IsValid();
    if (bWasShown)
    {
        UGameInstance* GI = GetGameInstance();
        if (UGameViewportClient* ViewportClient = GI ? GI->GetGameViewportClient() : nullptr)
        {
            ViewportClient->RemoveViewportWidgetContent(LoadingSlateWidget.ToSharedRef());
        }

        UE_LOG(LogROPGame, Log, TEXT("Loading screen hidden (%.2fs)"), FPlatformTime::Seconds() - ShownTime);
    }

    LoadingSlateWidget.Reset();
    LoadingWidget = nullptr;
    CurrentStage = EROPLoadingStage::None;

    /* 첫 로딩 화면이 닫혔다 → 다음부터는 일반 로딩 위젯 */
    bFirstLoad = false;
    MoviePlayerWidget = nullptr;

    if (bWasShown)
    {
        OnLoadingScreenHidden.Broadcast();
    }
}

void UROPLoadingScreenSubsystem::HandlePreLoadMap(const FString& MapName)
{
    bLoadingMap = true;
    SetupMoviePlayerLoadingScreen();
}

void UROPLoadingScreenSubsystem::HandlePostLoadMap(UWorld* LoadedWorld)
{
    bLoadingMap = false;

    /* 이어서 뜨는 뷰포트 로딩 화면이 MoviePlayer 화면의 진행률에서 이어받는다 */
    HandoffProgress = MoviePlayerWidget ? MoviePlayerWidget->GetLoadingProgress() : 0.f;
}

void UROPLoadingScreenSubsystem::SetupMoviePlayerLoadingScreen()
{
    /* 에디터(PIE)·데디케이티드 서버·-NoLoadingScreen에서는 꺼져 있다 */
    if (!IsMoviePlayerEnabled())
    {
        return;
    }

    IGameMoviePlayer* MoviePlayer = GetMoviePlayer();
    UROPGameInstance* GI = Cast<UROPGameInstance>(GetGameInstance());
    if (!MoviePlayer || !GI)
    {
        return;
    }

    const TSubclassOf<UROPWidgetLoading> WidgetClass = GetWidgetClassToUse();
    MoviePlayerWidget = WidgetClass ? CreateWidget<UROPWidgetLoading>(GI, WidgetClass) : nullptr;

    FLoadingScreenAttributes Attributes;
    Attributes.bAutoCompleteWhenLoadingCompletes = true;
    Attributes.MinimumLoadingScreenDisplayTime = GetMinimumDisplayTime();
    if (IsUsingFirstLoadingScreen() && FirstLoadStartTime <= 0.0)
    {
        FirstLoadStartTime = FPlatformTime::Seconds();
    }

    if (MoviePlayerWidget)
    {
        InitWidget(MoviePlayerWidget);

        /* 로드 중에는 게임 스레드가 멈춰 서브시스템이 진행률을 갱신할 수 없다 → 위젯 틱이 맵 로드 구간 끝 쪽으로 스스로 채운다 */
        float StageMin = 0.f;
        float StageMax = 1.f;
        GetStageRange(EROPLoadingStage::LoadingMap, 0.f, StageMin, StageMax);
        MoviePlayerWidget->StartAutoProgress(0.f, StageMin + (StageMax - StageMin) * 0.95f, EROPLoadingStage::LoadingMap);
        HandoffProgress = 0.f;

        Attributes.WidgetLoadingScreen = MoviePlayerWidget->TakeWidget();
    }
    else
    {
        Attributes.WidgetLoadingScreen = FLoadingScreenAttributes::NewTestLoadingScreenWidget();
    }

    MoviePlayer->SetupLoadingScreen(Attributes);
}

void UROPLoadingScreenSubsystem::GetStageRange(EROPLoadingStage Stage, float WaitingRatio, float& OutMin, float& OutMax)
{
    switch (Stage)
    {
    case EROPLoadingStage::Traveling:      OutMin = 0.00f; OutMax = 0.15f; break;
    case EROPLoadingStage::LoadingMap:     OutMin = 0.15f; OutMax = 0.60f; break;
    case EROPLoadingStage::PreparingWorld: OutMin = 0.60f; OutMax = 0.80f; break;
    case EROPLoadingStage::WaitingPlayers: OutMin = 0.80f; OutMax = 0.80f + 0.15f * FMath::Clamp(WaitingRatio, 0.f, 1.f); break;
    case EROPLoadingStage::Spawning:       OutMin = 0.95f; OutMax = 0.99f; break;
    default:                               OutMin = 1.00f; OutMax = 1.00f; break;
    }
}

void UROPLoadingScreenSubsystem::PreloadLoadingImages()
{
    const UROPGameInstance* GI = Cast<UROPGameInstance>(GetGameInstance());
    if (!GI)
    {
        return;
    }

    for (const TSoftObjectPtr<UTexture2D>& Image : GI->GetLoadingScreenImages())
    {
        if (UTexture2D* Texture = Image.LoadSynchronous())
        {
            PreloadedLoadingImages.AddUnique(Texture);
        }
    }
}

UTexture2D* UROPLoadingScreenSubsystem::PickLoadingImage() const
{
    return PreloadedLoadingImages.Num() > 0 ? PreloadedLoadingImages[FMath::RandRange(0, PreloadedLoadingImages.Num() - 1)].Get() : nullptr;
}

FText UROPLoadingScreenSubsystem::PickLoadingTip() const
{
    const UROPGameInstance* GI = Cast<UROPGameInstance>(GetGameInstance());
    const TArray<FText>* Tips = GI ? &GI->GetLoadingScreenTips() : nullptr;
    return (Tips && Tips->Num() > 0) ? (*Tips)[FMath::RandRange(0, Tips->Num() - 1)] : FText::GetEmpty();
}

void UROPLoadingScreenSubsystem::InitWidget(UROPWidgetLoading* Widget) const
{
    if (Widget)
    {
        Widget->InitLoadingScreen(PickLoadingImage(), PickLoadingTip());
    }
}

bool UROPLoadingScreenSubsystem::IsUsingFirstLoadingScreen() const
{
    /* 에디터 실행(PIE)에서는 첫 로딩 화면을 쓰지 않고 언제나 일반 로딩 위젯(UIW_Loading) */
    if (GIsEditor)
    {
        return false;
    }

    const UROPGameInstance* GI = Cast<UROPGameInstance>(GetGameInstance());
    return bFirstLoad && GI && GI->GetFirstLoadingScreenWidgetClass();
}

float UROPLoadingScreenSubsystem::GetMinimumDisplayTime() const
{
    const UROPGameInstance* GI = Cast<UROPGameInstance>(GetGameInstance());
    if (!GI)
    {
        return 1.0f;
    }

    return IsUsingFirstLoadingScreen() ? GI->GetFirstLoadingScreenMinimumDisplayTime() : GI->GetLoadingScreenMinimumDisplayTime();
}
