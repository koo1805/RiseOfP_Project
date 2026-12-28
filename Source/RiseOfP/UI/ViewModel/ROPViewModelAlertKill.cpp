// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelAlertKill.h"
#include <Engine/World.h>
#include <TimerManager.h>
#include <Character/Monster/ROPMonsterBase.h>
#include <Game/State/InGame/ROPGSInGame.h>
#include <GlobalDefines/ROPLogDefines.h>

#include UE_INLINE_GENERATED_CPP_BY_NAME(ROPViewModelAlertKill)

void UROPViewModelAlertKill::BindGameState(AROPGSInGame* InGameState, float InPlayDelay)
{
    UnbindGameState();

    PlayDelay = InPlayDelay;
    if (!InGameState)
    {
        return;
    }

    BoundGameState = InGameState;
    InGameState->OnInGamePhaseChanged.AddDynamic(this, &ThisClass::HandleInGamePhaseChanged);
}

void UROPViewModelAlertKill::UnbindGameState()
{
    if (AROPGSInGame* InGameState = BoundGameState.Get())
    {
        InGameState->OnInGamePhaseChanged.RemoveDynamic(this, &ThisClass::HandleInGamePhaseChanged);

        if (UWorld* World = InGameState->GetWorld())
        {
            World->GetTimerManager().ClearTimer(PlayTimerHandle);
        }
    }
    BoundGameState.Reset();
    PlayTimerHandle.Invalidate();
}

void UROPViewModelAlertKill::HandleInGamePhaseChanged(EROPInGamePhase NewPhase, EROPInGamePhase OldPhase)
{
    /* 보스를 잡은 순간에만 (이미 클리어된 판에 뒤늦게 들어온 경우는 OldPhase가 None이라 해당 없음) */
    if (OldPhase != EROPInGamePhase::BossFight || NewPhase != EROPInGamePhase::Cleared)
    {
        return;
    }

    const AROPGSInGame* InGameState = BoundGameState.Get();
    UWorld* World = InGameState ? InGameState->GetWorld() : nullptr;
    if (!World)
    {
        return;
    }

    if (PlayDelay > 0.f)
    {
        World->GetTimerManager().SetTimer(PlayTimerHandle, this, &ThisClass::StartAlert, PlayDelay, false);
    }
    else
    {
        StartAlert();
    }
}

void UROPViewModelAlertKill::StartAlert()
{
    if (!HasView() || bPlaying)
    {
        return;
    }

    /* 잡은 보스의 종족 (보스는 죽어도 현재 보스로 남아 있다) */
    const AROPGSInGame* InGameState = BoundGameState.Get();
    const AROPMonsterBase* Boss = InGameState ? InGameState->GetCurrentBoss() : nullptr;
    const EROPMonsterKind BossKind = Boss ? Boss->GetMonsterKind() : EROPMonsterKind::None;

    UE_LOG(LogROPGame, Log, TEXT("Kill alert : Boss[%s] Kind[%s]"), *GetNameSafe(Boss), *UEnum::GetValueAsString(BossKind));

    /* 종족을 먼저 넣는다 (위젯은 bPlaying이 켜질 때 종족을 읽는다) */
    UE_MVVM_SET_PROPERTY_VALUE(MonsterKind, BossKind);
    UE_MVVM_SET_PROPERTY_VALUE(bPlaying, true);
}

void UROPViewModelAlertKill::NotifyFinished()
{
    UE_MVVM_SET_PROPERTY_VALUE(bPlaying, false);
}

void UROPViewModelAlertKill::RemoveView()
{
    ViewCount = FMath::Max(0, ViewCount - 1);

    /* 보던 위젯이 재생 도중에 사라졌으면 끝난 것으로 한다 */
    if (ViewCount == 0)
    {
        NotifyFinished();
    }
}
