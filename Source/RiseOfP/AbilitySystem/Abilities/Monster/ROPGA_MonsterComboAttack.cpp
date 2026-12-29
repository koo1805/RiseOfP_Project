// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_MonsterComboAttack.h"
#include <Engine/World.h>
#include <AbilitySystemGlobals.h>
#include <AbilitySystemComponent.h>
#include <MotionWarpingComponent.h>

#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <AbilitySystem/Tasks/ROPAbilityTask_Tick.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include <AbilitySystem/Defines/ROPMonsterComboStructs.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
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

    ApplySkillImmuneTags(CurrentSkill.Get());

    SetSkillWarpTarget();

    /* 스킬 몽타주의 노티파이(UseNavi 등)가 같은 대상을 쓰도록 스킬 컴포넌트에 알린다 (몽타주 재생 전에) */
    if (UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr))
    {
        MonsterSkillComponent->SetCurrentSkillTarget(SkillTarget.Get());
        MonsterSkillComponent->NotifySkillStarted(CurrentSkill.Get());
    }

    LinkChanceResults.Reset();

    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    /* 넘김 태스크가 만들어지기 전(몽타주 재생 직후)에 이미 열린 연결 구간이 있을 수 있다 */
    if (IsActive())
    {
        RefreshLinkCheckTask();
    }
}

void UROPGA_MonsterComboAttack::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        /* InstancedPerActor라 다음 발동에 남지 않게 비운다 */
        ClearSkillWarpTarget();
        if (UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr))
        {
            MonsterSkillComponent->ClearCurrentSkillTarget(SkillTarget.Get());
        }
        SkillTarget.Reset();
        ApplySkillImmuneTags(nullptr);
        CurrentSkill.Reset();

        LinkChanceResults.Reset();

        /* 연결 검사 태스크는 어빌리티 종료와 함께 끝난다. 다음 발동에 이전 태스크를 가리키지 않게 비운다 */
        LinkCheckTask = nullptr;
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
    /* 이 구간이 (다시) 열렸다 : 이 구간 연결들의 확률 기록을 지워 새로 굴리게 한다 */
    if (const TArray<FROPComboLink>* Links = GetCurrentLinks())
    {
        for (int32 LinkIndex = 0; LinkIndex < Links->Num(); ++LinkIndex)
        {
            if ((*Links)[LinkIndex].ApplyWindowTag == WindowTag)
            {
                LinkChanceResults.Remove(LinkIndex);
            }
        }
    }

    /* 구간이 열려 있는 동안 반복 검사할 태스크를 켜고, 지금 한 번 검사한다 */
    RefreshLinkCheckTask();
    TryAdvanceByLink();
}

void UROPGA_MonsterComboAttack::OnInputWindowClosed(const FGameplayTag& WindowTag)
{
    Super::OnInputWindowClosed(WindowTag);

    RefreshLinkCheckTask();
}

void UROPGA_MonsterComboAttack::OnComboAdvanced(const FName& NewAction)
{
    Super::OnComboAdvanced(NewAction);

    /* 새 동작의 구간은 아직 열리지 않았다 (열리면 OnInputWindowOpened에서 다시 켠다) */
    RefreshLinkCheckTask();
}

bool UROPGA_MonsterComboAttack::HasOpenLinkWindow() const
{
    const TArray<FROPComboLink>* Links = GetCurrentLinks();
    if (!Links)
    {
        return false;
    }

    for (const FROPComboLink& Link : *Links)
    {
        if (Link.bEnabled && !Link.InputTag.IsValid() && IsInputWindowOpen(Link.ApplyWindowTag))
        {
            return true;
        }
    }

    return false;
}

void UROPGA_MonsterComboAttack::RefreshLinkCheckTask()
{
    const bool bShouldCheck = IsActive() && HasOpenLinkWindow();

    if (bShouldCheck && !LinkCheckTask)
    {
        LinkCheckTask = UROPAbilityTask_Tick::CreateTickTask(this, LinkCheckInterval);
        if (LinkCheckTask)
        {
            LinkCheckTask->OnTick.AddUObject(this, &ThisClass::TryAdvanceByLink);
            LinkCheckTask->ReadyForActivation();

            if (UROPMonsterSkillComponent::IsDebugLogEnabled())
            {
                UE_LOG(LogROPAbility, Log, TEXT("[MonsterSkill] [%s] link check START"), *GetNameSafe(GetAvatarActorFromActorInfo()));
            }
        }
    }
    else if (!bShouldCheck && LinkCheckTask)
    {
        /* EndTask가 끝나기 전에 다시 들어오지 않게 먼저 비운다 */
        UROPAbilityTask_Tick* Task = LinkCheckTask;
        LinkCheckTask = nullptr;
        Task->EndTask();

        if (UROPMonsterSkillComponent::IsDebugLogEnabled())
        {
            UE_LOG(LogROPAbility, Log, TEXT("[MonsterSkill] [%s] link check STOP"), *GetNameSafe(GetAvatarActorFromActorInfo()));
        }
    }
}

void UROPGA_MonsterComboAttack::TryAdvanceByLink()
{
    if (!IsActive())
    {
        return;
    }

    const TArray<FROPComboLink>* Links = GetCurrentLinks();
    if (!Links)
    {
        LinkChanceResults.Reset();
        return;
    }

    /* 구간이 닫힌 연결의 확률 기록은 지운다 */
    for (auto It = LinkChanceResults.CreateIterator(); It; ++It)
    {
        if (!Links->IsValidIndex(It.Key()) || !IsInputWindowOpen((*Links)[It.Key()].ApplyWindowTag))
        {
            It.RemoveCurrent();
        }
    }

    /* 이 구간의 연결 중 입력이 없는(몬스터) 연결을 위에서부터 보고, 조건이 맞는 첫 연결로 넘긴다 */
    for (int32 LinkIndex = 0; LinkIndex < Links->Num(); ++LinkIndex)
    {
        const FROPComboLink& Link = (*Links)[LinkIndex];
        /* 꺼 둔 연결은 건너뛴다 (순번은 그대로라 확률 기록의 키는 밀리지 않는다) */
        if (!Link.bEnabled || !IsInputWindowOpen(Link.ApplyWindowTag) || Link.InputTag.IsValid())
        {
            continue;
        }

        /* 거리·각도 : 안 맞으면 다음 검사 때 다시 본다 (아직 확률은 굴리지 않는다) */
        if (!CheckLinkCondition(Link))
        {
            continue;
        }

        /* 확률 : 거리·각도가 처음 맞은 순간 한 번만 굴린다. 실패한 연결은 이 구간 동안 다시 굴리지 않는다 */
        if (!RollLinkChance(Link, LinkIndex))
        {
            continue;
        }

        /* 넘어간 뒤에는 현재 동작(연결 목록)이 바뀌므로 필요한 값은 미리 꺼내 둔다 */
        const FROPMonsterComboLinkExtension* Extension = Link.Extension.GetPtr<FROPMonsterComboLinkExtension>();
        const UROPMonsterSkillData* NextSkill = Extension ? Extension->NextSkill.Get() : nullptr;
        const FName NextAction = Link.NextAction;
        const bool bApplyNextSkillCooldown = Extension && Extension->bApplyNextSkillCooldown;

        if (TryAdvance(Link))
        {
            /* 다음 동작으로 넘어갔다 : 순번이 가리키는 연결 목록이 바뀌었으니 기록을 비운다 */
            LinkChanceResults.Reset();

            /* 지금 쓰는 스킬 = 넘어간 스킬 */
            const UROPMonsterSkillData* PrevSkill = CurrentSkill.Get();
            if (NextSkill)
            {
                CurrentSkill = NextSkill;
                ApplySkillImmuneTags(CurrentSkill.Get());
            }
            else
            {
                UE_LOG(LogROPAbility, Warning, TEXT("[%s] Monster combo : link to %s has no NextSkill (current skill stays %s)"),
                    *GetNameSafe(GetAvatarActorFromActorInfo()), *NextAction.ToString(), *GetNameSafe(PrevSkill));
            }

            if (UROPMonsterSkillComponent::IsDebugLogEnabled())
            {
                /* 넘어간 순간 대상까지의 거리와 방향 (정면 0도에서 시계 방향 0~360, 연결 조건과 같은 표기) */
                float TargetDistance = -1.f;
                float TargetAngle = -1.f;
                const AActor* Avatar = GetAvatarActorFromActorInfo();
                const AActor* Target = SkillTarget.Get();
                if (Avatar && Target)
                {
                    const FVector ToTarget2D = FVector(Target->GetActorLocation().X - Avatar->GetActorLocation().X, Target->GetActorLocation().Y - Avatar->GetActorLocation().Y, 0.f);
                    const float DeltaYaw = FMath::FindDeltaAngleDegrees(Avatar->GetActorRotation().Yaw, ToTarget2D.Rotation().Yaw);
                    TargetDistance = ToTarget2D.Size();
                    TargetAngle = DeltaYaw < 0.f ? DeltaYaw + 360.f : DeltaYaw;
                }

                UE_LOG(LogROPAbility, Log, TEXT("[MonsterSkill] [%s] link %s -> %s%s : target dist %.0f angle %.0f"),
                    *GetNameSafe(Avatar), *GetNameSafe(PrevSkill), *GetNameSafe(CurrentSkill.Get()),
                    bApplyNextSkillCooldown ? TEXT(" (apply cooldown)") : TEXT(""), TargetDistance, TargetAngle);
            }

            /* 이어진 스킬이 시작됐음을 알린다 (쿨타임을 거는지와 무관하게) */
            if (NextSkill)
            {
                if (UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(GetAvatarActorFromActorInfo()))
                {
                    MonsterSkillComponent->NotifySkillStarted(NextSkill);
                }
            }

            /* 이어진 스킬의 쿨타임 (연결에서 켠 경우만. 스킬·그룹 쿨타임만 걸고 사용 횟수는 올리지 않는다) */
            if (bApplyNextSkillCooldown && NextSkill)
            {
                if (UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(GetAvatarActorFromActorInfo()))
                {
                    MonsterSkillComponent->StartCooldown(NextSkill, MakeLinkCooldownOptions());
                }
            }

            return;
        }
    }
}

FROPSkillUseOptions UROPGA_MonsterComboAttack::MakeLinkCooldownOptions()
{
    /* 연결로 이어진 스킬 : 스킬·그룹 쿨타임만 확인하고 건다. 전역 쿨타임은 건드리지 않는다 */
    FROPSkillUseOptions Options;
    Options.bCheckCooldown = true;
    Options.bApplyCooldown = true;
    Options.bCheckGlobalCooldown = false;
    Options.bApplyGlobalCooldown = false;

    return Options;
}

bool UROPGA_MonsterComboAttack::CheckLinkCondition(const FROPComboLink& Link) const
{
    /* 확장 데이터가 없는 연결 = 조건 없음 */
    const FROPMonsterComboLinkExtension* Extension = Link.Extension.GetPtr<FROPMonsterComboLinkExtension>();
    if (!Extension)
    {
        return true;
    }

    if (!Extension->RequiredOwnerTags.IsEmpty())
    {
        const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
        if (!ASC || !ASC->HasAllMatchingGameplayTags(Extension->RequiredOwnerTags))
        {
            return false;
        }
    }

    /* 타격 결과 조건 (대상 위치와 상관없으므로 먼저 본다) */
    if (!CheckLinkHitCondition(*Extension))
    {
        return false;
    }

    const AActor* Avatar = GetAvatarActorFromActorInfo();
    const AActor* Target = SkillTarget.Get();
    if (!Avatar || !Target)
    {
        return false;
    }

    // 공격 대상의 상태 태그 검사
    if (!Extension->RequiredTargetTags.IsEmpty())
    {
        const UAbilitySystemComponent* TargetASC =
            UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);

        if (!TargetASC ||
            !TargetASC->HasAllMatchingGameplayTags(Extension->RequiredTargetTags))
        {
            return false;
        }
    }

    if (!Extension->IsTargetInRange(Avatar->GetActorLocation(), Avatar->GetActorRotation(), Target->GetActorLocation()))
    {
        return false;
    }

    /* 다음 스킬이 쿨타임 중이면 넘어가지 않는다 (스킬·그룹 쿨타임만. 전역 쿨타임은 콤보 도중이라 보지 않는다) */
    if (Extension->bCheckNextSkillCooldown && Extension->NextSkill)
    {
        const UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Avatar);
        if (MonsterSkillComponent && !MonsterSkillComponent->IsSkillReady(Extension->NextSkill, MakeLinkCooldownOptions()))
        {
            return false;
        }
    }

    return true;
}

bool UROPGA_MonsterComboAttack::CheckLinkHitCondition(const FROPMonsterComboLinkExtension& Extension) const
{
    if (!Extension.bConditionHitTarget)
    {
        return true;
    }

    /* TODO, 임시 : 퍼펙트 가드가 아직 없으므로 "퍼펙트 가드에 막혔을 때" 연결은 넘어가지 않는다.
       (조건 없이 통과시키면 식인곰 ToughHit처럼 막혔을 때만 나와야 하는 동작이 콤보 도중에 나온다)
       나머지 종류는 타격 결과를 받을 때까지 통과시킨다 */
    return Extension.HitType != EROPMonsterLinkHitType::PerfectGuard;
}

bool UROPGA_MonsterComboAttack::RollLinkChance(const FROPComboLink& Link, int32 LinkIndex)
{
    /* 확장 데이터가 없는 연결 = 확률 없음 */
    const FROPMonsterComboLinkExtension* Extension = Link.Extension.GetPtr<FROPMonsterComboLinkExtension>();
    if (!Extension)
    {
        return true;
    }

    /* 이미 굴렸으면 그 결과 */
    if (const bool* bRolledResult = LinkChanceResults.Find(LinkIndex))
    {
        return *bRolledResult;
    }

    const bool bPassed = Extension->RollChance();
    LinkChanceResults.Add(LinkIndex, bPassed);

    if (UROPMonsterSkillComponent::IsDebugLogEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("[MonsterSkill] [%s] link #%d -> %s : chance %.0f%% = %s"),
            *GetNameSafe(GetAvatarActorFromActorInfo()), LinkIndex, *Link.NextAction.ToString(), Extension->Chance, bPassed ? TEXT("pass") : TEXT("fail"));
    }

    return bPassed;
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

void UROPGA_MonsterComboAttack::ApplySkillImmuneTags(const UROPMonsterSkillData* Skill)
{
    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (nullptr == ASC)
    {
        return;
    }

    if (false == AppliedSkillImmuneTags.IsEmpty())
    {
        ASC->RemoveLooseGameplayTags(AppliedSkillImmuneTags);
        AppliedSkillImmuneTags.Reset();
    }

    if (nullptr != Skill && false == Skill->ImmuneTags.IsEmpty())
    {
        AppliedSkillImmuneTags = Skill->ImmuneTags;
        ASC->AddLooseGameplayTags(AppliedSkillImmuneTags);
    }
}
