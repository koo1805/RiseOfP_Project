// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Character/ROPCharacterBase.h>
#include <GenericTeamAgentInterface.h>
#include <GameplayTagContainer.h>
#include <Character/Interface/ROPInteractableInterface.h>
#include <Components/SkinnedMeshComponent.h>
#include <Engine/TimerHandle.h>
#include "ROPPlayerCharacter.generated.h"

class UROPCostumeComponent;
/* 전방 선언 */
class UROPSpringArmComponent;
class UCameraComponent;
class UAbilitySystemComponent;
class UROPTargetLockComponent;
class UROPInteractorComponent;
class UROPInteractableComponent;
class UROPHurtboxComponent;
class UROPPendingHitComponent;
class UROPHeadTagComponent;

/**
 * 캐릭터 - 플레이어 베이스 클래스
 */
UCLASS(Abstract)
class RISEOFP_API AROPPlayerCharacter : public AROPCharacterBase, 
                                        public IGenericTeamAgentInterface, 
                                        public IROPInteractableInterface
{
	GENERATED_BODY()

public:
    AROPPlayerCharacter(const FObjectInitializer& ObjectInitializer);

#pragma region[Interfaces]
private:
    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

public:
    /* IGenericTeamAgentInterface : 플레이어 팀 (기본 구현은 값을 저장하지 않아 팀이 없었다) */
    virtual void SetGenericTeamId(const FGenericTeamId& InTeamID) override { GenericTeamId = InTeamID; }
    virtual FGenericTeamId GetGenericTeamId() const override { return GenericTeamId; }

    /**
     * IROPInteractableInterface : 기절해 있으면 다른 플레이어에게 소생(Event.Interact.Revive).
     * 조건 = 나는 State.Downed이고 State.Dead가 아님, 상대는 나 자신이 아니고 기절·사망 상태가 아님.
     */
    virtual FGameplayTag GetInteractionEventTag(const AActor* Interactor) const override;
#pragma endregion

#pragma region[Parent Functions Override]
protected:
    /* 컴포넌트 델리게이트 연결 (상호작용 대상 변경) */
    virtual void PostInitializeComponents() override;

public:
    /**
     * 낙사 : 맵 밖으로 떨어졌을 때 (월드 세팅의 KillZ 아래, 또는 KillZVolume에 들어감. 엔진이 서버와 클라이언트에서 각각 부른다).
     * 엔진 기본 동작은 액터 파괴다. 플레이어는 파괴하지 않고, 서버가 마지막 안전 지점(이동 컴포넌트 기록)으로 되돌린 뒤
     * Event.Character.Movement.FellOut을 보낸다 -> 낙하 피해 Ability가 기절시킨다 (되돌린 자리에서 동료가 일으킬 수 있다).
     * 클라이언트에서는 아무것도 하지 않는다 (서버의 위치 보정으로 따라간다).
     */
    virtual void FellOutOfWorld(const class UDamageType& DmgType) override;

    /**
     * 숨어 있는 동안에만 몸의 뼈 자세도 갱신한다 (맵 도착 연출. 클라이언트).
     * 평소 설정은 그려지지 않으면 뼈가 멈춰 있어서, 다시 보이는 첫 프레임에 숨기 전 자세(선 자세)가 그려진다.
     * 몬스터 등 다른 캐릭터에는 적용하지 않는다.
     */
    virtual void SetActorHiddenInGame(bool bNewHidden) override;

private:
    /* Pawn과 연동되는 PlayerState가 변경될때 호출, 여기서 AbilitySystem 초기화 */
    virtual void OnPlayerStateChanged(APlayerState* NewPlayerState, APlayerState* OldPlayerState) override;
#pragma endregion

#pragma region[Member Functions]
protected:
    UFUNCTION(BlueprintNativeEvent)
    void OnSetPlayerState();

    UFUNCTION(BlueprintNativeEvent)
    void OnResetPlayerState();

public:
    /* 타겟잠금 컴포넌트 반환 */
    UFUNCTION(BlueprintPure, Category = "Character|Component|TargetLock")
    UROPTargetLockComponent* GetTargetLockComponent() const { return TargetLockComponent; }

    /* 카메라 스프링 암 반환 */
    UFUNCTION(BlueprintPure, Category = "Character|Component|Camera")
    UROPSpringArmComponent* GetSpringArmComponent() const { return CameraBoom; }

    /* 상호작용자 캡슐 반환 (다른 대상을 찾는 쪽) */
    UFUNCTION(BlueprintPure, Category = "Character|Component|Interaction")
    UROPInteractorComponent* GetInteractorComponent() const { return InteractorComponent; }

    /* 상호작용 대상 트리거 반환 (기절했을 때 다른 플레이어가 찾는 쪽) */
    UFUNCTION(BlueprintPure, Category = "Character|Component|Interaction")
    UROPInteractableComponent* GetInteractableComponent() const { return InteractableComponent; }

    // Hurtbox 반환
    UFUNCTION(BlueprintPure, Category = "Character|Component|Hurtbox")
    UROPHurtboxComponent* GetHurtboxComponent() const { return HurtboxComponent; }

    // 방어 유예(피해 보류) 반환 (서버)
    UFUNCTION(BlueprintPure, Category = "Character|Component|Hurtbox")
    UROPPendingHitComponent* GetPendingHitComponent() const { return PendingHitComponent; }

private:
    /* State.Downed / State.Dead 태그 변화 : 대상 트리거 켜고 끄기 + 내 상호작용 대상 다시 고르기 */
    void BindInteractionStateTags(UAbilitySystemComponent* ASC);
    void UnbindInteractionStateTags();
    void HandleInteractionStateTagChanged(const FGameplayTag Tag, int32 NewCount);
    void UpdateInteractionState();

    /* 상호작용 대상이 바뀌었을 때 (시험용 로그, ROP.Debug.Interaction) */
    UFUNCTION()
    void HandleInteractionTargetChanged(AActor* OldTarget, AActor* NewTarget);
#pragma endregion

private:
    /* 숨는 동안 바꿔 둔 몸 메시의 갱신 설정을 원래대로 되돌린다 */
    void RestoreBodyAnimTickOption();

    /* 바꾸기 전 설정. 값이 있으면 지금 바꿔 둔 상태 */
    TOptional<EVisibilityBasedAnimTickOption> SavedBodyAnimTickOption;
    FTimerHandle RestoreBodyAnimTickTimerHandle;

private:
    TWeakObjectPtr<UAbilitySystemComponent> CachedAbilitySystemComponent;

    FDelegateHandle DownedTagChangedHandle;
    FDelegateHandle DeadTagChangedHandle;
    FDelegateHandle DownedSettledTagChangedHandle;
    FDelegateHandle BeingRevivedTagChangedHandle;

    /* 팀 (생성자에서 TeamId::Player) */
    FGenericTeamId GenericTeamId = FGenericTeamId::NoTeam;
	
private:
    /* 카메라 컴포넌트 조작 SpringArm*/
    UPROPERTY(VisibleAnywhere, Category = Camera)
    TObjectPtr<UROPSpringArmComponent> CameraBoom;

    /* 캐릭터에 붙은 카메라 컴포넌트 */
    UPROPERTY(VisibleAnywhere, Category = Camera)
    TObjectPtr<UCameraComponent> FollowCamera;

    /* 타겟잠금 컴포넌트 */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UROPTargetLockComponent> TargetLockComponent;

    /* 상호작용자 캡슐 (조작 중인 머신에서만 감지) */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UROPInteractorComponent> InteractorComponent;

    /* 상호작용 대상 트리거 (기절해 있을 때만 켜짐) */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UROPInteractableComponent> InteractableComponent;

    // Hurtbox
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UROPHurtboxComponent> HurtboxComponent;

    // 방어 유예(피해 보류)
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UROPPendingHitComponent> PendingHitComponent;

    /* 머리 위 이름표 (이름 + 체력바). 다른 플레이어 화면에만 보인다. 위젯은 캐릭터 BP에서 지정 */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UROPHeadTagComponent> NameplateComponent;

    /* 장착한 의상(옷, 모자, 안경)을 메시에 적용 */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UROPCostumeComponent> CostumeComponent;
};
