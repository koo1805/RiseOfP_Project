// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_InteractInput.h"
#include <AbilitySystemComponent.h>
#include <Character/Player/ROPPlayerCharacter.h>
#include <Character/Components/ROPInteractorComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>

UROPGA_InteractInput::UROPGA_InteractInput()
{
    /* Ability 활성화 입력 트리거 지정 */
    SetActivateInputTrigger(ETriggerEvent::Triggered);

    /* 대상 고르기는 조작 중인 머신에서만 한다. 서버에는 이벤트로 발동하는 상호작용 Ability가 대상을 보낸다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;

    /* 상호작용할 수 없는 상태 (실제 상호작용 Ability도 같은 조건으로 막는다) */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Action);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_UseAbility);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Reaction);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Downed);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Dead);
}

void UROPGA_InteractInput::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    AROPPlayerCharacter* PlayerCharacter = Cast<AROPPlayerCharacter>(GetAvatarActorFromActorInfo());
    UROPInteractorComponent* InteractorComponent = PlayerCharacter ? PlayerCharacter->GetInteractorComponent() : nullptr;
    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();

    if (InteractorComponent && ASC)
    {
        /* 누른 순간의 몸 방향으로 다시 고른다 */
        InteractorComponent->RefreshTarget();

        AActor* Target = InteractorComponent->GetCurrentTarget();
        const FGameplayTag EventTag = InteractorComponent->GetCurrentEventTag();
        if (Target && EventTag.IsValid())
        {
            FGameplayEventData EventData;
            EventData.EventTag = EventTag;
            EventData.Instigator = PlayerCharacter;
            EventData.Target = Target;

            /* 이 이벤트로 상호작용 Ability가 예측 발동하고, 발동 요청과 함께 이벤트 데이터가 서버로 간다 */
            ASC->HandleGameplayEvent(EventTag, &EventData);
        }
    }

    EndAbility(Handle, ActorInfo, ActivationInfo, false, false);
}
