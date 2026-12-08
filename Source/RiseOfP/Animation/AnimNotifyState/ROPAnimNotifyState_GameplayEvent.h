// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Animation/AnimNotifies/AnimNotifyState.h>
#include <GameplayTagContainer.h>
#include "ROPAnimNotifyState_GameplayEvent.generated.h"

class UAbilitySystemComponent;

/*
 * 구간의 시작 / 종료를 메시 소유 액터의 AbilitySystemComponent에 GameplayEvent로 알리는 범용 노티파이.
 * 두 태그는 서로 독립이고, 비워 둔 것은 아무 일도 하지 않는다.
 *
 *  - BeginEventTag : 구간 시작 시 GameplayEvent로 보낸다.
 *  - EndEventTag   : 구간 종료 시 GameplayEvent로 보낸다.
 *
 * 쓰임새
 *  - 시작과 끝에 무언가를 실행하면 되는 구간(타격 판정 등)에 쓴다.
 *  - 입력 구간(선입력 예약, 입력 적용)은 전용 노티파이 UROPAnimNotifyState_InputWindow를 쓴다.
 *
 * 주의
 *  - 몽타주가 재생되는 모든 머신에서 각각 실행된다 (복제하지 않는다).
 *  - 몽타주가 중간에 끊겨도 구간 끝 처리는 불리므로 종료 이벤트가 나간다.
 *  - ASC에 태그를 붙이지 않는다. "지금 구간 안인가"는 이벤트를 받는 쪽이 직접 기억한다.
 *  - 노티파이 객체는 에셋에 하나만 있고 여러 캐릭터가 함께 쓰므로, 이 클래스 안에 실행 중 상태를 저장하지 않는다.
 */
UCLASS(Blueprintable, meta = (DisplayName = "Gameplay Event Window (ROP)"))
class RISEOFP_API UROPAnimNotifyState_GameplayEvent : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

private:
    /* 메시 소유 액터의 ASC 반환. 애니메이션 에디터 미리보기처럼 ASC가 없으면 nullptr */
    static UAbilitySystemComponent* GetOwnerAbilitySystemComponent(const USkeletalMeshComponent* MeshComp);

    /* GameplayEvent 전송 (태그가 비어 있으면 보내지 않는다) */
    static void SendGameplayEvent(const USkeletalMeshComponent* MeshComp, const FGameplayTag& EventTag);

private:
    /* 구간 시작 시 보낼 GameplayEvent 태그 */
    UPROPERTY(EditAnywhere, Category = "GameplayEvent", meta = (Categories = "Event"))
    FGameplayTag BeginEventTag;

    /* 구간 종료 시 보낼 GameplayEvent 태그 */
    UPROPERTY(EditAnywhere, Category = "GameplayEvent", meta = (Categories = "Event"))
    FGameplayTag EndEventTag;
};
