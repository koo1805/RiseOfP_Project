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

public:
    virtual void Clear() override;
    virtual void SetMoveFor(ACharacter* InCharacter, float InDeltaTime, FVector const& NewAccel, class FNetworkPredictionData_Client_Character& ClientData) override;
    virtual void PrepMoveFor(ACharacter* InCharacter) override;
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