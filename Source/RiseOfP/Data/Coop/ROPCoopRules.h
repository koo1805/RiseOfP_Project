// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include "ROPCoopRules.generated.h"

/**
 * 협동 한 판의 규칙 묶음 (공용 소생 게이지, 소생 비용, 전멸 판정 시간).
 *
 * 서버가 인게임 맵 시작 때 한 벌을 골라(AROPGMInGame::SelectCoopRules) 인게임 GameState에 복제하고,
 * 모든 머신은 AROPGSInGame::GetCoopRules()로 같은 값을 읽는다 (클라이언트의 소생 비용 검사가 서버와 어긋나지 않게).
 * 기본 규칙은 프로젝트 설정 > Game > RiseOfP Coop의 DefaultCoopRules.
 * 난이도가 생기면 난이도마다 에셋을 두고 SelectCoopRules가 고르게 한다.
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPCoopRules : public UDataAsset
{
    GENERATED_BODY()

public:
    /* 맵 시작 때 채워지는 팀 공용 소생 게이지 최대치. 게이지는 회복되지 않는다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Revive", meta = (ClampMin = "0"))
    int32 MaxReviveGauge = 200;

    /* 스스로 일어날 때 쓰는 게이지 양 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Revive", meta = (ClampMin = "0"))
    int32 SelfReviveCost = 60;

    /* 동료를 일으킬 때 쓰는 게이지 양 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Revive", meta = (ClampMin = "0"))
    int32 AllyReviveCost = 20;

    /**
     * 전원이 쓰러졌는데 게이지가 셀프 소생 비용 이상 남아 있을 때, 아무도 일어나지 않으면 전멸시키는 시간(초).
     * 0 이하면 시간 제한 없음 (게이지가 남아 있는 한 전멸하지 않는다)
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wipe", meta = (ClampMin = "0.0", Units = "Seconds"))
    float AllDownedWipeTime = 30.f;

    /* 전멸 뒤 호텔로 이동하기까지 기다리는 시간(초). 이동 전 사망 화면 연출 시간 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wipe", meta = (ClampMin = "0.0", Units = "Seconds"))
    float WipeReturnDelay = 6.5f;

    /* 보스를 잡은 직후, 귀환 카운트다운을 시작하기 전의 여유 시간(초). Cleared 단계의 길이 (이 동안 처치 알림이 나온다). 0 이하면 바로 귀환 카운트다운 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clear", meta = (ClampMin = "0.0", Units = "Seconds"))
    float ClearCelebrateTime = 10.f;

    /* 여유 시간이 끝난 뒤 호텔로 이동하기까지 기다리는 시간(초). Returning 단계의 길이. 화면에 남은 시간을 띄운다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clear", meta = (ClampMin = "0.0", Units = "Seconds"))
    float ClearReturnDelay = 30.f;
};
