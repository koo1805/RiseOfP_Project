// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <BehaviorTree/Tasks/BTTask_BlackboardBase.h>
#include <AI/Defines/ROPAIStructs.h>
#include "ROPBTTask_TurnToTarget.generated.h"

class UAnimMontage;
class ACharacter;

/**
 * Turn To Target 태스크 노드 메모리 (AI마다 따로)
 * 회전은 턴 몽타주의 모션 워핑이, 워핑 대상 지정·제거는 UROPMoveMontageComponent::PlayTurnMontage가 맡는다.
 */
struct FROPTurnToTargetMemory
{
    /* 재생한 턴 몽타주 */
    TWeakObjectPtr<UAnimMontage> Montage;
};

/**
 * 대상 쪽으로 제자리 회전 (턴 몽타주)
 *
 * 원작 일반 몬스터의 턴 몽타주(MT_Turn_C_L/R_90, 공용 동작 Turn_Left/Turn_Right)는 몸을 돌리지 않고 제자리에서
 * 발을 옮기는 동작만 담고 있다(루트 모션 없음). 원작은 재생하는 동안 코드가 액터를 돌렸다.
 * 이 태스크는
 *  1. 대상과 몸의 각도 차이가 AcceptableAngle 안이거나, 마지막 턴이 끝난 뒤 RotateCooldown이 안 지났으면 돌지 않고 바로 성공
 *     (쿨타임 중에도 성공이라 뒤에 이어지는 이동은 막히지 않는다. 원작 BTask_RotateAction { CoolTime=3 }, NPCInfo _rotate_cooltime 3).
 *  2. 아니면 방향에 맞는 턴 몽타주를 UROPMoveMontageComponent::PlayTurnMontage로 재생한다(클라이언트로 복제).
 *  3. 회전은 모션 워핑: 컴포넌트가 워핑 대상(WarpTargetName)을 지정하고, 턴 몽타주의 워핑 노티파이 구간(회전만, Facing, Slerp)이
 *     그쪽으로 몸을 돌린다. 에셋 설정은 Scripts/setup_turn_montage_warp.py.
 *     기본은 "시작할 때 방향 ± 최대 MaxTurnAngle" 쪽의 고정 지점이라 한 번에 최대 90도만 돌고 턴 도중 대상을 따라가지 않는다
 *     (원작 턴 애니가 _90 = 90도용; 대상까지 끝까지 따라 돌면 플레이어가 뒤를 잡을 수 없었다).
 *  4. 몽타주가 끝나면 성공, 다른 몽타주가 끊으면 실패.
 * 이동 몽타주 컴포넌트가 없거나 몽타주를 못 찾으면 실패.
 */
UCLASS(DisplayName = "Turn To Target (ROP)")
class RISEOFP_API UROPBTTask_TurnToTarget : public UBTTask_BlackboardBase
{
    GENERATED_BODY()

public:
    UROPBTTask_TurnToTarget(const FObjectInitializer& ObjectInitializer);

protected:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
    virtual void OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult) override;
    virtual uint16 GetInstanceMemorySize() const override;
    virtual void InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const override;
    virtual void CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryClear::Type CleanupType) const override;
    virtual FString GetStaticDescription() const override;

private:
    /* 블랙보드 키(액터 또는 위치)에서 바라볼 지점 */
    bool GetTargetLocation(UBehaviorTreeComponent& OwnerComp, FVector& OutLocation, AActor*& OutActor) const;

    /* 회전 방향에 맞는 몽타주 (직접 지정이 우선, 없으면 액션 그룹 이름) */
    UAnimMontage* ResolveMontage(const ACharacter* Character, bool bTurnRight) const;

private:
    /* 이 각도(도) 안이면 돌지 않고 바로 성공 */
    UPROPERTY(EditAnywhere, Category = "Turn", meta = (ClampMin = "0", ClampMax = "180"))
    float AcceptableAngle;

    /* 턴 한 번에 도는 최대 각도(도). 0이면 대상 방향까지 다 돈다 */
    UPROPERTY(EditAnywhere, Category = "Turn", meta = (ClampMin = "0", ClampMax = "180"))
    float MaxTurnAngle;

    /* 마지막 턴이 끝난 뒤 이 시간(초) 동안은 돌지 않고 바로 성공. 0이면 쿨타임 없음 */
    UPROPERTY(EditAnywhere, Category = "Turn", meta = (ClampMin = "0"))
    float RotateCooldown;

    /*
     * 켜면 턴 도중 대상 액터를 따라 돈다 (각도 차이가 MaxTurnAngle 안일 때만, 대상이 액터 키일 때만).
     * 끄면(기본) 시작할 때 정한 고정 방향으로만 돈다.
     */
    UPROPERTY(EditAnywhere, Category = "Turn")
    bool bFollowTarget;

    /* 턴 몽타주의 모션 워핑 노티파이가 쓰는 대상 이름 (setup_turn_montage_warp.py 기본 TurnTarget) */
    UPROPERTY(EditAnywhere, Category = "Turn")
    FName WarpTargetName;

    /* 왼쪽 턴 몽타주 (비우면 LeftActionName으로 액션 그룹에서 찾음) */
    UPROPERTY(EditAnywhere, Category = "Montage")
    TObjectPtr<UAnimMontage> TurnLeftMontage;

    /* 오른쪽 턴 몽타주 (비우면 RightActionName으로 액션 그룹에서 찾음) */
    UPROPERTY(EditAnywhere, Category = "Montage")
    TObjectPtr<UAnimMontage> TurnRightMontage;

    /* 액션 그룹 동작 이름 (원작 공용 동작 이름) */
    UPROPERTY(EditAnywhere, Category = "Montage")
    FName LeftActionName;

    UPROPERTY(EditAnywhere, Category = "Montage")
    FName RightActionName;

    UPROPERTY(EditAnywhere, Category = "Montage", meta = (ClampMin = "0.1"))
    float PlayRate;

    /* 중단될 때 몽타주 블렌드 아웃 시간 (음수면 몽타주 설정) */
    UPROPERTY(EditAnywhere, Category = "Montage")
    float StopBlendOutTime;
};
