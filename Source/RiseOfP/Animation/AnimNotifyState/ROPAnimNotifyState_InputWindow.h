// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Animation/AnimNotifies/AnimNotifyState.h>
#include <GameplayTagContainer.h>
#include "ROPAnimNotifyState_InputWindow.generated.h"

/*
 * 몽타주의 입력 구간 노티파이 (선입력 예약 구간, 입력 적용 구간 등).
 *
 * 구간이 열릴 때 Event.InputWindow.Open, 닫힐 때 Event.InputWindow.Close를
 * 메시 소유 액터의 AbilitySystemComponent에 GameplayEvent로 보낸다. ASC에 태그를 붙이지 않는다.
 *
 *  - 어떤 구간인지 : 이벤트 데이터의 InstigatorTags에 WindowTag가 들어 있다.
 *  - 누가 보냈는지 : 이벤트 데이터의 OptionalObject가 이 노티파이가 놓인 몽타주다.
 *
 * "지금 열려 있는가"는 이벤트를 받는 쪽(콤보 넘김 태스크 등)이 직접 기억한다.
 * 받는 쪽은 자기가 재생한 몽타주가 보낸 이벤트만 받아들이면 되므로, 이전 몽타주나 다른 어빌리티의
 * 몽타주가 보낸 구간과 섞이지 않고, 받는 쪽이 끝나면 구간 상태도 함께 사라진다.
 *
 * 몽타주가 재생되는 모든 머신에서 각각 실행된다 (복제하지 않는다).
 * 몽타주가 중간에 끊겨도 구간 끝 처리는 불리므로 닫힘 이벤트가 나간다.
 */
UCLASS(Blueprintable, meta = (DisplayName = "Input Window (ROP)"))
class RISEOFP_API UROPAnimNotifyState_InputWindow : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference);
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

private:
    /* 구간 열림 / 닫힘 이벤트 전송 */
    void SendWindowEvent(const USkeletalMeshComponent* MeshComp, const UAnimSequenceBase* Animation, const FGameplayTag& EventTag) const;

private:
    /* 어떤 입력 구간인지 */
    UPROPERTY(EditAnywhere, Category = "InputWindow", meta = (Categories = "InputWindow"))
    FGameplayTag WindowTag;
};
