// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <BehaviorTree/Tasks/BTTask_MoveTo.h>
#include "ROPBTTask_MoveToWithMontage.generated.h"

class UAnimMontage;
class ACharacter;

/**
 * 루트 모션 몽타주로 이동하는 MoveTo
 *
 * 엔진 MoveTo로 경로를 따라가면서, 이동하는 동안 이동 몽타주(예: MT_Walk_C_F, MoveSlot, 반복 섹션)를 재생한다.
 * 실제 이동량은 몽타주의 루트 모션이 만들고, 방향은 경로 추적의 이동 포커스(Allow Strafe 끔)가
 * 컨트롤러를 돌리면 몬스터가 bUseControllerDesiredRotation으로 따라 돈다.
 * 이동이 끝나거나(도착·실패) 중단되면 몽타주를 멈춘다.
 *
 * 몽타주는 MoveMontage를 직접 지정하거나, 비워 두고 ActionName으로 액션 그룹에서 찾는다.
 * BT는 서버에서만 돈다. 몽타주는 캐릭터의 UROPMoveMontageComponent로 재생해 클라이언트로 복제하고
 * (흐름은 UAbilityTask_PlayMontageAndWait를 따름), 다른 몽타주가 덮어써 끊기면 이동 태스크를 실패로 끝낸다
 * (루트 모션 없이 미끄러지지 않게).
 */
UCLASS(DisplayName = "Move To With Montage (ROP)")
class RISEOFP_API UROPBTTask_MoveToWithMontage : public UBTTask_MoveTo
{
	GENERATED_BODY()

public:
    UROPBTTask_MoveToWithMontage(const FObjectInitializer& ObjectInitializer);

protected:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual void OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult) override;
    virtual FString GetStaticDescription() const override;

private:
    /* 재생할 몽타주 (MoveMontage가 우선, 없으면 ActionName으로 액션 그룹에서 찾음) */
    virtual UAnimMontage* ResolveMontage(const ACharacter* Character) const;

    /* 이동 몽타주 컴포넌트로 재생하고(복제됨) 끊김 콜백을 건다. 재생 실패면 false */
    bool PlayMoveMontage(UBehaviorTreeComponent& OwnerComp, ACharacter* Character, UAnimMontage* Montage) const;

    /* 이동 몽타주를 멈춘다 (이 태스크가 지정한 몽타주가 재생 중일 때만) */
    void StopMoveMontage(UBehaviorTreeComponent& OwnerComp) const;

private:
    /* 이동하는 동안 재생할 몽타주. 비우면 ActionName으로 찾는다. */
    UPROPERTY(EditAnywhere, Category = "Montage")
    TObjectPtr<UAnimMontage> MoveMontage;

    /* MoveMontage가 비어 있을 때 액션 그룹에서 찾을 동작 이름 */
    UPROPERTY(EditAnywhere, Category = "Montage")
    FName ActionName;

    /* 몽타주 재생 속도 (루트 모션 이동 속도도 같은 비율로 바뀜) */
    UPROPERTY(EditAnywhere, Category = "Montage", meta = (ClampMin = "0.1"))
    float PlayRate;

    /* 이동이 끝날 때 몽타주 블렌드 아웃 시간 (음수면 몽타주의 블렌드 아웃 설정 사용) */
    UPROPERTY(EditAnywhere, Category = "Montage")
    float StopBlendOutTime;
};
