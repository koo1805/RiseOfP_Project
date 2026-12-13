// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_StaminaRegenBlock.h"
#include <Components/SkeletalMeshComponent.h>
#include <Animation/AnimSequenceBase.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <GlobalDefines/ROPGameplayTags.h>

UROPAnimNotifyState_StaminaRegenBlock::UROPAnimNotifyState_StaminaRegenBlock()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(110, 190, 90, 255);
#endif
}

void UROPAnimNotifyState_StaminaRegenBlock::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    SendRegenBlockEvent(MeshComp, Animation, ROPGameplayTags::Event_StaminaRegenBlock_Open);
}

void UROPAnimNotifyState_StaminaRegenBlock::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    SendRegenBlockEvent(MeshComp, Animation, ROPGameplayTags::Event_StaminaRegenBlock_Close);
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
