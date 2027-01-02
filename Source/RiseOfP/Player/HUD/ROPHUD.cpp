// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPHUD.h"
#include <Blueprint/UserWidget.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemInterface.h>
#include <GameFramework/PlayerState.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <UI/Widget/HUD/ROPWidgetGameHUD.h>
#include <UI/ViewModel/ROPViewModelPlayerStatus.h>
#include <UI/ViewModel/ROPViewModelInteraction.h>
#include <UI/ViewModel/ROPViewModelReviveGauge.h>
#include <UI/ViewModel/ROPViewModelPartyMember.h>
#include <UI/ViewModel/ROPViewModelHUDCountdown.h>
#include <UI/ViewModel/ROPViewModelDepartureInfo.h>
#include <UI/ViewModel/ROPViewModelListMenu.h>
#include <UI/ViewModel/ROPViewModelTravel.h>
#include <UI/ViewModel/ROPViewModelLegionArmExchange.h>
#include <UI/ViewModel/ROPViewModelConfirmPopup.h>
#include <UI/ViewModel/ROPViewModelGameMenu.h>
#include <UI/ViewModel/ROPViewModelSetting.h>
#include <UI/ViewModel/ROPViewModelWindow.h>
#include <UI/Widget/Common/ROPWidgetWindow.h>
#include <Data/Travel/ROPTravelDestinationData.h>
#include <Game/State/InGame/ROPGSInGame.h>
#include <Game/State/Lobby/ROPGSLobby.h>
#include <Game/Instance/ROPOnlineSessionSubsystem.h>
#include <Kismet/KismetSystemLibrary.h>
#include <LevelObject/Stargazer/ROPStargazer.h>
#include <Engine/World.h>
#include <EngineUtils.h>
#include <Character/Player/ROPPlayerCharacter.h>
#include <Character/Components/ROPInteractorComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Player/Controller/ROPPlayerController.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>
#include <AbilitySystem/Attributes/ROPAttributeSetMonster.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <Player/Input/ROPInputComponent.h>
#include <Data/Coop/ROPCoopRules.h>
#include <Engine/GameInstance.h>
#include <UI/ViewModel/ROPViewModelInventory.h>
#include <UI/ViewModel/ROPViewModelQuickSlot.h>
#include <UI/ViewModel/ROPViewModelActiveWeapon.h>
#include <UI/ViewModel/ROPViewModelEquipment.h>
#include <UI/ViewModel/ROPViewModelInventoryItem.h>
#include <UI/ViewModel/ROPViewModelCurrency.h>
#include <UI/ViewModel/ROPViewModelItemAcquired.h>
#include <UI/ViewModel/ROPViewModelBossStatus.h>
#include <UI/ViewModel/ROPViewModelScreenFade.h>
#include <UI/ViewModel/ROPViewModelAlertKill.h>
#include <UI/ViewModel/ROPViewModelHUDVisibility.h>
#include <UI/ViewModel/ROPViewModelMonologue.h>
#include <Game/State/ROPGameStateBase.h>
#include <Character/Monster/ROPMonsterBase.h>
#include <LevelObject/CharacterRoom/ROPCharacterRoom.h>
#include <AbilitySystemGlobals.h>
#include <TimerManager.h>
#include <Engine/GameViewportClient.h>
#include <Engine/Level.h>
#include <Engine/LevelStreamingDynamic.h>
#include <UnrealClient.h>

#include "AbilitySystem/Component/ROPAbilitySystemComponent.h"
#include "UI/ViewModel/ROPViewModelGrowth.h"
#include <UI/ViewModel/ROPViewModelCharacterInfo.h>

AROPHUD::AROPHUD()
{
    /* 전원 기절 카운트다운 중에만 켠다 */
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
}

void AROPHUD::BeginPlay()
{
    Super::BeginPlay();

    AROPPlayerController* ROPPC = Cast<AROPPlayerController>(GetOwningPlayerController());
    if (nullptr == ROPPC || !ROPPC->IsLocalController())
    {
        return;
    }

    /* Seamless Travel : 이전 맵 HUD는 이동 액터로 따라오는데, 서버가 새 컨트롤러를 만들면 새 HUD가 하나 더 생긴다.
       로컬 HUD는 하나만 있어야 하므로 남은 HUD를 먼저 정리한다 (위젯·뷰모델·구독 해제) */
    if (UWorld* World = GetWorld())
    {
        for (TActorIterator<AROPHUD> It(World); It; ++It)
        {
            AROPHUD* OtherHUD = *It;
            if (OtherHUD && OtherHUD != this && !OtherHUD->IsActorBeingDestroyed())
            {
                ROP_LOG(LogROPGame, Log, TEXT("Destroy stale HUD [%s]"), *OtherHUD->GetName());
                OtherHUD->Destroy();
            }
        }
    }

    CreateViewModels();

    /* 맵에 들어오면 바로 게임 입력 모드 (커서 가두기 / 캡처). UI가 열리면 RefreshUIInputMode가 바꾼다 */
    ApplyGameInputMode();

    LoadCharacterRoomLevel();

    /* Main HUD Widget 생성 */
    if (MainHUDWidgetClass)
    {
        MainHUDWidget = CreateWidget<UROPWidgetGameHUD>(ROPPC, MainHUDWidgetClass);
        if (MainHUDWidget)
        {
            MainHUDWidget->AddToViewport();
        }
    }

    /* 이벤트는 바뀌는 순간에만 오므로, 이미 설정된 PlayerState(리슨 서버·스탠드얼론, 또는 복제가 HUD보다 먼저 온 클라이언트)는 직접 처리 */
    PlayerStateChangedHandle = ROPPC->OnSetPlayerStateDelegate.AddUObject(this, &ThisClass::OnPlayerStateChanged);
    OnPlayerStateChanged(nullptr, ROPPC->PlayerState);

    /* 상호작용 안내 : 조종하는 폰의 상호작용자 캡슐을 구독 (폰이 바뀌면 다시 연결, 이미 있는 폰은 직접 처리) */
    ROPPC->OnPossessedPawnChanged.AddDynamic(this, &ThisClass::OnPossessedPawnChanged);
    BindInteractor(ROPPC->GetPawn());

    /* 공용 소생 게이지 : GameState가 정해지면 구독 (이미 있으면 직접 처리) */
    if (UWorld* World = GetWorld())
    {
        GameStateSetHandle = World->GameStateSetEvent.AddUObject(this, &ThisClass::OnGameStateSet);
        BindGameState(World->GetGameState());
        BindLobbyGameState(World->GetGameState());

        /* 파티원 : GameState의 플레이어 추가·제거를 구독 */
        BindPartyGameState(World->GetGameState());
    }

    /* 맵에 도착하는 중이면 (컨트롤러가 HUD보다 먼저 안 경우) 가림막을 바로 깐다 */
    RefreshTravelArrival();
}

void AROPHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (AROPPlayerController* ROPPC = Cast<AROPPlayerController>(GetOwningPlayerController()))
    {
        ROPPC->OnSetPlayerStateDelegate.Remove(PlayerStateChangedHandle);
        ROPPC->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::OnPossessedPawnChanged);
    }

    if (UWorld* World = GetWorld())
    {
        World->GameStateSetEvent.Remove(GameStateSetHandle);
    }
    GameStateSetHandle.Reset();

    PlayerStateChangedHandle.Reset();
    UnbindPartyGameState();
    UnbindGameState();
    UnbindLobbyGameState();
    UnbindInteractor();
    UnbindInputComponent();
    /* 메뉴가 떠 있는 채로 HUD가 없어지면 입력 모드·커서를 되돌린다 (뷰모델을 빼기 전에) */
    CloseGameMenu();
    CloseConfirmPopup();
    CloseLegionArmExchange();
    CloseTravelScreen();
    CloseListMenu();
    UnbindAbilitySystem();
    if (InventoryViewModel)
    {
        InventoryViewModel->UnbindInventory();
    }
    if (CurrencyViewModel)
    {
        CurrencyViewModel->UnbindCurrency();
    }
    if (GrowthViewModel)
    {
        GrowthViewModel->UnbindGrowth();
    }
    if (CharacterInfoViewModel)
    {
        CharacterInfoViewModel->UnbindPlayer();
    }
    if (ItemAcquiredViewModel)
    {
        ItemAcquiredViewModel->UnbindInventory();
    }
    ReleaseViewModels();

    /* 위젯은 뷰포트에 남으므로 직접 뗀다 (Seamless Travel로 HUD가 바뀌면 이전 위젯이 겹쳐 남는다) */
    if (MainHUDWidget)
    {
        MainHUDWidget->RemoveFromParent();
        MainHUDWidget = nullptr;
    }

    /* 방 레벨을 내린다. 방이 켜져 있었으면 방 액터의 EndPlay가 시점을 되돌린다 */
    if (CharacterRoomStreaming)
    {
        CharacterRoomStreaming->OnLevelShown.RemoveDynamic(this, &ThisClass::RefreshCharacterRoom);
        CharacterRoomStreaming->SetIsRequestingUnloadAndRemoval(true);
        CharacterRoomStreaming = nullptr;
    }

    Super::EndPlay(EndPlayReason);
}

void AROPHUD::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    UpdateCountdownRemaining();
    UpdateDepartureRemaining();
}

void AROPHUD::OnPossessedPawnChanged(APawn* OldPawn, APawn* NewPawn)
{
    BindInteractor(NewPawn);
}

void AROPHUD::OnLobbyPhaseChanged(EROPLobbyPhase NewPhase, EROPLobbyPhase OldPhase)
{
    RefreshDepartureInfo();
}

void AROPHUD::OnGameStateSet(AGameStateBase* GameState)
{
    BindGameState(GameState);
    BindLobbyGameState(GameState);
    BindPartyGameState(GameState);
}

void AROPHUD::BindGameState(AGameStateBase* GameState)
{
    AROPGSInGame* InGameState = Cast<AROPGSInGame>(GameState);
    if (BoundInGameState.Get() == InGameState && InGameState)
    {
        return;
    }

    UnbindGameState();

    if (nullptr == ReviveGaugeViewModel)
    {
        return;
    }

    if (InGameState)
    {
        InGameState->OnReviveGaugeChanged.AddDynamic(this, &ThisClass::OnReviveGaugeChanged);
        InGameState->OnInGamePhaseChanged.AddDynamic(this, &ThisClass::OnInGamePhaseChanged);
        InGameState->OnAllDownedCountdownChanged.AddDynamic(this, &ThisClass::OnAllDownedCountdownChanged);
        BoundInGameState = InGameState;

        /* 처치 알림 : 뷰모델이 단계 변화를 직접 본다 */
        if (AlertKillViewModel)
        {
            AlertKillViewModel->BindGameState(InGameState, KillAlertDelay);
        }

        /* 보스 체력바 : 현재 보스와 보스방 입장 단계 */
        CurrentBossChangedHandle = InGameState->OnCurrentBossChanged.AddUObject(this, &ThisClass::OnCurrentBossChanged);
        BossEntryChangedHandle = InGameState->OnBossEntryChanged.AddUObject(this, &ThisClass::OnBossEntryChanged);
        BindBoss(InGameState->GetCurrentBoss());

        /* 보스 페이즈 전환 암전 */
        BossPhaseBlackoutChangedHandle = InGameState->OnBossPhaseBlackoutChanged.AddUObject(this, &ThisClass::OnBossPhaseBlackoutChanged);
        OnBossPhaseBlackoutChanged(InGameState->IsBossPhaseBlackout());

        /* 현재 값으로 한 번 채움 (Max 먼저) */
        ReviveGaugeViewModel->SetMaxReviveGauge(InGameState->GetMaxReviveGauge());
        ReviveGaugeViewModel->SetReviveGauge(InGameState->GetReviveGauge());

        /* 이미 카운트다운 중이거나 전멸·클리어했으면 (HUD가 늦게 생긴 경우) 바로 반영 */
        RefreshCountdown();
        RefreshWipePresentation();
    }

    ReviveGaugeViewModel->SetIsAvailable(nullptr != InGameState);
}

void AROPHUD::UnbindGameState()
{
    if (AROPGSInGame* InGameState = BoundInGameState.Get())
    {
        InGameState->OnReviveGaugeChanged.RemoveDynamic(this, &ThisClass::OnReviveGaugeChanged);
        InGameState->OnInGamePhaseChanged.RemoveDynamic(this, &ThisClass::OnInGamePhaseChanged);
        InGameState->OnAllDownedCountdownChanged.RemoveDynamic(this, &ThisClass::OnAllDownedCountdownChanged);
        InGameState->OnCurrentBossChanged.Remove(CurrentBossChangedHandle);
        InGameState->OnBossEntryChanged.Remove(BossEntryChangedHandle);
        InGameState->OnBossPhaseBlackoutChanged.Remove(BossPhaseBlackoutChangedHandle);
    }
    if (AlertKillViewModel)
    {
        AlertKillViewModel->UnbindGameState();
    }
    BoundInGameState.Reset();
    CurrentBossChangedHandle.Reset();
    BossEntryChangedHandle.Reset();
    BossPhaseBlackoutChangedHandle.Reset();
    UnbindBoss();
    OnBossPhaseBlackoutChanged(false);

    if (ReviveGaugeViewModel)
    {
        ReviveGaugeViewModel->SetIsAvailable(false);
    }

    /* 카운트다운도 끈다 */
    CountdownDeadlineServerTime = 0.0;
    RefreshTickEnabled();
    if (CountdownViewModel)
    {
        CountdownViewModel->SetIsCounting(false);
    }
}

void AROPHUD::OnBossPhaseBlackoutChanged(bool bBlackout)
{
    if (ScreenFadeViewModel)
    {
        ScreenFadeViewModel->SetBlackout(bBlackout);
    }
}

void AROPHUD::OnCurrentBossChanged(AROPMonsterBase* NewBoss)
{
    BindBoss(NewBoss);
}

void AROPHUD::OnBossEntryChanged()
{
    RefreshBossStatusVisible();
}

void AROPHUD::BindBoss(AROPMonsterBase* NewBoss)
{
    if (BoundBoss.Get() == NewBoss && NewBoss)
    {
        return;
    }

    UnbindBoss();

    if (NewBoss && BossStatusViewModel)
    {
        BoundBoss = NewBoss;
        BossStatusViewModel->SetBossName(NewBoss->GetDisplayName());

        if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(NewBoss))
        {
            BoundBossAbilitySystemComponent = ASC;
            BossHealthChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetCommon::GetHealthAttribute())
                .AddUObject(this, &ThisClass::HandleBossHealthChanged);
            BossMaxHealthChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetCommon::GetMaxHealthAttribute())
                .AddUObject(this, &ThisClass::HandleBossHealthChanged);
            BossHealthRegainChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetMonster::GetHealthRegainAttribute())
                .AddUObject(this, &ThisClass::HandleBossHealthChanged);
        }

        RefreshBossHealth();

        ROP_LOG(LogROPGame, Log, TEXT("Boss status bound : Boss[%s] Name[%s] Health[%.0f / %.0f]"),
            *GetNameSafe(NewBoss), *BossStatusViewModel->GetBossName().ToString(), BossStatusViewModel->GetHealth(), BossStatusViewModel->GetMaxHealth());
    }

    RefreshBossStatusVisible();
}

void AROPHUD::UnbindBoss()
{
    /* 보스가 바뀌면 이전 보스에게 준 피해 숫자는 지운다 */
    ClearBossDealtDamage();

    if (UAbilitySystemComponent* ASC = BoundBossAbilitySystemComponent.Get())
    {
        ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetCommon::GetHealthAttribute()).Remove(BossHealthChangedHandle);
        ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetCommon::GetMaxHealthAttribute()).Remove(BossMaxHealthChangedHandle);
        ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetMonster::GetHealthRegainAttribute()).Remove(BossHealthRegainChangedHandle);
    }

    BoundBoss.Reset();
    BoundBossAbilitySystemComponent.Reset();
    BossHealthChangedHandle.Reset();
    BossMaxHealthChangedHandle.Reset();
    BossHealthRegainChangedHandle.Reset();
}

bool AROPHUD::NotifyBossDamageDealt(AActor* Target, float Damage)
{
    if (!Target || Target != BoundBoss.Get() || !BossStatusViewModel)
    {
        return false;
    }

    if (Damage > 0.f)
    {
        /* 숫자가 떠 있으면 더하고, 이미 지워졌으면(0) 새로 시작한다. 시간은 마지막 타격부터 다시 센다 */
        BossStatusViewModel->SetDealtDamage(BossStatusViewModel->GetDealtDamage() + Damage);
        GetWorldTimerManager().SetTimer(BossDamageExpireTimerHandle, this, &ThisClass::ClearBossDealtDamage, BossDamageShowTime, false);
    }

    return true;
}

void AROPHUD::ClearBossDealtDamage()
{
    GetWorldTimerManager().ClearTimer(BossDamageExpireTimerHandle);

    if (BossStatusViewModel)
    {
        BossStatusViewModel->SetDealtDamage(0.f);
    }
}

void AROPHUD::HandleBossHealthChanged(const FOnAttributeChangeData& Data)
{
    RefreshBossHealth();
}

void AROPHUD::RefreshBossHealth()
{
    const UAbilitySystemComponent* ASC = BoundBossAbilitySystemComponent.Get();
    if (!ASC || !BossStatusViewModel)
    {
        return;
    }

    /* Max 먼저 (비율이 잠깐 1을 넘지 않게) */
    BossStatusViewModel->SetMaxHealth(ASC->GetNumericAttribute(UROPAttributeSetCommon::GetMaxHealthAttribute()));
    BossStatusViewModel->SetHealth(ASC->GetNumericAttribute(UROPAttributeSetCommon::GetHealthAttribute()));
    BossStatusViewModel->SetHealthRegain(ASC->GetNumericAttribute(UROPAttributeSetMonster::GetHealthRegainAttribute()));
}

void AROPHUD::RefreshBossStatusVisible()
{
    if (!BossStatusViewModel)
    {
        return;
    }

    /* 보스와 싸우는 동안 (조건은 GameState가 정한다. 보스 음악과 같은 기준) */
    const AROPGSInGame* InGameState = BoundInGameState.Get();
    const bool bVisible = InGameState && BoundBoss.IsValid() && InGameState->IsBossEngaged();

    if (BossStatusViewModel->GetIsVisible() != bVisible)
    {
        ROP_LOG(LogROPGame, Log, TEXT("Boss status visible : %d (Boss[%s])"), bVisible ? 1 : 0, *GetNameSafe(BoundBoss.Get()));
    }

    BossStatusViewModel->SetIsVisible(bVisible);
}

void AROPHUD::BindLobbyGameState(AGameStateBase* GameState)
{
    AROPGSLobby* LobbyGS = Cast<AROPGSLobby>(GameState);
    if (BoundLobbyGameState.Get() == LobbyGS)
    {
        return;
    }

    UnbindLobbyGameState();

    if (LobbyGS)
    {
        LobbyGS->OnLobbyPhaseChanged.AddDynamic(this, &ThisClass::OnLobbyPhaseChanged);
        LobbyDepartureChangedHandle = LobbyGS->OnDepartureChanged.AddUObject(this, &ThisClass::OnLobbyDepartureChanged);
        LobbyDepartureHeadcountChangedHandle = LobbyGS->OnDepartureHeadcountChanged.AddUObject(this, &ThisClass::OnLobbyDepartureHeadcountChanged);
        BoundLobbyGameState = LobbyGS;

        /* 이미 출발 준비 중이면 (HUD가 늦게 생긴 경우) 바로 반영 */
        RefreshDepartureInfo();
    }
}

void AROPHUD::UnbindLobbyGameState()
{
    AROPGSLobby* LobbyGS = BoundLobbyGameState.Get();
    if (!LobbyGS)
    {
        return;
    }

    LobbyGS->OnLobbyPhaseChanged.RemoveDynamic(this, &ThisClass::OnLobbyPhaseChanged);
    LobbyGS->OnDepartureChanged.Remove(LobbyDepartureChangedHandle);
    LobbyGS->OnDepartureHeadcountChanged.Remove(LobbyDepartureHeadcountChangedHandle);
    LobbyDepartureChangedHandle.Reset();
    LobbyDepartureHeadcountChangedHandle.Reset();
    BoundLobbyGameState.Reset();

    /* 출발 안내를 끈다 */
    RefreshDepartureInfo();
}

void AROPHUD::BindInputComponent()
{
    UROPInputComponent* ROPInputComponent = UROPGameplayFunctionLibrary::GetInputComponent(GetOwningPlayerController());
    if (BoundInputComponent.Get() == ROPInputComponent)
    {
        return;
    }

    UnbindInputComponent();
    if (ROPInputComponent)
    {
        InputConfigsChangedHandle = ROPInputComponent->OnBoundInputConfigsChanged.AddUObject(this, &ThisClass::OnBoundInputConfigsChanged);
        BoundInputComponent = ROPInputComponent;

        /* 무기 칸의 페이블아츠 키 안내 */
        if (ActiveWeaponViewModel)
        {
            ActiveWeaponViewModel->SetInputComponent(ROPInputComponent);
        }
    }
}

void AROPHUD::UnbindInputComponent()
{
    if (UROPInputComponent* ROPInputComponent = BoundInputComponent.Get())
    {
        ROPInputComponent->OnBoundInputConfigsChanged.Remove(InputConfigsChangedHandle);
    }
    BoundInputComponent.Reset();
    InputConfigsChangedHandle.Reset();
}

void AROPHUD::OnBoundInputConfigsChanged()
{
    RefreshInteractionViewModel();
}

#pragma region [ViewModel]
void AROPHUD::CreateViewModels()
{
    PlayerStatusViewModel = NewObject<UROPViewModelPlayerStatus>(this);

    UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    if (nullptr == MVVMSubsystem)
    {
        ROP_LOG(LogROPGame, Warning, TEXT("MVVM game subsystem not found"));
        return;
    }

    /* 전역 컬렉션은 GameInstance 단위라 맵을 옮겨도 남는다. 같은 이름이 이미 있으면 새 등록이 거부되므로
       (Seamless Travel 때 이전 맵 HUD의 뷰모델이 아직 남아 있는 경우) 이전 것을 빼고 이 HUD의 것으로 바꾼다 */
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem->GetViewModelCollection();
    auto Register = [this, Collection](UClass* ContextClass, FName ContextName, UMVVMViewModelBase* ViewModel)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = ContextClass;
        Context.ContextName = ContextName;

        if (UMVVMViewModelBase* Existing = Collection->FindViewModelInstance(Context))
        {
            if (Existing != ViewModel)
            {
                ROP_LOG(LogROPGame, Log, TEXT("Replace stale global viewmodel [%s]"), *ContextName.ToString());
                Collection->RemoveViewModel(Context);
            }
        }
        Collection->AddViewModelInstance(Context, ViewModel);
    };

    /* 플레이어 기본상태(HP, 스태미나 등) */
    Register(UROPViewModelPlayerStatus::StaticClass(), PlayerStatusViewModelName, PlayerStatusViewModel);

    /* 상호작용 안내 */
    InteractionViewModel = NewObject<UROPViewModelInteraction>(this);
    Register(UROPViewModelInteraction::StaticClass(), InteractionViewModelName, InteractionViewModel);

    /* 팀 공용 소생 게이지 */
    ReviveGaugeViewModel = NewObject<UROPViewModelReviveGauge>(this);
    Register(UROPViewModelReviveGauge::StaticClass(), ReviveGaugeViewModelName, ReviveGaugeViewModel);

    /* 카운트다운 (전원 기절·클리어 귀환) */
    CountdownViewModel = NewObject<UROPViewModelHUDCountdown>(this);
    Register(UROPViewModelHUDCountdown::StaticClass(), CountdownViewModelName, CountdownViewModel);

    /* 출발 안내 (호텔 로비에서 출발 준비 중) */
    DepartureInfoViewModel = NewObject<UROPViewModelDepartureInfo>(this);
    Register(UROPViewModelDepartureInfo::StaticClass(), DepartureInfoViewModelName, DepartureInfoViewModel);

    /* 목록 메뉴 (별바라기 메뉴, NPC 선택지 등) */
    ListMenuViewModel = NewObject<UROPViewModelListMenu>(this);
    Register(UROPViewModelListMenu::StaticClass(), ListMenuViewModelName, ListMenuViewModel);

    /* 이동 화면 (별바라기에서 이동할 지역 고르기) */
    TravelViewModel = NewObject<UROPViewModelTravel>(this);
    Register(UROPViewModelTravel::StaticClass(), TravelViewModelName, TravelViewModel);

    /* 리전 암 교체 화면 (공작 기계) */
    LegionArmExchangeViewModel = NewObject<UROPViewModelLegionArmExchange>(this);
    Register(UROPViewModelLegionArmExchange::StaticClass(), LegionArmExchangeViewModelName, LegionArmExchangeViewModel);

    /* 확인 팝업 */
    ConfirmPopupViewModel = NewObject<UROPViewModelConfirmPopup>(this);
    Register(UROPViewModelConfirmPopup::StaticClass(), ConfirmPopupViewModelName, ConfirmPopupViewModel);

    /* ESC 메뉴. 닫기 / 창 요청은 HUD가 받는다 (연결은 HUD가 살아 있는 동안 유지) */
    GameMenuViewModel = NewObject<UROPViewModelGameMenu>(this);
    GameMenuViewModel->OnCloseRequested.AddUObject(this, &ThisClass::CloseGameMenu);
    GameMenuViewModel->OnWindowRequested.AddUObject(this, &ThisClass::OnGameMenuWindowRequested);
    Register(UROPViewModelGameMenu::StaticClass(), GameMenuViewModelName, GameMenuViewModel);

    /* 설정 창 내용. 나가기 요청은 HUD가 받는다 (연결은 HUD가 살아 있는 동안 유지) */
    SettingViewModel = NewObject<UROPViewModelSetting>(this);
    SettingViewModel->OnReturnToTitleRequested.AddUObject(this, &ThisClass::OnSettingReturnToTitleRequested);
    SettingViewModel->OnQuitGameRequested.AddUObject(this, &ThisClass::OnSettingQuitGameRequested);
    Register(UROPViewModelSetting::StaticClass(), SettingViewModelName, SettingViewModel);
    
    /* 인벤토리 (탭·섹션 구성은 레이아웃 에셋에서 한 번 만든다. 항목 연결은 PlayerState가 정해질 때) */
    InventoryViewModel = NewObject<UROPViewModelInventory>(this);
    if (nullptr == InventoryLayoutData)
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Inventory layout data is not set (BP_HUD InventoryLayoutData)"));
    }

    InventoryViewModel->SetLayout(InventoryLayoutData);
    InventoryViewModel->OnUseItemRequested.AddUObject(this, &ThisClass::OnInventoryUseItemRequested);
    Register(UROPViewModelInventory::StaticClass(), InventoryViewModelName, InventoryViewModel);
    
    /* 퀵슬롯 벨트 (인벤토리 ViewModel의 아이템을 같이 쓴다. PlayerState 연결은 인벤토리 ViewModel을 따라간다) */
    QuickSlotViewModel = NewObject<UROPViewModelQuickSlot>(this);
    QuickSlotViewModel->Initialize(InventoryViewModel);
    Register(UROPViewModelQuickSlot::StaticClass(), QuickSlotViewModelName, QuickSlotViewModel);

    /* 무기 칸 (퀵슬롯처럼 인벤토리 ViewModel을 따라간다) */
    ActiveWeaponViewModel = NewObject<UROPViewModelActiveWeapon>(this);
    ActiveWeaponViewModel->Initialize(InventoryViewModel);
    Register(UROPViewModelActiveWeapon::StaticClass(), ActiveWeaponViewModelName, ActiveWeaponViewModel);
    
    /* 장비 창 (퀵슬롯처럼 인벤토리 ViewModel을 따라간다) */
    EquipmentViewModel = NewObject<UROPViewModelEquipment>(this);
    EquipmentViewModel->Initialize(InventoryViewModel);
    Register(UROPViewModelEquipment::StaticClass(), EquipmentViewModelName, EquipmentViewModel);
    for (const UE::FieldNotification::FFieldId& FieldId : { UE::FieldNotification::FFieldId(UROPViewModelEquipment::FFieldNotificationClassDescriptor::SelectedSlotTag),
                                                           UE::FieldNotification::FFieldId(UROPViewModelEquipment::FFieldNotificationClassDescriptor::Slots) })
    {
        EquipmentViewModel->AddFieldValueChangedDelegate(FieldId, INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleEquipmentSelectionChanged));
    }
    
    /* 재화 (컴포넌트 연결은 PlayerState가 정해질 때) */
    CurrencyViewModel = NewObject<UROPViewModelCurrency>(this);
    Register(UROPViewModelCurrency::StaticClass(), CurrencyViewModelName, CurrencyViewModel);
    
    /* 강화 창 (컴포넌트 연결은 PlayerState가 정해질 때) */
    GrowthViewModel = NewObject<UROPViewModelGrowth>(this);
    if (nullptr == GrowthLayoutData)
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Growth layout data is not set (BP_HUD GrowthLayoutData)"));
    }
    GrowthViewModel->SetLayout(GrowthLayoutData);
    Register(UROPViewModelGrowth::StaticClass(), GrowthViewModelName, GrowthViewModel);

    /* 캐릭터 정보 창 (컴포넌트 연결은 PlayerState가 정해질 때) */
    CharacterInfoViewModel = NewObject<UROPViewModelCharacterInfo>(this);
    CharacterInfoViewModel->SetLayout(GrowthLayoutData, CharacterInfoLayoutData);
    Register(UROPViewModelCharacterInfo::StaticClass(), CharacterInfoViewModelName, CharacterInfoViewModel);
    
    /* 아이템 획득 알림 (컴포넌트 연결은 PlayerState가 정해질 때) */
    ItemAcquiredViewModel = NewObject<UROPViewModelItemAcquired>(this);
    Register(UROPViewModelItemAcquired::StaticClass(), ItemAcquiredViewModelName, ItemAcquiredViewModel);

    /* 보스 상태 (보스 체력바) */
    BossStatusViewModel = NewObject<UROPViewModelBossStatus>(this);
    Register(UROPViewModelBossStatus::StaticClass(), BossStatusViewModelName, BossStatusViewModel);

    /* 화면 암전 (보스 페이즈 전환) */
    ScreenFadeViewModel = NewObject<UROPViewModelScreenFade>(this);
    Register(UROPViewModelScreenFade::StaticClass(), ScreenFadeViewModelName, ScreenFadeViewModel);

    /* HUD 숨김 상태 (메인 HUD 위젯이 보고 숨김·표시 애니메이션을 재생한다) */
    HUDVisibilityViewModel = NewObject<UROPViewModelHUDVisibility>(this);
    Register(UROPViewModelHUDVisibility::StaticClass(), HUDVisibilityViewModelName, HUDVisibilityViewModel);

    /* 대사 자막. 뷰모델이 월드의 대사 서브시스템을 직접 본다 */
    MonologueViewModel = NewObject<UROPViewModelMonologue>(this);
    Register(UROPViewModelMonologue::StaticClass(), MonologueViewModelName, MonologueViewModel);
    MonologueViewModel->BindWorld(this);

    /* 보스 처치 알림. 나오는 동안 HUD 구역을 숨기려고 bPlaying을 본다 */
    AlertKillViewModel = NewObject<UROPViewModelAlertKill>(this);
    Register(UROPViewModelAlertKill::StaticClass(), AlertKillViewModelName, AlertKillViewModel);
    AlertKillViewModel->AddFieldValueChangedDelegate(UROPViewModelAlertKill::FFieldNotificationClassDescriptor::bPlaying,
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::OnKillAlertPlayingChanged));

    /* 파티원 칸 (자기를 뺀 플레이어) */
    PartyMemberViewModels.Reset();
    PartySlots.SetNum(MaxPartyMemberSlots);
    for (int32 SlotIndex = 0; SlotIndex < MaxPartyMemberSlots; ++SlotIndex)
    {
        UROPViewModelPartyMember* PartyViewModel = NewObject<UROPViewModelPartyMember>(this);
        PartyMemberViewModels.Add(PartyViewModel);

        Register(UROPViewModelPartyMember::StaticClass(), FName(*FString::Printf(TEXT("%s%d"), *PartyMemberViewModelNamePrefix, SlotIndex)), PartyViewModel);
    }
}

void AROPHUD::ReleaseViewModels()
{
    UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;

    /* 이 HUD가 등록한 인스턴스만 뺀다 (이름으로 빼면 새 맵 HUD가 먼저 등록한 같은 이름의 뷰모델을 지울 수 있다) */
    if (MVVMSubsystem)
    {
        UMVVMViewModelCollectionObject* Collection = MVVMSubsystem->GetViewModelCollection();
        TArray<UMVVMViewModelBase*> OwnedViewModels = { PlayerStatusViewModel, 
                                                        InteractionViewModel, 
                                                        ReviveGaugeViewModel, 
                                                        CountdownViewModel, 
                                                        DepartureInfoViewModel, 
                                                        ListMenuViewModel, 
                                                        TravelViewModel, 
                                                        LegionArmExchangeViewModel,
                                                        ConfirmPopupViewModel, 
                                                        GameMenuViewModel,
                                                        SettingViewModel,
                                                        InventoryViewModel,
                                                        QuickSlotViewModel,
                                                        ActiveWeaponViewModel,
                                                        EquipmentViewModel,
                                                        CurrencyViewModel,
                                                        GrowthViewModel,
                                                        CharacterInfoViewModel,
                                                        ItemAcquiredViewModel,
                                                        BossStatusViewModel,
                                                        ScreenFadeViewModel,
                                                        AlertKillViewModel,
                                                        HUDVisibilityViewModel,
                                                        MonologueViewModel};

        for (UROPViewModelPartyMember* PartyViewModel : PartyMemberViewModels)
        {
            OwnedViewModels.Add(PartyViewModel);
        }

        for (UMVVMViewModelBase* ViewModel : OwnedViewModels)
        {
            if (ViewModel)
            {
                Collection->RemoveAllViewModelInstance(ViewModel);
            }
        }
    }

    PlayerStatusViewModel = nullptr;
    InteractionViewModel = nullptr;
    ReviveGaugeViewModel = nullptr;
    CountdownViewModel = nullptr;
    DepartureInfoViewModel = nullptr;
    ListMenuViewModel = nullptr;
    TravelViewModel = nullptr;
    LegionArmExchangeViewModel = nullptr;
    ConfirmPopupViewModel = nullptr;
    GameMenuViewModel = nullptr;
    SettingViewModel = nullptr;
    InventoryViewModel = nullptr;

    if (QuickSlotViewModel)
    {
        QuickSlotViewModel->Deinitialize();
    }
    QuickSlotViewModel = nullptr;

    if (ActiveWeaponViewModel)
    {
        ActiveWeaponViewModel->Deinitialize();
    }
    ActiveWeaponViewModel = nullptr;

    if (EquipmentViewModel)
    {
        EquipmentViewModel->RemoveAllFieldValueChangedDelegates(this);
        EquipmentViewModel->Deinitialize();
    }
    EquipmentViewModel = nullptr;

    CurrencyViewModel = nullptr;
    GrowthViewModel = nullptr;
    CharacterInfoViewModel = nullptr;
    ItemAcquiredViewModel = nullptr;
    BossStatusViewModel = nullptr;
    if (AlertKillViewModel)
    {
        AlertKillViewModel->RemoveAllFieldValueChangedDelegates(this);
    }
    AlertKillViewModel = nullptr;
    HUDVisibilityViewModel = nullptr;
    if (MonologueViewModel)
    {
        MonologueViewModel->Unbind();
    }
    MonologueViewModel = nullptr;
    ScreenFadeViewModel = nullptr;
    OpenUIScreens.Reset();
    PartyMemberViewModels.Reset();
}
#pragma endregion

#pragma region [List Menu]
bool AROPHUD::OpenListMenu(const FText& MenuName, const FText& MenuDescription, const TArray<FROPUIMenuEntry>& Entries, bool bWithBlackout)
{
    APlayerController* PlayerController = GetOwningPlayerController();
    if (!ListMenuViewModel || !PlayerController || Entries.Num() == 0)
    {
        return false;
    }

    /* 보여 줄 위젯이 없으면 열지 않는다 (입력만 UI로 넘어가 갇힌다) */
    if (!ListMenuViewModel->HasView())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("List menu has no view (place a UROPWidgetListMenu widget in the main HUD widget)."));
        return false;
    }

    /* 이미 진행 중이면 닫고 새로 연다 (이전에 띄운 쪽의 연결을 비운다) */
    CloseListMenu();

    /* 설명 문구에 리치 텍스트 스타일을 씌운다 */
    const FText StyledDescription = MenuDescription.IsEmpty() ? FText::GetEmpty() : FText::Format(ListMenuDescriptionFormat, MenuDescription);

    /* 메뉴가 진행되는 동안 입력은 UI만 받고, HUD 구역과 상호작용 안내는 부른 순간 숨긴다 */
    PushUIScreen(ListMenuViewModel);

    /* 암전과 함께면 ViewModel이 배경만 켜 두고, 화면 페이드 위젯의 암전이 끝났을 때 메뉴를 연다 */
    ListMenuViewModel->OpenMenu(MenuName, StyledDescription, Entries, bWithBlackout);
    return true;
}

void AROPHUD::CloseListMenu()
{
    if (!IsListMenuOpen())
    {
        return;
    }

    PopUIScreen(ListMenuViewModel);
}

bool AROPHUD::IsListMenuOpen() const
{
    return ListMenuViewModel && ListMenuViewModel->IsMenuActive();
}
#pragma endregion

#pragma region [Travel Screen]
bool AROPHUD::OpenTravelScreen(const TArray<FROPTravelChapter>& Chapters)
{
    if (!TravelViewModel || !GetOwningPlayerController() || Chapters.Num() == 0)
    {
        return false;
    }

    /* 보여 줄 위젯이 없으면 열지 않는다 (입력만 UI로 넘어가 갇힌다) */
    if (!TravelViewModel->HasView())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Travel screen has no view (place a UROPWidgetTravel widget in the main HUD widget)."));
        return false;
    }

    /* 이미 떠 있으면 닫고 새로 연다 (이전에 띄운 쪽의 연결을 비운다) */
    CloseTravelScreen();

    /* 아래 화면(예 : 목록 메뉴)은 이 화면이 떠 있는 동안 입력을 멈춘다 */
    PushUIScreen(TravelViewModel);

    TravelViewModel->OpenScreen(Chapters);
    return true;
}

void AROPHUD::CloseTravelScreen()
{
    if (!IsTravelScreenOpen())
    {
        return;
    }

    PopUIScreen(TravelViewModel);
}

bool AROPHUD::IsTravelScreenOpen() const
{
    return TravelViewModel && TravelViewModel->GetIsOpen();
}

#pragma endregion

#pragma region [Legion Arm Exchange]
bool AROPHUD::OpenLegionArmExchange()
{
    if (!LegionArmExchangeViewModel || !InventoryViewModel || !InventoryViewModel->GetBoundInventory() || !GetOwningPlayerController())
    {
        return false;
    }

    /* 보여 줄 위젯이 없으면 열지 않는다 (입력만 UI로 넘어가 갇힌다) */
    if (!LegionArmExchangeViewModel->HasView())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Legion arm exchange has no view (place a UROPWidgetLegionArmExchange widget in the main HUD widget)."));
        return false;
    }

    /* 이미 떠 있으면 닫고 새로 연다 (이전에 띄운 쪽의 연결을 비운다) */
    CloseLegionArmExchange();

    LegionArmExchangeViewModel->SetCharacterRoomView(EROPCharacterRoomView::LegionArm);
    PushUIScreen(LegionArmExchangeViewModel);
    LegionArmExchangeViewModel->OpenScreen(InventoryViewModel);
    return true;
}

void AROPHUD::CloseLegionArmExchange()
{
    if (IsLegionArmExchangeOpen())
    {
        PopUIScreen(LegionArmExchangeViewModel);
    }
}

bool AROPHUD::IsLegionArmExchangeOpen() const
{
    return LegionArmExchangeViewModel && LegionArmExchangeViewModel->GetIsOpen();
}
#pragma endregion

#pragma region [Confirm Popup]
bool AROPHUD::OpenConfirmPopup(const FText& Title, const FText& Message, EROPPopupButtons Buttons)
{
    if (!ConfirmPopupViewModel || !GetOwningPlayerController())
    {
        return false;
    }

    /* 보여 줄 위젯이 없으면 열지 않는다 (입력만 UI로 넘어가 갇힌다) */
    if (!ConfirmPopupViewModel->HasView())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Confirm popup has no view (place a UROPWidgetConfirmPopup widget in the main HUD widget)."));
        return false;
    }

    /* 이미 떠 있으면 닫고 새로 연다 (이전에 띄운 쪽의 연결을 비운다) */
    CloseConfirmPopup();

    /* 아래 화면(예 : 이동 화면)은 팝업이 떠 있는 동안 입력을 멈춘다 */
    PushUIScreen(ConfirmPopupViewModel);

    ConfirmPopupViewModel->OpenPopup(Title, Message, Buttons);
    return true;
}

void AROPHUD::CloseConfirmPopup()
{
    if (!IsConfirmPopupOpen())
    {
        return;
    }

    PopUIScreen(ConfirmPopupViewModel);
}

bool AROPHUD::IsConfirmPopupOpen() const
{
    return ConfirmPopupViewModel && ConfirmPopupViewModel->GetIsOpen();
}

void AROPHUD::ShowSaveDisabledPopup(const AROPPlayerState* PlayerState)
{
    if (!PlayerState || !PlayerState->ShouldNotifySaveDisabled())
    {
        return;
    }

    if (OpenConfirmPopup(SaveDisabledPopupTitle, SaveDisabledPopupMessage, EROPPopupButtons::ConfirmOnly))
    {
        ConfirmPopupViewModel->OnConfirmed.AddUObject(this, &ThisClass::CloseConfirmPopup);
        ConfirmPopupViewModel->OnCanceled.AddUObject(this, &ThisClass::CloseConfirmPopup);
    }
}
#pragma endregion

#pragma region [Game Menu]
bool AROPHUD::OpenGameMenu()
{
    if (!GameMenuViewModel || !GetOwningPlayerController())
    {
        return false;
    }

    /* ESC 메뉴는 아무 화면도 떠 있지 않을 때만 연다 (별바라기 메뉴·팝업 위에 겹쳐 뜨지 않게) */
    if (IsAnyUIScreenOpen())
    {
        return false;
    }

    /* 기절·사망 중에는 열지 않는다 */
    const UAbilitySystemComponent* ASC = BoundASC.Get();
    if (ASC && (ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed) || ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Dead)))
    {
        return false;
    }

    /* 보여 줄 위젯이 없으면 열지 않는다 (입력만 UI로 넘어가 갇힌다) */
    if (!GameMenuViewModel->HasView())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Game menu has no view (place a UROPWidgetGameMenu widget in the main HUD widget)."));
        return false;
    }

    PushUIScreen(GameMenuViewModel);
    GameMenuViewModel->OpenMenu();
    return true;
}

void AROPHUD::CloseGameMenu()
{
    if (!IsGameMenuOpen())
    {
        return;
    }

    PopUIScreen(GameMenuViewModel);
}

bool AROPHUD::IsGameMenuOpen() const
{
    return GameMenuViewModel && GameMenuViewModel->GetIsOpen();
}

void AROPHUD::OnGameMenuWindowRequested(FName WindowName)
{
    OpenWindow(WindowName);
}

void AROPHUD::OnInventoryUseItemRequested(const FGuid& EntryId)
{
    /* 위에 떠 있는 인벤토리 창도 함께 닫힌다 */
    CloseGameMenu();

    UROPAbilitySystemComponent* ASC = Cast<UROPAbilitySystemComponent>(BoundASC.Get());
    if (!ASC)
    {
        return;
    }

    /* TargetData는 핸들이 소유한다 (핸들이 사라질 때 해제) */
    FROPGameplayAbilityTargetData_ItemUse* ItemUseData = new FROPGameplayAbilityTargetData_ItemUse();
    ItemUseData->EntryId = EntryId;

    FGameplayAbilityTargetDataHandle TargetData;
    TargetData.Add(ItemUseData);

    /* 단축키와 같은 어빌리티. 공격·피격 중처럼 쓸 수 없으면 발동하지 않고 소모도 없다 */
    if (!ASC->TryActivateAbilityWithTargetData(ROPGameplayTags::Input_Ability_QuickSlot_Use, TargetData))
    {
        ROP_LOG(LogROPGame, Log, TEXT("Inventory use item : ability not activated [%s]"), *EntryId.ToString());
    }
}
#pragma endregion

#pragma region [Window]
bool AROPHUD::OpenWindow(FName WindowName)
{
    APlayerController* PlayerController = GetOwningPlayerController();
    if (!PlayerController || WindowName.IsNone())
    {
        return false;
    }

    const TSoftClassPtr<UROPWidgetWindow>* SoftClass = WindowClasses.Find(WindowName);
    UClass* WindowClass = SoftClass ? SoftClass->LoadSynchronous() : nullptr;
    if (!WindowClass)
    {
        ROP_LOG(LogROPGame, Warning, TEXT("No window class for [%s] (BP_HUD WindowClasses)"), *WindowName.ToString());
        return false;
    }

    UROPWidgetWindow* WindowWidget = CreateWidget<UROPWidgetWindow>(PlayerController, WindowClass);
    if (!WindowWidget)
    {
        return false;
    }

    /* 창마다 화면 핸들(ViewModel)을 하나 만든다. 위젯이 들고 있고, 떠 있는 동안 화면 스택도 들고 있다 */
    UROPViewModelWindow* WindowViewModel = NewObject<UROPViewModelWindow>(this);
    WindowViewModel->OnCloseRequested.AddUObject(this, &ThisClass::CloseWindow);
    /* 창에서 다른 창을 여는 요청도 ESC 메뉴와 같은 방식으로 처리한다 */
    WindowViewModel->OnOpenWindowRequested.AddUObject(this, &ThisClass::OnGameMenuWindowRequested);
    WindowWidget->SetWindowViewModel(WindowViewModel);
    WindowViewModel->SetCharacterRoomView(WindowWidget->GetCharacterRoomView());

    /* 아래 화면(ESC 메뉴)은 창이 떠 있는 동안 입력을 멈춘다 */
    PushUIScreen(WindowViewModel);
    WindowViewModel->OpenWindow(WindowName);
    WindowWidget->AddToViewport(WindowZOrder);

    ROP_LOG(LogROPGame, Log, TEXT("Window opened [%s] %s"), *WindowName.ToString(), *WindowClass->GetName());
    return true;
}

void AROPHUD::CloseWindow(UROPViewModelWindow* Window)
{
    if (!Window || !Window->GetIsOpen())
    {
        return;
    }

    /* 창 위젯은 ViewModel이 닫히면 스스로 뷰포트에서 떨어진다 */
    PopUIScreen(Window);
}
#pragma endregion

#pragma region [Setting]
void AROPHUD::OnSettingReturnToTitleRequested()
{
    if (OpenConfirmPopup(ReturnToTitlePopupTitle, ReturnToTitlePopupMessage))
    {
        ConfirmPopupViewModel->OnConfirmed.AddUObject(this, &ThisClass::ReturnToTitle);
        ConfirmPopupViewModel->OnCanceled.AddUObject(this, &ThisClass::CloseConfirmPopup);
    }
}

void AROPHUD::OnSettingQuitGameRequested()
{
    if (OpenConfirmPopup(QuitGamePopupTitle, QuitGamePopupMessage))
    {
        ConfirmPopupViewModel->OnConfirmed.AddUObject(this, &ThisClass::QuitGame);
        ConfirmPopupViewModel->OnCanceled.AddUObject(this, &ThisClass::CloseConfirmPopup);
    }
}

void AROPHUD::ReturnToTitle()
{
    /* 두 번 눌러 이동이 겹치지 않게 먼저 닫는다 */
    CloseConfirmPopup();

    APlayerController* PlayerController = GetOwningPlayerController();
    if (!PlayerController || TitleMap.IsNull())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Could not return to title : TitleMap[%s]"), *TitleMap.ToString());
        return;
    }

    ROP_LOG(LogROPGame, Log, TEXT("Return to title : %s"), *TitleMap.GetLongPackageName());

    if (UROPOnlineSessionSubsystem* OnlineSession = UROPOnlineSessionSubsystem::Get(GetWorld()))
    {
        OnlineSession->LeaveSession();
    }

    /* 절대 이동 → 서버와의 연결을 끊고 이 클라이언트만 타이틀 맵을 연다 */
    PlayerController->ClientTravel(TitleMap.GetLongPackageName(), TRAVEL_Absolute);
}

void AROPHUD::QuitGame()
{
    ROP_LOG(LogROPGame, Log, TEXT("Quit game"));

    UKismetSystemLibrary::QuitGame(this, GetOwningPlayerController(), EQuitPreference::Quit, false);
}
#pragma endregion

#pragma region [UI Screen Stack]
void AROPHUD::PushUIScreen(UROPViewModelUIScreen* Screen)
{
    if (!Screen)
    {
        return;
    }

    /* 이미 떠 있던 화면이면 맨 위로 다시 올린다 */
    OpenUIScreens.Remove(Screen);

    /* 지금 맨 위 화면은 새 화면이 떠 있는 동안 입력을 멈춘다 */
    if (OpenUIScreens.Num() > 0 && OpenUIScreens.Last())
    {
        OpenUIScreens.Last()->SetInputSuspended(true);
    }

    OpenUIScreens.Add(Screen);
    Screen->SetInputSuspended(false);

    RefreshUIInputMode();
    RefreshHUDHidden();
    RefreshInteractionViewModel();
    RefreshCharacterRoom();
}

void AROPHUD::PopUIScreen(UROPViewModelUIScreen* Screen)
{
    if (!Screen)
    {
        return;
    }

    const int32 ScreenIndex = OpenUIScreens.IndexOfByKey(Screen);
    if (ScreenIndex == INDEX_NONE)
    {
        /* 배열에 없는 화면 (띄우다 만 경우 등) : 그 화면만 닫는다 */
        Screen->CloseScreen();
        return;
    }

    /* Screen과 그 위에 떠 있는 화면을 위에서부터 닫는다 (Screen이 사라지면 그 위 화면은 주인이 없다) */
    while (OpenUIScreens.Num() > ScreenIndex)
    {
        UROPViewModelUIScreen* TopScreen = OpenUIScreens.Pop();
        if (TopScreen)
        {
            TopScreen->CloseScreen();
            TopScreen->SetInputSuspended(false);
        }
    }

    /* 새로 맨 위가 된 화면이 다시 입력을 받는다 */
    if (OpenUIScreens.Num() > 0 && OpenUIScreens.Last())
    {
        OpenUIScreens.Last()->SetInputSuspended(false);
    }

    RefreshUIInputMode();
    RefreshHUDHidden();
    RefreshInteractionViewModel();
    RefreshCharacterRoom();
}

EROPCharacterRoomView AROPHUD::GetWantedCharacterRoomView() const
{
    for (int32 Index = OpenUIScreens.Num() - 1; Index >= 0; --Index)
    {
        if (OpenUIScreens[Index] && OpenUIScreens[Index]->GetCharacterRoomView() != EROPCharacterRoomView::None)
        {
            return OpenUIScreens[Index]->GetCharacterRoomView();
        }
    }
    return EROPCharacterRoomView::None;
}

AROPCharacterRoom* AROPHUD::FindCharacterRoom() const
{
    const ULevel* RoomLevel = CharacterRoomStreaming ? CharacterRoomStreaming->GetLoadedLevel() : nullptr;
    if (!RoomLevel)
    {
        return nullptr;
    }

    for (AActor* Actor : RoomLevel->Actors)
    {
        if (AROPCharacterRoom* Room = Cast<AROPCharacterRoom>(Actor))
        {
            return Room;
        }
    }
    return nullptr;
}

void AROPHUD::DragCharacterRoom(float DragDistance)
{
    if (AROPCharacterRoom* CharacterRoom = FindCharacterRoom())
    {
        CharacterRoom->DragCharacter(DragDistance);
    }
}

void AROPHUD::HandleEquipmentSelectionChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    RefreshCharacterRoomWeapon();
}

void AROPHUD::RefreshCharacterRoomWeapon()
{
    AROPCharacterRoom* CharacterRoom = GetWantedCharacterRoomView() == EROPCharacterRoomView::Equipment ? FindCharacterRoom() : nullptr;
    const FGameplayTag SlotTag = EquipmentViewModel ? EquipmentViewModel->GetSelectedSlotTag() : FGameplayTag();

    /* 무기 칸이 아니면 마지막에 고른 무기를 그대로 든다 (원작과 같다) */
    if (CharacterRoom && SlotTag.MatchesTag(ROPGameplayTags::Item_EquipmentSlots_Weapons))
    {
        const UROPViewModelInventoryItem* Item = EquipmentViewModel->GetSlotItem(SlotTag);
        CharacterRoom->SetSelectedWeapon(Item ? Item->GetItemId() : FPrimaryAssetId());
    }
}

void AROPHUD::RefreshCharacterRoom()
{
    if (!CharacterRoomStreaming)
    {
        return;
    }

    AROPCharacterRoom* CharacterRoom = FindCharacterRoom();
    const EROPCharacterRoomView View = GetWantedCharacterRoomView();
    const bool bShow = View != EROPCharacterRoomView::None;
    if (!bShow && CharacterRoom)
    {
        CharacterRoom->Hide();
    }

    /* 쓰지 않는 동안 방의 조명과 벽이 비용을 내지 않게 레벨째 숨긴다 */
    CharacterRoomStreaming->SetShouldBeVisible(bShow);

    const bool bRoomReady = bShow && CharacterRoom && CharacterRoomStreaming->IsLevelVisible();
    if (bRoomReady)
    {
        RefreshCharacterRoomWeapon();
        CharacterRoom->Show(GetOwningPlayerController(), View);
    }

    /* 메뉴 배경의 어두운 막은 방이 실제로 보일 때 걷는다 (준비되는 몇 프레임 동안은 막이 게임 화면을 가려 준다) */
    if (ScreenFadeViewModel)
    {
        ScreenFadeViewModel->SetMenuDimHidden(bRoomReady);
    }
}

void AROPHUD::LoadCharacterRoomLevel()
{
    if (CharacterRoomStreaming || CharacterRoomLevel.IsNull() || !GetWorld())
    {
        return;
    }

    ULevelStreamingDynamic::FLoadLevelInstanceParams Params(GetWorld(), CharacterRoomLevel.GetLongPackageName(), FTransform(CharacterRoomLocation));
    Params.bInitiallyVisible = false;
    Params.LevelStreamingCreatedCallback = [](ULevelStreaming* Streaming)
    {
        Streaming->bClientOnlyVisible = true;
    };

    bool bSuccess = false;
    CharacterRoomStreaming = ULevelStreamingDynamic::LoadLevelInstance(Params, bSuccess);
    if (!CharacterRoomStreaming || !bSuccess)
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Could not load the character room level [%s]"), *CharacterRoomLevel.ToString());
        return;
    }

    /* 화면을 연 뒤에 레벨이 보이게 되면 그때 방을 켠다 */
    CharacterRoomStreaming->OnLevelShown.AddDynamic(this, &ThisClass::RefreshCharacterRoom);
}

bool AROPHUD::IsAnyUIScreenOpen() const
{
    return OpenUIScreens.Num() > 0;
}

void AROPHUD::RefreshUIInputMode()
{
    const bool bShouldApply = IsAnyUIScreenOpen();
    if (bUIInputModeApplied == bShouldApply)
    {
        return;
    }
    bUIInputModeApplied = bShouldApply;

    APlayerController* PlayerController = GetOwningPlayerController();
    if (!PlayerController)
    {
        return;
    }

    if (bShouldApply)
    {
        /* UI가 떠 있는 동안 입력은 UI만 받는다. 포커스는 각 위젯이 열릴 때 스스로 가져온다 */
        FInputModeUIOnly InputMode;
        InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        PlayerController->SetInputMode(InputMode);
        PlayerController->SetShowMouseCursor(true);
        PlayerController->FlushPressedKeys();
    }
    else
    {
        ApplyGameInputMode();
    }
}

void AROPHUD::ApplyGameInputMode()
{
    APlayerController* PlayerController = GetOwningPlayerController();
    if (!PlayerController)
    {
        return;
    }

    /* 캡처를 위한 첫 클릭을 버리지 않는다 (그대로 공격 입력이 된다) */
    FInputModeGameOnly InputMode;
    InputMode.SetConsumeCaptureMouseDown(false);
    PlayerController->SetInputMode(InputMode);
    PlayerController->SetShowMouseCursor(false);

    UGameViewportClient* GameViewportClient = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
    if (!GameViewportClient)
    {
        return;
    }

    /* 캡처 여부와 상관없이 커서를 게임 창 안에 가둔다 (UI 입력 모드는 다시 DoNotLock으로 바꾼다) */
    GameViewportClient->SetMouseLockMode(EMouseLockMode::LockAlways);

    /* 게임 창이 활성일 때는 지금 바로 캡처한다 (다른 창을 보고 있으면 클릭해서 돌아올 때 캡처된다) */
    if (FViewport* Viewport = GameViewportClient->Viewport)
    {
        if (Viewport->HasFocus())
        {
            Viewport->CaptureMouse(true);
        }
    }
}
#pragma endregion

#pragma region [PlayerState Binding]
void AROPHUD::OnPlayerStateChanged(APlayerState* PrevState, APlayerState* CurrentState)
{
    /* 인벤토리 : PlayerState의 인벤토리 컴포넌트에 연결 (없으면 해제. 이전 PlayerState가 이미 파괴됐어도 캐시가 비워지도록 Unbind를 직접 부른다) */
    if (InventoryViewModel)
    {
        const AROPPlayerState* ROPPlayerState = Cast<AROPPlayerState>(CurrentState);
        UROPInventoryManagerComponent* Inventory = ROPPlayerState ? ROPPlayerState->GetInventoryManagerComponent() : nullptr;
        if (Inventory)
        {
            InventoryViewModel->BindInventory(Inventory);
        }
        else
        {
            InventoryViewModel->UnbindInventory();
        }
    }
    
    /* 재화 : PlayerState의 재화 컴포넌트에 연결 (없으면 해제) */
    if (CurrencyViewModel)
    {
        const AROPPlayerState* ROPPlayerState = Cast<AROPPlayerState>(CurrentState);
        CurrencyViewModel->BindCurrency(ROPPlayerState ? ROPPlayerState->GetCurrencyManagerComponent() : nullptr);
    }
    
    const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(CurrentState);
    UAbilitySystemComponent* ASC = ASI ? ASI->GetAbilitySystemComponent() : nullptr;
    
    /* 강화 : PlayerState의 강화·재화 컴포넌트와 ASC에 연결 (없으면 해제) */
    if (GrowthViewModel)
    {
        const AROPPlayerState* ROPPlayerState = Cast<AROPPlayerState>(CurrentState);
        GrowthViewModel->BindGrowth(
            ROPPlayerState ? ROPPlayerState->GetGrowthManagerComponent() : nullptr,
            ROPPlayerState ? ROPPlayerState->GetCurrencyManagerComponent() : nullptr,
            ASC);
    }

    /* 캐릭터 정보 : 강화 컴포넌트와 ASC에 연결 (없으면 해제) */
    if (CharacterInfoViewModel)
    {
        const AROPPlayerState* ROPPlayerState = Cast<AROPPlayerState>(CurrentState);
        CharacterInfoViewModel->BindPlayer(ROPPlayerState ? ROPPlayerState->GetGrowthManagerComponent() : nullptr, ASC);
    }
    
    /* 획득 알림 : PlayerState의 인벤토리 컴포넌트에 연결 (없으면 해제) */
    if (ItemAcquiredViewModel)
    {
        const AROPPlayerState* ROPPlayerState = Cast<AROPPlayerState>(CurrentState);
        ItemAcquiredViewModel->BindInventory(ROPPlayerState ? ROPPlayerState->GetInventoryManagerComponent() : nullptr);
    }

    /* 자기 PlayerState가 정해지면 파티원 목록에서 자기를 빼야 하므로 다시 채운다 */
    RefreshPartyMembers();

    ShowSaveDisabledPopup(Cast<AROPPlayerState>(CurrentState));

    if (BoundASC.Get() == ASC)
    {
        return;
    }

    UnbindAbilitySystem();

    if (ASC)
    {
        BindAbilitySystem(ASC);
    }
}

void AROPHUD::BindAbilitySystem(UAbilitySystemComponent* ASC)
{
    check(ASC);

    if (nullptr == PlayerStatusViewModel)
    {
        return;
    }

    BoundASC = ASC;

    auto Bind = [this, ASC](const FGameplayAttribute& Attribute, void (AROPHUD::*Callback)(const FOnAttributeChangeData&))
    {
        const FDelegateHandle Handle = ASC->GetGameplayAttributeValueChangeDelegate(Attribute).AddUObject(this, Callback);
        AttributeChangeHandles.Emplace(Attribute, Handle);
    };

    Bind(UROPAttributeSetCommon::GetHealthAttribute(), &ThisClass::OnHealthChanged);
    Bind(UROPAttributeSetCommon::GetMaxHealthAttribute(), &ThisClass::OnMaxHealthChanged);
    Bind(UROPAttributeSetPlayer::GetGuardRegainAttribute(), &ThisClass::OnGuardRegainChanged);
    Bind(UROPAttributeSetPlayer::GetStaminaAttribute(), &ThisClass::OnStaminaChanged);
    Bind(UROPAttributeSetPlayer::GetMaxStaminaAttribute(), &ThisClass::OnMaxStaminaChanged);
    Bind(UROPAttributeSetPlayer::GetFableAttribute(), &ThisClass::OnFableChanged);
    Bind(UROPAttributeSetPlayer::GetMaxFableAttribute(), &ThisClass::OnMaxFableChanged);
    Bind(UROPAttributeSetPlayer::GetLegionGaugeAttribute(), &ThisClass::OnLegionGaugeChanged);
    Bind(UROPAttributeSetPlayer::GetMaxLegionGaugeAttribute(), &ThisClass::OnMaxLegionGaugeChanged);

    /* 셀프 소생 안내 (태그는 조작 중인 클라이언트에 로컬로 붙는다) */
    DownedSettledTagHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed_Settled, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::OnDownedSettledTagChanged);
    BeingRevivedTagHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed_BeingRevived, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::OnDownedSettledTagChanged);

    /* 기절·사망 중 HUD 구역 숨김 (태그는 서버에서 복제되거나 조작 중인 클라이언트에서 직접 붙는다) */
    DownedTagHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::OnDownedOrDeadTagChanged);
    DeadTagHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::OnDownedOrDeadTagChanged);

    /* 맵 이동 연출 중 HUD 숨김 */
    TravelTagHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Reaction_Travel, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::OnTravelTagChanged);
    RefreshHUDHidden();

    /* 현재 값으로 한 번 채움 (Max 먼저) */
    PlayerStatusViewModel->SetMaxHealth(ASC->GetNumericAttribute(UROPAttributeSetCommon::GetMaxHealthAttribute()));
    PlayerStatusViewModel->SetHealth(ASC->GetNumericAttribute(UROPAttributeSetCommon::GetHealthAttribute()));
    PlayerStatusViewModel->SetGuardRegain(ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetGuardRegainAttribute()));
    PlayerStatusViewModel->SetMaxStamina(ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetMaxStaminaAttribute()));
    PlayerStatusViewModel->SetStamina(ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetStaminaAttribute()));
    PlayerStatusViewModel->SetMaxFable(ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetMaxFableAttribute()));
    PlayerStatusViewModel->SetFable(ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetFableAttribute()));
    PlayerStatusViewModel->SetMaxLegionGauge(ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetMaxLegionGaugeAttribute()));
    PlayerStatusViewModel->SetLegionGauge(ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetLegionGaugeAttribute()));
}

void AROPHUD::UnbindAbilitySystem()
{
    if (UAbilitySystemComponent* ASC = BoundASC.Get())
    {
        for (const TPair<FGameplayAttribute, FDelegateHandle>& Pair : AttributeChangeHandles)
        {
            ASC->GetGameplayAttributeValueChangeDelegate(Pair.Key).Remove(Pair.Value);
        }

        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed_Settled, EGameplayTagEventType::NewOrRemoved).Remove(DownedSettledTagHandle);
        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed_BeingRevived, EGameplayTagEventType::NewOrRemoved).Remove(BeingRevivedTagHandle);
        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed, EGameplayTagEventType::NewOrRemoved).Remove(DownedTagHandle);
        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved).Remove(DeadTagHandle);
        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Reaction_Travel, EGameplayTagEventType::NewOrRemoved).Remove(TravelTagHandle);
    }

    DownedSettledTagHandle.Reset();
    BeingRevivedTagHandle.Reset();
    DownedTagHandle.Reset();
    DeadTagHandle.Reset();
    TravelTagHandle.Reset();
    AttributeChangeHandles.Reset();
    BoundASC.Reset();
}

void AROPHUD::OnHealthChanged(const FOnAttributeChangeData& Data)
{
    PlayerStatusViewModel->SetHealth(Data.NewValue);
}

void AROPHUD::OnMaxHealthChanged(const FOnAttributeChangeData& Data)
{
    PlayerStatusViewModel->SetMaxHealth(Data.NewValue);
}

void AROPHUD::OnGuardRegainChanged(const FOnAttributeChangeData& Data)
{
    PlayerStatusViewModel->SetGuardRegain(Data.NewValue);
}

void AROPHUD::OnStaminaChanged(const FOnAttributeChangeData& Data)
{
    PlayerStatusViewModel->SetStamina(Data.NewValue);
}

void AROPHUD::OnMaxStaminaChanged(const FOnAttributeChangeData& Data)
{
    PlayerStatusViewModel->SetMaxStamina(Data.NewValue);
}

void AROPHUD::OnFableChanged(const FOnAttributeChangeData& Data)
{
    PlayerStatusViewModel->SetFable(Data.NewValue);
}

void AROPHUD::OnMaxFableChanged(const FOnAttributeChangeData& Data)
{
    PlayerStatusViewModel->SetMaxFable(Data.NewValue);
}

void AROPHUD::OnLegionGaugeChanged(const FOnAttributeChangeData& Data)
{
    PlayerStatusViewModel->SetLegionGauge(Data.NewValue);
}

void AROPHUD::OnMaxLegionGaugeChanged(const FOnAttributeChangeData& Data)
{
    PlayerStatusViewModel->SetMaxLegionGauge(Data.NewValue);
}

void AROPHUD::OnDownedSettledTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    RefreshInteractionViewModel();
}

void AROPHUD::OnDownedOrDeadTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    /* 기절·사망하면 ESC 메뉴를 닫는다 */
    if (NewCount > 0)
    {
        CloseGameMenu();
    }

    RefreshHUDHidden();
}

void AROPHUD::OnTravelTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    /* 출발이 시작됐는데 메뉴나 장비 창이 떠 있으면 전부 닫는다 (맨 아래 화면을 닫으면 그 위도 같이 닫힌다) */
    if (NewCount > 0 && OpenUIScreens.Num() > 0)
    {
        PopUIScreen(OpenUIScreens[0]);
    }

    RefreshHUDHidden();
    RefreshInteractionViewModel();
}

void AROPHUD::RefreshTravelArrival()
{
    const AROPPlayerController* ROPPC = Cast<AROPPlayerController>(GetOwningPlayerController());
    if (ScreenFadeViewModel)
    {
        ScreenFadeViewModel->SetTravelCover(ROPPC && ROPPC->IsTravelCovered());
    }

    RefreshHUDHidden();
    RefreshInteractionViewModel();
}

void AROPHUD::RefreshHUDHidden()
{
    const UAbilitySystemComponent* ASC = BoundASC.Get();
    const bool bDownedOrDead = ASC && (ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed) || ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Dead));

    /* 처치 알림이 나오는 동안과 내 캐릭터를 크게 보여 주는 화면(장비 창, 리전 암)에서는 전부 숨긴다 (원작 화면).
       기절·사망·메뉴는 HUD 구역만 숨긴다 (파티원·소생 게이지는 남긴다) */
    const bool bKillAlertPlaying = AlertKillViewModel && AlertKillViewModel->GetPlaying();
    /* 맵 이동 연출 : 출발해서 이동할 때까지, 도착해서 일어설 때까지 전부 숨긴다 */
    const AROPPlayerController* ROPPC = Cast<AROPPlayerController>(GetOwningPlayerController());
    const bool bTraveling = (ROPPC && ROPPC->IsTravelArriving()) || (ASC && ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Reaction_Travel));

    const bool bShouldHide = bDownedOrDead || IsAnyUIScreenOpen() || bKillAlertPlaying || bTraveling;
    bHUDHidden = bShouldHide;

    if (HUDVisibilityViewModel)
    {
        EROPHUDHiddenFlags HiddenFlags = EROPHUDHiddenFlags::None;
        if (bShouldHide)
        {
            HiddenFlags |= EROPHUDHiddenFlags::Regions;
        }

        if (bKillAlertPlaying || bTraveling || GetWantedCharacterRoomView() != EROPCharacterRoomView::None)
        {
            HiddenFlags |= EROPHUDHiddenFlags::Extra;
        }

        HUDVisibilityViewModel->SetHiddenFlags(HiddenFlags);
    }
}
#pragma endregion

#pragma region [Interaction]
void AROPHUD::OnInteractionTargetChanged(AActor* OldTarget, AActor* NewTarget)
{
    RefreshInteractionViewModel();
}

void AROPHUD::BindInteractor(APawn* Pawn)
{
    UROPInteractorComponent* Interactor = UROPGameplayFunctionLibrary::GetInteractorComponent(Pawn);
    if (BoundInteractor.Get() != Interactor)
    {
        UnbindInteractor();

        if (Interactor)
        {
            Interactor->OnInteractionTargetChanged.AddDynamic(this, &ThisClass::OnInteractionTargetChanged);
            BoundInteractor = Interactor;
        }
    }

    /* 컨트롤러 입력 컴포넌트는 조종이 시작될 때 만들어지므로 폰이 바뀔 때마다 확인한다 */
    BindInputComponent();

    RefreshInteractionViewModel();
}

void AROPHUD::UnbindInteractor()
{
    if (UROPInteractorComponent* Interactor = BoundInteractor.Get())
    {
        Interactor->OnInteractionTargetChanged.RemoveDynamic(this, &ThisClass::OnInteractionTargetChanged);
    }
    BoundInteractor.Reset();

    RefreshInteractionViewModel();
}

void AROPHUD::RefreshInteractionViewModel()
{
    if (nullptr == InteractionViewModel)
    {
        return;
    }

    /* 스타일을 씌우고 앞에 입력 태그에 매핑된 키 아이콘을 붙인다 (UIDT_TextImage 행 = 키 이름) */
    auto Decorate = [this](const FText& Body, const FGameplayTag& InputTag)
    {
        FText Result = FText::Format(InteractionTextFormat, Body);

        const UROPInputComponent* ROPInputComponent = UROPGameplayFunctionLibrary::GetInputComponent(GetOwningPlayerController());
        const FKey Key = ROPInputComponent ? ROPInputComponent->FindMappedKey(InputTag) : EKeys::Invalid;
        if (Key.IsValid())
        {
            Result = FText::Format(FText::FromString(TEXT("{0}{1}")),
                FText::Format(InteractionKeyIconFormat, FText::FromName(Key.GetFName())), Result);
        }
        return Result;
    };

    /* 셀프 소생 : 기절 몽타주가 끝나 자리 잡은 동안은 상호작용 대상 대신 표시 (기절 중에는 상호작용 감지가 꺼져 있다) */
    const UAbilitySystemComponent* ASC = BoundASC.Get();
    /* 동료가 일으키는 중이면 셀프 소생을 막으므로 안내도 숨긴다 */
    const bool bBeingRevived = ASC && ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed_BeingRevived);
    if (ASC && ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed_Settled) && !bBeingRevived && !SelfReviveText.IsEmpty())
    {
        InteractionViewModel->SetInteractionText(Decorate(SelfReviveText, ROPGameplayTags::Input_Ability_SelfRevive));
        InteractionViewModel->SetHasTarget(true);
        return;
    }

    const UROPInteractorComponent* Interactor = BoundInteractor.Get();
    /* 화면을 덮는 UI(목록 메뉴, 이동 화면)가 떠 있는 동안에는 안내를 숨긴다 */
    const AROPPlayerController* ROPPC = Cast<AROPPlayerController>(GetOwningPlayerController());
    const bool bTraveling = (ROPPC && ROPPC->IsTravelArriving()) || (ASC && ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Reaction_Travel));
    const bool bHasTarget = !IsAnyUIScreenOpen() && !bTraveling && Interactor && Interactor->GetCurrentTarget();

    /* 문구 : 이벤트 태그로 표에서 찾고 {Name}에 대상 이름을 넣은 뒤 스타일을 씌운다 */
    FText Text = FText::GetEmpty();
    if (bHasTarget)
    {
        const FGameplayTag EventTag = Interactor->GetCurrentEventTag();
        if (const FText* Template = InteractionTexts.Find(EventTag))
        {
            FFormatNamedArguments Args;
            Args.Add(TEXT("Name"), Interactor->GetCurrentDisplayName());
            Text = Decorate(FText::Format(*Template, Args), ROPGameplayTags::Input_Ability_Interact);
        }
        else
        {
            ROP_LOG(LogROPGame, Warning, TEXT("No interaction text for %s (AROPHUD::InteractionTexts)"), *EventTag.ToString());
        }
    }

    /* 문구를 먼저 바꾼 뒤 표시 (보이는 순간 이전 문구가 한 프레임 나오지 않게) */
    InteractionViewModel->SetInteractionText(Text);
    InteractionViewModel->SetHasTarget(bHasTarget);
}
#pragma endregion

#pragma region [Revive Gauge]
void AROPHUD::OnReviveGaugeChanged(int32 NewGauge, int32 OldGauge, int32 MaxGauge)
{
    if (ReviveGaugeViewModel)
    {
        ReviveGaugeViewModel->SetMaxReviveGauge(MaxGauge);
        ReviveGaugeViewModel->SetReviveGauge(NewGauge);
    }
}

void AROPHUD::OnInGamePhaseChanged(EROPInGamePhase NewPhase, EROPInGamePhase OldPhase)
{
    RefreshCountdown();
    RefreshWipePresentation();
    RefreshBossStatusVisible();
}

void AROPHUD::OnAllDownedCountdownChanged(double DeadlineServerTime)
{
    RefreshCountdown();
}

void AROPHUD::RefreshCountdown()
{
    const AROPGSInGame* InGameState = BoundInGameState.Get();
    if (!CountdownViewModel || !InGameState)
    {
        return;
    }

    double Deadline = 0.0;
    float Total = 0.f;
    EROPHUDCountdownType CountdownType = EROPHUDCountdownType::None;
    const UROPCoopRules* Rules = InGameState->GetCoopRules();
    if (InGameState->GetInGamePhase() == EROPInGamePhase::Returning)
    {
        /* 보스를 잡고 여유 구간이 끝난 뒤 : 호텔 귀환 대기 (마감 = 이 단계 시작 시각 + ClearReturnDelay) */
        Total = Rules->ClearReturnDelay;
        Deadline = Total > 0.f ? InGameState->GetPhaseStartServerTime() + Total : 0.0;
        CountdownType = EROPHUDCountdownType::ClearReturn;
    }
    else if (InGameState->GetAllDownedDeadlineServerTime() > 0.0)
    {
        /* 전원 기절, 게이지가 남아 전멸을 기다리는 중 */
        Total = Rules->AllDownedWipeTime;
        Deadline = InGameState->GetAllDownedDeadlineServerTime();
        CountdownType = EROPHUDCountdownType::AllDowned;
    }

    CountdownDeadlineServerTime = Deadline;
    const bool bCounting = Deadline > 0.0;

    /* 종류는 숨길 때 그대로 둔다 (사라지는 동안 문구·색이 바뀌지 않게). 안내 문구·막대 색은 위젯이 종류로 고른다 */
    if (bCounting)
    {
        CountdownViewModel->SetCountdownType(CountdownType);
        CountdownViewModel->SetTotalSeconds(Total);
    }
    UpdateCountdownRemaining();
    CountdownViewModel->SetIsCounting(bCounting);

    RefreshTickEnabled();
}

void AROPHUD::UpdateCountdownRemaining()
{
    /* 서버 시각은 로비·인게임 어느 GameState에서든 같은 방식으로 얻는다 */
    const UWorld* World = GetWorld();
    const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
    if (!CountdownViewModel || !GameState)
    {
        return;
    }

    const float Remaining = CountdownDeadlineServerTime > 0.0
        ? FMath::Max(0.f, static_cast<float>(CountdownDeadlineServerTime - GameState->GetServerWorldTimeSeconds()))
        : 0.f;
    CountdownViewModel->SetRemainingSeconds(Remaining);
}

void AROPHUD::RefreshTickEnabled()
{
    SetActorTickEnabled(CountdownDeadlineServerTime > 0.0 || DepartureDeadlineServerTime > 0.0);
}

void AROPHUD::OnKillAlertPlayingChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    RefreshHUDHidden();
}

void AROPHUD::RefreshWipePresentation()
{
    const AROPGSInGame* InGameState = BoundInGameState.Get();
    if (bWipePresented || !MainHUDWidget || !InGameState || InGameState->GetInGamePhase() != EROPInGamePhase::Wiped)
    {
        return;
    }

    bWipePresented = true;

    /* 서버가 단계를 바꾼 뒤 남은 대기 시간 (복제 지연만큼 줄인다) */
    const float ReturnDelay = InGameState->GetCoopRules()->WipeReturnDelay;
    const float Elapsed = static_cast<float>(InGameState->GetServerWorldTimeSeconds() - InGameState->GetPhaseStartServerTime());
    const float Remaining = FMath::Max(0.f, ReturnDelay - FMath::Max(0.f, Elapsed));

    ROP_LOG(LogROPGame, Log, TEXT("Wipe presentation : return in %.1fs"), Remaining);
    MainHUDWidget->OnWipeStarted(Remaining);
}
#pragma endregion

#pragma region [Departure Info]
void AROPHUD::OnLobbyDepartureChanged()
{
    RefreshDepartureInfo();
}

void AROPHUD::OnLobbyDepartureHeadcountChanged()
{
    RefreshDepartureInfo();
}

void AROPHUD::RefreshDepartureInfo()
{
    if (!DepartureInfoViewModel)
    {
        return;
    }

    const AROPGSLobby* LobbyGS = BoundLobbyGameState.Get();
    const EROPLobbyPhase Phase = LobbyGS ? LobbyGS->GetLobbyPhase() : EROPLobbyPhase::None;
    const bool bDeparting = LobbyGS && LobbyGS->GetDeparture().IsValid()
        && (Phase == EROPLobbyPhase::Assembling || Phase == EROPLobbyPhase::AllReady);

    if (!bDeparting)
    {
        /* 지역·인원은 그대로 둔다 (패널이 사라지는 동안 내용이 비지 않게) */
        DepartureDeadlineServerTime = 0.0;
        DepartureInfoViewModel->SetIsCounting(false);
        DepartureInfoViewModel->SetIsActive(false);
        RefreshTickEnabled();
        return;
    }

    /* 이동할 지역 : 출발 별바라기의 지역 목록에서 찾는다 (서버가 같은 목록으로 검증한 지역이다) */
    const FROPLobbyDeparture& Departure = LobbyGS->GetDeparture();
    const UROPTravelDestinationData* DestinationData = Departure.Stargazer ? Departure.Stargazer->GetTravelDestinations() : nullptr;
    const FROPTravelDestination* Destination = DestinationData ? DestinationData->FindDestination(Departure.DestinationId) : nullptr;
    if (Destination)
    {
        DepartureInfoViewModel->SetDestination(Destination->DisplayName, Destination->PreviewImage);
    }
    else
    {
        DepartureInfoViewModel->SetDestination(FText::FromString(Departure.DestinationId.ToString()), nullptr);
    }

    DepartureInfoViewModel->SetHeadcount(LobbyGS->GetDepartureGatheredCount(), LobbyGS->GetDeparturePlayerCount());

    /* 전원이 고리 안에 모여 출발을 기다리는 중.
       전체 시간은 서버(게임모드)만 알고 있으므로 마감 − 단계 시작 시각으로 구한다 (둘 다 카운트다운이 시작될 때 정해진다) */
    const bool bCounting = Phase == EROPLobbyPhase::AllReady && LobbyGS->GetDepartureDeadlineServerTime() > 0.0;
    DepartureDeadlineServerTime = bCounting ? LobbyGS->GetDepartureDeadlineServerTime() : 0.0;
    if (bCounting)
    {
        DepartureInfoViewModel->SetTotalSeconds(static_cast<float>(DepartureDeadlineServerTime - LobbyGS->GetPhaseStartServerTime()));
    }
    UpdateDepartureRemaining();
    DepartureInfoViewModel->SetIsCounting(bCounting);
    DepartureInfoViewModel->SetIsActive(true);

    RefreshTickEnabled();
}

void AROPHUD::UpdateDepartureRemaining()
{
    const UWorld* World = GetWorld();
    const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
    if (!DepartureInfoViewModel || !GameState || DepartureDeadlineServerTime <= 0.0)
    {
        return;
    }

    DepartureInfoViewModel->SetRemainingSeconds(FMath::Max(0.f, static_cast<float>(DepartureDeadlineServerTime - GameState->GetServerWorldTimeSeconds())));
}
#pragma endregion

#pragma region [Party Members]
void AROPHUD::BindPartyGameState(AGameStateBase* GameState)
{
    AROPGameStateBase* ROPGameState = Cast<AROPGameStateBase>(GameState);
    if (BoundPartyGameState.Get() != ROPGameState)
    {
        UnbindPartyGameState();

        if (ROPGameState)
        {
            PlayerAddedHandle = ROPGameState->OnPlayerStateAdded.AddUObject(this, &ThisClass::OnPartyPlayerStateAdded);
            PlayerRemovedHandle = ROPGameState->OnPlayerStateRemoved.AddUObject(this, &ThisClass::OnPartyPlayerStateRemoved);
            BoundPartyGameState = ROPGameState;
        }
    }

    RefreshPartyMembers();
}

void AROPHUD::UnbindPartyGameState()
{
    if (AROPGameStateBase* ROPGameState = BoundPartyGameState.Get())
    {
        ROPGameState->OnPlayerStateAdded.Remove(PlayerAddedHandle);
        ROPGameState->OnPlayerStateRemoved.Remove(PlayerRemovedHandle);
    }
    PlayerAddedHandle.Reset();
    PlayerRemovedHandle.Reset();
    BoundPartyGameState.Reset();

    UnbindAllPartySlots();
}

void AROPHUD::OnPartyPlayerStateAdded(APlayerState* PlayerState)
{
    RefreshPartyMembers();
}

void AROPHUD::OnPartyPlayerStateRemoved(APlayerState* PlayerState)
{
    RefreshPartyMembers();
}

void AROPHUD::RefreshPartyMembers()
{
    if (PartyMemberViewModels.Num() == 0)
    {
        return;
    }

    /* 자기를 뺀 플레이어를 PlayerId 순으로 (모든 머신에서 같은 순서) */
    TArray<AROPPlayerState*> Members;
    const APlayerController* OwningPC = GetOwningPlayerController();
    const APlayerState* OwnPlayerState = OwningPC ? OwningPC->PlayerState : nullptr;
    const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
    if (GameState && OwnPlayerState)
    {
        for (APlayerState* Each : GameState->PlayerArray)
        {
            AROPPlayerState* ROPPlayerState = Cast<AROPPlayerState>(Each);
            if (ROPPlayerState && ROPPlayerState != OwnPlayerState && !ROPPlayerState->IsInactive())
            {
                Members.Add(ROPPlayerState);
            }
        }
        Members.Sort([](const AROPPlayerState& A, const AROPPlayerState& B) { return A.GetPlayerId() < B.GetPlayerId(); });
    }

    for (int32 SlotIndex = 0; SlotIndex < PartyMemberViewModels.Num(); ++SlotIndex)
    {
        AROPPlayerState* NewMember = Members.IsValidIndex(SlotIndex) ? Members[SlotIndex] : nullptr;
        if (PartySlots[SlotIndex].PlayerState.Get() != NewMember)
        {
            UnbindPartySlot(SlotIndex);
            if (NewMember)
            {
                BindPartySlot(SlotIndex, NewMember);
            }
        }
        else if (NewMember)
        {
            /* 같은 사람이라도 ASC가 늦게 복제되었을 수 있다 */
            RefreshPartySlotValues(SlotIndex);
        }

        PartyMemberViewModels[SlotIndex]->SetIsAvailable(nullptr != NewMember);
    }
}

void AROPHUD::BindPartySlot(int32 SlotIndex, AROPPlayerState* PlayerState)
{
    check(PlayerState);
    FPartySlotBinding& Slot = PartySlots[SlotIndex];
    Slot.PlayerState = PlayerState;
    Slot.LifeStateHandle = PlayerState->OnLifeStateChanged.AddUObject(this, &ThisClass::OnPartyLifeStateChanged);
    Slot.NameHandle = PlayerState->OnPlayerNameChanged.AddUObject(this, &ThisClass::OnPartyNameChanged);

    RefreshPartySlotValues(SlotIndex);
}

void AROPHUD::UnbindPartySlot(int32 SlotIndex)
{
    if (!PartySlots.IsValidIndex(SlotIndex))
    {
        return;
    }

    FPartySlotBinding& Slot = PartySlots[SlotIndex];
    if (UAbilitySystemComponent* ASC = Slot.ASC.Get())
    {
        ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetCommon::GetHealthAttribute()).Remove(Slot.HealthHandle);
        ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetCommon::GetMaxHealthAttribute()).Remove(Slot.MaxHealthHandle);
    }

    if (AROPPlayerState* PlayerState = Slot.PlayerState.Get())
    {
        PlayerState->OnLifeStateChanged.Remove(Slot.LifeStateHandle);
        PlayerState->OnPlayerNameChanged.Remove(Slot.NameHandle);
    }

    Slot = FPartySlotBinding();

    if (UROPViewModelPartyMember* PartyViewModel = PartyMemberViewModels.IsValidIndex(SlotIndex) ? PartyMemberViewModels[SlotIndex].Get() : nullptr)
    {
        PartyViewModel->SetIsAvailable(false);
        PartyViewModel->SetIsDowned(false);
        PartyViewModel->SetIsDead(false);
    }
}

void AROPHUD::UnbindAllPartySlots()
{
    for (int32 SlotIndex = 0; SlotIndex < PartySlots.Num(); ++SlotIndex)
    {
        UnbindPartySlot(SlotIndex);
    }
}

void AROPHUD::RefreshPartySlotValues(int32 SlotIndex)
{
    FPartySlotBinding& Slot = PartySlots[SlotIndex];
    AROPPlayerState* PlayerState = Slot.PlayerState.Get();
    UROPViewModelPartyMember* PartyViewModel = PartyMemberViewModels[SlotIndex];
    if (nullptr == PlayerState || nullptr == PartyViewModel)
    {
        return;
    }

    /* 체력 속성 구독 (ASC를 처음 얻었을 때 한 번) */
    const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(PlayerState);
    UAbilitySystemComponent* ASC = ASI ? ASI->GetAbilitySystemComponent() : nullptr;
    if (ASC && Slot.ASC.Get() != ASC)
    {
        Slot.ASC = ASC;
        Slot.HealthHandle = ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetCommon::GetHealthAttribute())
            .AddUObject(this, &ThisClass::OnPartyHealthChanged, SlotIndex);
        Slot.MaxHealthHandle = ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetCommon::GetMaxHealthAttribute())
            .AddUObject(this, &ThisClass::OnPartyMaxHealthChanged, SlotIndex);
    }

    PartyViewModel->SetMemberName(FText::FromString(PlayerState->GetPlayerName()));
    if (ASC)
    {
        PartyViewModel->SetMaxHealth(ASC->GetNumericAttribute(UROPAttributeSetCommon::GetMaxHealthAttribute()));
        PartyViewModel->SetHealth(ASC->GetNumericAttribute(UROPAttributeSetCommon::GetHealthAttribute()));
    }
    PartyViewModel->SetIsDowned(PlayerState->GetLifeState() == EROPPlayerLifeState::Downed);
    PartyViewModel->SetIsDead(PlayerState->GetLifeState() == EROPPlayerLifeState::Dead);
}

void AROPHUD::OnPartyHealthChanged(const FOnAttributeChangeData& Data, int32 SlotIndex)
{
    if (PartyMemberViewModels.IsValidIndex(SlotIndex))
    {
        PartyMemberViewModels[SlotIndex]->SetHealth(Data.NewValue);
    }
}

void AROPHUD::OnPartyMaxHealthChanged(const FOnAttributeChangeData& Data, int32 SlotIndex)
{
    if (PartyMemberViewModels.IsValidIndex(SlotIndex))
    {
        PartyMemberViewModels[SlotIndex]->SetMaxHealth(Data.NewValue);
    }
}

void AROPHUD::OnPartyLifeStateChanged(AROPPlayerState* PlayerState, EROPPlayerLifeState NewState, EROPPlayerLifeState OldState)
{
    const int32 SlotIndex = FindPartySlot(PlayerState);
    if (PartyMemberViewModels.IsValidIndex(SlotIndex))
    {
        PartyMemberViewModels[SlotIndex]->SetIsDowned(NewState == EROPPlayerLifeState::Downed);
        PartyMemberViewModels[SlotIndex]->SetIsDead(NewState == EROPPlayerLifeState::Dead);
    }
}

void AROPHUD::OnPartyNameChanged(AROPPlayerState* PlayerState)
{
    const int32 SlotIndex = FindPartySlot(PlayerState);
    if (PartyMemberViewModels.IsValidIndex(SlotIndex) && PlayerState)
    {
        PartyMemberViewModels[SlotIndex]->SetMemberName(FText::FromString(PlayerState->GetPlayerName()));
    }
}

int32 AROPHUD::FindPartySlot(const AROPPlayerState* PlayerState) const
{
    for (int32 SlotIndex = 0; SlotIndex < PartySlots.Num(); ++SlotIndex)
    {
        if (PartySlots[SlotIndex].PlayerState.Get() == PlayerState)
        {
            return SlotIndex;
        }
    }
    return INDEX_NONE;
}
#pragma endregion
