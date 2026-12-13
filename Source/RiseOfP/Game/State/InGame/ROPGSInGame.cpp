// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPGSInGame.h"
#include <Net/UnrealNetwork.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Engine/Engine.h>
#include <Data/Coop/ROPCoopRules.h>
#include <Data/Coop/ROPCoopSettings.h>

void AROPGSInGame::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AROPGSInGame, CoopRules);
    DOREPLIFETIME(AROPGSInGame, AllDownedDeadlineServerTime);
    DOREPLIFETIME(AROPGSInGame, ReviveGauge);
    DOREPLIFETIME(AROPGSInGame, InGamePhase);
    DOREPLIFETIME(AROPGSInGame, PhaseStartServerTime);
    DOREPLIFETIME(AROPGSInGame, NumArrivedPlayers);
    DOREPLIFETIME(AROPGSInGame, NumExpectedPlayers);
}

void AROPGSInGame::BeginPlay()
{
    Super::BeginPlay();

    /* 맵(GameState)마다 새로 시작하므로 여기서 가득 채운다. */
    if (HasAuthority())
    {
        SetReviveGauge(GetMaxReviveGauge());
    }
}

void AROPGSInGame::SetCoopRules(const UROPCoopRules* NewRules)
{
    if (!HasAuthority())
    {
        return;
    }

    /* 에셋(읽기 전용 데이터)을 가리키기만 한다. UPROPERTY가 const 포인터를 받지 않아 const를 뗀다 */
    CoopRules = const_cast<UROPCoopRules*>(NewRules);

    ROP_LOG(LogROPGame, Log, TEXT("Coop rules : %s"), *GetNameSafe(CoopRules));
}

void AROPGSInGame::SetAllDownedDeadline(double NewDeadlineServerTime)
{
    if (!HasAuthority() || AllDownedDeadlineServerTime == NewDeadlineServerTime)
    {
        return;
    }

    AllDownedDeadlineServerTime = NewDeadlineServerTime;

    /* 서버는 OnRep이 오지 않으므로 직접 알린다. */
    OnAllDownedCountdownChanged.Broadcast(AllDownedDeadlineServerTime);
}

int32 AROPGSInGame::GetMaxReviveGauge() const
{
    return GetCoopRules()->MaxReviveGauge;
}

bool AROPGSInGame::IsRevivePhase() const
{
    return InGamePhase == EROPInGamePhase::Exploring || InGamePhase == EROPInGamePhase::BossFight;
}

const UROPCoopRules* AROPGSInGame::GetCoopRules() const
{
    return CoopRules ? CoopRules.Get() : UROPCoopSettings::GetDefaultCoopRules();
}

void AROPGSInGame::OnRep_AllDownedDeadline()
{
    OnAllDownedCountdownChanged.Broadcast(AllDownedDeadlineServerTime);
}

void AROPGSInGame::SetInGamePhase(EROPInGamePhase NewPhase)
{
    if (!HasAuthority() || InGamePhase == NewPhase)
    {
        return;
    }

    const EROPInGamePhase OldPhase = InGamePhase;
    InGamePhase = NewPhase;
    PhaseStartServerTime = GetServerWorldTimeSeconds();

    ROP_LOG(LogROPGame, Log, TEXT("InGame phase : %s -> %s"),
        *UEnum::GetValueAsString(OldPhase), *UEnum::GetValueAsString(NewPhase));

    /* 서버는 OnRep이 오지 않으므로 직접 알린다. */
    OnInGamePhaseChanged.Broadcast(InGamePhase, OldPhase);
}

void AROPGSInGame::SetArrivalCount(int32 NewNumArrived, int32 NewNumExpected)
{
    if (!HasAuthority() || (NumArrivedPlayers == NewNumArrived && NumExpectedPlayers == NewNumExpected))
    {
        return;
    }

    NumArrivedPlayers = NewNumArrived;
    NumExpectedPlayers = NewNumExpected;

    OnArrivalCountChanged.Broadcast(NumArrivedPlayers, NumExpectedPlayers);
}

bool AROPGSInGame::TryConsumeReviveGauge(int32 Cost)
{
    if (!HasAuthority())
    {
        return false;
    }

    if (!CanAffordRevive(Cost))
    {
        ROP_LOG(LogROPGame, Log, TEXT("Revive gauge not enough : Cost[%d] Gauge[%d / %d]"),
            Cost, ReviveGauge, GetMaxReviveGauge());
        return false;
    }

    if (Cost > 0)
    {
        SetReviveGauge(ReviveGauge - Cost);
    }
    return true;
}

bool AROPGSInGame::CanAffordRevive(int32 Cost) const
{
    return Cost <= 0 || ReviveGauge >= Cost;
}

void AROPGSInGame::ROPGameStatus()
{
#if !UE_BUILD_SHIPPING
    const double AllDownedRemaining = AllDownedDeadlineServerTime > 0.0 ? AllDownedDeadlineServerTime - GetServerWorldTimeSeconds() : -1.0;
    const FString Status = FString::Printf(TEXT("[%s] InGame Phase[%s] Elapsed[%.1fs] Arrived[%d / %d] Players[%d] ReviveGauge[%d / %d] Rules[%s] AllDownedRemaining[%.1fs]"),
        HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT"),
        *UEnum::GetValueAsString(InGamePhase),
        GetServerWorldTimeSeconds() - PhaseStartServerTime,
        NumArrivedPlayers, NumExpectedPlayers, PlayerArray.Num(),
        ReviveGauge, GetMaxReviveGauge(), *GetNameSafe(GetCoopRules()), AllDownedRemaining);

    ROP_LOG(LogROPGame, Log, TEXT("%s"), *Status);

    if (GEngine && GetNetMode() != NM_DedicatedServer)
    {
        GEngine->AddOnScreenDebugMessage(-1, 8.f, FColor::Cyan, Status);
    }
#endif
}

void AROPGSInGame::OnRep_ReviveGauge(int32 OldGauge)
{
    OnReviveGaugeChanged.Broadcast(ReviveGauge, OldGauge, GetMaxReviveGauge());
}

void AROPGSInGame::SetReviveGauge(int32 NewGauge)
{
    NewGauge = FMath::Clamp(NewGauge, 0, GetMaxReviveGauge());
    if (!HasAuthority() || ReviveGauge == NewGauge)
    {
        return;
    }

    const int32 OldGauge = ReviveGauge;
    ReviveGauge = NewGauge;

    ROP_LOG(LogROPGame, Log, TEXT("Revive gauge : %d -> %d (Max %d)"), OldGauge, ReviveGauge, GetMaxReviveGauge());

    /* 서버는 OnRep이 오지 않으므로 직접 알린다. */
    OnReviveGaugeChanged.Broadcast(ReviveGauge, OldGauge, GetMaxReviveGauge());
}

void AROPGSInGame::OnRep_InGamePhase(EROPInGamePhase OldPhase)
{
    OnInGamePhaseChanged.Broadcast(InGamePhase, OldPhase);
}

void AROPGSInGame::OnRep_ArrivalCount()
{
    OnArrivalCountChanged.Broadcast(NumArrivedPlayers, NumExpectedPlayers);
}
