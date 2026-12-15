// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_StaminaRegenBlock.h"
#include <Components/SkeletalMeshComponent.h>
#include <Animation/AnimSequenceBase.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPAnimNotifyState_StaminaRegenBlock::UROPAnimNotifyState_StaminaRegenBlock()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(110, 190, 90, 255);
#endif

    /* 같은 몽타주가 겹쳐 재생될 때(이전 재생이 블렌드 아웃 중인데 다시 재생) 재생마다 시작 / 끝을 따로 받는다.
       엔진의 기본 동작은 같은 노티파이를 하나로 합쳐서, 새 재생의 구간 시작이 오지 않는다 (UAnimInstance::TriggerAnimNotifies) */
    NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

void UROPAnimNotifyState_StaminaRegenBlock::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    /* 끊겼거나 블렌드 아웃 중인 재생의 구간은 알리지 않는다.
       (받는 쪽은 몽타주로만 구분하므로, 이전 재생의 늦은 닫힘이 같은 몽타주의 새 재생 구간을 닫지 않게 한다.
        끊긴 재생의 닫힘은 나가지 않으며, 받는 어빌리티가 종료 / 다음 동작으로 넘어갈 때 회복 정지를 걷는다) */
    if (UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        SendRegenBlockEvent(MeshComp, Animation, ROPGameplayTags::Event_StaminaRegenBlock_Open);
    }
}

void UROPAnimNotifyState_StaminaRegenBlock::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    if (UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        SendRegenBlockEvent(MeshComp, Animation, ROPGameplayTags::Event_StaminaRegenBlock_Close);
    }
}

FString UROPAnimNotifyState_StaminaRegenBlock::GetNotifyName_Implementation() const
{
    return TEXT("Stamina Regen Block");
}

void UROPAnimNotifyState_StaminaRegenBlock::SendRegenBlockEvent(const USkeletalMeshComponent* MeshComp, const UAnimSequenceBase* Animation, const FGameplayTag& EventTag) const
{
    /* 회복은 서버가 처리한다. 클라이언트에서는 알릴 필요가 없다 */
    AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
    if (!Owner || !Owner->HasAuthority())
    {
        return;
    }

    /* 애니메이션 에디터 미리보기처럼 ASC가 없으면 아무것도 하지 않는다 */
    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner);
    if (!ASC)
    {
        return;
    }

    FGameplayEventData Payload;
    Payload.EventTag = EventTag;
    Payload.Instigator = Owner;
    Payload.Target = Owner;
    Payload.OptionalObject = Animation;     /* 보낸 몽타주 */

    ASC->HandleGameplayEvent(EventTag, &Payload);
}
