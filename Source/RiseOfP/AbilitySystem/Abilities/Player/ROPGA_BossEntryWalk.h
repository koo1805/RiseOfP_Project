// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPGA_BossEntryBase.h"
#include "ROPGA_BossEntryWalk.generated.h"

/**
 * 보스방 입장 : 막에 상호작용한 플레이어가 막을 걸어서 통과하는 Ability
 *
 * Event.Character.BossEntry.Walk로 발동한다 (공통 부분은 UROPGA_BossEntryBase).
 *
 *  - 막의 설 자리(AROPBossGate::GetStandTransform)를 모션 워핑 대상(WalkWarpTargetName)으로 넣는다.
 *    몽타주의 같은 이름 워핑 구간이 끝날 때 그 자리·방향에 오게 된다 (구간 길이는 몽타주에서 정한다)
 *  - 통과 몽타주(WalkActionName)를 처음부터 재생한다
 *  - 통과하는 동안 막의 차단 상자를 이동 충돌에서 빼고, 다른 캐릭터를 통과한다
 *    (막 앞에서 무릎 꿇고 기다리는 동료에게 걸음이 막히지 않게. 서버와 클라이언트가 같은 이동을 계산하게 양쪽에서)
 *  - 서버 : 몽타주의 노티파이 이벤트(손이 닿음 / 안쪽에 들어섬)를 받아 막에 알린다 → 막이 이벤트를 내고 게임모드가 단계를 넘긴다
 */
UCLASS()
class RISEOFP_API UROPGA_BossEntryWalk : public UROPGA_BossEntryBase
{
    GENERATED_BODY()

public:
    UROPGA_BossEntryWalk();

#pragma region [Member Functions]
protected:
    virtual void StartEntry(const FGameplayEventData& EventData) override;
    virtual void CleanupEntry() override;

private:
    /* 막의 설 자리를 모션 워핑 대상으로 넣는다 / 지운다 */
    void SetWalkWarpTarget();
    void ClearWalkWarpTarget();

    /* 막의 차단 상자를 이동 충돌에서 빼고 다른 캐릭터를 통과한다 / 되돌린다 */
    void SetPassThrough(bool bPassThrough);

    /* 서버 : 몽타주 노티파이 이벤트를 기다린다 */
    void WaitEntryEvents();

private:
    UFUNCTION()
    void OnWallOpenEvent(FGameplayEventData Payload);

    UFUNCTION()
    void OnWalkerInsideEvent(FGameplayEventData Payload);
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 통과 몽타주의 동작 이름 (캐릭터의 공용 몽타주 / 액션 그룹에서 찾는다) */
    UPROPERTY(EditDefaultsOnly, Category = "BossEntry")
    FName WalkActionName = TEXT("BossGate_Walk");

    /* 막의 설 자리를 넣을 모션 워핑 대상 이름. 통과 몽타주의 워핑 구간과 같은 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "BossEntry")
    FName WalkWarpTargetName = TEXT("BossGateWalk");

private:
    /* 캐릭터 통과(PushMoveCollisionDisable)의 출처 번호. 몽타주 인스턴스 ID(0 이상)와 겹치지 않는 값 */
    static constexpr int32 PassThroughSourceId = -24001;

    /* 끝날 때 되돌릴 것 */
    bool bAddedWalkWarpTarget = false;
    bool bPassingThrough = false;
#pragma endregion
};
