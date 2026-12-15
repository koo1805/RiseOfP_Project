// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_MonsterComboAttack.h"
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Data/MonsterSkill/ROPMonsterSkillData.h>
#include <Character/Components/ROPMonsterSkillComponent.h>

#include <MotionWarpingComponent.h>
#include <Engine/World.h>

UROPGA_MonsterComboAttack::UROPGA_MonsterComboAttack()
{
    /* 서버의 AI가 판단하고 서버에서만 실행한다 (몽타주는 ASC가 클라이언트로 복제) */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

    /* 발동 : Event.Ability.MonsterSkill 이벤트 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Ability_MonsterSkill;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);
}

FGameplayEventData UROPGA_MonsterComboAttack::MakeSkillEventData(const UROPMonsterSkillData* Skill, AActor* Target)
{
    FGameplayEventData EventData;
    EventData.EventTag = ROPGameplayTags::Event_Ability_MonsterSkill;
    EventData.Target = Target;
    EventData.OptionalObject = Skill;

    return EventData;
}

void UROPGA_MonsterComboAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{

    SkillTarget = TriggerEventData ? const_cast<AActor*>(TriggerEventData->Target.Get()) : nullptr;
    CurrentSkill = TriggerEventData ? Cast<UROPMonsterSkillData>(TriggerEventData->OptionalObject.Get()) : nullptr;
    SetSkillWarpTarget();

    WindowChanceStates.Reset();

    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    /* 실제로 시작했으면(몽타주 재생됨) 스킬 쿨타임을 건다 */
    if (IsActive())
    {
        const AActor* Avatar = GetAvatarActorFromActorInfo();
        if (UROPMonsterSkillComponent* SkillComp = Avatar ? Avatar->FindComponentByClass<UROPMonsterSkillComponent>() : nullptr)
        {
            SkillComp->StartCooldown(CurrentSkill.Get());
        }
        /* 구간이 열려 있을 때까지 반복. */
        if (UWorld* World = GetWorld())
        {
            World->GetTimerManager().SetTimer(
                LinkCheckTimer,
                this,
                &ThisClass::CheckLinks,
                0.05f,
                true
            );
        }
    }
}

void UROPGA_MonsterComboAttack::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        /* InstancedPerActor라 다음 발동에 남지 않게 비운다 */
        ClearSkillWarpTarget();
        SkillTarget.Reset();
        CurrentSkill.Reset();

        WindowChanceStates.Reset();

        /* 타이머 초기화 */
        if (UWorld* World = GetWorld())
        {
            World->GetTimerManager().ClearTimer(LinkCheckTimer);
        }
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

FName UROPGA_MonsterComboAttack::ResolveStartAction(const FGameplayEventData* TriggerEventData, const FROPComboData& ComboData, const FGameplayTagContainer& OwnerTags) const
{
    const UROPMonsterSkillData* Skill = TriggerEventData ? Cast<UROPMonsterSkillData>(TriggerEventData->OptionalObject.Get()) : nullptr;
    const FName StartAction = Skill ? Skill->ActionName : NAME_None;
    if (StartAction.IsNone())
    {
        UE_LOG(LogROPAbility, Warning, TEXT("[%s] Monster combo : no skill data (or empty ActionName) in event data"), *GetNameSafe(GetAvatarActorFromActorInfo()));
    }

    return StartAction;
}

void UROPGA_MonsterComboAttack::OnInputWindowOpened(const FGameplayTag& WindowTag)
{
    WindowChanceStates.FindOrAdd(WindowTag) = FLinkChanceState{};

    CheckLinks();
}

void UROPGA_MonsterComboAttack::CheckLinks()
{
    if (!IsActive())
    {
        return;
    }

    // 닫힌 Window의 확률 기록만 제거
    for (auto It = WindowChanceStates.CreateIterator(); It; ++It)
    {
        if (!IsInputWindowOpen(It.Key()))
        {
            It.RemoveCurrent();
        }
    }

    const TArray<FROPComboLink>* Links = GetCurrentLinks();
    if (!Links)
    {
        return;
    }

    /* 이 구간의 연결 중 입력이 없는(몬스터) 연결을 위에서부터 보고, 조건이 맞는 첫 연결로 넘긴다 */
    for (const FROPComboLink& Link : *Links)
    {
        if (!IsInputWindowOpen(Link.ApplyWindowTag) || Link.InputTag.IsValid())
        {
            continue;
        }
        /* 거리 실패 시에는 다시 검사 가능, 확률 실패 시에는 재검사 하지 않는다. */
        if (!CheckLinkCondition(Link))
        {
            continue;
        }

        if (TryAdvance(Link))
        {
            return;
        }
    }
}

bool UROPGA_MonsterComboAttack::CheckLinkCondition(const FROPComboLink& Link)
{
    const FROPComboLinkCondition& Condition = Link.Condition;
    if (!Condition.bEnabled)
    {
        return true;
    }

    const AActor* Avatar = GetAvatarActorFromActorInfo();
    const AActor* Target = SkillTarget.Get();
    if (!Avatar || !Target)
    {
        return false;
    }

    /* 거리, 각도 실패: 다음 타이머 검사에서 재확인한다. */
    if (!Condition.IsTargetInRange(Avatar->GetActorLocation(), Avatar->GetActorRotation(), Target->GetActorLocation()))
    {
        return false;
    }

    /* 범위 검사에 성공했다면 확률을 계산한다. */
    /* 현재 태그가 확률 계산을 하지 않았다면 true로 변경한다. */
    FLinkChanceState& State = WindowChanceStates.FindOrAdd(Link.ApplyWindowTag);
    if (!State.bChanceChecked)
    {
        State.bChanceChecked = true;
        State.bChancePassed = Condition.RollChance();
    }

    /* 이미 추첨했다면 결과 반환. */
    return State.bChancePassed;

}

void UROPGA_MonsterComboAttack::SetSkillWarpTarget()
{
    const AActor* Target = SkillTarget.Get();
    UMotionWarpingComponent* MotionWarpingComp = UROPGameplayFunctionLibrary::GetMotionWarpingComponent(GetAvatarActorFromActorInfo());
    if (!MotionWarpingComp || SkillWarpTargetName.IsNone())
    {
        return;
    }

    /* 대상이 없으면 이전 스킬의 대상이 남지 않게 지운다 (워핑 노티파이는 대상이 없으면 아무것도 안 함) */
    if (!Target || !Target->GetRootComponent())
    {
        MotionWarpingComp->RemoveWarpTarget(SkillWarpTargetName);
        return;
    }

    /* 대상 액터를 따라간다 (원작 RotateTrackingFullHomingUse: 구간 동안 계속 추적) */
    MotionWarpingComp->AddOrUpdateWarpTargetFromComponent(SkillWarpTargetName, Target->GetRootComponent(), NAME_None, true,
        EWarpTargetLocationOffsetDirection::TargetsForwardVector, FVector::ZeroVector, FRotator::ZeroRotator);
}

void UROPGA_MonsterComboAttack::ClearSkillWarpTarget()
{
    if (UMotionWarpingComponent* MotionWarpingComp = UROPGameplayFunctionLibrary::GetMotionWarpingComponent(GetAvatarActorFromActorInfo()))
    {
        if (!SkillWarpTargetName.IsNone())
        {
            MotionWarpingComp->RemoveWarpTarget(SkillWarpTargetName);
        }
    }
}
