// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_GuardInput.h"
#include <Character/Components/ROPPendingHitComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>

UROPGA_GuardInput::UROPGA_GuardInput()
{
    /* Ability 활성화 입력 트리거 지정 */
    SetActivateInputTrigger(ETriggerEvent::Started);

    /* 어빌리티 식별 태그 */
    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_Guard));

    /* 가드 입력을 누르는 동안 부여되는 상태 태그.
       이동 컴포넌트가 이 태그의 추가/제거를 감시해서 가드 입력 플래그를 켜고 끈다.
       (UROPCharacterMovementComponent::BindAbilitySystem) */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Guard_InputPress);

    /* 행동(무기 교체 등) 중에는 가드 불가 */
    //ActivationBlockedTags.AddTag(ROPGameplayTags::State_Action);

    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
}

void UROPGA_GuardInput::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    if (false == IsActive() || false == HasAuthority(&ActivationInfo))
    {
        return;
    }

    // 퍼펙트 가드 구간은 키를 새로 누른 순간부터 (서버)
    const AActor* Avatar = GetAvatarActorFromActorInfo();
    if (UROPPendingHitComponent* PendingHitComponent = Avatar ? Avatar->FindComponentByClass<UROPPendingHitComponent>() : nullptr)
    {
        PendingHitComponent->NotifyGuardPressed();
    }
}

void UROPGA_GuardInput::OnNotifyAbilityInput(const FInputActionValue& InputActionValue, const FGameplayTag& InputTag, ETriggerEvent InputTrigger)
{
    Super::OnNotifyAbilityInput(InputActionValue, InputTag, InputTrigger);

    /* Guard 입력 키가 떼어지면 EndAbility 호출 */
    if (ETriggerEvent::Completed == InputTrigger)
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}
