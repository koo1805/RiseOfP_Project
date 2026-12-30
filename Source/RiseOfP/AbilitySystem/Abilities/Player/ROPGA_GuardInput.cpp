// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_GuardInput.h"
#include <AbilitySystem/Component/ROPAbilitySystemComponent.h>
#include <Character/Components/ROPDefenseWindowComponent.h>
#include <Character/Components/ROPPendingHitComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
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

    /* 비무장 구역에서는 가드 불가 (누른 채 들어온 가드는 UROPGA_Peace가 끊는다) */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Peace);

    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
}

void UROPGA_GuardInput::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    if (false == IsActive() || false == HasAuthority(&ActivationInfo))
    {
        return;
    }

    // 가드가 나올 수 없는 동작 중에 누른 것은 퍼펙트 가드 시도로 치지 않음 (재시도 잠금도 걸지 않음)
    if (false == CanGuardStartNow())
    {
        return;
    }

    // 퍼펙트 가드 구간은 키를 새로 누른 순간부터 (서버)
    const AActor* Avatar = GetAvatarActorFromActorInfo();
    if (UROPPendingHitComponent* PendingHitComponent = Avatar ? Avatar->FindComponentByClass<UROPPendingHitComponent>() : nullptr)
    {
        PendingHitComponent->NotifyGuardPressed();
    }

    // 일반 가드 구간도 누른 시각부터 치도록 기억해 둠 (구간은 다음 이동에서 UROPGA_Guarding이 엶)
    if (UROPDefenseWindowComponent* DefenseWindow = UROPGameplayFunctionLibrary::GetDefenseWindowComponent(Avatar))
    {
        DefenseWindow->NotifyDefenseInputPressed(ROPGameplayTags::DefenseWindow_Guard);
    }
}

bool UROPGA_GuardInput::CanGuardStartNow() const
{
    const UROPAbilitySystemComponent* ASC = Cast<UROPAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
    if (nullptr == ASC)
    {
        return true;
    }

    // 가드를 막는 동작 중이 아님 (이동 컴포넌트 ResolveMovementStateFlags와 같은 태그)
    if (false == ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Action)
        && false == ASC->HasMatchingGameplayTag(ROPGameplayTags::State_UseAbility)
        && false == ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Reaction))
    {
        return true;
    }

    // 가드 피격 중 : 방어 구간이 계속 열려 있음
    const UROPDefenseWindowComponent* DefenseWindow = UROPGameplayFunctionLibrary::GetDefenseWindowComponent(GetAvatarActorFromActorInfo());
    if (DefenseWindow && DefenseWindow->IsDefenseActive(ROPGameplayTags::DefenseWindow_Guard))
    {
        return true;
    }

    // 동작의 가드 구간이면 다음 이동에서 가드로 끊음. 이동 허용 구간은 클라이언트가 이미 이동으로 끝냈을 수 있음
    return ASC->IsAbilityInputWindowOpen(ROPGameplayTags::InputWindow_Apply_Guard)
        || ASC->IsAbilityInputWindowOpen(ROPGameplayTags::InputWindow_Allow_Move);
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
