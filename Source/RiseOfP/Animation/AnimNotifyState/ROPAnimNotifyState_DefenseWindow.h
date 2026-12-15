// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Animation/AnimNotifies/AnimNotifyState.h>
#include <GameplayTagContainer.h>
#include "ROPAnimNotifyState_DefenseWindow.generated.h"

/*
 * 몽타주의 방어 구간 노티파이 (회피 무적, 퍼펙트 가드, 패리 등).
 *
 * 구간이 열릴 때 Event.DefenseWindow.Open, 닫힐 때 Event.DefenseWindow.Close를
 * 메시 소유 액터의 AbilitySystemComponent에 GameplayEvent로 보낸다. ASC에 태그를 붙이지 않는다.
 *
 *  - 어떤 방어 구간인지 : 이벤트 데이터의 InstigatorTags에 WindowTag(DefenseWindow.*)가 들어 있다.
 *  - 누가 보냈는지     : 이벤트 데이터의 OptionalObject가 이 노티파이가 놓인 몽타주다.
 *
 * 받는 쪽(회피 어빌리티 등)이 구간 동안 상태 태그 GE를 적용하고 방어 구간 기록(UROPDefenseWindowComponent)에 남긴다.
 * 피격 판정은 서버가 하므로 서버에서만 보낸다.
 * 몽타주가 중간에 끊겨도 구간 끝 처리는 불리므로 닫힘 이벤트가 나간다.
 *
 * 원작 대응 : LAnimNotifyState_ApplyActionState { Dodge } (대시 몽타주 0 ~ 0.30 / 0.36초)
 */
UCLASS(Blueprintable, meta = (DisplayName = "Defense Window (ROP)"))
class RISEOFP_API UROPAnimNotifyState_DefenseWindow : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_DefenseWindow();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

private:
    /* 구간 열림 / 닫힘 이벤트 전송 (서버) */
    void SendWindowEvent(const USkeletalMeshComponent* MeshComp, const UAnimSequenceBase* Animation, const FGameplayTag& EventTag) const;

private:
    /* 어떤 방어 구간인지 */
    UPROPERTY(EditAnywhere, Category = "DefenseWindow", meta = (Categories = "DefenseWindow"))
    FGameplayTag WindowTag;
};
