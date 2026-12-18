// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Character/ROPCharacterBase.h>
#include <GenericTeamAgentInterface.h>
#include <GameplayTagContainer.h>
#include <Character/Interface/ROPInteractableInterface.h>
#include "ROPPlayerCharacter.generated.h"

/* 전방 선언 */
class USpringArmComponent;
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
    TObjectPtr<USpringArmComponent> CameraBoom;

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
};
