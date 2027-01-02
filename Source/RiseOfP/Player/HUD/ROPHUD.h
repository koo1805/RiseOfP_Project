// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/HUD.h>
#include <AttributeSet.h>
#include <GameplayTagContainer.h>
#include <FieldNotificationId.h>
#include <Player/State/ROPPlayerState.h>
#include <Game/Defines/ROPGameEnums.h>
#include <UI/Defines/ROPUIEnums.h>
#include <UI/Defines/ROPUIStructs.h>
#include "ROPHUD.generated.h"

class UROPGrowthUILayoutData;
class UROPViewModelGrowth;
class UROPCharacterInfoUILayoutData;
class UROPViewModelCharacterInfo;
class UROPViewModelItemAcquired;
class UROPViewModelBossStatus;
class UROPViewModelScreenFade;
class UROPViewModelAlertKill;
class UROPViewModelHUDVisibility;
class UROPViewModelMonologue;
class AROPMonsterBase;
class UROPViewModelCurrency;
class UROPViewModelEquipment;
class UROPViewModelQuickSlot;
class UROPViewModelActiveWeapon;
class UROPInventoryUILayoutData;
class UROPViewModelInventory;
class UROPWidgetGameHUD;
class UROPViewModelListMenu;
class UROPViewModelTravel;
class UROPViewModelLegionArmExchange;
class UROPViewModelConfirmPopup;
class UROPViewModelGameMenu;
class UROPViewModelSetting;
class UROPViewModelWindow;
class UROPWidgetWindow;
class UROPViewModelUIScreen;
class ULevelStreamingDynamic;
class AROPCharacterRoom;
struct FROPTravelChapter;
class UROPViewModelPlayerStatus;
class UROPViewModelInteraction;
class UROPViewModelReviveGauge;
class UROPViewModelPartyMember;
class UROPViewModelHUDCountdown;
class UROPViewModelDepartureInfo;
class AROPGameStateBase;
class UROPInteractorComponent;
class UROPInputComponent;
class AGameStateBase;
class AROPGSInGame;
class AROPGSLobby;
class UAbilitySystemComponent;
class APlayerState;
struct FOnAttributeChangeData;

/**
 * 게임 플레이 HUD. 로컬 플레이어 화면에 메인 HUD 위젯을 띄운다(AHUD는 로컬 플레이어 컨트롤러에만 생기므로 데디케이티드 서버에는 없다).
 * 뷰모델을 만들어 MVVM 전역 컬렉션에 등록하고, 컨트롤러의 PlayerState 변경 이벤트를 받아 PlayerState ASC의 속성 값을 뷰모델에 넣는다.
 */
UCLASS()
class RISEOFP_API AROPHUD : public AHUD
{
	GENERATED_BODY()

public:
    AROPHUD();

private:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /* 카운트다운(전원 기절·클리어 귀환) 중에만 켜진다 (남은 시간 갱신) */
    virtual void Tick(float DeltaSeconds) override;

public:
    UROPWidgetGameHUD* GetMainHUDWidget() const { return MainHUDWidget; }

    UROPViewModelPlayerStatus* GetPlayerStatusViewModel() const { return PlayerStatusViewModel; }
    UROPViewModelInteraction* GetInteractionViewModel() const { return InteractionViewModel; }
    UROPViewModelReviveGauge* GetReviveGaugeViewModel() const { return ReviveGaugeViewModel; }
    UROPViewModelHUDCountdown* GetCountdownViewModel() const { return CountdownViewModel; }
    UROPViewModelTravel* GetTravelViewModel() const { return TravelViewModel; }
    UROPViewModelLegionArmExchange* GetLegionArmExchangeViewModel() const { return LegionArmExchangeViewModel; }
    UROPViewModelInventory* GetInventoryViewModel() const { return InventoryViewModel; }
    UROPViewModelQuickSlot* GetQuickSlotViewModel() const { return QuickSlotViewModel; }
    UROPViewModelEquipment* GetEquipmentViewModel() const { return EquipmentViewModel; }

private:
    /* 컨트롤러가 조종하는 폰이 바뀜 (클라이언트는 Pawn 복제 시점)  */
    UFUNCTION()
    void OnPossessedPawnChanged(APawn* OldPawn, APawn* NewPawn);

    /* 로비 단계 변경 → 출발 안내 다시 결정 */
    UFUNCTION()
    void OnLobbyPhaseChanged(EROPLobbyPhase NewPhase, EROPLobbyPhase OldPhase);

private:
    void OnGameStateSet(AGameStateBase* GameState);
    void BindGameState(AGameStateBase* GameState);
    void UnbindGameState();

    /* 호텔 로비 GameState의 단계·출발 준비 내용·모인 인원 변경을 구독한다 (출발 안내. 로비가 아닌 맵에서는 아무것도 하지 않는다) */
    void BindLobbyGameState(AGameStateBase* GameState);
    void UnbindLobbyGameState();

    void BindInputComponent();
    void UnbindInputComponent();
    void OnBoundInputConfigsChanged();

#pragma region [ViewModel]
private:
    /* 뷰모델 생성 + 전역 컬렉션 등록 (위젯 생성보다 먼저: 위젯이 생성될 때 컬렉션에서 찾는다) */
    void CreateViewModels();

    /* 전역 컬렉션에서 제거 */
    void ReleaseViewModels();
#pragma endregion

#pragma region [List Menu]
public:
    /**
     * 목록 메뉴(별바라기 메뉴, NPC 선택지 등)를 띄운다 : 목록 메뉴 ViewModel에 내용을 넣고 연다.
     * 위젯은 메인 HUD 위젯 안에 배치돼 있고 ViewModel을 보고 스스로 나타난다 (HUD는 위젯을 모른다).
     *  - 메뉴 위젯 = UROPWidgetListMenu,  화면 암전·어둡게 = UROPWidgetScreenFade
     *
     * bWithBlackout (원작 별바라기 흐름) : 화면이 암전된 뒤에 메뉴가 나타난다.
     *   언제 나타날지는 화면 페이드 위젯의 암전 애니메이션이 정한다 (끝나면 ViewModel이 메뉴를 연다. HUD는 시간을 재지 않는다).
     *   false면 암전 없이 바로 연다.
     * 부른 순간부터 입력은 UI만 받고(UI 전용 입력 모드) 마우스 커서를 보이며, HUD 구역과 상호작용 안내를 숨긴다.
     * 항목을 고르거나 닫기 키를 눌러도 스스로 닫지 않는다 → 띄운 쪽이 ViewModel의 델리게이트를 받아 CloseListMenu()를 부른다.
     *  (GetListMenuViewModel()->OnEntrySelected / OnCloseRequested. 이 함수가 true를 돌려준 뒤에 연결한다. 암전 중에 연결해도 된다)
     * 항목이 없거나 메뉴를 보여 줄 위젯이 없으면 false.
     */
    bool OpenListMenu(const FText& MenuName, const FText& MenuDescription, const TArray<FROPUIMenuEntry>& Entries, bool bWithBlackout = false);

    /* 목록 메뉴를 닫고(암전 중이면 취소) 화면 어둡기·입력 모드·커서·HUD 구역·상호작용 안내를 되돌린다. 그 위에 떠 있던 화면도 함께 닫힌다. 떠 있지 않으면 아무것도 하지 않는다 */
    void CloseListMenu();

    /* 목록 메뉴가 진행 중인지 (암전 중이라 아직 메뉴가 안 떴어도 true) */
    bool IsListMenuOpen() const;

    UROPViewModelListMenu* GetListMenuViewModel() const { return ListMenuViewModel; }
    
    /* 화면 암전 뷰모델. 메뉴를 띄운 쪽이 메뉴 배경의 어두운 막을 잠시 걷을 때 쓴다 (SetMenuDimHidden) */
    UROPViewModelScreenFade* GetScreenFadeViewModel() const { return ScreenFadeViewModel; }
#pragma endregion

#pragma region [Travel Screen]
public:
    /**
     * 이동 화면(이동할 지역 고르기, 원작 UIW_Teleport)을 띄운다 : 이동 화면 ViewModel에 챕터 - 지역 목록을 넣고 연다.
     * 위젯(UROPWidgetTravel)은 메인 HUD 위젯 안에 배치돼 있고 ViewModel을 보고 스스로 나타난다.
     * 다른 화면(예 : 목록 메뉴)이 떠 있으면 그 위에 뜬다 → 아래 화면은 입력을 멈췄다가, 이동 화면을 닫으면 다시 입력을 받는다.
     * 지역을 고르거나 닫기 키를 눌러도 스스로 닫지 않는다 → 띄운 쪽이 ViewModel의 델리게이트를 받아 CloseTravelScreen()을 부른다.
     *  (GetTravelViewModel()->OnDestinationSelected / OnCloseRequested. 이 함수가 true를 돌려준 뒤에 연결한다)
     * 챕터가 없거나 화면을 보여 줄 위젯이 없으면 false.
     */
    bool OpenTravelScreen(const TArray<FROPTravelChapter>& Chapters);

    /* 이동 화면을 닫는다. 그 위에 떠 있던 화면(확인 팝업 등)도 함께 닫히고, 아래 화면이 다시 입력을 받는다. 떠 있지 않으면 아무것도 하지 않는다 */
    void CloseTravelScreen();

    bool IsTravelScreenOpen() const;

#pragma endregion

#pragma region [Legion Arm Exchange]
public:
    /**
     * 리전 암 교체 화면(원작 UIW_SlaveArm_Equipment)을 띄운다. 내용은 인벤토리 ViewModel에서 읽는다.
     * 이동 화면과 같이 다른 화면(예 : 목록 메뉴) 위에 뜨고, 스스로 닫지 않는다
     *  → 띄운 쪽이 GetLegionArmExchangeViewModel()의 델리게이트를 받아 CloseLegionArmExchange()를 부른다 (이 함수가 true를 돌려준 뒤에 연결한다)
     * 인벤토리가 없거나 화면을 보여 줄 위젯이 없으면 false.
     */
    bool OpenLegionArmExchange();

    /* 교체 화면을 닫는다. 떠 있지 않으면 아무것도 하지 않는다 */
    void CloseLegionArmExchange();

    bool IsLegionArmExchangeOpen() const;
#pragma endregion

#pragma region [Confirm Popup]
public:
    /**
     * 확인 팝업(제목 + 안내 문구 + 확인 / 취소)을 띄운다 : 확인 팝업 ViewModel에 내용을 넣고 연다.
     * 위젯(UROPWidgetConfirmPopup)은 메인 HUD 위젯 안에 배치돼 있고 ViewModel을 보고 스스로 나타난다.
     * 다른 화면(예 : 이동 화면)이 떠 있으면 그 위에 뜬다 → 아래 화면은 입력을 멈췄다가, 팝업을 닫으면 다시 입력을 받는다.
     * 확인·취소를 골라도 스스로 닫지 않는다 → 띄운 쪽이 ViewModel의 델리게이트를 받아 CloseConfirmPopup()을 부른다.
     *  (GetConfirmPopupViewModel()->OnConfirmed / OnCanceled. 이 함수가 true를 돌려준 뒤에 연결한다)
     * 팝업을 보여 줄 위젯이 없으면 false.
     */
    bool OpenConfirmPopup(const FText& Title, const FText& Message, EROPPopupButtons Buttons = EROPPopupButtons::ConfirmCancel);

    /* 확인 팝업을 닫는다. 아래 화면이 다시 입력을 받는다. 떠 있지 않으면 아무것도 하지 않는다 */
    void CloseConfirmPopup();

    bool IsConfirmPopupOpen() const;

private:
    /* 이번 플레이가 저장되지 않는 플레이어면 안내를 띄운다 (접속 직후 한 번, 확인만 있는 팝업) */
    void ShowSaveDisabledPopup(const AROPPlayerState* PlayerState);

public:

    UROPViewModelConfirmPopup* GetConfirmPopupViewModel() const { return ConfirmPopupViewModel; }
#pragma endregion

#pragma region [Game Menu]
public:
    /**
     * ESC 메뉴(원작 UIW_HUD_Menu)를 띄운다 : ESC 메뉴 ViewModel을 연다. 위젯(UROPWidgetGameMenu)은 메인 HUD 위젯 안에 배치돼 있다.
     * 다른 화면(별바라기 메뉴, 팝업 등)이 떠 있거나 기절·사망 중이면 열지 않는다. 메뉴를 보여 줄 위젯이 없어도 false.
     * 닫기 키(위젯이 받는다)를 누르면 HUD가 스스로 닫는다.
     */
    UFUNCTION(BlueprintCallable, Category = "UI|GameMenu")
    bool OpenGameMenu();

    /* ESC 메뉴를 닫는다. 그 위에 떠 있던 화면(장비 창 등)도 함께 닫힌다. 떠 있지 않으면 아무것도 하지 않는다 */
    UFUNCTION(BlueprintCallable, Category = "UI|GameMenu")
    void CloseGameMenu();

    UFUNCTION(BlueprintPure, Category = "UI|GameMenu")
    bool IsGameMenuOpen() const;

    UROPViewModelGameMenu* GetGameMenuViewModel() const { return GameMenuViewModel; }

private:
    /* ESC 메뉴 버튼을 골랐을 때 (WindowName = 원작 버튼의 WidgetName) → 그 창을 연다 */
    void OnGameMenuWindowRequested(FName WindowName);
    
    /* 인벤토리 메뉴에서 "사용"을 골랐을 때 → 메뉴를 모두 닫고 아이템을 쓴다 */
    void OnInventoryUseItemRequested(const FGuid& EntryId);
#pragma endregion

#pragma region [Window]
public:
    /**
     * 전체 화면 창(원작 UIW_Window 계열 : 장비 UIW_Equipment, 인벤토리 UIW_Inventory 등)을 연다.
     * 원작처럼 메인 HUD 위젯에 미리 배치하지 않고, 이름 → 위젯 클래스 표(WindowClasses)에서 찾아 그때 만들어 뷰포트에 올린다.
     * 창마다 ViewModel(UROPViewModelWindow)을 하나 만들어 화면 스택에 넣는다 → 아래 화면(ESC 메뉴)은 입력을 멈추고 숨는다.
     * 창의 닫기 키를 누르면 HUD가 닫는다 (CloseWindow). 표에 없는 이름이면 false.
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Window")
    bool OpenWindow(FName WindowName);

    /* 창을 닫는다. 그 위에 떠 있던 화면도 함께 닫히고, 아래 화면이 다시 입력을 받는다 */
    void CloseWindow(UROPViewModelWindow* Window);
#pragma endregion

#pragma region [Character Room]
public:
    /* 화면 뒤 캐릭터 방의 캐릭터를 끌어서 돌린다 (끈 가로 거리, 화면 배율을 뺀 픽셀). 방이 꺼져 있으면 아무 일도 없다 */
    void DragCharacterRoom(float DragDistance);

private:
    /* 장비 창에서 고른 칸이나 그 칸의 아이템이 바뀌면 방의 캐릭터가 그 무기를 들게 한다 */
    void HandleEquipmentSelectionChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);
    void RefreshCharacterRoomWeapon();

    /* 떠 있는 화면 중 맨 위에서부터 처음으로 방을 쓰는 화면의 값. 없으면 None */
    EROPCharacterRoomView GetWantedCharacterRoomView() const;

    /* 불러온 방 레벨에 놓인 방 액터. 아직 안 불러왔으면 nullptr */
    AROPCharacterRoom* FindCharacterRoom() const;
#pragma endregion

#pragma region [Setting]
private:
    /* 설정 창에서 "타이틀 화면"을 골랐을 때 → 확인 팝업 → ReturnToTitle */
    void OnSettingReturnToTitleRequested();

    /* 설정 창에서 "게임 종료"를 골랐을 때 → 확인 팝업 → 종료 */
    void OnSettingQuitGameRequested();

    /* 접속을 정리하고 이 클라이언트만 타이틀 맵으로 나간다 (남은 플레이어는 계속 플레이한다) */
    void ReturnToTitle();

    void QuitGame();
#pragma endregion

#pragma region [UI Screen Stack]
private:
    /**
     * 화면을 덮는 UI(목록 메뉴, 이동 화면, 확인 팝업 등)를 떠 있는 순서대로 관리한다 (OpenUIScreens, 맨 뒤 = 맨 위).
     * 화면을 띄우는 함수(Open~)는 PushUIScreen, 닫는 함수(Close~)는 PopUIScreen을 부르기만 하면 된다
     *  → 어느 화면 위에 어느 화면이 뜨는지는 그 함수들이 알 필요가 없다.
     *
     * PushUIScreen : 지금 맨 위 화면의 입력을 멈추고, Screen을 맨 위에 올린다 (Screen을 여는 것은 부른 쪽)
     * PopUIScreen  : Screen과 그 위에 떠 있는 화면을 모두 닫고 뺀다 (위에서부터 UROPViewModelUIScreen::CloseScreen).
     *                그 뒤 새로 맨 위가 된 화면의 입력을 푼다. Screen이 맨 위가 아니어도 위 화면이 주인 없이 남지 않는다
     * 둘 다 끝에 입력 모드·커서, HUD 구역 숨김, 상호작용 안내를 지금 상태에 맞춘다.
     */
    void PushUIScreen(UROPViewModelUIScreen* Screen);
    void PopUIScreen(UROPViewModelUIScreen* Screen);

    /* 떠 있는 화면 중 캐릭터 방을 쓰는 맨 위 화면에 맞춰 방 레벨을 보이고 숨긴다. 레벨이 보이는 데 몇 프레임 걸리면 보인 뒤 다시 불린다 */
    UFUNCTION()
    void RefreshCharacterRoom();

    /* 캐릭터 방 레벨을 숨긴 채로 미리 불러온다. 이 클라이언트만 갖는 레벨이라 서버에 알리지 않는다 */
    void LoadCharacterRoomLevel();

    /* 화면을 덮는 UI가 하나라도 떠 있는지 */
    bool IsAnyUIScreenOpen() const;

    /* 위 상태에 맞춰 입력 모드(UI 전용 / 게임)와 마우스 커서를 맞춘다 (바뀔 때만) */
    void RefreshUIInputMode();

    /* 게임 입력 모드 : 숨긴 커서를 게임 화면에 잡아 둔다.
       엔진 기본(LockOnCapture)은 뷰포트가 마우스를 캡처한 뒤에만 커서를 가두는데, 맵 이동·UI 닫기 뒤에는 클릭 전까지 캡처가 없어
       시점을 돌리다 숨은 커서가 화면 끝에 걸리고 그 자리 클릭이 게임에 안 들어갔다 (공격·락온이 들어왔다 안 들어왔다 함) */
    void ApplyGameInputMode();
#pragma endregion

#pragma region [PlayerState Binding]
private:
    /* 컨트롤러 PlayerState 변경 이벤트 (Current가 nullptr이면 해제) */
    void OnPlayerStateChanged(APlayerState* PrevState, APlayerState* CurrentState);

    /* PlayerState의 ASC 속성 변경을 구독하고 현재 값으로 한 번 채운다 */
    void BindAbilitySystem(UAbilitySystemComponent* ASC);

    /* 구독 해제 */
    void UnbindAbilitySystem();

    void OnHealthChanged(const FOnAttributeChangeData& Data);
    void OnMaxHealthChanged(const FOnAttributeChangeData& Data);
    void OnGuardRegainChanged(const FOnAttributeChangeData& Data);
    void OnStaminaChanged(const FOnAttributeChangeData& Data);
    void OnMaxStaminaChanged(const FOnAttributeChangeData& Data);
    void OnFableChanged(const FOnAttributeChangeData& Data);
    void OnMaxFableChanged(const FOnAttributeChangeData& Data);
    void OnLegionGaugeChanged(const FOnAttributeChangeData& Data);
    void OnMaxLegionGaugeChanged(const FOnAttributeChangeData& Data);

    /* 기절 몽타주가 끝나 자리 잡음(State.Downed.Settled) 태그 변경 → 셀프 소생 안내 갱신 */
    void OnDownedSettledTagChanged(const FGameplayTag Tag, int32 NewCount);

    /* 기절·사망 태그 변경 → HUD 구역 숨김·표시 */
    void OnDownedOrDeadTagChanged(const FGameplayTag Tag, int32 NewCount);

    /* 맵 이동 연출(State.Reaction.Travel) 태그 변경 → 떠 있던 화면을 닫고 HUD를 숨긴다 */
    void OnTravelTagChanged(const FGameplayTag Tag, int32 NewCount);

    /* HUD 구역 숨김 판정 : 기절·사망이거나 목록 메뉴가 떠 있으면 숨기고 아니면 보인다 */
    void RefreshHUDHidden();

public:
    /* 컨트롤러의 맵 도착 상태(가림막, 등장 대기)를 화면에 반영한다. 컨트롤러가 상태를 바꿀 때 부른다 */
    void RefreshTravelArrival();

    /* HUD 구역을 숨긴 상태인지 (기절·사망, 화면을 덮는 UI). 머리 위 체력바도 이 동안 숨는다 */
    bool IsHUDHidden() const { return bHUDHidden; }
#pragma endregion

#pragma region [Interaction]
private:
    /* 상호작용 대상이 바뀜 → 뷰모델 갱신 */
    UFUNCTION()
    void OnInteractionTargetChanged(AActor* OldTarget, AActor* NewTarget);

private:
    void BindInteractor(APawn* Pawn);
    void UnbindInteractor();
    void RefreshInteractionViewModel();
#pragma endregion

#pragma region [Revive Gauge]
private:
    UFUNCTION()
    void OnReviveGaugeChanged(int32 NewGauge, int32 OldGauge, int32 MaxGauge);

    /* 인게임 단계 변경 → 전멸이면 사망 화면 연출 */
    UFUNCTION()
    void OnInGamePhaseChanged(EROPInGamePhase NewPhase, EROPInGamePhase OldPhase);

    /* 전원 기절 카운트다운 시작·해제 → 카운트다운 다시 결정 */
    UFUNCTION()
    void OnAllDownedCountdownChanged(double DeadlineServerTime);

private:
    /**
     * 지금 띄울 카운트다운을 정해 뷰모델에 넣는다 (Tick은 카운트다운 중에만 켠다).
     * 호텔 로비의 출발 카운트다운은 여기가 아니라 출발 안내 패널에 보인다 (RefreshDepartureInfo).
     *  - 클리어 단계 : 호텔 귀환까지 (단계 시작 서버 시각 + ClearReturnDelay)
     *  - 전원 기절 카운트다운 중 : 전멸까지 (GameState의 마감 서버 시각)
     *  - 그 밖 : 숨김
     */
    void RefreshCountdown();

    /* 마감 서버 시각으로 남은 시간을 계산해 뷰모델에 넣는다 */
    void UpdateCountdownRemaining();

    /* 지금 단계가 전멸이면 위젯 연출을 한 번 시작한다 */
    void RefreshWipePresentation();

    /* 처치 알림 뷰모델의 bPlaying이 바뀜 → 나오는 동안 HUD를 전부 숨긴다 (알림을 언제 띄울지는 뷰모델이 GameState를 보고 정한다) */
    void OnKillAlertPlayingChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    /* 남은 시간을 매 틱 갱신해야 하는 동안에만 Tick을 켠다 (화면 중앙 카운트다운 또는 출발 카운트다운) */
    void RefreshTickEnabled();
#pragma endregion

#pragma region [Boss Status]
public:
    /**
     * 내가 대상에게 피해를 줬다 (컨트롤러가 서버의 알림을 받아 부른다. 조작 중인 클라이언트에서만).
     * 대상이 지금 보스면 보스 체력바의 숫자에 더하고 true. 아니면 아무것도 하지 않고 false (머리 위 체력바가 처리한다).
     * 숫자가 떠 있는 동안(BossDamageShowTime) 또 주면 더하고, 시간이 지나면 지운다
     */
    bool NotifyBossDamageDealt(AActor* Target, float Damage);

private:
    /**
     * 보스 체력바용 뷰모델 채우기 (인게임 GameState를 구독하는 동안)
     *  - 현재 보스가 바뀌면(스폰·제거·페이즈 교체) 그 보스 ASC의 체력·최대 체력 변화를 구독하고 이름·체력을 넣는다
     *  - 보일지 여부 : 현재 보스가 있고, 보스방 입장이 안쪽 도착 단계(보스가 깨어나는 시점) 이후이거나 보스전 단계일 때
     */
    void OnCurrentBossChanged(AROPMonsterBase* NewBoss);
    void OnBossEntryChanged();

    /* 보스 페이즈 전환 암전이 켜지거나 꺼짐 → 화면 암전 뷰모델에 넣는다 (화면 페이드 위젯이 보고 화면을 가린다) */
    void OnBossPhaseBlackoutChanged(bool bBlackout);

    /* 보스의 체력 변화를 구독 / 해제 */
    void BindBoss(AROPMonsterBase* NewBoss);
    void UnbindBoss();
    void HandleBossHealthChanged(const FOnAttributeChangeData& Data);

    /* 보스의 지금 체력·최대 체력을 뷰모델에 넣는다 */
    void RefreshBossHealth();

    /* 보스 체력바를 보일지 다시 정한다 */
    void RefreshBossStatusVisible();

    /* 준 피해 숫자를 지운다 (시간 만료·보스 교체) */
    void ClearBossDealtDamage();
#pragma endregion

#pragma region [Departure Info]
private:
    /* 로비의 출발 준비 내용이 바뀜 (시작·취소) */
    void OnLobbyDepartureChanged();

    /* 로비의 모인 인원·접속 인원이 바뀜 */
    void OnLobbyDepartureHeadcountChanged();

    /**
     * 호텔 로비의 출발 준비 상태를 출발 안내 뷰모델에 넣는다 (화면 오른쪽 아래 안내 패널).
     *  - 출발 준비 중(Assembling / AllReady) : 패널을 켜고 지역 이름·그림(출발 별바라기의 지역 목록에서 찾는다)·모인 인원을 넣는다
     *  - 전원이 모여 카운트다운 중(AllReady) : 남은 시간도 넣는다 (GameState의 마감 서버 시각. 전체 시간 = 마감 − 단계 시작)
     *  - 그 밖 : 패널을 끈다
     */
    void RefreshDepartureInfo();

    /* 출발 마감 서버 시각으로 남은 시간을 계산해 출발 안내 뷰모델에 넣는다 */
    void UpdateDepartureRemaining();
#pragma endregion

#pragma region [Party Members]
private:
    /* GameState의 플레이어 추가·제거를 구독하고 파티원 칸을 다시 채운다 (로비·인게임 공용) */
    void BindPartyGameState(AGameStateBase* GameState);
    void UnbindPartyGameState();

    void OnPartyPlayerStateAdded(APlayerState* PlayerState);
    void OnPartyPlayerStateRemoved(APlayerState* PlayerState);

    /* 자기를 뺀 플레이어를 PlayerId 순으로 칸에 배정한다 (바뀐 칸만 다시 구독) */
    void RefreshPartyMembers();

    void BindPartySlot(int32 SlotIndex, AROPPlayerState* PlayerState);
    void UnbindPartySlot(int32 SlotIndex);
    void UnbindAllPartySlots();

    /* 칸에 배정된 PlayerState의 ASC를 늦게 얻었을 수 있으므로 다시 시도한다 */
    void RefreshPartySlotValues(int32 SlotIndex);

    void OnPartyHealthChanged(const FOnAttributeChangeData& Data, int32 SlotIndex);
    void OnPartyMaxHealthChanged(const FOnAttributeChangeData& Data, int32 SlotIndex);
    void OnPartyLifeStateChanged(AROPPlayerState* PlayerState, EROPPlayerLifeState NewState, EROPPlayerLifeState OldState);
    void OnPartyNameChanged(AROPPlayerState* PlayerState);

    int32 FindPartySlot(const AROPPlayerState* PlayerState) const;
#pragma endregion

private:
    UPROPERTY()
    TObjectPtr<UROPWidgetGameHUD> MainHUDWidget;

    UPROPERTY()
    TObjectPtr<UROPViewModelPlayerStatus> PlayerStatusViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelInteraction> InteractionViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelReviveGauge> ReviveGaugeViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelHUDCountdown> CountdownViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelDepartureInfo> DepartureInfoViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelListMenu> ListMenuViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelTravel> TravelViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelLegionArmExchange> LegionArmExchangeViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelConfirmPopup> ConfirmPopupViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelGameMenu> GameMenuViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelSetting> SettingViewModel;
    
    /* 인벤토리 내용 (HUD와 같은 수명. 창이 닫혀 있어도 항목 이벤트를 받아 캐시를 최신으로 유지한다) */
    UPROPERTY()
    TObjectPtr<UROPViewModelInventory> InventoryViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelQuickSlot> QuickSlotViewModel;

    /* HUD 무기 칸 (지금 든 무기의 그림과 내구도) */
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelActiveWeapon> ActiveWeaponViewModel;
    
    UPROPERTY()
    TObjectPtr<UROPViewModelEquipment> EquipmentViewModel;
    
    /* 로컬 플레이어의 재화 */
    UPROPERTY()
    TObjectPtr<UROPViewModelCurrency> CurrencyViewModel;
    
    /* 강화 창 내용 (HUD와 같은 수명. 창을 닫아도 응답 대기가 이어진다) */
    UPROPERTY()
    TObjectPtr<UROPViewModelGrowth> GrowthViewModel;

    /* 캐릭터 정보 창 내용 */
    UPROPERTY()
    TObjectPtr<UROPViewModelCharacterInfo> CharacterInfoViewModel;
    
    /* 떠 있는 화면 (뜬 순서, 맨 뒤 = 맨 위 = 입력을 받는 화면) */
    UPROPERTY()
    TArray<TObjectPtr<UROPViewModelUIScreen>> OpenUIScreens;

    /* 이 클라이언트에만 불러온 캐릭터 방 레벨 */
    UPROPERTY(Transient)
    TObjectPtr<ULevelStreamingDynamic> CharacterRoomStreaming;
    
    /* 아이템 획득 알림 */
    UPROPERTY()
    TObjectPtr<UROPViewModelItemAcquired> ItemAcquiredViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelBossStatus> BossStatusViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelScreenFade> ScreenFadeViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelAlertKill> AlertKillViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelHUDVisibility> HUDVisibilityViewModel;

    UPROPERTY()
    TObjectPtr<UROPViewModelMonologue> MonologueViewModel;

private:
    /* 지금 UI 전용 입력 모드를 걸어 둔 상태인지 (이 HUD가 건 것만 되돌린다) */
    bool bUIInputModeApplied = false;

    /* RefreshHUDHidden이 마지막으로 정한 HUD 숨김 상태 */
    bool bHUDHidden = false;

    /* 지금 카운트다운이 끝나는 서버 시각 (0 = 카운트다운 없음) */
    double CountdownDeadlineServerTime = 0.0;

    /* 지금 출발 카운트다운이 끝나는 서버 시각 (0 = 카운트다운 없음) */
    double DepartureDeadlineServerTime = 0.0;

    /* 로비 GameState 구독 핸들 */
    FDelegateHandle LobbyDepartureChangedHandle;
    FDelegateHandle LobbyDepartureHeadcountChangedHandle;

    /* 구독 중인 인게임 GameState */
    TWeakObjectPtr<AROPGSInGame> BoundInGameState;

    /* 인게임 GameState의 현재 보스·보스방 입장 구독 핸들 */
    FDelegateHandle CurrentBossChangedHandle;
    FDelegateHandle BossEntryChangedHandle;
    FDelegateHandle BossPhaseBlackoutChangedHandle;

    /* 체력을 구독 중인 보스와 그 ASC, 구독 핸들 */
    TWeakObjectPtr<AROPMonsterBase> BoundBoss;
    TWeakObjectPtr<UAbilitySystemComponent> BoundBossAbilitySystemComponent;
    FDelegateHandle BossHealthChangedHandle;
    FDelegateHandle BossMaxHealthChangedHandle;
    FDelegateHandle BossHealthRegainChangedHandle;

    /* 보스에게 준 피해 숫자를 지우는 타이머 */
    FTimerHandle BossDamageExpireTimerHandle;

    /* 구독 중인 로비 GameState */
    TWeakObjectPtr<AROPGSLobby> BoundLobbyGameState;

    /* 전멸 연출을 이미 시작했는지 (HUD는 판마다 새로 만들어지므로 판마다 한 번) */
    bool bWipePresented = false;

    /* 월드 GameState 설정 이벤트 핸들 */
    FDelegateHandle GameStateSetHandle;

    /* 파티원 칸별 뷰모델 */
    UPROPERTY()
    TArray<TObjectPtr<UROPViewModelPartyMember>> PartyMemberViewModels;

    /* 파티원 칸별 구독 정보 */
    struct FPartySlotBinding
    {
        TWeakObjectPtr<AROPPlayerState> PlayerState;
        TWeakObjectPtr<UAbilitySystemComponent> ASC;
        FDelegateHandle HealthHandle;
        FDelegateHandle MaxHealthHandle;
        FDelegateHandle LifeStateHandle;
        FDelegateHandle NameHandle;
    };
    TArray<FPartySlotBinding> PartySlots;

    /* 구독 중인 GameState (플레이어 추가·제거) */
    TWeakObjectPtr<AROPGameStateBase> BoundPartyGameState;
    FDelegateHandle PlayerAddedHandle;
    FDelegateHandle PlayerRemovedHandle;

    /* 구독 중인 상호작용자 캡슐 */
    TWeakObjectPtr<UROPInteractorComponent> BoundInteractor;

    /* 구독 중인 입력 컴포넌트 (입력 설정 바인딩·해제) */
    TWeakObjectPtr<UROPInputComponent> BoundInputComponent;
    FDelegateHandle InputConfigsChangedHandle;

    /* 구독 중인 ASC */
    TWeakObjectPtr<UAbilitySystemComponent> BoundASC;

    /* 구독한 속성과 핸들 */
    TArray<TPair<FGameplayAttribute, FDelegateHandle>> AttributeChangeHandles;

    /* 컨트롤러 PlayerState 변경 이벤트 핸들 */
    FDelegateHandle PlayerStateChangedHandle;

    /* State.Downed.Settled 태그 이벤트 핸들 */
    FDelegateHandle DownedSettledTagHandle;

    /* State.Downed.BeingRevived 태그 이벤트 핸들 (동료가 일으키는 동안 셀프 소생 안내를 숨긴다) */
    FDelegateHandle BeingRevivedTagHandle;

    /* State.Downed / State.Dead 태그 이벤트 핸들 */
    FDelegateHandle DownedTagHandle;
    FDelegateHandle DeadTagHandle;
    FDelegateHandle TravelTagHandle;

protected:
    /* 메인 HUD 위젯 클래스 */
    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UROPWidgetGameHUD> MainHUDWidgetClass;

    /* 위젯이 전역 컬렉션(Global Viewmodel Collection)에서 플레이어 상태 뷰모델을 찾을 때 쓰는 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName PlayerStatusViewModelName = TEXT("PlayerStatus");

    /* 위젯이 전역 컬렉션에서 상호작용 안내 뷰모델을 찾을 때 쓰는 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName InteractionViewModelName = TEXT("Interaction");

    /* 위젯이 전역 컬렉션에서 공용 소생 게이지 뷰모델을 찾을 때 쓰는 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName ReviveGaugeViewModelName = TEXT("ReviveGauge");

    /* 위젯이 전역 컬렉션에서 카운트다운(전원 기절·클리어 귀환) 뷰모델을 찾을 때 쓰는 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName CountdownViewModelName = TEXT("HUDCountdown");

    /* 위젯이 전역 컬렉션에서 출발 안내 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetDepartureInfo::ViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName DepartureInfoViewModelName = TEXT("DepartureInfo");

    /* 위젯이 전역 컬렉션에서 목록 메뉴 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetListMenu::ViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName ListMenuViewModelName = TEXT("ListMenu");

    /* 위젯이 전역 컬렉션에서 이동 화면 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetTravel::ViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName TravelViewModelName = TEXT("Travel");

    /* 위젯이 전역 컬렉션에서 리전 암 교체 화면 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetLegionArmExchange::ViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName LegionArmExchangeViewModelName = TEXT("LegionArmExchange");

    /* 위젯이 전역 컬렉션에서 확인 팝업 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetConfirmPopup::ViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName ConfirmPopupViewModelName = TEXT("ConfirmPopup");

    /* 위젯이 전역 컬렉션에서 ESC 메뉴 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetGameMenu::ViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName GameMenuViewModelName = TEXT("GameMenu");

    /* 위젯이 전역 컬렉션에서 설정 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetSetting::SettingViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName SettingViewModelName = TEXT("Setting");
    
    /* 위젯이 전역 컬렉션에서 인벤토리 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetInventory::ViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName InventoryViewModelName = TEXT("Inventory");

    /* 인벤토리 탭·섹션 구성 (탭 배열 순서 = 화면 순서) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Inventory")
    TObjectPtr<UROPInventoryUILayoutData> InventoryLayoutData;
    
    /* 위젯이 전역 컬렉션에서 퀵슬롯 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetQuickSlot::ViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Inventory")
    FName QuickSlotViewModelName = TEXT("QuickSlot");

    /* 위젯이 전역 컬렉션에서 무기 칸 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetActiveWeapon::ViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName ActiveWeaponViewModelName = TEXT("ActiveWeapon");
    
    /* 위젯이 전역 컬렉션에서 장비 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetEquipment의 이름과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName EquipmentViewModelName = TEXT("Equipment");
    
    /* 위젯이 전역 컬렉션에서 재화 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetProfileErgo::ViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName CurrencyViewModelName = TEXT("Currency");
    
    /* 위젯이 전역 컬렉션에서 강화 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetGrowth::GrowthViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Growth")
    FName GrowthViewModelName = TEXT("Growth");

    /* 강화 창에 보일 스탯 이름·아이콘, 미리보기 줄 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Growth")
    TObjectPtr<UROPGrowthUILayoutData> GrowthLayoutData;

    /* 위젯이 전역 컬렉션에서 캐릭터 정보 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetCharacterInfo::InfoViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|CharacterInfo")
    FName CharacterInfoViewModelName = TEXT("CharacterInfo");

    /* 캐릭터 정보 창에 보일 능력치 줄 (기본 능력의 이름은 GrowthLayoutData를 같이 쓴다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|CharacterInfo")
    TObjectPtr<UROPCharacterInfoUILayoutData> CharacterInfoLayoutData;
    
    /* 위젯이 전역 컬렉션에서 획득 알림 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetItemAcquiredPopup::ViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName ItemAcquiredViewModelName = TEXT("ItemAcquired");

    /* 위젯이 전역 컬렉션에서 보스 상태 뷰모델을 찾을 때 쓰는 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName BossStatusViewModelName = TEXT("BossStatus");

    /* 위젯이 전역 컬렉션에서 화면 암전 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetScreenFade::FadeViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName ScreenFadeViewModelName = TEXT("ScreenFade");

    /* 위젯이 전역 컬렉션에서 처치 알림 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetAlertKill::ViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName AlertKillViewModelName = TEXT("AlertKill");

    /* 메인 HUD 위젯이 전역 컬렉션에서 HUD 숨김 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetGameHUD::HUDVisibilityViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName HUDVisibilityViewModelName = TEXT("HUDVisibility");

    /* 자막 위젯이 전역 컬렉션에서 대사 자막 뷰모델을 찾을 때 쓰는 이름 (UROPWidgetMonologue::ViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FName MonologueViewModelName = TEXT("Monologue");

    /* 보스에게 준 피해 숫자가 떠 있는 시간 (초). 그 안에 또 주면 더한다 (원작 UIDT_Time Show_Damage = 3) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Boss", meta = (ClampMin = "0.1"))
    float BossDamageShowTime = 3.f;

    /* 보스를 잡은 뒤 처치 알림이 뜨기까지의 시간(초). 처치 알림 뷰모델에 넘긴다. 원작 영상(1초 간격)으로 잰 약 4초 : 보스가 쓰러지는 동작이 끝난 뒤에 뜬다.
       알림(5.25초)까지 여유 구간(UROPCoopRules::ClearCelebrateTime) 안에 들어가야 귀환 카운트다운과 겹치지 않는다 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Boss", meta = (ClampMin = "0.0", Units = "Seconds"))
    float KillAlertDelay = 4.f;

    /* 창 이름(ESC 메뉴 버튼의 WidgetName) → 창 위젯 클래스. 예 : Equipment → UIW_Equipment, Inventory → UIW_Inventory */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Window")
    TMap<FName, TSoftClassPtr<UROPWidgetWindow>> WindowClasses;

    /* 장비 창·리전 암 화면 뒤에 내 캐릭터를 보여 주는 방 레벨 (AROPCharacterRoom 하나와 벽, 조명이 들어 있다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Window")
    TSoftObjectPtr<UWorld> CharacterRoomLevel;

    /* 방을 둘 자리. 맵과 겹치지 않는 높은 곳 (낮은 곳은 높이 안개가 짙다) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Window")
    FVector CharacterRoomLocation = FVector(0.f, 0.f, 500000.f);

    /* 창을 올릴 뷰포트 Z 순서 (메인 HUD 위젯 = 0보다 위) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Window")
    int32 WindowZOrder = 10;

    /* 설정 창 "타이틀 화면"으로 나갈 맵 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Setting")
    TSoftObjectPtr<UWorld> TitleMap;

    /* 이번 플레이가 저장되지 않을 때 접속 직후 띄우는 안내 제목 / 문구 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Save")
    FText SaveDisabledPopupTitle;

    UPROPERTY(EditDefaultsOnly, Category = "UI|Save", meta = (MultiLine = "true"))
    FText SaveDisabledPopupMessage;

    /* "타이틀 화면" 확인 팝업 제목 / 문구 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Setting")
    FText ReturnToTitlePopupTitle;

    UPROPERTY(EditDefaultsOnly, Category = "UI|Setting", meta = (MultiLine = "true"))
    FText ReturnToTitlePopupMessage;

    /* "게임 종료" 확인 팝업 제목 / 문구 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Setting")
    FText QuitGamePopupTitle;

    UPROPERTY(EditDefaultsOnly, Category = "UI|Setting", meta = (MultiLine = "true"))
    FText QuitGamePopupMessage;

    /* 목록 메뉴 설명 문구에 씌우는 리치 텍스트 형식 ({0} = 설명, 스타일 이름은 UIDT_TextStyle 행). 설명이 비어 있으면 씌우지 않는다 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ListMenu")
    FText ListMenuDescriptionFormat = FText::FromString(TEXT("<Info_M>{0}</>"));

    /* 파티원 칸 수 (3인 협동 = 자기 제외 2칸). 뷰모델 이름 = 접두사 + 칸 번호 (PartyMember_0, PartyMember_1 …) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel", meta = (ClampMin = "0"))
    int32 MaxPartyMemberSlots = 2;

    UPROPERTY(EditDefaultsOnly, Category = "UI|ViewModel")
    FString PartyMemberViewModelNamePrefix = TEXT("PartyMember_");

    /**
     * 상호작용 종류(대상이 돌려주는 이벤트 태그)별 안내 문구.
     * {Name} 자리에 대상의 표시 이름(IROPInteractableInterface::GetInteractionDisplayName)이 들어간다. 예 : "{Name}와(과) 대화"
     * 문구는 String Table /Game/UI/StringTable/ST_Interaction 항목을 참조한다(FText 옆 깃발 → Referenced String Table).
     * 표에 없는 태그는 빈 문구로 표시하고 경고 로그를 남긴다.
     */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Interaction")
    TMap<FGameplayTag, FText> InteractionTexts;

    /* 상호작용 안내 문구에 씌우는 리치 텍스트 형식 ({0} = 위 표의 문구, 스타일 이름은 UIDT_TextStyle 행) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Interaction")
    FText InteractionTextFormat = FText::FromString(TEXT("<Info_M>{0}</>"));

    /**
     * 상호작용 키 아이콘 태그 형식 ({0} = 키 이름). 키를 못 찾으면 붙이지 않는다.
     * 키 = 입력 컴포넌트에서 Input.Ability.Interact에 지금 매핑된 키보드·마우스 키 (UROPInputComponent::FindMappedKey).
     * 원작 UIDT_TextImage 행 이름 = 언리얼 키 이름 (예 : E, LeftMouseButton)
     */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Interaction")
    FText InteractionKeyIconFormat = FText::FromString(TEXT("<img id=\"{0}\"/> "));

    /**
     * 셀프 소생 안내 문구 (기절 몽타주가 끝나 State.Downed.Settled가 붙어 있는 동안 상호작용 안내 대신 표시).
     * 키 아이콘은 Input.Ability.SelfRevive에 매핑된 키. String Table ST_Interaction 항목 Interact.SelfRevive를 참조한다
     */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Interaction")
    FText SelfReviveText;
};
