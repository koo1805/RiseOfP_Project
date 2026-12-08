// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_StaminaExhausted.h"
#include <AbilitySystemComponent.h>
#include <Abilities/Tasks/AbilityTask_WaitAttributeChangeRatioThreshold.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>
#include <GlobalDefines/ROPGameplayTags.h>

UROPGA_StaminaExhausted::UROPGA_StaminaExhausted()
{
    /* 탈진 판정과 Effect 적용은 서버에서만 한다. 태그는 Effect를 통해 클라이언트로 복제된다. */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

    /* Stamina가 0이 되었을 때 AttributeSet이 보내는 이벤트로 활성화 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Character_Stamina_Exhausted;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);
}

void UROPGA_StaminaExhausted::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!IsActive() || !ASC || !HasAuthority(&ActivationInfo))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    /* 탈진 Effect 적용 */
    if (ExhaustedEffectClass)
    {
        const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(ExhaustedEffectClass, GetAbilityLevel());
        if (SpecHandle.IsValid())
        {
            ExhaustedEffectHandle = ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
        }
    }

    /* Stamina / MaxStamina 비율이 회복 기준 이상이 될 때까지 대기.
       Task는 시작 시 현재 상태로 한 번 콜백을 보내므로(이 시점에는 기준 미달) 콜백에서 bMatchesComparison을 확인한다. */
    UAbilityTask_WaitAttributeChangeRatioThreshold* WaitRecoverTask =
        UAbilityTask_WaitAttributeChangeRatioThreshold::WaitForAttributeChangeRatioThreshold(
            this,
            UROPAttributeSetPlayer::GetStaminaAttribute(),
            UROPAttributeSetPlayer::GetMaxStaminaAttribute(),
            EWaitAttributeChangeComparison::GreaterThanOrEqualTo,
            RecoverRatio,
            false);

    if (WaitRecoverTask)
    {
        WaitRecoverTask->OnChange.AddDynamic(this, &UROPGA_StaminaExhausted::OnStaminaRatioChanged);
        WaitRecoverTask->ReadyForActivation();
    }
}

void UROPGA_StaminaExhausted::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        /* 정상 종료, 취소 모두 탈진 Effect를 제거해 태그가 남지 않게 한다 */
        RemoveExhaustedEffect();
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UROPGA_StaminaExhausted::OnStaminaRatioChanged(bool bMatchesComparison, float CurrentRatio)
{
    /* 회복 기준 이상으로 Stamina가 찼으면 탈진 종료 */
    if (bMatchesComparison && IsActive())
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}

void UROPGA_StaminaExhausted::RemoveExhaustedEffect()
{
    if (!ExhaustedEffectHandle.IsValid())
    {
        return;
    }

    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
    {
        ASC->RemoveActiveGameplayEffect(ExhaustedEffectHandle);
    }

    ExhaustedEffectHandle.Invalidate();
}
