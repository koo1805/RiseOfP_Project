// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/CharacterMovementComponent.h>
#include <Character/Defines/ROPCharacterEnums.h>

#pragma region[FSavedMove_AGPCharacter]

/* 커스텀 SavedMove 구조체 */
class FROPSavedMove_Character : public FSavedMove_Character
{
public:
    typedef FSavedMove_Character Super;

public:
    /* 이동 입력 상태 */
    EROPMovementInputFlags MovementInputFlags = EROPMovementInputFlags::None;

    /* 이 이동을 시작할 때 남아 있던 밀림 : 속도(월드, cm/s)와 시간(초). 재실행 때 같은 만큼 다시 민다 */
    FVector KnockbackVelocity = FVector::ZeroVector;
    float KnockbackTimeRemaining = 0.f;

public:
    virtual void Clear() override;
    virtual void SetMoveFor(ACharacter* InCharacter, float InDeltaTime, FVector const& NewAccel, class FNetworkPredictionData_Client_Character& ClientData) override;
    virtual void PrepMoveFor(ACharacter* InCharacter) override;

    /* 재실행 뒤 기록 갱신. 재실행에서 다시 계산된 방향 대신 이 이동을 처음 했을 때의 끝 방향으로 되돌린다 (cpp 설명 참고) */
    virtual void PostUpdate(ACharacter* InCharacter, EPostUpdateMode PostUpdateMode) override;

    virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
    virtual bool IsImportantMove(const FSavedMovePtr& LastAckedMove) const override;
};

#pragma endregion

#pragma region[FROPNetworkPredictionData_Client_Character]

class FROPNetworkPredictionData_Client_Character : public FNetworkPredictionData_Client_Character
{
public:
    FROPNetworkPredictionData_Client_Character(const UCharacterMovementComponent& ClientMovement);

public:
    virtual FSavedMovePtr AllocateNewMove() override;
};

#pragma endregion

#pragma region[FROPCharacterNetworkMoveData]

struct FROPCharacterNetworkMoveData : public FCharacterNetworkMoveData
{
public:
    /* 이동 입력 Flag */
    EROPMovementInputFlags MovementInputFlags = EROPMovementInputFlags::None;

    /**
     * 이 이동을 시작할 때 클라이언트 캐릭터의 방향 (Yaw, 도).
     * 서버는 이동을 계산하기 전에 캐릭터 방향을 이 값으로 맞춘다 → 루트 모션이 클라이언트와 같은 방향으로 나간다.
     * (위치는 계속 서버가 계산하고 검증한다. UROPCharacterMovementComponent::OnMoveAutonomous_FacingUpdate 참고)
     */
    float StartYaw = 0.f;

public:
    FROPCharacterNetworkMoveData();

public:
    virtual void ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove, ENetworkMoveType MoveType) override;
    virtual bool Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap, ENetworkMoveType MoveType) override;
};

#pragma endregion

#pragma region[FROPCharacterNetworkMoveDataContainer]

struct FROPCharacterNetworkMoveDataContainer : public FCharacterNetworkMoveDataContainer
{
private:
    FROPCharacterNetworkMoveData CustomMoveDataBuffer[3];

public:
    FROPCharacterNetworkMoveDataContainer();
};

#pragma endregion