// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_SprintInput.h"
#include <GlobalDefines/ROPGameplayTags.h>

UROPGA_SprintInput::UROPGA_SprintInput()
{
    /* Ability 활성화 입력 트리거 지정 */
    SetActivateInputTrigger(ETriggerEvent::Triggered);

    /* 어빌리티 식별 태그 */
    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_Sprint));

    /* 질주 입력 누르는동안 부여되는 상태 태그.
       이동 컴포넌트가 이 태그의 추가/제거를 감시해서 질주 입력 플래그를 켜고 끈다. 
       (UROPCharacterMovementComponent::BindAbilitySystem) */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Sprint_InputPress);

    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
}

void UROPGA_SprintInput::OnNotifyAbilityInput(const FInputActionValue& InputActionValue, const FGameplayTag& InputTag, ETriggerEvent InputTrigger)
{
    Super::OnNotifyAbilityInput(InputActionValue, InputTag, InputTrigger);

    /* Sprint 입력 키가 떼어지면 EndAbility 호출 */
    if (ETriggerEvent::Completed == InputTrigger)
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}

