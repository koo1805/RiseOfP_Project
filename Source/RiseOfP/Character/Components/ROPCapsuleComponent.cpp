// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPCapsuleComponent.h"
#include <GameFramework/Character.h>
#include <Engine/World.h>
#include <Engine/OverlapResult.h>
#include <CollisionQueryParams.h>
#include <TimerManager.h>
#include <HAL/IConsoleManager.h>
#include <GlobalDefines/ROPLogDefines.h>

static TAutoConsoleVariable<int32> CVarROPPawnCollisionDebug(
    TEXT("ROP.Debug.PawnCollision"),
    0,
    TEXT("1 = 캐릭터 캡슐의 통과 / 떨어지기 대기 상태 변화를 로그로 남긴다"));

void UROPCapsuleComponent::BeginPlay()
{
    Super::BeginPlay();

    OnComponentEndOverlap.AddUniqueDynamic(this, &ThisClass::HandleEndOverlap);
}

void UROPCapsuleComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    OnComponentEndOverlap.RemoveDynamic(this, &ThisClass::HandleEndOverlap);

    if (const UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(SeparationWaitTimeoutHandle);
    }

    Super::EndPlay(EndPlayReason);
}

void UROPCapsuleComponent::SetIgnorePawnWhileDowned(bool bIgnore)
{
    if (bIgnoringPawnWhileDowned == bIgnore)
    {
        return;
    }

    bIgnoringPawnWhileDowned = bIgnore;
    RefreshPawnState();
}

void UROPCapsuleComponent::PushMoveCollisionDisable(int32 SourceId)
{
    MoveCollisionDisableSources.Add(SourceId);
    RefreshPawnState();
}

void UROPCapsuleComponent::PopMoveCollisionDisable(int32 SourceId)
{
    if (MoveCollisionDisableSources.RemoveSingle(SourceId) > 0)
    {
        RefreshPawnState();
    }
}

void UROPCapsuleComponent::RefreshPawnState()
{
    const bool bShouldPassThrough = bIgnoringPawnWhileDowned || MoveCollisionDisableSources.Num() > 0;

    if (bShouldPassThrough)
    {
        if (EROPCapsulePawnState::PassThrough == PawnState)
        {
            return;
        }

        if (EROPCapsulePawnState::Normal == PawnState)
        {
            SavedPawnResponse = GetCollisionResponseToChannel(ECC_Pawn);
        }
        else if (const UWorld* World = GetWorld())
        {
            /* 떨어지기 대기 중에 통과할 이유가 다시 생겼다 : 대기는 접고, 이유가 끝날 때 다시 판단한다 */
            World->GetTimerManager().ClearTimer(SeparationWaitTimeoutHandle);
        }

        PawnState = EROPCapsulePawnState::PassThrough;
        SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
        LogPawnState(TEXT("PassThrough"));
        return;
    }

    /* 통과할 이유가 없다. 통과 중이었을 때만 할 일이 있다 (대기 중이면 겹침 종료를 계속 기다린다) */
    if (EROPCapsulePawnState::PassThrough != PawnState)
    {
        return;
    }

    /* Overlap으로 바꾸고(계속 통과 + 떨어지는 순간을 겹침 종료 이벤트로 받는다) 지금 겹친 캐릭터가 있는지 본다 */
    SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

    FString OverlappingNames;
    const bool bDebug = CVarROPPawnCollisionDebug.GetValueOnGameThread() > 0;
    if (!HasOverlappingCharacterCapsule(bDebug ? &OverlappingNames : nullptr))
    {
        PawnState = EROPCapsulePawnState::Normal;
        SetCollisionResponseToChannel(ECC_Pawn, SavedPawnResponse);
        LogPawnState(TEXT("Normal (no overlap)"));
        return;
    }

    PawnState = EROPCapsulePawnState::WaitingSeparation;

    if (const UWorld* World = GetWorld())
    {
        SeparationWaitStartTime = World->GetTimeSeconds();

        if (MaxSeparationWaitTime > 0.f)
        {
            World->GetTimerManager().SetTimer(SeparationWaitTimeoutHandle, this, &ThisClass::HandleSeparationWaitTimeout, MaxSeparationWaitTime, false);
        }
    }

    LogPawnState(TEXT("WaitingSeparation"), OverlappingNames);
}

void UROPCapsuleComponent::FinishSeparationWait(const TCHAR* Reason)
{
    if (EROPCapsulePawnState::WaitingSeparation != PawnState)
    {
        return;
    }

    double Waited = 0.0;
    if (const UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(SeparationWaitTimeoutHandle);
        Waited = World->GetTimeSeconds() - SeparationWaitStartTime;
    }

    PawnState = EROPCapsulePawnState::Normal;
    SetCollisionResponseToChannel(ECC_Pawn, SavedPawnResponse);

    LogPawnState(TEXT("Normal"), FString::Printf(TEXT("%s, waited %.2f s"), Reason, Waited));
}

bool UROPCapsuleComponent::HasOverlappingCharacterCapsule(FString* OutNames) const
{
    const UWorld* World = GetWorld();
    if (!World)
    {
        return false;
    }

    /*
     * 엔진의 겹침 목록(GetOverlappingComponents)을 쓰지 않고 직접 묻는다.
     * 충돌 끄기 구간의 끝은 몽타주 노티파이에서 오는데, 그 시점은 캐릭터 이동 계산 안(이동 갱신을 모아 두는 구간)이라
     * 응답을 바꿔도 겹침 목록이 그 자리에서 갱신되지 않는다 -> 겹쳐 있는데 "겹침 없음"으로 보고 충돌을 바로 켜 버렸다.
     * 살짝 닿은 정도는 겹침으로 치지 않게 캡슐을 1 cm 줄여서 묻는다.
     */
    const float QueryRadius = FMath::Max(GetScaledCapsuleRadius() - 1.f, 1.f);
    const float QueryHalfHeight = FMath::Max(GetScaledCapsuleHalfHeight() - 1.f, QueryRadius);

    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ROPCapsulePawnSeparation), false, GetOwner());
    TArray<FOverlapResult> OverlapResults;
    World->OverlapMultiByObjectType(OverlapResults, GetComponentLocation(), GetComponentQuat(),
        FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeCapsule(QueryRadius, QueryHalfHeight), QueryParams);

    bool bFound = false;

    for (const FOverlapResult& OverlapResult : OverlapResults)
    {
        const UPrimitiveComponent* OtherComp = OverlapResult.GetComponent();
        const ACharacter* OtherCharacter = OtherComp ? Cast<ACharacter>(OtherComp->GetOwner()) : nullptr;
        if (!OtherCharacter || OtherCharacter == GetOwner())
        {
            continue;
        }

        /* 다른 캐릭터의 루트 캡슐만 센다 (그 캐릭터에 딸린 다른 Pawn 타입 컴포넌트는 세지 않는다) */
        if (OtherComp != OtherCharacter->GetRootComponent())
        {
            continue;
        }

        /* 상대가 Pawn을 무시 중(통과 중, 기절·사망)이면 이미 서로 통과하는 사이라 세지 않는다 */
        if (ECR_Ignore == OtherComp->GetCollisionResponseToChannel(ECC_Pawn))
        {
            continue;
        }

        bFound = true;

        if (!OutNames)
        {
            break;
        }

        *OutNames += OutNames->IsEmpty() ? OtherCharacter->GetName() : (TEXT(", ") + OtherCharacter->GetName());
    }

    return bFound;
}

void UROPCapsuleComponent::HandleEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
    if (EROPCapsulePawnState::WaitingSeparation != PawnState)
    {
        return;
    }

    if (!HasOverlappingCharacterCapsule())
    {
        FinishSeparationWait(TEXT("separated"));
    }
}

void UROPCapsuleComponent::HandleSeparationWaitTimeout()
{
    FinishSeparationWait(TEXT("timeout"));
}

void UROPCapsuleComponent::LogPawnState(const TCHAR* Message, const FString& Detail) const
{
    if (CVarROPPawnCollisionDebug.GetValueOnGameThread() <= 0)
    {
        return;
    }

    const UWorld* World = GetWorld();
    const TCHAR* Machine = (World && World->GetNetMode() == NM_Client) ? TEXT("C") : TEXT("S");

    UE_LOG(LogROPCharacter, Log, TEXT("PawnCollision [%s] %s | %s%s%s (sources %d, downed %d)"),
        Machine, *GetNameSafe(GetOwner()), Message, Detail.IsEmpty() ? TEXT("") : TEXT(" : "), *Detail,
        MoveCollisionDisableSources.Num(), bIgnoringPawnWhileDowned ? 1 : 0);
}
