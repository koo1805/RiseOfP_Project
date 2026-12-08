// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_GameplayEvent.h"
#include <Components/SkeletalMeshComponent.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>

void UROPAnimNotifyState_GameplayEvent::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    SendGameplayEvent(MeshComp, BeginEventTag);
}

void UROPAnimNotifyState_GameplayEvent::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    SendGameplayEvent(MeshComp, EndEventTag);
}

FString UROPAnimNotifyState_GameplayEvent::GetNotifyName_Implementation() const
{
    /* 타임라인에서 어떤 구간인지 알아볼 수 있게 지정된 태그를 이름으로 쓴다 */
    if (BeginEventTag.IsValid())
    {
        return BeginEventTag.ToString();
    }

    if (EndEventTag.IsValid())
    {
        return EndEventTag.ToString();
    }

    return TEXT("GameplayEventWindow");
}

UAbilitySystemComponent* UROPAnimNotifyState_GameplayEvent::GetOwnerAbilitySystemComponent(const USkeletalMeshComponent* MeshComp)
{
    const AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;

    return Owner ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner) : nullptr;
}

void UROPAnimNotifyState_GameplayEvent::SendGameplayEvent(const USkeletalMeshComponent* MeshComp, const FGameplayTag& EventTag)
{
    if (!EventTag.IsValid())
    {
        return;
    }

    UAbilitySystemComponent* ASC = GetOwnerAbilitySystemComponent(MeshComp);
    if (!ASC)
    {
        return;
    }

    AActor* Owner = MeshComp->GetOwner();

    FGameplayEventData Payload;
    Payload.EventTag = EventTag;
    Payload.Instigator = Owner;
    Payload.Target = Owner;

    ASC->HandleGameplayEvent(EventTag, &Payload);
}
