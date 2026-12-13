// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPMonsterSkillComponent.h"
#include <Engine/World.h>
#include <Data/MonsterSkill/ROPMonsterSkillSetData.h>
#include <Data/MonsterSkill/ROPMonsterSkillData.h>

UROPMonsterSkillComponent::UROPMonsterSkillComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(false);
}

bool UROPMonsterSkillComponent::IsSkillReady(const UROPMonsterSkillData* Skill) const
{
    if (!Skill)
    {
        return false;
    }

    const double Now = GetNow();
    const double* ReadyTime = SkillReadyTimes.Find(Skill);

    /* 개별 쿨타임 */
    if (ReadyTime && Now < *ReadyTime)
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

    /* 글로벌 쿨타임 */
    if (Skill->bUseGlobalCooldown && Now < GlobalReadyTime)
    {
        return false;
    }

    return true;
}

bool UROPMonsterSkillComponent::IsSkillGlobalReady() const
{
    const double Now = GetNow();

    /* 글쿨 체크 */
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
    const float NewMaxLocation) const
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
    if (SkillComp && !SkillComp->IsSkillReady(Candidate->Skill))
    {
        return false;
    }

    return true;
}

void UROPMonsterSkillComponent::InitializedSkillCooldown(const UROPMonsterSkillData* Skill)
{
    if (!Skill)
    {
        return;
    }

    const double Now = GetNow();

    /* 처음 검사하는 스킬 : 초기 쿨타임 시작 */
    const double* ReadyTime = SkillReadyTimes.Find(Skill);
    if (!ReadyTime)
    {
        const double Initial = FMath::FRandRange(Skill->InitialCooldownMin, Skill->InitialCooldownMax);
        ReadyTime = &SkillReadyTimes.Add(Skill, Now + Initial);
    }
}

void UROPMonsterSkillComponent::StartCooldown(const UROPMonsterSkillData* Skill)
{
    if (!Skill)
    {
        return;
    }

    const double Now = GetNow();
    SkillReadyTimes.Add(Skill, Now + FMath::FRandRange(Skill->CooldownMin, Skill->CooldownMax));

    if (!Skill->SkillGroup.IsNone())
    {
        GroupReadyTimes.Add(Skill->SkillGroup, Now + FMath::FRandRange(Skill->GroupCooldownMin, Skill->GroupCooldownMax));
    }

    if (Skill->bUseGlobalCooldown)
    {
        GlobalReadyTime = Now + FMath::FRandRange(Skill->GlobalCooldownMin, Skill->GlobalCooldownMax);
    }
}

void UROPMonsterSkillComponent::SetGlobalCooldown(float Min, float Max)
{
    const double Now = GetNow();
    GlobalReadyTime = Now + FMath::FRandRange(Min, Max);
}

float UROPMonsterSkillComponent::GetRemainingCooldown(const UROPMonsterSkillData* Skill) const
{
    if (!Skill)
    {
        return 0.f;
    }

    const double Now = GetNow();
    double Latest = Now;

    if (const double* ReadyTime = SkillReadyTimes.Find(Skill))
    {
        Latest = FMath::Max(Latest, *ReadyTime);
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

void UROPMonsterSkillComponent::ResetCooldowns()
{
    SkillReadyTimes.Reset();
    GroupReadyTimes.Reset();
    GlobalReadyTime = 0.0;
}

double UROPMonsterSkillComponent::GetNow() const
{
    const UWorld* World = GetWorld();
    return World ? World->GetTimeSeconds() : 0.0;
}
