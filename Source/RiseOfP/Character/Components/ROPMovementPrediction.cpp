// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPMovementPrediction.h"
#include <GameFramework/Character.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <GlobalDefines/ROPLogDefines.h>

/* 1 = 서버 보정 후 재실행에서 캐릭터 방향을 다시 계산하지 않고 저장된 이동의 방향을 쓴다 (FROPSavedMove_Character::PostUpdate). 0 = 엔진 기본 */
static TAutoConsoleVariable<int32> CVarROPNetReplayKeepRotation(
    TEXT("ROP.Net.ReplayKeepRotation"), 1,
    TEXT("1 = client replays after a server correction keep each saved move's original facing instead of re-simulating rotation"));

#pragma region[FSavedMove_AGPCharacter]

void FROPSavedMove_Character::Clear()
{
    Super::Clear();

    MovementInputFlags = EROPMovementInputFlags::None;
    KnockbackVelocity = FVector::ZeroVector;
    KnockbackTimeRemaining = 0.f;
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

    /* 밀리는 중의 이동은 합치지 않는다 (합치면 앞 이동을 다시 계산해 두 번 민다) */
    if (KnockbackTimeRemaining > 0.f || NewCustomMove->KnockbackTimeRemaining > 0.f)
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
    KnockbackVelocity = CMC->HitReactKnockbackVelocity;
    KnockbackTimeRemaining = CMC->HitReactKnockbackTimeRemaining;
}

void FROPSavedMove_Character::PrepMoveFor(ACharacter* InCharacter)
{
    Super::PrepMoveFor(InCharacter);

    UROPCharacterMovementComponent* CMC = InCharacter ? InCharacter->GetCharacterMovement<UROPCharacterMovementComponent>() : nullptr;
    if (CMC)
    {
        CMC->MovementInputFlags = MovementInputFlags;
        CMC->HitReactKnockbackVelocity = KnockbackVelocity;
        CMC->HitReactKnockbackTimeRemaining = KnockbackTimeRemaining;
    }

    /* 재실행 : 줄에 끌려 날아가기(UROPAbilityTask_WireFly)가 끝난 다음 이동이면 남은 힘과 속도를 지운다.
       엔진의 PrepMoveFor는 이 이동에 Root Motion Source가 없으면 CurrentRootMotion을 건드리지 않는다.
       그래서 바로 앞 이동의 날아가는 힘이 그대로 남아, 재실행하는 동안 몇 m를 더 날아간다 (2026-12-28 지연 로그 : 7 m).
       CurrentRootMotion은 재실행이 끝나면 엔진이 원래 값으로 되돌린다 */
    if (CMC && InCharacter->bClientUpdating && !SavedRootMotion.HasActiveRootMotionSources())
    {
        const FNetworkPredictionData_Client_Character* ClientData = CMC->GetPredictionData_Client_Character();
        const int32 MoveIndex = ClientData->SavedMoves.IndexOfByPredicate([this](const FSavedMovePtr& Move) { return Move.Get() == this; });
        const FSavedMovePtr& PreviousMove = ClientData->SavedMoves.IsValidIndex(MoveIndex - 1) ? ClientData->SavedMoves[MoveIndex - 1] : ClientData->LastAckedMove;
        const FROPSavedMove_Character* PreviousROPMove = static_cast<const FROPSavedMove_Character*>(PreviousMove.Get());

        /* 표시(WireFly)는 날아가기가 끝난 뒤 이동 한둘까지 남으므로 이 이동의 것도 본다 */
        const EROPMovementInputFlags PreviousFlags = PreviousROPMove ? PreviousROPMove->MovementInputFlags : EROPMovementInputFlags::None;
        if (EnumHasAnyFlags(MovementInputFlags | PreviousFlags, EROPMovementInputFlags::WireFly))
        {
            CMC->CurrentRootMotion.Clear();
            CMC->Velocity = FVector::ZeroVector;
        }
    }

    /* 재실행 : 이 이동을 처음 했을 때의 시작 방향에서 다시 계산한다. (아래 PostUpdate 설명 참고) */
    if (InCharacter && InCharacter->bClientUpdating && CVarROPNetReplayKeepRotation.GetValueOnGameThread() != 0)
    {
        if (USceneComponent* Root = InCharacter->GetRootComponent())
        {
            Root->SetWorldRotation(StartRotation, false, nullptr, ETeleportType::TeleportPhysics);
        }
    }
}

void FROPSavedMove_Character::PostUpdate(ACharacter* InCharacter, EPostUpdateMode PostUpdateMode)
{
    /**
     * 서버 보정 후 재실행에서는 캐릭터 방향을 다시 계산하지 않고, 이동마다 처음 했을 때의 방향(시작 / 끝)을 그대로 쓴다.
     *
     * 엔진의 재실행은 "지금 방향"에서 출발해 저장된 이동을 다시 돌리며 회전도 다시 적용한다.
     * 공격 몽타주의 회전 구간(모션 워핑, 최대 1000도/초)이 켜진 상태에서 재실행하면, 회전 구간 밖의 이동들에도
     * 워핑 회전이 걸려 한 번에 끝까지 돌아 버리고, 그 방향으로 루트 모션 이동이 다시 계산되어 위치가 1m 넘게 틀어진다.
     * (2026-12-08 지연 200ms 로그 : 재실행 한 번에 yaw 13.6 → 89.7, 위치 130cm 차이)
     *
     * 캐릭터 방향은 조작 중인 클라이언트가 정하고 서버가 그 값을 따른다 (UROPCharacterMovementComponent::OnMoveAutonomous_FacingUpdate).
     * 따라서 재실행으로 다시 구할 것은 위치뿐이다.
     *  - PrepMoveFor : 이동 직전에 방향을 그 이동의 시작 방향으로
     *  - PostUpdate  : 이동 직후에 방향을 그 이동의 원래 끝 방향으로 (엔진이 덮어쓰는 기록도 원래 값으로 유지)
     * 콘솔 변수 ROP.Net.ReplayKeepRotation 0 으로 끌 수 있다 (비교 시험용).
     */
    const bool bKeepRotation = (PostUpdateMode == PostUpdate_Replay) && InCharacter && CVarROPNetReplayKeepRotation.GetValueOnGameThread() != 0;
    const FRotator OriginalEndRotation = SavedRotation;

    Super::PostUpdate(InCharacter, PostUpdateMode);

    if (bKeepRotation)
    {
        SavedRotation = OriginalEndRotation;

        if (USceneComponent* Root = InCharacter->GetRootComponent())
        {
            Root->SetWorldRotation(OriginalEndRotation, false, nullptr, ETeleportType::TeleportPhysics);
        }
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

    /* 이동 시작 시점의 캐릭터 방향 (합쳐진 이동이면 첫 이동의 시작 방향) */
    StartYaw = ClientMove.StartRotation.Yaw;
}

bool FROPCharacterNetworkMoveData::Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap, ENetworkMoveType MoveType)
{
    if (!FCharacterNetworkMoveData::Serialize(CharacterMovement, Ar, PackageMap, MoveType))
    {
        return false;
    }

    const bool bIsSaving = Ar.IsSaving();

    SerializeOptionalValue<EROPMovementInputFlags>(bIsSaving, Ar, MovementInputFlags, EROPMovementInputFlags::None);

    /* 방향은 16비트로 압축해 보낸다 (약 0.0055도 단위) */
    uint16 CompressedYaw = bIsSaving ? FRotator::CompressAxisToShort(StartYaw) : 0;
    Ar << CompressedYaw;
    if (!bIsSaving)
    {
        StartYaw = FRotator::DecompressAxisFromShort(CompressedYaw);
    }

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
