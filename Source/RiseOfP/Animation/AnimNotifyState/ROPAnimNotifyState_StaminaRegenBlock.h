// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotifyState.h>
#include <GameplayTagContainer.h>
#include "ROPAnimNotifyState_StaminaRegenBlock.generated.h"

/*
 * 스태미나 자연 회복 정지 구간 (원작 LAnimNotifyState_StaminaRestore 자리에 놓는다).
 *
 * 구간의 시작 / 끝을 서버에서만 GameplayEvent로 알린다. (Event.StaminaRegenBlock.Open / Close)
 *  - OptionalObject = 이 노티파이가 놓인 몽타주 (받는 쪽이 자기가 재생한 몽타주의 구간인지 구분하는 용도)
 *
 * 노티파이는 알리기만 한다. 실제 회복 정지(회복 정지 GE 적용 / 제거)는 이벤트를 받은 어빌리티가 한다.
 * (콤보 공격 : UROPGA_ComboAttackBase. 회복 정지 GE가 State.Stamina.RegenBlock을 부여하고 GE_StaminaRegen이 그 태그가 있으면 멈춘다)
 * 받는 어빌리티가 없으면 아무 일도 일어나지 않는다.
 *
 * 원작 구간은 공격 몽타주의 0초부터 다음 입력을 받기 시작하는 시점 근처까지 깔려 있다.
 * "구간 동안 회복이 멈춘다"는 동작은 원작 이름과 구간 위치로 본 추정이다 (원작 로직은 덤프에 없음).
 */
UCLASS(meta = (DisplayName = "Stamina Regen Block (ROP)"))
class RISEOFP_API UROPAnimNotifyState_StaminaRegenBlock : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_StaminaRegenBlock();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

private:
    /* 서버에서만 메시 소유 액터의 ASC에 구간 시작 / 끝 이벤트 전송 */
    void SendRegenBlockEvent(const USkeletalMeshComponent* MeshComp, const UAnimSequenceBase* Animation, const FGameplayTag& EventTag) const;
};
