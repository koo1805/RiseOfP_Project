// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/Components/ROPPendingHitComponent.h"
#include <AbilitySystem/Abilities/Common/ROPGA_ComboAttackBase.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <Character/Components/ROPDefenseWindowComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPLogDefines.h>

#include <Engine/World.h>
#include <Engine/NetConnection.h>
#include <GameFramework/Character.h>
#include <GameFramework/PlayerController.h>
#include <HAL/IConsoleManager.h>

namespace
{
    // 디버그 로그 (ROP.Debug.HitTrace 1 이상)
    bool IsPendingHitDebugEnabled()
    {
        static const IConsoleVariable* HitTraceDebugCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.HitTrace"));
        return HitTraceDebugCVar && HitTraceDebugCVar->GetInt() >= 1;
    }
}

// Sets default values for this component's properties
UROPPendingHitComponent::UROPPendingHitComponent()
{
    // 보류 중인 Hit가 있을 때만 틱
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;

    SetIsReplicatedByDefault(false);
}


// Called when the game starts
void UROPPendingHitComponent::BeginPlay()
{
	Super::BeginPlay();

    if (GetOwner() && GetOwner()->HasAuthority())
    {
        if (UROPCharacterMovementComponent* MoveComp = GetOwnerMovementComponent())
        {
            TimeStampResetHandle = MoveComp->OnServerClientMoveTimeStampReset.AddUObject(this, &ThisClass::OnClientMoveTimeStampReset);
        }
    }
}

void UROPPendingHitComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (TimeStampResetHandle.IsValid())
    {
        if (UROPCharacterMovementComponent* MoveComp = GetOwnerMovementComponent())
        {
            MoveComp->OnServerClientMoveTimeStampReset.Remove(TimeStampResetHandle);
        }
        TimeStampResetHandle.Reset();
    }

    // 사라지는 캐릭터의 보류 Hit는 버림
    PendingHits.Reset();

    Super::EndPlay(EndPlayReason);
}


// Called every frame
void UROPPendingHitComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    ProcessPendingHits();
}

void UROPPendingHitComponent::AddPendingHit(const FGameplayEffectSpecHandle& SpecHandle, const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow)
{
    const UWorld* World = GetWorld();
    if (false == SpecHandle.IsValid() || nullptr == World || nullptr == GetOwner() || false == GetOwner()->HasAuthority())
    {
        return;
    }

    const float RoundTripTime = FMath::Clamp(GetOwnerRoundTripTime(), 0.0f, MaxHoldTime);

    FPendingHit& PendingHit = PendingHits.AddDefaulted_GetRef();
    PendingHit.SpecHandle = SpecHandle;
    PendingHit.HitResult = HitResult;
    PendingHit.SkillHitRow = SkillHitRow;
    PendingHit.HitTime = GetDefenseTimeNow();
    PendingHit.QueryTime = PendingHit.HitTime + RoundTripTime;
    PendingHit.AddedServerTime = World->GetTimeSeconds();

    if (IsPendingHitDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("PendingHit Add : %s -> %s (Bone : %s, M0 : %.3f, M1 : %.3f, RTT : %.0f ms, Pending : %d)"),
            *GetNameSafe(HitResult.Attacker.Get()), *GetNameSafe(GetOwner()), *HitResult.HitBone.ToString(),
            PendingHit.HitTime, PendingHit.QueryTime, RoundTripTime * 1000.f, PendingHits.Num());
    }

    SetComponentTickEnabled(true);

    // 지연이 없으면 바로 확정 (리슨 호스트 등..)
    ProcessPendingHits();
}

void UROPPendingHitComponent::ProcessPendingHits()
{
    const UWorld* World = GetWorld();
    if (nullptr == World)
    {
        return;
    }

    const double ServerNow = World->GetTimeSeconds();
    const float TimeNow = GetDefenseTimeNow();

    // 맞은 순서대로 처리 -> 앞 Hit가 아직 처리가 안됐으면 뒤의 Hit도 기다림
    int32 NumReady = 0;
    TArray<bool, TInlineAllocator<4>> TimedOutFlags;
    for (; NumReady < PendingHits.Num(); ++NumReady)
    {
        const FPendingHit& PendingHit = PendingHits[NumReady];
        const bool bReached = TimeNow >= PendingHit.QueryTime;
        const bool bTimedOut = (ServerNow - PendingHit.AddedServerTime) >= MaxHoldTime;
        if (false == bReached && false == bTimedOut)
        {
            break;
        }
        TimedOutFlags.Add(false == bReached);
    }

    if (NumReady > 0)
    {
        // 확정중 데미지 처리가 목록을 건드려도 안전하게 먼저 꺼내기
        TArray<FPendingHit> ReadyHits(PendingHits.GetData(), NumReady);
        PendingHits.RemoveAt(0, NumReady);

        for (int32 Index = 0; Index < ReadyHits.Num(); ++Index)
        {
            ConfirmPendingHit(ReadyHits[Index], TimedOutFlags[Index], ServerNow);
        }
    }

    if (PendingHits.IsEmpty())
    {
        SetComponentTickEnabled(false);
    }
}

void UROPPendingHitComponent::ConfirmPendingHit(const FPendingHit& PendingHit, bool bTimedOut, double ServerNow) const
{
    if (IsPendingHitDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("PendingHit Confirm : %s -> %s (Bone : %s, Wait : %.0f ms, Reason : %s)"),
            *GetNameSafe(PendingHit.HitResult.Attacker.Get()), *GetNameSafe(GetOwner()), *PendingHit.HitResult.HitBone.ToString(),
            (ServerNow - PendingHit.AddedServerTime) * 1000.0, bTimedOut ? TEXT("Timeout") : TEXT("Reached"));
    }

    UROPGA_ComboAttackBase::ApplyHitDamageSpec(PendingHit.SpecHandle, GetOwner());
}

float UROPPendingHitComponent::GetDefenseTimeNow() const
{
    // 원격 플레이어 = 서버가 처리 중인 클라이언트 이동 시각
    // 방어 구간과 같은 기준을 사용
    if (const UROPDefenseWindowComponent* DefenseWindow = UROPGameplayFunctionLibrary::GetDefenseWindowComponent(GetOwner()))
    {
        return DefenseWindow->GetDefenseTimeNow();
    }

    const UWorld* World = GetWorld();
    return World ? World->GetTimeSeconds() : 0.0f;
}

float UROPPendingHitComponent::GetOwnerRoundTripTime() const
{
    // 접속의 평균 왕복 지연 (초) -> 리슨 호스트 등 원격 접속이 없으면 0
    const APawn* OwnerPawn = Cast<APawn>(GetOwner());
    const APlayerController* PlayerController = OwnerPawn ? Cast<APlayerController>(OwnerPawn->GetController()) : nullptr;
    const UNetConnection* Connection = PlayerController ? PlayerController->GetNetConnection() : nullptr;

    return Connection ? Connection->AvgLag : 0.f;
}

void UROPPendingHitComponent::OnClientMoveTimeStampReset(float ResetAmount)
{
    for (FPendingHit& PendingHit : PendingHits)
    {
        PendingHit.HitTime -= ResetAmount;
        PendingHit.QueryTime -= ResetAmount;
    }
}

UROPCharacterMovementComponent* UROPPendingHitComponent::GetOwnerMovementComponent() const
{
    const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
    return OwnerCharacter ? Cast<UROPCharacterMovementComponent>(OwnerCharacter->GetCharacterMovement()) : nullptr;
}