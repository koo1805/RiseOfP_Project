// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_MonsterComboAttack.h"
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <MotionWarpingComponent.h>
#include <Data/MonsterSkill/ROPMonsterSkillData.h>
#include <Character/Components/ROPMonsterSkillComponent.h>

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

    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    /* 실제로 시작했으면(몽타주 재생됨) 스킬 쿨타임을 건다 */
    if (IsActive())
    {
        const AActor* Avatar = GetAvatarActorFromActorInfo();
        if (UROPMonsterSkillComponent* SkillComp = Avatar ? Avatar->FindComponentByClass<UROPMonsterSkillComponent>() : nullptr)
        {
            SkillComp->StartCooldown(CurrentSkill.Get());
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
    const TArray<FROPComboLink>* Links = GetCurrentLinks();
    if (!Links)
    {
        return;
    }

    /* 이 구간의 연결 중 입력이 없는(몬스터) 연결을 위에서부터 보고, 조건이 맞는 첫 연결로 넘긴다 */
    for (const FROPComboLink& Link : *Links)
    {
        if (Link.ApplyWindowTag != WindowTag || Link.InputTag.IsValid())
        {
            continue;
        }

        if (!CheckLinkCondition(Link))
        {
            continue;
        }

        TryAdvance(Link);
        return;
    }
}

bool UROPGA_MonsterComboAttack::CheckLinkCondition(const FROPComboLink& Link) const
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

    if (!Condition.IsTargetInRange(Avatar->GetActorLocation(), Avatar->GetActorRotation(), Target->GetActorLocation()))
    {
        return false;
    }

    return Condition.RollChance();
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
