#pragma once

#include <CoreMinimal.h>
#include <GameplayEffectComponent.h>
#include "ROPGEComponent_RepairDurability.generated.h"

/**
 * GE가 실행될 때 대상 플레이어의 활성 무기 내구도를 수리한다 (그라인더).
 *  - Instant / Period GE에서만 동작한다 (서버 전용). Period GE는 주기마다 RepairAmount만큼 수리한다.
 */
UCLASS(DisplayName = "Repair Durability")
class RISEOFP_API UROPGEComponent_RepairDurability : public UGameplayEffectComponent
{
    GENERATED_BODY()

public:
    UROPGEComponent_RepairDurability();

    virtual void OnGameplayEffectExecuted(FActiveGameplayEffectsContainer& ActiveGEContainer,
        FGameplayEffectSpec& GESpec, FPredictionKey& PredictionKey) const override;

private:
    /* 한 번 실행될 때 수리하는 양 (무기의 MaxDurability와 같은 단위. 최대 10000) */
    UPROPERTY(EditDefaultsOnly, Category = "Durability", meta = (ClampMin = "0.0"))
    float RepairAmount = 0.f;
};
