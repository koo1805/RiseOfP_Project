// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Attributes/ROPAttributeSetBase.h>
#include "ROPAttributeSetMonster.generated.h"

/**
 * 몬스터 전용 Attribute. ROPMonsterBase에 둔다.
 */
UCLASS()
class RISEOFP_API UROPAttributeSetMonster : public UROPAttributeSetBase
{
    GENERATED_BODY()

public:
    UROPAttributeSetMonster();

#pragma region[Parent Functions Override]
public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
    virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;
    virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;
#pragma endregion

#pragma region[Attributes]
public:
    /* 현재 그로기 게이지 (가득 차면 그로기) */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_GroggyGauge, Category = "Attributes|Monster")
    FGameplayAttributeData GroggyGauge;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetMonster, GroggyGauge)

    /* 최대 그로기 게이지 */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxGroggyGauge, Category = "Attributes|Monster")
    FGameplayAttributeData MaxGroggyGauge;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetMonster, MaxGroggyGauge)
#pragma endregion

#pragma region[Replication Notify]
private:
    UFUNCTION()
    void OnRep_GroggyGauge(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_MaxGroggyGauge(const FGameplayAttributeData& OldValue);
#pragma endregion
};
