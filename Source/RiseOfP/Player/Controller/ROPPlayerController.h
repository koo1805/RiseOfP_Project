// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/PlayerController.h>
#include "ROPPlayerController.generated.h"

class UROPInputComponent;
class UROPInputConfig;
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
#pragma endregion

#pragma region [Target Lock]
private:
    /* 조종 중인 폰의 타겟잠금 컴포넌트 (없으면 nullptr) */
    class UROPTargetLockComponent* GetTargetLockComponent() const;

    /* 타겟잠금 중이면 컨트롤 회전을 대상 쪽으로 보간한다. 적용했으면 true */
    bool UpdateTargetLockRotation(float DeltaTime);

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

    /* 타겟잠금 : 카메라가 대상을 따라가는 보간 속도 */
    UPROPERTY(EditDefaultsOnly, Category = "ROP|TargetLock")
    float TargetLockRotationInterpSpeed = 8.f;

    /* Base Input 설정 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ROP|Input", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UROPInputConfig> BaseInputConfig;
#pragma endregion
};
