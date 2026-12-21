// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "ROPBTService_CheckSkillRangeFail.generated.h"

/**
 * 선선택된 스킬의 사거리 또는 각도를 만족하지 못한 채 제자리에 정체된 상태를 감지한다.
 * 선선택 스킬의 거리나 각도 조건을 만족하지 못한 채 몬스터가 제자리에 머무는 시간을 잰다.
 * 정체가 기본 1~2초 이상 이어지면 FailKey를 켠다. 실제 스킬 재선택은 BT 분기에서 처리한다.
 *
 * 접근 이동과 재선택 분기를 모두 감싸는 상위 노드에 붙인다.
 * 이동 노드에만 붙이면 이동 종료 시 서비스도 꺼져 재선택 분기가 플래그를 읽기 전에 초기화될 수 있다.
 * 일반 이동, 대치이동, 글로벌 쿨타임 중에는 정체 시간을 측정하지 않는다.
 * 정체 상태가 설정된 시간(기본 1~2초) 동안 지속되면
 * 블랙보드의 SkillRange_Fail을 true로 설정하여 스킬 재선택을 유도한다.
 *
 * 이동 재개, 사거리 및 각도 만족, 선선택 스킬 변경,
 * 서비스 비활성화 시 정체 타이머와 실패 플래그를 초기화한다.
 */
UCLASS()
class RISEOFP_API UROPBTService_CheckSkillRangeFail : public UBTService
{
	GENERATED_BODY()
public:
    UROPBTService_CheckSkillRangeFail();

private:
    virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
    virtual void OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

    /** 정체가 시작될 때 한 번 뽑는 대기 시간의 최솟값(초). */
    UPROPERTY(EditAnywhere, Category = "Skill", meta = (ClampMin = "0.0"))
    float MinWait = 1.f;

    /** 대기 시간의 최댓값(초). MinWait와 같게 설정하면 항상 같은 시간만큼 기다린다. */
    UPROPERTY(EditAnywhere, Category = "Skill", meta = (ClampMin = "0.0"))
    float MaxWait = 2.f;

    /** 수평 속도가 이 값(cm/s) 이하면 미세하게 움직여도 정지 상태로 본다. */
    UPROPERTY(EditAnywhere, Category = "Skill", meta = (ClampMin = "0.0"))
    float StationarySpeed = 1.f;

    // 정체로 판정할 월드 시각(초). 음수면 아직 시간을 재지 않는 상태다.
    double Deadline = -1.0;

    // 타이머를 시작한 선택의 버전. 같은 스킬이 다시 뽑혀도 이전 대기 시간을 이어받지 않는다.
    uint32 TrackedRevision = 0;

    // 같은 정체 구간에서 블랙보드에 한 번만 알리기 위한 값.
    bool bReported = false;
};
