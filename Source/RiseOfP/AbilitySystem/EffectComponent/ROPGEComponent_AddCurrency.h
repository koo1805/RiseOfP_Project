#pragma once

#include <CoreMinimal.h>
#include <GameplayEffectComponent.h>
#include <GameplayTagContainer.h>
#include "ROPGEComponent_AddCurrency.generated.h"

/**
 * GE가 실행될 때 대상 플레이어의 CurrencyManagerComponent에 재화를 추가한다.
 *  - 획득량은 SetByCaller(Data.Currency.Amount)로 받는다.
 *  - Instant / Period GE에서만 동작한다 (서버 전용).
 */
UCLASS(DisplayName = "Add Currency")
class RISEOFP_API UROPGEComponent_AddCurrency : public UGameplayEffectComponent
{
    GENERATED_BODY()

public:
    UROPGEComponent_AddCurrency();

    virtual void OnGameplayEffectExecuted(FActiveGameplayEffectsContainer& ActiveGEContainer,
        FGameplayEffectSpec& GESpec, FPredictionKey& PredictionKey) const override;

private:
    /* 추가할 재화 종류 */
    UPROPERTY(EditDefaultsOnly, Category = "Currency", meta = (Categories = "Currency"))
        FGameplayTag CurrencyTag;
};