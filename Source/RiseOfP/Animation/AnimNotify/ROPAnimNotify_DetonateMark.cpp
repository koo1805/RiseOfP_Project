// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotify_DetonateMark.h"
#include <Components/SkeletalMeshComponent.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>

void UROPAnimNotify_DetonateMark::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::Notify(MeshComp, Animation, EventReference);

    /* 판정은 서버만 한다 */
    AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
    if (!Owner || !Owner->HasAuthority() || !MarkTag.IsValid())
    {
        return;
    }

    /* 끊겼거나 블렌드 아웃 중인 재생의 노티파이는 무시한다 */
    if (!UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        return;
    }

    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner);
    if (!ASC)
    {
        return;
    }

    FGameplayEventData Payload;
    Payload.EventTag = ROPGameplayTags::Event_Ability_Mark_Detonate;
    Payload.Instigator = Owner;
    Payload.Target = Owner;
    Payload.OptionalObject = this;

    ASC->HandleGameplayEvent(Payload.EventTag, &Payload);
}

FString UROPAnimNotify_DetonateMark::GetNotifyName_Implementation() const
{
    return FString::Printf(TEXT("Detonate %s"), MarkTag.IsValid() ? *MarkTag.ToString() : TEXT("Mark"));
}
