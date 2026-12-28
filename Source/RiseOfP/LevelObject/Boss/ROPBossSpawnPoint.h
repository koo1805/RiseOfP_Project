// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/TargetPoint.h>
#include "ROPBossSpawnPoint.generated.h"

class AROPMonsterBase;

/**
 * 보스가 스폰되는 자리 (원작 BP_BossRoomSpot의 BossNpcSpotList 한 칸)
 *
 * 맵에 놓아 두면 게임모드의 보스 관리 컴포넌트가 시작할 때 모아서 쓴다.
 *  - 위치·방향 : 이 액터의 트랜스폼. 높이는 대략이면 된다 (스폰할 때 이 자리 아래 바닥을 찾아 그 위에 세운다)
 *  - BossClass : 이 자리에서 스폰할 보스
 *  - PhaseIndex : 몇 번째 페이즈인지 (0부터). 작은 번호부터 차례로 스폰되고, 앞 페이즈가 죽으면 다음 페이즈가 나온다
 *
 * 아무 동작도 하지 않는 표시용 액터다 (복제하지 않고 서버만 읽는다).
 */
UCLASS()
class RISEOFP_API AROPBossSpawnPoint : public ATargetPoint
{
    GENERATED_BODY()

#pragma region [Member Functions]
public:
    TSubclassOf<AROPMonsterBase> GetBossClass() const { return BossClass; }
    int32 GetPhaseIndex() const { return PhaseIndex; }
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 이 자리에서 스폰할 보스 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss")
    TSubclassOf<AROPMonsterBase> BossClass;

    /* 몇 번째 페이즈인지 (0부터). 같은 번호가 둘 이상이면 데이터 오류로 본다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss", meta = (ClampMin = "0"))
    int32 PhaseIndex = 0;
#pragma endregion
};
