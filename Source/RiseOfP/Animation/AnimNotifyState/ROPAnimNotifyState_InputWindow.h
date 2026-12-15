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
 *
 * 같은 몽타주가 겹쳐 재생될 때 (이전 재생이 블렌드 아웃 중인데 같은 몽타주를 다시 재생. 연속 대시 등)
 *  - 재생마다 시작 / 끝을 따로 받도록 NoMergeOnConcurrentPlay를 켠다 (생성자).
 *    엔진의 기본 동작은 같은 노티파이를 하나로 합쳐서, 새 재생의 구간 열림이 오지 않는다.
 *  - 끊겼거나 블렌드 아웃 중인 재생의 구간은 알리지 않는다 (열림도 닫힘도).
 *    받는 쪽은 몽타주로만 구분하므로, 이전 재생의 늦은 닫힘이 새 재생의 구간을 닫지 않게 하기 위함이다.
 *    그래서 몽타주가 끊기면 닫힘 이벤트는 나가지 않는다. 받는 쪽이 어빌리티 종료 / 다음 동작으로 넘어갈 때 구간 상태를 비운다.
 */
UCLASS(Blueprintable, meta = (DisplayName = "Input Window (ROP)"))
class RISEOFP_API UROPAnimNotifyState_InputWindow : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_InputWindow();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    //virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

private:
    /* 구간 열림 / 닫힘 이벤트 전송. 끊겼거나 블렌드 아웃 중인 재생의 구간은 알리지 않는다 */
    void SendWindowEvent(const USkeletalMeshComponent* MeshComp, const UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference, const FGameplayTag& EventTag) const;

private:
    /* 어떤 입력 구간인지 */
    UPROPERTY(EditAnywhere, Category = "InputWindow", meta = (Categories = "InputWindow"))
    FGameplayTag WindowTag;
};
