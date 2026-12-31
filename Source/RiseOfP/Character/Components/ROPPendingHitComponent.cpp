// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/Components/ROPPendingHitComponent.h"
#include <AbilitySystem/Abilities/Common/ROPGA_ComboAttackBase.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <Character/Components/ROPDefenseWindowComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Data/SkillHit/ROPSkillHitRow.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <Item/Data/Property/ROPItemProperty.h>
#include <Item/Components/ROPInventoryManagerComponent.h>

#include <Engine/World.h>
#include <Engine/NetConnection.h>
#include <GameFramework/Character.h>
#include <GameFramework/PlayerController.h>
#include <HAL/IConsoleManager.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <GameplayEffect.h>
#include <TimerManager.h>

namespace
{
    // 디버그 로그 (ROP.Debug.HitTrace 1 이상)
    bool IsPendingHitDebugEnabled()
    {
        static const IConsoleVariable* HitTraceDebugCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.HitTrace"));
        return HitTraceDebugCVar && HitTraceDebugCVar->GetInt() >= 1;
    }

    // 로그용 결과 이름
    const TCHAR* GetPendingHitResultName(EROPPendingHitResult Result)
    {
        switch (Result)
        {
        case EROPPendingHitResult::Hit:             return TEXT("Hit");
        case EROPPendingHitResult::Dodged:          return TEXT("Dodged");
        case EROPPendingHitResult::PerfectGuarded:  return TEXT("PerfectGuarded");
        case EROPPendingHitResult::Guarded:         return TEXT("Guarded");
        case EROPPendingHitResult::Discarded:       return TEXT("Discarded");
        default:                                    return TEXT("Unknown");
        }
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
    // 빈 스펙(데미지 0)도 보류 -> 회피/가드 판정과 피격 리액션은 같이, HP 데미지만 없음 (확정 때 ApplyHitDamageSpec이 무시)
    if (nullptr == World || nullptr == GetOwner() || false == GetOwner()->HasAuthority())
    {
        return;
    }

    const float RawRoundTripTime = GetOwnerRoundTripTime();
    const float RoundTripTime = FMath::Clamp(RawRoundTripTime, 0.0f, MaxHoldTime);

    FPendingHit& PendingHit = PendingHits.AddDefaulted_GetRef();
    PendingHit.SpecHandle = SpecHandle;
    PendingHit.HitResult = HitResult;
    PendingHit.SkillHitRow = SkillHitRow;
    PendingHit.HitTime = GetDefenseTimeNow();
    PendingHit.QueryTime = PendingHit.HitTime + RoundTripTime;
    PendingHit.AddedServerTime = World->GetTimeSeconds();

    if (IsPendingHitDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("PendingHit Add : %s -> %s (Bone : %s, M0 : %.3f, M1 : %.3f, RTT : %.0f ms (Raw : %.0f ms), Pending : %d)"),
            *GetNameSafe(HitResult.Attacker.Get()), *GetNameSafe(GetOwner()), *HitResult.HitBone.ToString(),
            PendingHit.HitTime, PendingHit.QueryTime, RoundTripTime * 1000.0f, RawRoundTripTime * 1000.0f, PendingHits.Num());
    }

    SetComponentTickEnabled(true);

    // 지연이 없으면 바로 확정 (리슨 호스트 등..)
    ProcessPendingHits();
}

void UROPPendingHitComponent::HoldGuardAfterReact()
{
    EndGuardHold();

    UWorld* World = GetWorld();
    UROPDefenseWindowComponent* DefenseWindow = UROPGameplayFunctionLibrary::GetDefenseWindowComponent(GetOwner());
    const float RoundTripTime = GetOwnerRoundTripTime();
    if (nullptr == World || nullptr == DefenseWindow || RoundTripTime <= 0.0f)
    {
        return;
    }

    // 왕복 지연 + 이동 패킷 간격
    constexpr float MoveInterval = 0.05f;
    const float HoldTime = FMath::Min(RoundTripTime + MoveInterval, MaxGuardHoldTime);
    if (HoldTime <= 0.0f)
    {
        return;
    }

    DefenseWindow->OpenDefenseWindow(ROPGameplayTags::DefenseWindow_Guard);
    bGuardHoldOpened = true;

    World->GetTimerManager().SetTimer(GuardHoldTimerHandle, this, &ThisClass::EndGuardHold, HoldTime, false);
}

void UROPPendingHitComponent::NotifyGuardPressed()
{
    if (nullptr == GetOwner() || false == GetOwner()->HasAuthority())
    {
        return;
    }

    const float Now = GetDefenseTimeNow();

    // 남은 시간이 잠금 길이보다 길면 시각 기준이 바뀐 것 -> 잠금 무시
    const float LockRemain = PerfectGuardLockEndTime - Now;
    const bool bLocked = bPerfectGuardLocked && LockRemain > 0.0f && LockRemain <= PerfectGuardLockDuration;

    if (IsPendingHitDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("PerfectGuard Press : %s (%s, Time : %.3f, LockRemain : %.3f)"),
            *GetNameSafe(GetOwner()), bLocked ? TEXT("Locked") : TEXT("Open"), Now, bLocked ? LockRemain : 0.0f);
    }

    // 잠금 중에 누르면 일반 가드만 됨 (잠금은 늘어나지 않음)
    if (bLocked)
    {
        return;
    }

    PerfectGuardStartTime = Now;
    PerfectGuardLockEndTime = Now + PerfectGuardLockDuration;
    bPerfectGuardStarted = true;
    bPerfectGuardLocked = true;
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

EROPPendingHitResult UROPPendingHitComponent::ResolvePendingHit(const FPendingHit& PendingHit) const
{
    // 앞 Hit로 이미 사망 | 기절 -> 뒤의 Hit는 버림
    if (UROPGameplayFunctionLibrary::IsDownedOrDead(GetOwner()))
    {
        return EROPPendingHitResult::Discarded;
    }

    const UROPDefenseWindowComponent* DefenseWindow = UROPGameplayFunctionLibrary::GetDefenseWindowComponent(GetOwner());
    if (nullptr == DefenseWindow)
    {
        return EROPPendingHitResult::Hit;
    }

    // 히트 데이터가 없으면 무시 플래그 없음으로 봄
    const FROPSkillHitRow* SkillHitRow = PendingHit.SkillHitRow;
    const float QueryTime = PendingHit.QueryTime;

    const bool bFuryAttack = (nullptr != SkillHitRow) && SkillHitRow->bFuryAttack;

    // 회피
    const bool bIgnoreDodge = (nullptr != SkillHitRow) && SkillHitRow->ShouldIgnoreDodge();
    if (false == bIgnoreDodge && DefenseWindow->WasDefenseActiveAt(ROPGameplayTags::DefenseWindow_Dodge, QueryTime))
    {
        return EROPPendingHitResult::Dodged;
    }

    // 가드 자세 + 정면 (일반 가드, 퍼펙트 가드 공통)
    const bool bGuarding = DefenseWindow->WasDefenseActiveAt(ROPGameplayTags::DefenseWindow_Guard, QueryTime) && IsAttackerInGuardAngle(PendingHit);

    // 퍼펙트 가드 (원작에서 퍼펙트 가드 = 패리 -> 두 무시 플래그 중 하나라도 켜져 있으면 건너뜀)
    const bool bIgnorePerfectGuard = (nullptr != SkillHitRow) && (SkillHitRow->bIgnorePerfectGuard || SkillHitRow->bIgnoreParry);
    if (false == bIgnorePerfectGuard)
    {
        const bool bPerfectGuard = bGuarding && IsInPerfectGuardWindow(QueryTime);
        if (bPerfectGuard || DefenseWindow->WasDefenseActiveAt(ROPGameplayTags::DefenseWindow_Parry, QueryTime))
        {
            return EROPPendingHitResult::PerfectGuarded;
        }
    }

    // 일반 가드
    const bool bIgnoreGuard = (nullptr != SkillHitRow) && (SkillHitRow->bIgnoreGuard || bFuryAttack);
    if (false == bIgnoreGuard && bGuarding)
    {
        return EROPPendingHitResult::Guarded;
    }

    return EROPPendingHitResult::Hit;
}

void UROPPendingHitComponent::ConfirmPendingHit(const FPendingHit& PendingHit, bool bTimedOut, double ServerNow)
{
    const EROPPendingHitResult Result = ResolvePendingHit(PendingHit);

    if (IsPendingHitDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("PendingHit Confirm : %s -> %s (Bone : %s, Wait : %.0f ms, Reason : %s, Result : %s)"),
            *GetNameSafe(PendingHit.HitResult.Attacker.Get()), *GetNameSafe(GetOwner()), *PendingHit.HitResult.HitBone.ToString(),
            (ServerNow - PendingHit.AddedServerTime) * 1000.0, bTimedOut ? TEXT("Timeout") : TEXT("Reached"),
            GetPendingHitResultName(Result));
    }

    // 그대로 맞음 : 데미지 전부 / 가드 : 스태미나 데미지 + 줄어든 데미지
    if (EROPPendingHitResult::Hit == Result)
    {
        EndGuardHold();
        UROPGA_ComboAttackBase::ApplyHitDamageSpec(PendingHit.SpecHandle, GetOwner());
        ClearGuardRegainOnHit(PendingHit);
    }
    else if (EROPPendingHitResult::Guarded == Result)
    {
        const bool bGuardBroken = ApplyGuardedHit(PendingHit);
        ConsumeWeaponDurabilityOnGuard(PendingHit);
        if (bGuardBroken)
        {
            EndGuardHold();
        }
        UROPGA_HitReact::SendGuardReactEvent(PendingHit.HitResult, PendingHit.SkillHitRow, bGuardBroken);

        ExecuteGuardCue(PendingHit, bGuardBroken);
    }

    // 피격 리액션 : 그대로 맞았을 때만
    if (EROPPendingHitResult::Hit == Result)
    {
        UROPGA_HitReact::SendHitReactEvent(PendingHit.HitResult, PendingHit.SkillHitRow);
    }

    // 퍼펙트 가드 : 잠금 해제, 스태미나 데미지, 가드 피격, 연출, 페이블 충전
    if (EROPPendingHitResult::PerfectGuarded == Result)
    {
        ApplyPerfectGuardedHit(PendingHit);

        // 가드 키로 막았을 때만 (페이블 아츠 패리는 자기 몽타주를 끊지 않음)
        if (IsInPerfectGuardWindow(PendingHit.QueryTime))
        {
            UROPGA_HitReact::SendGuardReactEvent(PendingHit.HitResult, PendingHit.SkillHitRow, false, true);
        }

        ExecutePerfectGuardCue(PendingHit);
        ApplyFableGainOnPerfectGuard(PendingHit);
        RecoverGuardRegainOnPerfectGuard();
    }

    OnPendingHitResolved.Broadcast(PendingHit.HitResult, PendingHit.SkillHitRow, Result);
}

void UROPPendingHitComponent::EndGuardHold()
{
    if (false == bGuardHoldOpened)
    {
        return;
    }

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(GuardHoldTimerHandle);
    }

    if (UROPDefenseWindowComponent* DefenseWindow = UROPGameplayFunctionLibrary::GetDefenseWindowComponent(GetOwner()))
    {
        DefenseWindow->CloseDefenseWindow(ROPGameplayTags::DefenseWindow_Guard);
    }

    bGuardHoldOpened = false;
}

void UROPPendingHitComponent::ApplyFableGainOnPerfectGuard(const FPendingHit& PendingHit) const
{
    if (!FableGainEffectClass)
    {
        return;
    }

    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
    if (nullptr == ASC || nullptr == ASC->GetSet<UROPAttributeSetPlayer>())
    {
        return;
    }

    const FROPItemProperty_Weapon* Weapon = UROPGameplayFunctionLibrary::GetEquippedWeaponProperty(GetOwner());
    const float Gain = Weapon ? Weapon->FableGainOnPerfectGuard : 0.f;

    // 로그 (ROP.Debug.Fable 1 이상)
    static const IConsoleVariable* FableDebugCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.Fable"));
    if (FableDebugCVar && FableDebugCVar->GetInt() >= 1)
    {
        UE_LOG(LogROPAbility, Log, TEXT("Fable gain (perfect guard) : %s <- %s (Row : %s, Gain : %.1f)"),
            *GetNameSafe(GetOwner()), *GetNameSafe(PendingHit.HitResult.Attacker.Get()), *PendingHit.HitResult.SkillHitRowName.ToString(), Gain);
    }

    if (Gain <= 0.0f)
    {
        return;
    }

    const FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(FableGainEffectClass, 1.f, ASC->MakeEffectContext());
    if (!SpecHandle.IsValid())
    {
        return;
    }

    SpecHandle.Data->SetSetByCallerMagnitude(ROPGameplayTags::Data_Fable_Gain, Gain);
    ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

void UROPPendingHitComponent::ConsumeWeaponDurabilityOnGuard(const FPendingHit& PendingHit) const
{
    const FROPItemProperty_Weapon* Weapon = UROPGameplayFunctionLibrary::GetEquippedWeaponProperty(GetOwner());
    UROPInventoryManagerComponent* Inventory = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(GetOwner());
    if (nullptr == Weapon || nullptr == Inventory)
    {
        return;
    }

    const float Ratio = PendingHit.SkillHitRow ? PendingHit.SkillHitRow->GuardDurabilityCostRatio : 1.0f;
    Inventory->ConsumeActiveWeaponDurability(Weapon->DurabilityCostOnGuard * Ratio, TEXT("Guard"));
}

void UROPPendingHitComponent::AddGuardRegainOnGuard(float LostHealth) const
{
    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
    if (nullptr == ASC || LostHealth <= 0.0f || nullptr == ASC->GetSet<UROPAttributeSetPlayer>())
    {
        return;
    }

    UROPAttributeSetPlayer::AddGuardRegain(ASC, LostHealth, TEXT("Guard"));

    if (GuardRegainDecayDelayEffectClass)
    {
        ASC->ApplyGameplayEffectToSelf(GuardRegainDecayDelayEffectClass.GetDefaultObject(), 1.0f, ASC->MakeEffectContext());
    }
}

void UROPPendingHitComponent::RecoverGuardRegainOnPerfectGuard() const
{
    const FROPItemProperty_Weapon* Weapon = UROPGameplayFunctionLibrary::GetEquippedWeaponProperty(GetOwner());
    if (nullptr == Weapon)
    {
        return;
    }

    UROPAttributeSetPlayer::RecoverHealthFromGuardRegain(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()),
        Weapon->GuardRegainPerfectGuardHeal * PerfectGuardRegainHealRatio, TEXT("PerfectGuard"));
}

void UROPPendingHitComponent::ClearGuardRegainOnHit(const FPendingHit& PendingHit) const
{
    // 데미지가 0인 타격(밀쳐내기, 당기기 등)으로는 잃지 않음 (빈 스펙 = 데미지 없음)
    const bool bHasDamage = PendingHit.SpecHandle.IsValid()
        && PendingHit.SpecHandle.Data->GetSetByCallerMagnitude(ROPGameplayTags::Data_Damage, false, 0.0f) > 0.0f;
    if (false == bHasDamage)
    {
        return;
    }

    UROPAttributeSetPlayer::ClearGuardRegain(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()), TEXT("Hit"));
}

bool UROPPendingHitComponent::IsAttackerInGuardAngle(const FPendingHit& PendingHit) const
{
    const AActor* Owner = GetOwner();
    //const AActor* Attacker = PendingHit.HitResult.Attacker.Get();
    if (nullptr == Owner)
    {
        return false;
    }

    // 모든 방향에서 막을 수 있는 공격
    if (nullptr != PendingHit.SkillHitRow && PendingHit.SkillHitRow->bAllow360Guard)
    {
        return true;
    }

    // 확정 시점의 방향 = 피격자 화면에서 공격이 닿은 때의 방향 (투사체는 투사체 위치 기준)
    FVector AttackOrigin = FVector::ZeroVector;
    const FVector ToAttack = PendingHit.HitResult.GetAttackOrigin(AttackOrigin)
        ? (AttackOrigin - Owner->GetActorLocation()).GetSafeNormal2D() : PendingHit.HitResult.DirectionToAttack.GetSafeNormal2D();

    // 위치가 겹쳐 방향을 알 수 없으면 정면으로 봄
    if (ToAttack.IsNearlyZero())
    {
        return true;
    }

    const float Dot = FVector::DotProduct(Owner->GetActorForwardVector().GetSafeNormal2D(), ToAttack);
    return Dot >= FMath::Cos(FMath::DegreesToRadians(GuardHalfAngle));
}

bool UROPPendingHitComponent::IsInPerfectGuardWindow(float TimeStamp) const
{
    return bPerfectGuardStarted && TimeStamp >= PerfectGuardStartTime && TimeStamp <= PerfectGuardStartTime + PerfectGuardDuration;
}

void UROPPendingHitComponent::ApplyPerfectGuardedHit(const FPendingHit& PendingHit)
{
    // 성공하면 바로 다시 시도할 수 있음
    bPerfectGuardLocked = false;

    // 무기 감소율을 적용한 스태미나 데미지 x 배율, 0이 되어도 가드 브레이크 없음
    const FROPItemProperty_WeaponInfo* WeaponInfo = UROPGameplayFunctionLibrary::GetEquippedWeaponInfo(GetOwner());
    const float StaminaReduction = WeaponInfo ? WeaponInfo->GuardStaminaReduction / 100.0f : 0.0f;
    const float StaminaDamage = ApplyGuardStaminaDamage(PendingHit, 1.0f - (1.0f - StaminaReduction) * PerfectGuardStaminaRatio);

    if (IsPendingHitDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("PerfectGuarded : %s <- %s (Row : %s, SinceStart : %.3f, StaminaDamage : %.1f)"),
            *GetNameSafe(GetOwner()), *GetNameSafe(PendingHit.HitResult.Attacker.Get()),
            *PendingHit.HitResult.SkillHitRowName.ToString(), PendingHit.QueryTime - PerfectGuardStartTime, StaminaDamage);
    }
}

void UROPPendingHitComponent::ExecutePerfectGuardCue(const FPendingHit& PendingHit) const
{
    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
    if (nullptr == ASC)
    {
        return;
    }

    // 피격 FX Cue에 퍼펙트 가드 표시를 실어 보냄 -> FX·소리는 표의 PerfectGuard / FuryAttack 행, 카메라 흔들림은 막은 본인만
    FGameplayCueParameters CueParameters;
    PendingHit.HitResult.SetCueParameters(CueParameters);
    CueParameters.GameplayEffectLevel = static_cast<int32>(PendingHit.SkillHitRow ? PendingHit.SkillHitRow->HitFxLevel : EROPHitFxLevel::Medium);

    const bool bFuryAttack = (nullptr != PendingHit.SkillHitRow) && PendingHit.SkillHitRow->bFuryAttack;
    CueParameters.AggregatedSourceTags.AddTag(bFuryAttack ? ROPGameplayTags::HitFx_Event_PerfectGuard_Fury : ROPGameplayTags::HitFx_Event_PerfectGuard);

    ASC->ExecuteGameplayCue(ROPGameplayTags::GameplayCue_Character_HitFx, CueParameters);
}

void UROPPendingHitComponent::ExecuteGuardCue(const FPendingHit& PendingHit, bool bGuardBroken) const
{
    if (nullptr == PendingHit.SkillHitRow || PendingHit.SkillHitRow->bIgnoreHitFx)
    {
        return;
    }

    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
    if (nullptr == ASC)
    {
        return;
    }

    FGameplayCueParameters CueParameters;
    PendingHit.HitResult.SetCueParameters(CueParameters);
    CueParameters.GameplayEffectLevel = static_cast<int32>(PendingHit.SkillHitRow->HitFxLevel);
    CueParameters.AggregatedSourceTags.AddTag(ROPGameplayTags::HitFx_Event_Guard);

    // 가드가 깨졌으면 표시를 덧붙임 -> 소리는 소리 표의 GuardBreak 행
    if (bGuardBroken)
    {
        CueParameters.AggregatedSourceTags.AddTag(ROPGameplayTags::HitFx_Event_Guard_Break);
    }
    // 강한 공격(Strong / Heavy)을 막음 -> 카메라 흔들림만 Strong
    else if (EROPGuardAttackType::Normal != PendingHit.SkillHitRow->GuardAttackType)
    {
        CueParameters.AggregatedSourceTags.AddTag(ROPGameplayTags::HitFx_Event_Guard_Strong);
    }

    ASC->ExecuteGameplayCue(ROPGameplayTags::GameplayCue_Character_HitFx, CueParameters);
}

bool UROPPendingHitComponent::ApplyGuardedHit(const FPendingHit& PendingHit) const
{
    const FROPItemProperty_WeaponInfo* WeaponInfo = UROPGameplayFunctionLibrary::GetEquippedWeaponInfo(GetOwner());
    const float DamageReduction = WeaponInfo ? WeaponInfo->PhysicalReduction / 100.0f : 0.0f;
    const float StaminaReduction = WeaponInfo ? WeaponInfo->GuardStaminaReduction / 100.0f : 0.0f;

    const float StaminaDamage = ApplyGuardStaminaDamage(PendingHit, StaminaReduction);

    // 가드 브레이크 : 가드를 깨는 공격 | 이번 가드로 스태미나가 0 (조건은 추정)
    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
    const float Stamina = ASC ? ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetStaminaAttribute()) : 0.0f;
    const bool bGuardBreakAttack = (nullptr != PendingHit.SkillHitRow) && PendingHit.SkillHitRow->bGuardBreakAttack;
    const bool bGuardBroken = bGuardBreakAttack || (StaminaDamage > 0.0f && Stamina <= 0.0f);

    // 임시 계산식 : 데미지 x (1 - 무기 감소율) x 관통 배율, 원래 데미지를 넘지 않음
    const float PenetrationRatio = PendingHit.SkillHitRow ? PendingHit.SkillHitRow->GuardPenetrationRatio : 1.0f;
    const float DamageScale = FMath::Clamp((1.0f - DamageReduction) * PenetrationRatio, 0.0f, 1.0f);

    float Damage = 0.0f;
    if (PendingHit.SpecHandle.IsValid())
    {
        // 원본 스펙은 그대로 두고 복사본의 데미지만 바꿈
        FGameplayEffectSpecHandle GuardSpec(new FGameplayEffectSpec(*PendingHit.SpecHandle.Data.Get()));
        Damage = GuardSpec.Data->GetSetByCallerMagnitude(ROPGameplayTags::Data_Damage, false, 0.0f) * DamageScale;

        if (Damage > 0.0f)
        {
            GuardSpec.Data->SetSetByCallerMagnitude(ROPGameplayTags::Data_Damage, Damage);

            // 실제로 줄어든 체력만큼 가드 리게인으로 쌓음
            const float OldHealth = ASC ? ASC->GetNumericAttribute(UROPAttributeSetCommon::GetHealthAttribute()) : 0.0f;
            UROPGA_ComboAttackBase::ApplyHitDamageSpec(GuardSpec, GetOwner());
            const float NewHealth = ASC ? ASC->GetNumericAttribute(UROPAttributeSetCommon::GetHealthAttribute()) : 0.0f;
            AddGuardRegainOnGuard(OldHealth - NewHealth);
        }
    }

    if (IsPendingHitDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Guarded : %s <- %s (Row : %s, Scale : %.3f, Damage : %.1f, StaminaDamage : %.1f, Stamina : %.1f%s)"),
            *GetNameSafe(GetOwner()), *GetNameSafe(PendingHit.HitResult.Attacker.Get()),
            *PendingHit.HitResult.SkillHitRowName.ToString(), DamageScale, Damage, StaminaDamage, Stamina,
            bGuardBroken ? TEXT(", Break") : TEXT(""));
    }

    return bGuardBroken;
}

float UROPPendingHitComponent::ApplyGuardStaminaDamage(const FPendingHit& PendingHit, float StaminaReduction) const
{
    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
    if (!GuardStaminaCostEffectClass || nullptr == ASC || nullptr == ASC->GetSet<UROPAttributeSetPlayer>())
    {
        return 0.0f;
    }

    const float Ratio = PendingHit.SkillHitRow ? PendingHit.SkillHitRow->GuardStaminaDamageRatio : 1.0f;
    const float StaminaDamage = GuardStaminaDamageBase * Ratio * FMath::Clamp(1.0f - StaminaReduction, 0.0f, 1.0f);
    if (StaminaDamage <= 0.0f)
    {
        return 0.0f;
    }

    const FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(GuardStaminaCostEffectClass, 1.0f, ASC->MakeEffectContext());
    if (false == SpecHandle.IsValid())
    {
        return 0.0f;
    }

    // Stamina에 더하는 GE라 음수로 넣음
    SpecHandle.Data->SetSetByCallerMagnitude(ROPGameplayTags::Data_Stat_Player_Stamina, -StaminaDamage);
    ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
    return StaminaDamage;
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

    return Connection ? Connection->AvgLag : 0.0f;
}

void UROPPendingHitComponent::OnClientMoveTimeStampReset(float ResetAmount)
{
    for (FPendingHit& PendingHit : PendingHits)
    {
        PendingHit.HitTime -= ResetAmount;
        PendingHit.QueryTime -= ResetAmount;
    }

    PerfectGuardStartTime -= ResetAmount;
    PerfectGuardLockEndTime -= ResetAmount;
}

UROPCharacterMovementComponent* UROPPendingHitComponent::GetOwnerMovementComponent() const
{
    const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
    return OwnerCharacter ? Cast<UROPCharacterMovementComponent>(OwnerCharacter->GetCharacterMovement()) : nullptr;
}