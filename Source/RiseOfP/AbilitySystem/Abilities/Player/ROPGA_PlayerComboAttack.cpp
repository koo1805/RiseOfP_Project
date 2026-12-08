// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_PlayerComboAttack.h"
#include <AbilitySystemComponent.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include <GlobalDefines/ROPGameplayTags.h>

UROPGA_PlayerComboAttack::UROPGA_PlayerComboAttack()
{
    /* Ability 활성화 입력 트리거 지정 */
    SetActivateInputTrigger(ETriggerEvent::Started);

    /* 약 / 강 입력에 따라 시작 동작이 달라진다. 발동 입력을 서버도 알 수 있게 이벤트 데이터로 발동한다 */
    SetActivateWithInputEvent(true);
}

void UROPGA_PlayerComboAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    ReservedInputTag = FGameplayTag();
    HeldInputTags.Reset();

    /* 발동시킨 입력은 지금 눌려 있다. (발동 입력은 OnNotifyAbilityInput으로 오지 않으므로 여기서 넣는다)
       강공격으로 시작해 곧바로 떼면 차지 구간이 열릴 때 일반 강공격으로 넘어간다. */
    if (IsLocallyControlled() && TriggerEventData && TriggerEventData->EventTag.IsValid())
    {
        HeldInputTags.AddTag(TriggerEventData->EventTag);
    }

    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
}

void UROPGA_PlayerComboAttack::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        /* InstancedPerActor라 다음 발동에 남지 않게 비운다 */
        ReservedInputTag = FGameplayTag();
        HeldInputTags.Reset();
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UROPGA_PlayerComboAttack::OnNotifyAbilityInput(const FInputActionValue& InputActionValue, const FGameplayTag& InputTag, ETriggerEvent InputTrigger)
{
    Super::OnNotifyAbilityInput(InputActionValue, InputTag, InputTrigger);

    if (InputTrigger == GetInputPressedTrigger())
    {
        HeldInputTags.AddTag(InputTag);
        HandleInputPressed(InputTag);
    }
    else if (InputTrigger == GetInputReleasedTrigger())
    {
        HeldInputTags.RemoveTag(InputTag);

        /* 차지 구간 안에서 키를 떼면 일반 강공격으로 넘어간다 */
        TryChargeCancel();
    }
}

void UROPGA_PlayerComboAttack::HandleInputPressed(const FGameplayTag& InputTag)
{
    /* 현재 동작에 이 입력으로 넘어가는 연결이 없으면 무시 */
    const FROPComboLink* Link = FindPressLink(InputTag);
    if (!Link)
    {
        return;
    }

    /* 적용 구간이 열려 있으면 바로 넘긴다 */
    if (IsInputWindowOpen(Link->ApplyWindowTag))
    {
        ReservedInputTag = FGameplayTag();
        TryAdvance(*Link);
        return;
    }

    /* 예약 구간이면 기억해 둔다. 적용 구간이 열리면 OnInputWindowOpened에서 넘긴다.
       이미 기억해 둔 입력이 있으면 마지막 입력으로 바꾼다 */
    if (IsInputWindowOpen(ROPGameplayTags::InputWindow_Reserve))
    {
        ReservedInputTag = InputTag;
    }
}

FGameplayTag UROPGA_PlayerComboAttack::GetStartInputTag(const FGameplayEventData* TriggerEventData) const
{
    /* 발동시킨 입력 태그는 이벤트 데이터로 온다 (bActivateWithInputEvent).
       발동 요청과 같은 RPC로 서버에 전달되므로 클라이언트와 서버가 같은 값을 받는다. */
    if (!TriggerEventData || !TriggerEventData->EventTag.IsValid())
    {
        return FGameplayTag();
    }

    /* 클라이언트가 보낸 값이므로, 이 Ability에 실제로 지정된 입력 태그일 때만 받아들인다 */
    const FGameplayAbilitySpec* Spec = GetCurrentAbilitySpec();
    if (!Spec || !Spec->GetDynamicSpecSourceTags().HasTagExact(TriggerEventData->EventTag))
    {
        return FGameplayTag();
    }

    return TriggerEventData->EventTag;
}

void UROPGA_PlayerComboAttack::OnComboAdvanced(const FName& NewAction)
{
    Super::OnComboAdvanced(NewAction);

    /* 새 동작에서는 새로 입력을 받는다. (눌려 있는 키 정보는 그대로 둔다) */
    ReservedInputTag = FGameplayTag();
}

void UROPGA_PlayerComboAttack::OnInputWindowOpened(const FGameplayTag& WindowTag)
{
    Super::OnInputWindowOpened(WindowTag);

    /* 입력 판단은 조작 중인 머신에서만 한다 */
    if (!IsLocallyControlled())
    {
        return;
    }

    /* 차지 구간이 열렸다. 키가 이미 떼어져 있으면(짧게 누름) 일반 강공격으로 넘어간다 */
    if (WindowTag == ROPGameplayTags::InputWindow_Apply_Attack_Charge)
    {
        TryChargeCancel();
        return;
    }

    /* 기억해 둔 입력이 있고, 열린 구간이 그 연결의 적용 구간이면 넘긴다 */
    if (!ReservedInputTag.IsValid())
    {
        return;
    }

    const FROPComboLink* Link = FindPressLink(ReservedInputTag);
    if (!Link || Link->ApplyWindowTag != WindowTag)
    {
        return;
    }

    ReservedInputTag = FGameplayTag();
    TryAdvance(*Link);
}

const FROPComboLink* UROPGA_PlayerComboAttack::FindPressLink(const FGameplayTag& InputTag) const
{
    const TArray<FROPComboLink>* Links = GetCurrentLinks();
    if (!Links)
    {
        return nullptr;
    }

    for (const FROPComboLink& Link : *Links)
    {
        /* 차지 구간의 연결은 "누름"이 아니라 "떼어져 있음"으로 넘어가므로 제외한다.
           적용 구간을 지정하지 않은 연결은 넘어갈 수 없다 (데이터 오류) */
        if (Link.InputTag == InputTag &&
            Link.ApplyWindowTag.IsValid() &&
            Link.ApplyWindowTag != ROPGameplayTags::InputWindow_Apply_Attack_Charge)
        {
            return &Link;
        }
    }

    return nullptr;
}

const FROPComboLink* UROPGA_PlayerComboAttack::FindChargeLink() const
{
    const TArray<FROPComboLink>* Links = GetCurrentLinks();
    if (!Links)
    {
        return nullptr;
    }

    for (const FROPComboLink& Link : *Links)
    {
        if (Link.ApplyWindowTag == ROPGameplayTags::InputWindow_Apply_Attack_Charge)
        {
            return &Link;
        }
    }

    return nullptr;
}

void UROPGA_PlayerComboAttack::TryChargeCancel()
{
    if (!IsLocallyControlled())
    {
        return;
    }

    /* 현재 동작에 차지 연결이 없으면 해당 없음 */
    const FROPComboLink* Link = FindChargeLink();
    if (!Link)
    {
        return;
    }

    /* 차지 구간이 아니다 */
    if (!IsInputWindowOpen(Link->ApplyWindowTag))
    {
        return;
    }

    /* 아직 누르고 있다 → 차지 계속 */
    if (HeldInputTags.HasTagExact(Link->InputTag))
    {
        return;
    }

    /* 떼어져 있다 → 차지를 그만두고 일반 강공격으로 */
    ReservedInputTag = FGameplayTag();
    TryAdvance(*Link);
}
