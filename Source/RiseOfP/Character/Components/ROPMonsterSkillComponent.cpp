// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPMonsterSkillComponent.h"
#include <Engine/World.h>
#include <TimerManager.h>
#include <HAL/IConsoleManager.h>
#include <GameFramework/Actor.h>
#include <AbilitySystemGlobals.h>
#include <AbilitySystemComponent.h>

#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Data/MonsterSkill/ROPMonsterSkillData.h>
#include <Data/MonsterSkill/ROPMonsterSkillSetData.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <AbilitySystem/Subsystem/ROPDamageEventSubsystem.h>

// 몬스터 스킬 디버그 로그 : 1 = 전투 시작(스킬별 초기 쿨타임)·끝, 스킬 사용(전투 시작 후 몇 초, 건 쿨타임)
static TAutoConsoleVariable<int32> CVarROPMonsterSkillDebug(
    TEXT("ROP.Debug.MonsterSkill"),
    0,
    TEXT("몬스터 스킬 쿨타임 로그 : 1 = 전투 시작(스킬별 초기 쿨타임)·끝, 스킬 사용(전투 시작 후 시각, 건 쿨타임). 서버에서 찍힌다"),
    ECVF_Default
);

UROPMonsterSkillComponent::UROPMonsterSkillComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(false);
}

void UROPMonsterSkillComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    UnregisterDamageEvent();

    ClearMonsterStateTags();
    Super::EndPlay(EndPlayReason);
}

#pragma region StateTag
bool UROPMonsterSkillComponent::AddMonsterStateTag(FGameplayTag Tag)
{
    AActor* Monster = GetOwner();
    if (!Monster || !Monster->HasAuthority() || !Tag.IsValid())
    {
        return false;
    }

    if (HasMonsterStateTag(Tag))
    {
        return true;
    }

    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Monster);
    if (!ASC)
    {
        return false;
    }

    // ASC의 태그 변경 콜백이 호출되기 전에 소유 상태를 갱신한다.
    OwnedMonsterStateTags.AddTag(Tag);
    ASC->AddLooseGameplayTag(Tag);
    return true;
}

bool UROPMonsterSkillComponent::RemoveMonsterStateTag(FGameplayTag Tag)
{
    AActor* Monster = GetOwner();
    if (!Monster || !Monster->HasAuthority() || !Tag.IsValid())
    {
        return false;
    }

    if (!HasMonsterStateTag(Tag))
    {
        return true;
    }

    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Monster);
    if (!ASC)
    {
        return false;
    }

    OwnedMonsterStateTags.RemoveTag(Tag);
    ASC->RemoveLooseGameplayTag(Tag);
    if (bInCombat)
    {
        RestartStateTimer(Tag);
    }
    return true;
}

void UROPMonsterSkillComponent::ClearMonsterStateTags()
{
    if (OwnedMonsterStateTags.IsEmpty())
    {
        return;
    }

    const FGameplayTagContainer TagsToRemove = MoveTemp(OwnedMonsterStateTags);
    if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()))
    {
        ASC->RemoveLooseGameplayTags(TagsToRemove);
    }
}
#pragma endregion

bool UROPMonsterSkillComponent::IsSkillGlobalReady() const
{
    const double Now = GetNow();

    /* 글로벌 쿨타임 체크 */
    if (Now < GlobalReadyTime)
    {
        return false;
    }

    return true;
}

// @TODO: Min, Max 거리 BT에서 설정했다면 새로 설정해주기
bool UROPMonsterSkillComponent::CanUseSkill(
    const FROPSkillCandidate* Candidate,
    const AActor* Target, 
    const float NewMinLocation,
    const float NewMaxLocation,
    const FROPSkillUseOptions& Options) const
{
    AActor* Monster = this->GetOwner();
    /* 몬스터 스킬 가져오기 */

    /* 몬스터 쿨타임 상태 (없으면 쿨타임 검사 생략) */
    UROPMonsterSkillComponent* SkillComp = Monster->FindComponentByClass<UROPMonsterSkillComponent>();

    /* 유효하지 않음 */
    if (!Candidate->Skill || Candidate->Skill->ActionName.IsNone() || Candidate->Weight <= 0)
    {
        return false;
    }

    /* 사용 거리·각도 */
    if (!Candidate->Skill->IsTargetInRange(Monster->GetActorLocation(), Monster->GetActorRotation(), Target->GetActorLocation()))
    {
        return false;
    }

    /* 스킬·그룹·전역 쿨타임 */
    if (SkillComp && !SkillComp->IsSkillReady(Candidate->Skill, Options))
    {
        return false;
    }

    return true;
}

bool UROPMonsterSkillComponent::IsSkillReady(const UROPMonsterSkillData* Skill, const FROPSkillUseOptions& Options) const
{
    if (!Skill)
    {
        return false;
    }

    const double Now = GetNow();
    const FROPMonsterSkillRuntime* Runtime = FindRuntime(Skill);

    if (Options.bCheckCooldown)
    {
        /* 개별 쿨타임 (테이블에 없으면 걸린 적이 없는 것) */
        if (Runtime && Now < Runtime->ReadyTime)
        {
            return false;
        }

        /* 그룹 쿨타임 */
        if (!Skill->SkillGroup.IsNone())
        {
            if (const double* GroupTime = GroupReadyTimes.Find(Skill->SkillGroup); GroupTime && Now < *GroupTime)
            {
                return false;
            }
        }
    }

    /* 글로벌 쿨타임 */
    if (Options.bCheckGlobalCooldown && Skill->bUseGlobalCooldown && Now < GlobalReadyTime)
    {
        return false;
    }

    return true;
}

bool UROPMonsterSkillComponent::MatchesSkillRange(const UROPMonsterSkillData* Skill, const AActor* Target,
    bool bCheckMin, bool bCheckMax, bool bCheckAngle) const
{
    const AActor* Owner = GetOwner();
    return IsValid(Owner) && IsValid(Target) && IsValid(Skill)
        && UROPGameplayFunctionLibrary::IsTargetInRange(
            Owner->GetActorLocation(), Owner->GetActorRotation(), Target->GetActorLocation(),
            bCheckMin ? Skill->DistanceMin : 0.f, bCheckMax ? Skill->DistanceMax : 0.f,
            bCheckAngle ? Skill->AngleStart : 0.f, bCheckAngle ? Skill->AngleEnd : 0.f);
}


bool UROPMonsterSkillComponent::IsChosenSkillInRange(const AActor* Target,
    bool bCheckMin, bool bCheckMax, bool bCheckAngle) const
{
    return HasChosenSkillFor(Target)
        && MatchesSkillRange(ChosenSkill.Skill, Target, bCheckMin, bCheckMax, bCheckAngle);
}

bool UROPMonsterSkillComponent::ChooseSkill(const FGameplayTag& ListTag, const AActor* Target,
    const FROPSkillUseOptions& Options, bool bCheckRange, bool bCheckAngle)
{
    const bool bReselect = bCheckRange || bCheckAngle;
    if (!bReselect && HasChosenSkillFor(Target) && ChosenListTag == ListTag
        && IsSkillReady(ChosenSkill.Skill, Options))
    {
        return true;
    }

    ClearChosenSkill();
    const TArray<FROPSkillCandidate>* List = SkillSet ? SkillSet->FindList(ListTag) : nullptr;
    if (!List || !IsValid(Target))
    {
        return false;
    }

    // 최초 선택은 접근 전에 유지하고, 재선택 시에만 지정한 조건으로 후보를 거른다.
    TArray<const FROPSkillCandidate*, TInlineAllocator<8>> Candidates;
    float TotalWeight = 0.f;
    for (const FROPSkillCandidate& Candidate : *List)
    {
        if (Candidate.Skill && !Candidate.Skill->ActionName.IsNone() && Candidate.Weight > 0
            && IsSkillReady(Candidate.Skill, Options)
            && (!bReselect || MatchesSkillRange(Candidate.Skill, Target, bCheckRange, bCheckRange, bCheckAngle)))
        {
            Candidates.Add(&Candidate);
            TotalWeight += Candidate.Weight;
        }
    }
    if (Candidates.IsEmpty())
    {
        return false;
    }

    float Roll = FMath::FRandRange(0.f, TotalWeight);
    ChosenSkill = *Candidates.Last();
    for (const FROPSkillCandidate* Candidate : Candidates)
    {
        Roll -= Candidate->Weight;
        if (Roll <= 0.f)
        {
            ChosenSkill = *Candidate;
            break;
        }
    }
    ChosenTarget = Target;
    ChosenListTag = ListTag;
    return true;
}

void UROPMonsterSkillComponent::ClearChosenSkill()
{
    ++ChoiceRevision;
    ChosenSkill = FROPSkillCandidate{};
    ChosenTarget.Reset();
    ChosenListTag = FGameplayTag();
}

const FROPSkillCandidate* UROPMonsterSkillComponent::PickFromList(const FGameplayTag& ListTag, const AActor* Target, const FROPSkillUseOptions& Options) const
{
    const TArray<FROPSkillCandidate>* List = SkillSet ? SkillSet->FindList(ListTag) : nullptr;
    if (!List || !Target)
    {
        return nullptr;
    }

    /* 쓸 수 있는 후보만 모은다 */
    TArray<const FROPSkillCandidate*, TInlineAllocator<8>> UsableCandidates;
    float TotalWeight = 0.f;
    for (const FROPSkillCandidate& Candidate : *List)
    {
        if (CanUseSkill(&Candidate, Target, 0.f, 0.f, Options))
        {
            UsableCandidates.Add(&Candidate);
            TotalWeight += Candidate.Weight;
        }
    }

    if (UsableCandidates.IsEmpty())
    {
        return nullptr;
    }

    /* 가중치 추첨 */
    float Roll = FMath::FRandRange(0.f, TotalWeight);
    for (const FROPSkillCandidate* Candidate : UsableCandidates)
    {
        Roll -= Candidate->Weight;
        if (Roll <= 0.f)
        {
            return Candidate;
        }
    }
    return UsableCandidates.Last();
}

bool UROPMonsterSkillComponent::HasUsableSkillInList(const FGameplayTag& ListTag, const AActor* Target, const FROPSkillUseOptions& Options) const
{
    const TArray<FROPSkillCandidate>* List = SkillSet ? SkillSet->FindList(ListTag) : nullptr;
    if (!List || !Target)
    {
        return false;
    }

    for (const FROPSkillCandidate& Candidate : *List)
    {
        if (CanUseSkill(&Candidate, Target, 0.f, 0.f, Options))
        {
            return true;
        }
    }
    return false;
}

void UROPMonsterSkillComponent::SetGlobalCooldown(float Min, float Max)
{
    /* 남은 전역 쿨타임이 더 길면 그대로 둔다 (짧은 값으로 덮어써서 줄어들지 않게) */
    GlobalReadyTime = FMath::Max(GlobalReadyTime, GetNow() + FMath::FRandRange(Min, Max));
    bUsedSkillSinceRest = false;

    if (IsDebugLogEnabled())
    {
        UE_LOG(LogROPCharacter, Log, TEXT("[MonsterSkill] [%s] set global cooldown (%.2f~%.2fs) : global %.2fs"),
            *GetNameSafe(GetOwner()), Min, Max, GlobalReadyTime - GetNow());
    }
}

float UROPMonsterSkillComponent::GetRemainingCooldown(const UROPMonsterSkillData* Skill) const
{
    if (!Skill)
    {
        return 0.f;
    }

    const double Now = GetNow();
    double Latest = Now;

    if (const FROPMonsterSkillRuntime* Runtime = FindRuntime(Skill))
    {
        Latest = FMath::Max(Latest, Runtime->ReadyTime);
    }
    if (const double* GroupTime = Skill->SkillGroup.IsNone() ? nullptr : GroupReadyTimes.Find(Skill->SkillGroup))
    {
        Latest = FMath::Max(Latest, *GroupTime);
    }
    if (Skill->bUseGlobalCooldown)
    {
        Latest = FMath::Max(Latest, GlobalReadyTime);
    }

    return static_cast<float>(Latest - Now);
}

double UROPMonsterSkillComponent::GetNow() const
{
    const UWorld* World = GetWorld();
    return World ? World->GetTimeSeconds() : 0.0;
}

void UROPMonsterSkillComponent::SetSkillSet(const UROPMonsterSkillSetData* InSkillSet)
{
    UnregisterDamageEvent();
    ClearMonsterStateTags();
    SkillSet = InSkillSet;

    SkillTable.Reset();
    GroupReadyTimes.Reset();
    GlobalReadyTime = 0.0;
    bInCombat = false;
    SkillUseCount = 0;
    bUsedSkillSinceRest = false;

    if (!SkillSet)
    {
        return;
    }

    /* 세트의 모든 스킬(목록 + 추가 스킬)을 테이블에 미리 넣는다 (초기 쿨타임은 BeginCombat에서) */
    TArray<const UROPMonsterSkillData*> Skills;
    SkillSet->GetAllSkills(Skills);
    for (const UROPMonsterSkillData* Skill : Skills)
    {
        FindOrAddRuntime(Skill);
    }
}

void UROPMonsterSkillComponent::BeginCombat()
{
    if (bInCombat)
    {
        return;
    }

    bInCombat = true;
    RegisterDamageEvent();
    /* 초기 타이머 실행. */
    for (const FROPTimerSetting& Timer : InitialTimers)
    {
        StartTimer(Timer.TimerName, Timer.MinTime, Timer.MaxTime);
    }

    /* 테이블의 모든 스킬에 초기 쿨타임 */
    const double Now = GetNow();
    CombatStartTime = Now;
    for (TPair<FPrimaryAssetId, FROPMonsterSkillRuntime>& Pair : SkillTable)
    {
        ApplyInitialCooldown(Pair.Value, Now);
    }

    if (IsDebugLogEnabled())
    {
        UE_LOG(LogROPCharacter, Log, TEXT("[MonsterSkill] [%s] BeginCombat : skill set %s, %d skills"),
            *GetNameSafe(GetOwner()), *GetNameSafe(SkillSet), SkillTable.Num());
        for (const TPair<FPrimaryAssetId, FROPMonsterSkillRuntime>& Pair : SkillTable)
        {
            UE_LOG(LogROPCharacter, Log, TEXT("[MonsterSkill]     %s : initial cooldown %.2fs"),
                *GetNameSafe(Pair.Value.Data), FMath::Max(0.0, Pair.Value.ReadyTime - Now));
        }
    }
}

void UROPMonsterSkillComponent::EndCombat()
{
    UnregisterDamageEvent();
    ClearMonsterStateTags();
    ClearChosenSkill();
    ResetCooldowns();
    SkillUseCount = 0;
    bUsedSkillSinceRest = false;
    bInCombat = false;
    TimerEndTimes.Reset();

    if (IsDebugLogEnabled())
    {
        UE_LOG(LogROPCharacter, Log, TEXT("[MonsterSkill] [%s] EndCombat (combat %.2fs)"),
            *GetNameSafe(GetOwner()), GetNow() - CombatStartTime);
    }
}

bool UROPMonsterSkillComponent::IsDebugLogEnabled()
{
    return CVarROPMonsterSkillDebug.GetValueOnGameThread() != 0;
}

void UROPMonsterSkillComponent::ResetCooldowns()
{
    /* 테이블의 스킬(세트)은 그대로 두고 시각만 지운다 */
    for (TPair<FPrimaryAssetId, FROPMonsterSkillRuntime>& Pair : SkillTable)
    {
        Pair.Value.ReadyTime = 0.0;
    }
    GroupReadyTimes.Reset();
    GlobalReadyTime = 0.0;
}

void UROPMonsterSkillComponent::StartCooldown(const UROPMonsterSkillData* Skill, const FROPSkillUseOptions& Options)
{
    if (!Skill)
    {
        return;
    }

    const double Now = GetNow();
    FROPMonsterSkillRuntime& Runtime = FindOrAddRuntime(Skill);

    const bool bApplyGroup = Options.bApplyCooldown && !Skill->SkillGroup.IsNone();
    const bool bApplyGlobal = Options.bApplyGlobalCooldown && Skill->bUseGlobalCooldown;

    if (Options.bApplyCooldown)
    {
        Runtime.ReadyTime = Now + FMath::FRandRange(Skill->CooldownMin, Skill->CooldownMax);
    }

    if (bApplyGroup)
    {
        GroupReadyTimes.Add(Skill->SkillGroup, Now + FMath::FRandRange(Skill->GroupCooldownMin, Skill->GroupCooldownMax));
    }

    if (IsDebugLogEnabled())
    {
        UE_LOG(LogROPCharacter, Log, TEXT("[MonsterSkill] [%s] used %s (combat +%.2fs) : %s%s"),
            *GetNameSafe(GetOwner()), *Skill->GetName(), Now - CombatStartTime,
            Options.bApplyCooldown ? *FString::Printf(TEXT("cooldown %.2fs"), Runtime.ReadyTime - Now) : TEXT("no cooldown (option off)"),
            bApplyGroup ? *FString::Printf(TEXT(", group %s"), *Skill->SkillGroup.ToString()) : TEXT(""));
    }

    /* 전역 쿨타임 (로그는 SetGlobalCooldown이 찍는다) */
    if (bApplyGlobal)
    {
        SetGlobalCooldown(Skill->GlobalCooldownMin, Skill->GlobalCooldownMax);
    }
}

void UROPMonsterSkillComponent::AddSkillUseCount()
{
    ++SkillUseCount;
    bUsedSkillSinceRest = true;

    if (IsDebugLogEnabled())
    {
        UE_LOG(LogROPCharacter, Log, TEXT("[MonsterSkill] [%s] skill use count %d"), *GetNameSafe(GetOwner()), SkillUseCount);
    }
}

void UROPMonsterSkillComponent::ResetSkillUseCount()
{
    if (IsDebugLogEnabled())
    {
        UE_LOG(LogROPCharacter, Log, TEXT("[MonsterSkill] [%s] skill use count reset (was %d)"), *GetNameSafe(GetOwner()), SkillUseCount);
    }

    SkillUseCount = 0;
}

void UROPMonsterSkillComponent::NotifySkillStarted(const UROPMonsterSkillData* Skill)
{
    if (Skill)
    {
        OnSkillStarted.Broadcast(Skill);
    }
}

void UROPMonsterSkillComponent::SetCurrentSkillTarget(AActor* InTarget)
{ 
    CurrentSkillTarget = InTarget; 
}

void UROPMonsterSkillComponent::ClearCurrentSkillTarget(const AActor* InTarget)
{
    /* 다른 스킬이 이미 새 대상을 넣었다면 지우지 않는다 (콤보 어빌리티가 끝나기 전에 다음 스킬이 시작된 경우) */
    if (CurrentSkillTarget.Get() == InTarget)
    {
        CurrentSkillTarget.Reset();
    }
}

void UROPMonsterSkillComponent::ApplyInitialCooldown(FROPMonsterSkillRuntime& Runtime, double Now) const
{
    const UROPMonsterSkillData* Skill = Runtime.Data;
    if (!Skill || Skill->InitialCooldownMax <= 0.f)
    {
        return;
    }

    const double InitialReadyTime = Now + FMath::FRandRange(Skill->InitialCooldownMin, Skill->InitialCooldownMax);
    Runtime.ReadyTime = FMath::Max(Runtime.ReadyTime, InitialReadyTime);
}

FPrimaryAssetId UROPMonsterSkillComponent::MakeSkillKey(const UROPMonsterSkillData* Skill)
{
    return Skill ? Skill->GetPrimaryAssetId() : FPrimaryAssetId();
}

const FROPMonsterSkillRuntime* UROPMonsterSkillComponent::FindRuntime(const UROPMonsterSkillData* Skill) const
{
    return Skill ? SkillTable.Find(MakeSkillKey(Skill)) : nullptr;
}

FROPMonsterSkillRuntime& UROPMonsterSkillComponent::FindOrAddRuntime(const UROPMonsterSkillData* Skill)
{
    FROPMonsterSkillRuntime& Runtime = SkillTable.FindOrAdd(MakeSkillKey(Skill));
    Runtime.Data = Skill;
    return Runtime;
}


void UROPMonsterSkillComponent::RestartStateTimer(FGameplayTag RemovedTag)
{
    for (const FROPStateTimerRule& Rule : StateTimers)
    {
        /* 태그와 타이머 조합이 틀리면 건너뛰기 */
        if (Rule.StateTimerRestartTag != RemovedTag)
        {
            continue;
        }
        for (const FROPTimerSetting& Timer : Rule.Timers)
        {
            StartTimer(Timer.TimerName, Timer.MinTime, Timer.MaxTime);
        }
    }
}

void UROPMonsterSkillComponent::StartTimer(
    FName TimerName, float MinTime, float MaxTime)
{
    if (TimerName.IsNone() ||
        MinTime < 0.f ||
        MaxTime <= 0.f ||
        MinTime > MaxTime)
    {
        return;
    }

    const float Duration = FMath::FRandRange(MinTime, MaxTime);

    // 확인하고자 하는 이후 시간을 기록한다. 
    TimerEndTimes.Add(TimerName, GetNow() + Duration);
}

void UROPMonsterSkillComponent::ClearTimer(FName TimerName)
{
    TimerEndTimes.Remove(TimerName);
}

bool UROPMonsterSkillComponent::HasTimer(FName TimerName) const
{
    return TimerEndTimes.Contains(TimerName);
}

bool UROPMonsterSkillComponent::IsTimerElapsed(FName TimerName) const
{
    const double* EndTime = TimerEndTimes.Find(TimerName);

    // 시간이 넘었는지 확인한다. 
    return EndTime && GetNow() >= *EndTime;
}

double UROPMonsterSkillComponent::GetRemainingTime(FName TimerName) const
{
    const double* EndTime = TimerEndTimes.Find(TimerName);

    return EndTime
        ? FMath::Max(0.0, *EndTime - GetNow())
        : 0.0;
}

#pragma region TakeDamage

void UROPMonsterSkillComponent::RegisterDamageEvent()
{
    if (!bUseTakeDamage || DamageEventHandle.IsValid())
    {
        return;
    }

    if (!GetOwner() || !GetOwner()->HasAuthority())
    {
        return;
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    UROPDamageEventSubsystem* DamageSubsystem =
        World->GetSubsystem<UROPDamageEventSubsystem>();

    if (DamageSubsystem)
    {
        // 피해 확정 시 호출. 
        DamageEventHandle = DamageSubsystem->OnDamageApplied.AddUObject(this, &ThisClass::HandleDamageApplied);
    }
}

void UROPMonsterSkillComponent::UnregisterDamageEvent()
{
    if (UWorld* World = GetWorld())
    {
        if (UROPDamageEventSubsystem* DamageSubsystem =
            World->GetSubsystem<UROPDamageEventSubsystem>())
        {
            DamageSubsystem->OnDamageApplied.Remove(DamageEventHandle);
        }

        World->GetTimerManager().ClearTimer(TakeDamageTimerHandle);
    }

    DamageEventHandle.Reset();
}

void UROPMonsterSkillComponent::HandleDamageApplied(const FROPDamageEvent& DamageEvent)
{
    // 자신이 피해를 받은 경우만 처리
    if (DamageEvent.Target != GetOwner() || DamageEvent.Damage <= 0.f)
    {
        return;
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    // 피격 상태 부여
    if (!AddMonsterStateTag(ROPGameplayTags::State_Monster_TakeDamage))
    {
        return;
    }

    // 다시 피격되면 유지 시간 갱신
    World->GetTimerManager().SetTimer(
        TakeDamageTimerHandle,
        this,
        &ThisClass::ClearTakeDamageTag,
        TakeDamageDuration,
        false);
}

void UROPMonsterSkillComponent::ClearTakeDamageTag()
{
    RemoveMonsterStateTag(ROPGameplayTags::State_Monster_TakeDamage);
}
#pragma endregion
