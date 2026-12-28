// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPGSInGame.h"
#include <Net/UnrealNetwork.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Engine/Engine.h>
#include <Data/Coop/ROPCoopRules.h>
#include <Data/Coop/ROPCoopSettings.h>
#include <Character/Monster/ROPMonsterBase.h>

void AROPGSInGame::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AROPGSInGame, CoopRules);
    DOREPLIFETIME(AROPGSInGame, AllDownedDeadlineServerTime);
    DOREPLIFETIME(AROPGSInGame, BossEntry);
    DOREPLIFETIME(AROPGSInGame, CurrentBoss);
    DOREPLIFETIME(AROPGSInGame, bBossPhaseBlackout);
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

void AROPGSInGame::SetBossEntry(const FROPBossEntry& NewEntry)
{
    if (!HasAuthority() || BossEntry == NewEntry)
    {
        return;
    }

    BossEntry = NewEntry;

    /* 입장 단계는 연출과 맞물려 있어 늦으면 안 된다 → 다음 복제 검토를 기다리지 않고 바로 보낸다.
       (엔진은 액터의 다음 검토 시각에 "0 ~ 그 프레임 길이"의 무작위 지연을 더한다. 틱 제한이 없는 에디터에서는
        로딩 직후의 긴 프레임에 걸리면 몇 초씩 밀린다. UNetDriver::ServerReplicateActors의 ServerTickTime) */
    ForceNetUpdate();

    /* 서버는 OnRep이 오지 않으므로 직접 알린다. */
    OnBossEntryChanged.Broadcast();
}

void AROPGSInGame::ClearBossEntry()
{
    SetBossEntry(FROPBossEntry());
}

void AROPGSInGame::SetBossEntryStage(EROPBossEntryStage NewStage)
{
    if (!HasAuthority() || !BossEntry.IsValid() || NewStage <= BossEntry.Stage)
    {
        return;
    }

    BossEntry.Stage = NewStage;
    ForceNetUpdate();

    /* 서버는 OnRep이 오지 않으므로 직접 알린다. */
    OnBossEntryChanged.Broadcast();
}

void AROPGSInGame::SetCurrentBoss(AROPMonsterBase* NewBoss)
{
    if (!HasAuthority() || CurrentBoss == NewBoss)
    {
        return;
    }

    CurrentBoss = NewBoss;

    /* 보스 체력바가 늦게 뜨지 않게 바로 보낸다 (이유는 SetBossEntry와 같다) */
    ForceNetUpdate();

    ROP_LOG(LogROPGame, Log, TEXT("Current boss : %s"), *GetNameSafe(CurrentBoss));

    /* 서버는 OnRep이 오지 않으므로 직접 알린다. */
    OnCurrentBossChanged.Broadcast(CurrentBoss);
}

void AROPGSInGame::SetBossPhaseBlackout(bool bNewBlackout)
{
    if (!HasAuthority() || bBossPhaseBlackout == bNewBlackout)
    {
        return;
    }

    bBossPhaseBlackout = bNewBlackout;

    /* 암전이 늦으면 보스가 바뀌는 순간이 보인다. 바로 보낸다 (이유는 SetBossEntry와 같다) */
    ForceNetUpdate();

    ROP_LOG(LogROPGame, Log, TEXT("Boss phase blackout : %d"), bBossPhaseBlackout);

    /* 서버는 OnRep이 오지 않으므로 직접 알린다. */
    OnBossPhaseBlackoutChanged.Broadcast(bBossPhaseBlackout);
}

int32 AROPGSInGame::GetMaxReviveGauge() const
{
    return GetCoopRules()->MaxReviveGauge;
}

bool AROPGSInGame::IsRevivePhase() const
{
    return InGamePhase == EROPInGamePhase::Exploring || InGamePhase == EROPInGamePhase::BossFight;
}

void AROPGSInGame::MulticastBossMonologue_Implementation(FName RowName, uint8 LineIndex)
{
    OnBossMonologue.Broadcast(RowName, LineIndex);
}

bool AROPGSInGame::IsBossEngaged() const
{
    if (!CurrentBoss)
    {
        return false;
    }

    /* 보스가 깨어나는 시점(통과자가 안쪽에 도착)부터 보스전이 끝날 때까지 */
    const bool bBossAwake = BossEntry.IsValid() && BossEntry.Stage >= EROPBossEntryStage::WalkerInside;
    return bBossAwake || InGamePhase == EROPInGamePhase::BossFight;
}

const UROPCoopRules* AROPGSInGame::GetCoopRules() const
{
    return CoopRules ? CoopRules.Get() : UROPCoopSettings::GetDefaultCoopRules();
}

void AROPGSInGame::OnRep_AllDownedDeadline()
{
    OnAllDownedCountdownChanged.Broadcast(AllDownedDeadlineServerTime);
}

void AROPGSInGame::OnRep_BossEntry()
{
    OnBossEntryChanged.Broadcast();
}

void AROPGSInGame::OnRep_CurrentBoss()
{
    ROP_LOG(LogROPGame, Log, TEXT("Current boss replicated : %s"), *GetNameSafe(CurrentBoss));

    OnCurrentBossChanged.Broadcast(CurrentBoss);
}

void AROPGSInGame::OnRep_BossPhaseBlackout()
{
    OnBossPhaseBlackoutChanged.Broadcast(bBossPhaseBlackout);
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
