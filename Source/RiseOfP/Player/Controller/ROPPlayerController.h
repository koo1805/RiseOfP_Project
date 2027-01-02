// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/PlayerController.h>
#include "ROPPlayerController.generated.h"

class UROPInputComponent;
class UROPInputConfig;

/* 타겟잠금 카메라 : 좌우 각도 차이 하나에 대한 회전 속도 비율 (원작 FLRotationYawSectionData) */
USTRUCT()
struct FROPTargetLockYawSpeedSection
{
    GENERATED_BODY()

    FROPTargetLockYawSpeedSection() = default;
    FROPTargetLockYawSpeedSection(float InYaw, float InSpeed) : Yaw(InYaw), Speed(InSpeed) {}

    /* 대상 방향과 카메라 방향의 좌우 각도 차이 (도) */
    UPROPERTY(EditDefaultsOnly)
    float Yaw = 0.f;

    /* 회전 속도 비율 (0 ~ 1) */
    UPROPERTY(EditDefaultsOnly)
    float Speed = 0.f;
};
struct FInputActionValue;
struct FGameplayTag;

/* Ability Input 델리게이트 */
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnAbilityInputEvent, const FInputActionValue& InputActionValue, FGameplayTag InInputTag);

/* PlayerState 설정 이벤트 델리게이트 */
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnSetPlayerStateControllerSignature, APlayerState* PrevState, APlayerState* CurrentState);

/**
 * 
 */
UCLASS(Abstract)
class RISEOFP_API AROPPlayerController : public APlayerController
{
	GENERATED_BODY()

#pragma region [Member Functions]
public:
    AROPPlayerController();

private:
    virtual void SetupInputComponent() override;
    virtual void PreClientTravel(const FString& PendingURL, ETravelType TravelType, bool bIsSeamlessTravel) override;
    virtual void SeamlessTravelTo(class APlayerController* NewPC) override;
    virtual void SeamlessTravelFrom(class APlayerController* OldPC) override;
    virtual void PostSeamlessTravel() override;
    virtual void NotifyLoadedWorld(FName WorldPackageName, bool bFinalDest) override;
    virtual void UpdateRotation(float DeltaTime) override;
    virtual void InitPlayerState() override;
    virtual void CleanupPlayerState() override;
    virtual void OnRep_PlayerState() override;

    /* 클라이언트 : 서버가 내보냄. 이유를 남겨 두면 메인 메뉴가 보여 준다 */
    virtual void ClientWasKicked_Implementation(const FText& KickReason) override;
#pragma endregion

#pragma region [Travel Arrival]
    /*
     * 맵 이동으로 도착했을 때의 등장 순서
     *  1. 서버 : 게임모드가 캐릭터를 숨긴 채로 스폰한다 (PrepareTravelArrival)
     *  2. 클라이언트 : 숨겨진 캐릭터를 조종하게 되면 입력을 막고 로딩 화면 뒤에 검은 가림막을 깐다
     *  3. 클라이언트 : 로딩 화면이 닫히면 가림막을 걷고(붓 자국), ArrivalMotionDelay 뒤에 서버에 알린다
     *  4. 서버 : 도착 Ability를 발동한다 (나타나며 일어섬). 알림이 ArrivalTimeout 안에 오지 않아도 발동한다
     *  5. 클라이언트 : Ability가 시작되면 입력 막기를 Ability에 넘긴다 (FinishTravelArrival)
     */
public:
    /* 서버 : 이 캐릭터를 숨기고 도착 알림을 기다린다 (조종을 시작하기 전) */
    void PrepareTravelArrival(APawn* ArrivingPawn);

    /* 클라이언트 : 등장이 시작됐다 → 입력을 돌려준다 (이후의 이동·행동 막기는 Ability가 한다) */
    void FinishTravelArrival();

    /* 클라이언트 : 도착했지만 아직 등장하지 않았다 / 검은 가림막이 깔려 있다 */
    bool IsTravelArriving() const { return bTravelArriving; }
    bool IsTravelCovered() const { return bTravelCovered; }

private:
    virtual void AcknowledgePossession(APawn* P) override;

    void BeginTravelArrival();
    void HandleLoadingScreenHidden();
    void RequestArrivalMotion();
    void RefreshHUDTravelArrival() const;

    UFUNCTION(Server, Reliable)
    void ServerNotifyArrivalReady();

    /* 도착 Ability를 발동하지 못했다 → 연출 없이 입력을 돌려준다 */
    UFUNCTION(Client, Reliable)
    void ClientCancelTravelArrival();

    /* 서버 : 도착 Ability를 발동한다 (한 번만) */
    void StartArrivalMotion();

private:
    /* 가림막이 걷히기 시작한 뒤 등장까지의 시간(초). 원작 영상에서 로딩 화면이 닫힌 뒤 약 2.5초 */
    UPROPERTY(EditDefaultsOnly, Category = "ROP|Travel", meta = (ClampMin = "0.0"))
    float ArrivalMotionDelay = 2.f;

    /* 서버가 클라이언트의 도착 알림을 기다리는 최대 시간(초) */
    UPROPERTY(EditDefaultsOnly, Category = "ROP|Travel", meta = (ClampMin = "0.0"))
    float ArrivalTimeout = 15.f;

    FTimerHandle ArrivalTimerHandle;
    FDelegateHandle LoadingScreenHiddenHandle;

    /* 서버 */
    bool bAwaitingArrival = false;

    /* 클라이언트 */
    bool bTravelArriving = false;
    bool bTravelCovered = false;
#pragma endregion

#pragma region [Target Lock]
private:
    /* 조종 중인 폰의 타겟잠금 컴포넌트 (없으면 nullptr) */
    class UROPTargetLockComponent* GetTargetLockComponent() const;

    /* 타겟잠금 중이면 컨트롤 회전을 대상 쪽으로 보간한다. 적용했으면 true */
    bool UpdateTargetLockRotation(float DeltaTime);

    /* 좌우 각도 차이(0~180)에 해당하는 회전 속도 비율을 표에서 구한다 */
    float EvaluateTargetLockYawSpeedRatio(float YawDifference) const;

    /**
     * 이동 입력 기준 Yaw. 평소에는 컨트롤 회전(카메라), 타겟잠금 중에는 폰 → 대상 방향.
     * 잠금 중 카메라는 보간으로 대상을 늦게 따라가서, 카메라 기준으로 옆 입력을 넣으면
     * 대상 둘레를 돌 때 이동 방향이 뒤로 기울어(약 14°) 블렌드 스페이스에 뒤-대각선(BR/BL)이 섞이고 다리가 헛돌았다.
     */
    float GetMovementBasisYaw() const;
#pragma endregion

#pragma region [PlayerState]
public:
    /**
     * PlayerState가 바뀔 때마다 (이전, 현재)로 한 번 알린다. 현재가 nullptr이면 해제.
     * 서버·스탠드얼론 = InitPlayerState / CleanupPlayerState, 클라이언트 = OnRep_PlayerState에서 온다.
     * 이미 설정된 뒤에 구독한 쪽은 이 이벤트를 다시 받지 못하므로, 구독 직후 GetPlayerState()로 현재 값을 직접 처리할 것.
     */
    FOnSetPlayerStateControllerSignature OnSetPlayerStateDelegate;

private:
    /* 현재 PlayerState가 마지막으로 알린 것과 다르면 (이전, 현재)로 브로드캐스트한다 */
    void NotifyPlayerStateChanged();

    /* 마지막으로 알린 PlayerState (OnRep에서는 이전 값을 알 수 없어서 직접 기억) */
    TWeakObjectPtr<APlayerState> NotifiedPlayerState;
#pragma endregion

#pragma region [Damage Event]
protected:
    /* 서버 : 월드 피해 이벤트 구독 / 해제 */
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    /* 서버 : 월드 피해 이벤트 중 이 플레이어가 가해자인 것만 클라이언트로 보낸다 */
    void HandleDamageApplied(const struct FROPDamageEvent& DamageEvent);

    /* 이 플레이어가 준 피해 (때린 플레이어에게만 감). 대상 머리 위 체력바에 피해 숫자를 더한다 */
    UFUNCTION(Client, Reliable)
    void ClientNotifyDamageDealt(AActor* Target, float Damage);

    FDelegateHandle DamageAppliedHandle;
#pragma endregion

#pragma region [Input]
public:
    UROPInputComponent* GetInputComponent() const;

public:
    /* AbilityInput - Started 델리게이트 */
    FOnAbilityInputEvent OnAbilityInputEvent_Started;

    /* AbilityInput - Triggered 델리게이트 */
    FOnAbilityInputEvent OnAbilityInputEvent_Triggered;

    /* AbilityInput - Completed 델리게이트 */
    FOnAbilityInputEvent OnAbilityInputEvent_Completed;

    /* AbilityInput - Ongoing 델리게이트 */
    FOnAbilityInputEvent OnAbilityInputEvent_Ongoing;

    /* AbilityInput - Canceled 델리게이트 */
    FOnAbilityInputEvent OnAbilityInputEvent_Canceled;

private:
    void OnNativeActionInput_Started(const FInputActionValue& InputActionValue, FGameplayTag InInputTag);
    void OnNativeActionInput_Triggered(const FInputActionValue& InputActionValue, FGameplayTag InInputTag);
    void OnNativeActionInput_Completed(const FInputActionValue& InputActionValue, FGameplayTag InInputTag);
    void OnNativeActionInput_Ongoing(const FInputActionValue& InputActionValue, FGameplayTag InInputTag);
    void OnNativeActionInput_Canceled(const FInputActionValue& InputActionValue, FGameplayTag InInputTag);

    void OnAbilityInput_Started(const FInputActionValue& InputActionValue, FGameplayTag InInputTag);
    void OnAbilityInput_Triggered(const FInputActionValue& InputActionValue, FGameplayTag InInputTag);
    void OnAbilityInput_Completed(const FInputActionValue& InputActionValue, FGameplayTag InInputTag);
    void OnAbilityInput_Ongoing(const FInputActionValue& InputActionValue, FGameplayTag InInputTag);
    void OnAbilityInput_Canceled(const FInputActionValue& InputActionValue, FGameplayTag InInputTag);

private:
    /* BaseInput - Move 콜백 */
    void OnInput_MoveHeld(const FInputActionValue& InputActionValue);

    /* BaseInput - Look 콜백 */
    void OnInput_LookHeld(const FInputActionValue& InputActionValue);
#pragma endregion

#pragma region [Test Commands]
    /*
     * 체력·기절·사망·소생 시험용 콘솔 명령 (개발 빌드 전용, Shipping에서는 아무것도 하지 않는다).
     * 클라이언트에서 입력하면 같은 명령을 ServerExec로 서버의 이 컨트롤러에 넘겨 서버에서 실행한다.
     * (직접 "ServerExec ROPDamageSelf 30"으로 입력해도 같다)
     */
public:
    /* 내 캐릭터에게 피해 */
    UFUNCTION(Exec)
    void ROPDamageSelf(float Amount = 30.f);

    /* 타겟잠금 대상, 없으면 가장 가까운 살아 있는 몬스터(TestDamageTargetRange 안)에게 피해 */
    UFUNCTION(Exec)
    void ROPDamageTarget(float Amount = 30.f);

    /* 내 캐릭터의 체력을 0으로 만든다 (최대 체력만큼 피해) */
    UFUNCTION(Exec)
    void ROPKillSelf();

    /* 내 캐릭터에게 소생 이벤트(Event.Character.Revive)를 보낸다 (기절 중일 때만 소생됨) */
    UFUNCTION(Exec)
    void ROPReviveSelf();

    /* 내 캐릭터를 낙사 처리한다 (맵 밖으로 떨어진 것과 같은 처리 : 마지막 안전 지점으로 되돌리고 기절) */
    UFUNCTION(Exec)
    void ROPFellOutSelf();

    /* 내 페이블에 점수를 더한다 (음수면 뺀다, 0 / 생략이면 한 칸). 0 ~ 최대로 잘린다 */
    UFUNCTION(Exec)
    void ROPAddFable(float Amount = 0.f);

    /* 든 무기의 내구도를 바꾼다. 단위는 최대치 대비 % (음수면 깎는다, 0 / 생략이면 가득 채운다) */
    UFUNCTION(Exec)
    void ROPAddDurability(float Percent = 0.f);

    /* 내 리전암 게이지에 더한다 (음수면 뺀다, 0 / 생략이면 가득 채운다). 0 ~ 최대로 잘린다 */
    UFUNCTION(Exec)
    void ROPAddLegionGauge(float Amount = 0.f);

    /* 내 무기를 넣거나 꺼낸다 (동작 없이 상태만 바꾼다) */
    UFUNCTION(Exec)
    void ROPToggleWeaponSheath();

    /* 아이템을 장착한다. 인벤토리에 없으면 하나 넣고, 그 아이템이 들어갈 수 있는 첫 번째 슬롯에 낀다 (있던 것은 해제).
       교체 화면이 아직 없는 장비(리전암)를 시험할 때 쓴다. 예 : ROPEquipItem DA_LegionArm_PuppetString */
    UFUNCTION(Exec)
    void ROPEquipItem(const FString& ItemAssetName);
    
    /* 아이템을 인벤토리에 넣는다 (장착하지 않는다). 이름이 정확히 맞으면 그 아이템 하나,
       아니면 그 글자로 시작하는 아이템을 모두 넣는다 ("DA_"는 빼도 된다).
       예 : ROPAddItem DA_Costume_Body_01 / ROPAddItem Costume_Head / ROPAddItem Costume (의상 전부) */
    UFUNCTION(Exec)
    void ROPAddItem(const FString& ItemAssetName);
    
    /* 내 에르고를 더한다 (음수면 뺀다). 예 : ROPAddErgo 5000 */
    UFUNCTION(Exec)
    void ROPAddErgo(int32 Amount);

    /*
     * 강화 요청을 UI와 같은 경로(서버 RPC)로 보낸다. 예 : ROPGrowthUpgrade Vitality 3
     * StatName = Vitality / Vigor / Capacity / Motivity / Technique / Advance, All이면 여섯 스탯을 한 번에.
     * Count를 빼면 1. Repeat는 같은 요청을 연달아 보내는 횟수 (중복 요청 시험용, 빼면 1)
     */
    UFUNCTION(Exec)
    void ROPGrowthUpgrade(const FString& StatName, int32 Count = 1, int32 Repeat = 1);

    /* 이 화면(클라이언트)이 알고 있는 레벨, 스탯, 다음 비용, 에르고, 능력치를 출력한다 */
    UFUNCTION(Exec)
    void ROPGrowthInfo();

    /*
     * FX 시험 : 내 캐릭터 앞에 나이아가라 시스템을 일정 간격으로 반복해서 띄운다 (내 화면에만, 서버로 넘기지 않는다).
     * 게임에 아직 연결되지 않은 FX를 화면으로 볼 때 쓴다. FX의 +X가 나를 향하게 놓는다 (맞은 표면에서 튀어나오는 방향).
     * 이름 = 에셋 이름(TestFxSearchFolders에서 찾음) 또는 /Game 경로. 이름 없이 입력하면 멈춘다. 간격을 빼면 1.5초.
     * 예 : ROPTestFx NS_Hit_Base_Metal_01_RSW 1.5
     */
    UFUNCTION(Exec)
    void ROPTestFx(const FString& SystemName, float Interval = 1.5f);
    
    /* 위젯 창을 연다 (BP_HUD의 WindowClasses에 등록한 이름). 예 : ROPOpenWindow LevelUp (강화 창) */
    UFUNCTION(Exec)
    void ROPOpenWindow(const FString& WindowName);

private:
    /* 클라이언트면 명령을 서버로 넘기고 true를 반환한다 */
    bool ForwardTestCommandToServer(const FString& Command);

    /* 서버 : 대상에게 테스트 피해 GE를 적용한다 (가해자 = 이 컨트롤러의 PlayerState ASC) */
    void ApplyTestDamage(AActor* Target, float Amount);

    /* 서버 : ROPDamageTarget의 대상 (타겟잠금 대상 → 가장 가까운 살아 있는 몬스터) */
    AActor* FindTestDamageTarget() const;

    /* ROPDamageTarget에서 잠금 대상이 없을 때 몬스터를 찾는 거리 (cm) */
    UPROPERTY(EditDefaultsOnly, Category = "ROP|Test")
    float TestDamageTargetRange = 2000.f;

    /* 테스트 피해 GE (Instant, IncomingDamage += SetByCaller Data.Damage). BP_PlayerController에서 지정 */
    UPROPERTY(EditDefaultsOnly, Category = "ROP|Test")
    TSubclassOf<class UGameplayEffect> TestDamageEffectClass;

    /* ROPTestFx : 시험 FX를 한 번 띄운다 (타이머가 반복 호출) */
    void SpawnTestFx();

    /* ROPTestFx에 에셋 이름만 넣었을 때 찾아볼 폴더 */
    UPROPERTY(EditDefaultsOnly, Category = "ROP|Test")
    TArray<FString> TestFxSearchFolders = { TEXT("/Game/ArtAsset/FX/05_Common/Hit"), TEXT("/Game/ArtAsset/FX/03_Monster/0_Com"), TEXT("/Game/ArtAsset/FX/01_PC") };

    /* ROPTestFx : 캐릭터 앞 거리 (cm) */
    UPROPERTY(EditDefaultsOnly, Category = "ROP|Test")
    float TestFxDistance = 150.f;

    /* ROPTestFx : 지금 반복해서 띄우는 시스템 */
    UPROPERTY(Transient)
    TObjectPtr<class UNiagaraSystem> TestFxSystem;

    FTimerHandle TestFxTimerHandle;
#pragma endregion

#pragma region [Variables]
protected:
    /* 캐싱된 PlayerInputComponent 약포인터 */
    TWeakObjectPtr<UROPInputComponent> CachedPlayerInputComponent;

    /* BaseInputConfig을 통해 바인딩된 입력 핸들 정보 */
    TArray<uint32> BindingBaseInputHandles;

protected:
    /* 마우스 입력 Yaw Scale */
    UPROPERTY(EditDefaultsOnly, Category = "ROP|Input")
    float MouseInputYawScale = 5.0f;

    /* 마우스 입력 Pitch Scale */
    UPROPERTY(EditDefaultsOnly, Category = "ROP|Input")
    float MouseInputPitchScale = 5.0f;

    /* 타겟잠금 : 카메라가 바라보는 기준점 높이 (폰 위치 기준, 카메라 붐 높이와 맞춤) */
    UPROPERTY(EditDefaultsOnly, Category = "ROP|TargetLock")
    float TargetLockViewHeight = 75.f;

    /* 타겟잠금 : 대상보다 조금 내려다보게 하는 각도 (클수록 더 내려다봄) */
    UPROPERTY(EditDefaultsOnly, Category = "ROP|TargetLock")
    float TargetLockPitchOffset = 10.f;

    /* 타겟잠금 : 카메라 Pitch 범위. 원작 몬스터 BP에서 가장 흔한 값(LockOnPitchMin -30, LockOnPitchMax 15) */
    UPROPERTY(EditDefaultsOnly, Category = "ROP|TargetLock")
    float TargetLockPitchMin = -30.f;

    UPROPERTY(EditDefaultsOnly, Category = "ROP|TargetLock")
    float TargetLockPitchMax = 15.f;

    /* 타겟잠금 : 카메라 Pitch가 대상을 따라가는 보간 속도 */
    UPROPERTY(EditDefaultsOnly, Category = "ROP|TargetLock")
    float TargetLockRotationInterpSpeed = 8.f;

    /* 타겟잠금 : 대상 방향과 카메라 방향의 좌우 각도 차이별 회전 속도 비율 (각도 오름차순, 사이는 직선으로 섞음).
       원작 LockOnSystemDataBP 의 RotationYawSectionDatas 값 그대로.
       차이가 작으면 거의 따라가지 않고, 60도 이상(대상을 뚫고 지나간 경우 등)이면 최대 속도로 돈다 */
    UPROPERTY(EditDefaultsOnly, Category = "ROP|TargetLock")
    TArray<FROPTargetLockYawSpeedSection> TargetLockYawSpeedSections =
    {
        FROPTargetLockYawSpeedSection(0.f, 0.f),
        FROPTargetLockYawSpeedSection(10.f, 0.05f),
        FROPTargetLockYawSpeedSection(15.f, 0.25f),
        FROPTargetLockYawSpeedSection(30.f, 0.75f),
        FROPTargetLockYawSpeedSection(60.f, 1.f),
    };

    /* 타겟잠금 : 속도 비율 1일 때의 Yaw 보간 속도. 원작 값은 데이터에 없어 원작 영상에 맞춘 추정값 */
    UPROPERTY(EditDefaultsOnly, Category = "ROP|TargetLock")
    float TargetLockMaxYawInterpSpeed = 40.f;

    /* Base Input 설정 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ROP|Input", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UROPInputConfig> BaseInputConfig;
#pragma endregion
};
