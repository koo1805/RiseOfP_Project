// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Animation/AnimNotifies/AnimNotify.h>
#include <GameplayTagContainer.h>
#include "ROPAnimNotify_GameplayEvent.generated.h"

/*
 * 지정한 태그의 GameplayEvent를 메시 소유 액터의 AbilitySystemComponent에 한 번 보내는 범용 노티파이.
 *
 * 받는 쪽은 어빌리티의 WaitGameplayEvent 태스크나 AbilityTriggers(GameplayEvent)로 반응한다.
 * 구간의 시작 / 유지 / 종료가 필요하면 UROPAnimNotifyState_GameplayEvent를 쓴다.
 *
 * 몽타주가 재생되는 모든 머신에서 각각 실행된다 (복제하지 않는다).
 */
UCLASS(Blueprintable, meta = (DisplayName = "Gameplay Event (ROP)"))
class RISEOFP_API UROPAnimNotify_GameplayEvent : public UAnimNotify
{
    GENERATED_BODY()

public:
    virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

private:
    /* 보낼 GameplayEvent 태그 */
    UPROPERTY(EditAnywhere, Category = "GameplayEvent", meta = (Categories = "Event"))
    FGameplayTag EventTag;

    /* 이벤트와 함께 넘길 수치 (FGameplayEventData::EventMagnitude). 쓰지 않으면 0 */
    UPROPERTY(EditAnywhere, Category = "GameplayEvent")
    float EventMagnitude = 0.f;
};
