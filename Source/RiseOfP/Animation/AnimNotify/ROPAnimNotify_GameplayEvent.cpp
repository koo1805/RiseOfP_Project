// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotify_GameplayEvent.h"
#include <Components/SkeletalMeshComponent.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>

void UROPAnimNotify_GameplayEvent::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::Notify(MeshComp, Animation, EventReference);

    if (!EventTag.IsValid())
    {
        return;
    }

    /* 애니메이션 에디터 미리보기처럼 ASC가 없는 소유자면 아무것도 하지 않는다 */
    AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
    UAbilitySystemComponent* ASC = Owner ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner) : nullptr;
    if (!ASC)
    {
        return;
    }

    FGameplayEventData Payload;
    Payload.EventTag = EventTag;
    Payload.Instigator = Owner;
    Payload.Target = Owner;
    Payload.EventMagnitude = EventMagnitude;

    ASC->HandleGameplayEvent(EventTag, &Payload);
}

FString UROPAnimNotify_GameplayEvent::GetNotifyName_Implementation() const
{
    /* 타임라인에서 어떤 이벤트인지 알아볼 수 있게 태그를 이름으로 쓴다 */
    return EventTag.IsValid() ? EventTag.ToString() : TEXT("GameplayEvent");
}
