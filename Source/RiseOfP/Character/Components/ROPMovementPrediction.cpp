// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPMovementPrediction.h"
#include <GameFramework/Character.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <GlobalDefines/ROPLogDefines.h>

#pragma region[FSavedMove_AGPCharacter]

void FROPSavedMove_Character::Clear()
{
    Super::Clear();

    MovementInputFlags = EROPMovementInputFlags::None;
}

bool FROPSavedMove_Character::CanCombineWith(const FSavedMovePtr& NewMove, 
                                            ACharacter* InCharacter, 
                                            float MaxDelta) const
{
    const FROPSavedMove_Character* NewCustomMove = static_cast<const FROPSavedMove_Character*>(NewMove.Get());
    if (!NewCustomMove)
    {
        return false;
    }

    /* 두 이동 정보간 이동 입력이 다르면 합칠 수 없음 */
    if (MovementInputFlags != NewCustomMove->MovementInputFlags)
    {
        return false;
    }

    return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void FROPSavedMove_Character::SetMoveFor(ACharacter* InCharacter, 
                                        float InDeltaTime, 
                                        FVector const& NewAccel, 
                                        class FNetworkPredictionData_Client_Character& ClientData)
{
    Super::SetMoveFor(InCharacter, InDeltaTime, NewAccel, ClientData);

    UROPCharacterMovementComponent* CMC = InCharacter ? 
                                        InCharacter->GetCharacterMovement<UROPCharacterMovementComponent>() :
                                        nullptr;
    if (nullptr == CMC)
    {
        return;
    }

    MovementInputFlags = CMC->GetMovementInputFlags();
}

void FROPSavedMove_Character::PrepMoveFor(ACharacter* InCharacter)
{
    Super::PrepMoveFor(InCharacter);

    UROPCharacterMovementComponent* CMC = InCharacter ? InCharacter->GetCharacterMovement<UROPCharacterMovementComponent>() : nullptr;
    if (CMC)
    {
        CMC->MovementInputFlags = MovementInputFlags;
    }
}

bool FROPSavedMove_Character::IsImportantMove(const FSavedMovePtr& LastAckedMove) const
{
    const FROPSavedMove_Character* ROPLastAckedMove = static_cast<const FROPSavedMove_Character*>(LastAckedMove.Get());
    checkf(ROPLastAckedMove, TEXT("[%s], Invalid ROPLastAckedMove"), LOG_CALLINFO);

    if (MovementInputFlags != ROPLastAckedMove->MovementInputFlags)
    {
        return true;
    }

    return Super::IsImportantMove(LastAckedMove);
}

#pragma endregion

#pragma region[FNetworkPredictionData_Client_AGPCharacter]

FROPNetworkPredictionData_Client_Character::FROPNetworkPredictionData_Client_Character(const UCharacterMovementComponent& ClientMovement)
    :FNetworkPredictionData_Client_Character(ClientMovement)
{
}

FSavedMovePtr FROPNetworkPredictionData_Client_Character::AllocateNewMove()
{
    return FSavedMovePtr(new FROPSavedMove_Character());
}

#pragma endregion


#pragma region[FROPCharacterNetworkMoveData]

FROPCharacterNetworkMoveData::FROPCharacterNetworkMoveData()
{
}

void FROPCharacterNetworkMoveData::ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove, ENetworkMoveType MoveType)
{
    FCharacterNetworkMoveData::ClientFillNetworkMoveData(ClientMove, MoveType);

    const FROPSavedMove_Character& SavedClientMove = static_cast<const FROPSavedMove_Character&>(ClientMove);
    
    /* 이동 입력 플래그들 설정 */
    MovementInputFlags = SavedClientMove.MovementInputFlags;
}

bool FROPCharacterNetworkMoveData::Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap, ENetworkMoveType MoveType)
{
    if (!FCharacterNetworkMoveData::Serialize(CharacterMovement, Ar, PackageMap, MoveType))
    {
        return false;
    }

    const bool bIsSaving = Ar.IsSaving();

    SerializeOptionalValue<EROPMovementInputFlags>(bIsSaving, Ar, MovementInputFlags, EROPMovementInputFlags::None);
              
    return !Ar.IsError();
}

#pragma endregion

#pragma region[FROPCharacterNetworkMoveDataContainer]

FROPCharacterNetworkMoveDataContainer::FROPCharacterNetworkMoveDataContainer()
{
    NewMoveData = &CustomMoveDataBuffer[0];
    PendingMoveData = &CustomMoveDataBuffer[1];
    OldMoveData = &CustomMoveDataBuffer[2];
}

#pragma endregion
