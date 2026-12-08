// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Character/ROPCharacterBase.h>
#include <GenericTeamAgentInterface.h>
#include "ROPPlayerCharacter.generated.h"

/* 전방 선언 */
class USpringArmComponent;
class UCameraComponent;
class UAbilitySystemComponent;
class UROPTargetLockComponent;

/**
 * 캐릭터 - 플레이어 베이스 클래스
 */
UCLASS(Abstract)
class RISEOFP_API AROPPlayerCharacter : public AROPCharacterBase, public IGenericTeamAgentInterface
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
#pragma endregion

#pragma region[Parent Functions Override]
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
#pragma endregion

private:
    TWeakObjectPtr<UAbilitySystemComponent> CachedAbilitySystemComponent;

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
};
