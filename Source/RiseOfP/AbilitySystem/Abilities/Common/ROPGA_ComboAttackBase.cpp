// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_ComboAttackBase.h"
#include <AbilitySystemComponent.h>
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <Animation/AnimInstance.h>
#include <Animation/AnimMontage.h>
#include <AbilitySystem/Tasks/ROPAbilityTask_AdvanceCombo.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <Data/ActionGroup/ROPActionGroupData.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <AbilitySystem/Defines/ROPComboNetDebug.h>

#include <AbilitySystem/Tasks/ROPAbilityTask_HitTrace.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <AbilitySystemGlobals.h>
#include <GameplayEffect.h>
#include <Character/Components/ROPHurtboxComponent.h>
#include <Data/HitZone/ROPHitZoneData.h>
#include <Data/SkillHit/ROPSkillHitRow.h>

UROPGA_ComboAttackBase::UROPGA_ComboAttackBase()
{
    /* 어빌리티 식별 태그 */
    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_Attack_Combo));

    /* 어빌리티 실행 동안 지정되는 상태 태그.
       이동 컴포넌트가 State.UseAbility를 감시해서 가드 / 질주 상태를 끈다. (UROPCharacterMovementComponent::BindAbilitySystem) */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_UseAbility_Attack);

    /* 행동(무기 교체 등) 중이거나 다른 전신 어빌리티 실행 중에는 발동하지 않는다 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Action);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_UseAbility);

    /* 조작 중인 클라이언트에서 바로 몽타주를 재생하고 서버가 확정한다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
}

void UROPGA_ComboAttackBase::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    /* 시작 동작 (플레이어 : 시작 입력과 캐릭터 태그, 클라이언트와 서버가 같은 결과를 얻는다 / 몬스터 : 이벤트로 받은 이름) */
    const FROPComboData* ComboData = GetComboData();
    const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();

    FGameplayTagContainer OwnerTags;
    if (ASC)
    {
        ASC->GetOwnedGameplayTags(OwnerTags);
    }

    const FName StartAction = ComboData ? ResolveStartAction(TriggerEventData, *ComboData, OwnerTags) : NAME_None;
    if (StartAction.IsNone())
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    if (!PlayComboMontage(StartAction))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    /* 넘김 태스크. 서버에서는 활성화 시 먼저 도착해 있던 넘김 요청을 바로 처리할 수 있으므로 몽타주 재생 뒤에 만든다 */
    AdvanceComboTask = UROPAbilityTask_AdvanceCombo::CreateAdvanceComboTask(this, StartAction);
    if (!AdvanceComboTask)
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    AdvanceComboTask->OnAdvanced.AddUObject(this, &ThisClass::HandleComboAdvanced);
    AdvanceComboTask->OnRejected.AddUObject(this, &ThisClass::HandleComboRejected);
    AdvanceComboTask->OnInputWindowOpened.AddUObject(this, &ThisClass::HandleInputWindowOpened);
    AdvanceComboTask->ReadyForActivation();

    /* 공격 판정 태스크 (서버만) -> 플레이어 콤보는 클라이언트에서도 돌지만 판정은 서버에서만 한다 */
    if (ActorInfo && ActorInfo->IsNetAuthority())
    {
        HitTraceTask = UROPAbilityTask_HitTrace::CreateHitTraceTask(this);
        if (HitTraceTask)
        {
            HitTraceTask->OnHit.AddUObject(this, &ThisClass::HandleHitTrace);
            HitTraceTask->ReadyForActivation();
        }
    }
}

void UROPGA_ComboAttackBase::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("EndAbility cancelled=%d"), bWasCancelled ? 1 : 0);

        /* 태스크는 어빌리티 종료와 함께 끝난다. InstancedPerActor라 다음 발동에 이전 태스크를 가리키지 않게 비운다 */
        AdvanceComboTask = nullptr;
        ComboMontageTask = nullptr;
        HitTraceTask = nullptr;
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

FName UROPGA_ComboAttackBase::ResolveStartAction(const FGameplayEventData* TriggerEventData, const FROPComboData& ComboData, const FGameplayTagContainer& OwnerTags) const
{
    return ComboData.FindStartAction(GetStartInputTag(TriggerEventData), OwnerTags);
}

bool UROPGA_ComboAttackBase::TryAdvance(const FROPComboLink& Link)
{
    return AdvanceComboTask && AdvanceComboTask->RequestAdvance(Link);
}

const TArray<FROPComboLink>* UROPGA_ComboAttackBase::GetCurrentLinks() const
{
    return AdvanceComboTask ? AdvanceComboTask->GetCurrentLinks() : nullptr;
}

const FROPComboData* UROPGA_ComboAttackBase::GetComboData() const
{
    const UROPActionGroupComponent* ActionGroupComponent = UROPGameplayFunctionLibrary::GetActionGroupComponent(GetAvatarActorFromActorInfo());
    const UROPActionGroupData* ActionGroup = ActionGroupComponent ? ActionGroupComponent->GetCurrentActionGroup() : nullptr;

    return ActionGroup ? &ActionGroup->ComboData : nullptr;
}

bool UROPGA_ComboAttackBase::IsInputWindowOpen(const FGameplayTag& WindowTag) const
{
    return AdvanceComboTask && AdvanceComboTask->IsInputWindowOpen(WindowTag);
}

void UROPGA_ComboAttackBase::HandleInputWindowOpened(const FGameplayTag& WindowTag)
{
    OnInputWindowOpened(WindowTag);
}

void UROPGA_ComboAttackBase::HandleHitTrace(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow)
{
    ApplyHitDamage(HitResult, SkillHitRow);
}

void UROPGA_ComboAttackBase::ApplyHitDamage(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow)
{
    if (!HitDamageEffectClass)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("[%s] HitDamageEffectClass is not set"), *GetName());
        return;
    }

    AActor* Target = HitResult.Target.Get();
    UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
    UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
    if (!SourceASC || !TargetASC)
    {
        return;
    }

    /* 임시 데미지 = 공격력 x 히트 데이터 물리 배율 x 부위 데미지 배율 (방어력,저항,속성은 5단계 Execution에서) */
    const float AttackPower = SourceASC->GetNumericAttribute(UROPAttributeSetCommon::GetAttackPowerAttribute());
    const float HitDataRatio = SkillHitRow ? SkillHitRow->PhysicalDamageRatio : 1.f;

    float HitZoneMultiplier = 1.f;
    if (const UROPHurtboxComponent* Hurtbox = Target->FindComponentByClass<UROPHurtboxComponent>())
    {
        HitZoneMultiplier = Hurtbox->ResolveHitZone(HitResult.HitBone).DamageMultiplier;
    }

    const float Damage = AttackPower * HitDataRatio * HitZoneMultiplier;
    if (Damage <= 0.f)
    {
        return;
    }

    /* 어빌리티가 만드는 스펙 : Context에 가해자(Owner) | 피해를 낸 것(Avatar) | 이 어빌리티가 들어간다 */
    const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(HitDamageEffectClass, GetAbilityLevel());
    if (!SpecHandle.IsValid())
    {
        return;
    }

    SpecHandle.Data->SetSetByCallerMagnitude(ROPGameplayTags::Data_Damage, Damage);

    /* 데미지 타입 태그 -> 사망 이벤트의 InstigatorTags로 전달된다 */
    if (SkillHitRow)
    {
        if (SkillHitRow->PhysicalDamageType.IsValid())
        {
            SpecHandle.Data->AddDynamicAssetTag(SkillHitRow->PhysicalDamageType);
        }

        if (SkillHitRow->ElementDamageType.IsValid())
        {
            SpecHandle.Data->AddDynamicAssetTag(SkillHitRow->ElementDamageType);
        }
    }

    SourceASC->ApplyGameplayEffectSpecToTarget(*SpecHandle.Data.Get(), TargetASC);
}

bool UROPGA_ComboAttackBase::PlayComboMontage(const FName& ActionName, const FName& StartSection)
{
    UAnimMontage* Montage = FindActionMontage(ActionName);
    if (!Montage)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("[%s] Combo montage '%s' not found"), *GetName(), *ActionName.ToString());
        return false;
    }

    /* 이전 몽타주의 대기를 먼저 끝낸다. 새 몽타주가 재생되면 이전 몽타주는 "중단됨"으로 보고되는데,
       그 신호로 어빌리티가 끝나지 않게 하기 위함이다. (EndTask는 몽타주 자체를 멈추지 않는다) */
    if (ComboMontageTask)
    {
        /* 이 어빌리티로 오는 연결을 먼저 끊는다. 끝낸 태스크가 뒤늦게 신호를 내더라도 받지 않는다 */
        ComboMontageTask->OnCompleted.RemoveAll(this);
        ComboMontageTask->OnBlendOut.RemoveAll(this);
        ComboMontageTask->OnInterrupted.RemoveAll(this);
        ComboMontageTask->OnCancelled.RemoveAll(this);

        ComboMontageTask->EndTask();
        ComboMontageTask = nullptr;
    }

    ComboMontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Montage, ComboMontagePlayRate, StartSection);
    if (!ComboMontageTask)
    {
        return false;
    }

    ComboMontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnComboMontageFinished);
    ComboMontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnComboMontageFinished);
    ComboMontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnComboMontageCancelled);
    ComboMontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnComboMontageCancelled);
    ComboMontageTask->ReadyForActivation();

    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("PlayMontage action=%s section=%s"), *ActionName.ToString(), *StartSection.ToString());

    return true;
}

void UROPGA_ComboAttackBase::HandleComboAdvanced(const FName& NextAction)
{
    /* 연결의 시작 섹션부터 재생한다 (원작 LinkSkillStartSectionOverride, 예: Link1) */
    const FName StartSection = AdvanceComboTask ? AdvanceComboTask->GetCurrentStartSection() : NAME_None;
    if (!PlayComboMontage(NextAction, StartSection))
    {
        CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
        return;
    }

    OnComboAdvanced(NextAction);
}

void UROPGA_ComboAttackBase::HandleComboRejected()
{
    /* 서버가 클라이언트의 넘김을 받아들이지 않았다. 서버에서 취소하면 클라이언트로 복제되어
       클라이언트가 먼저 재생한 다음 몽타주도 함께 멈춘다. (정상 플레이에서는 나오지 않아야 한다) */
    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("ComboRejected -> CancelAbility"));
    CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
}

void UROPGA_ComboAttackBase::OnComboMontageFinished()
{
    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("MontageFinished (completed / blend out)"));
    EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UROPGA_ComboAttackBase::OnComboMontageCancelled()
{
    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("MontageCancelled (interrupted / cancelled)"));
    CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
}
