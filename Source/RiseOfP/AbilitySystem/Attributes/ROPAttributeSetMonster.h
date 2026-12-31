// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Attributes/ROPAttributeSetBase.h>
#include <Data/Stat/ROPMonsterStatData.h>
#include <Engine/TimerHandle.h>
#include "ROPAttributeSetMonster.generated.h"

struct FOnAttributeChangeData;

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

    /* 리게인 : 한동안 맞지 않으면 되찾는 체력 (단위는 체력과 같다) */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_HealthRegain, Category = "Attributes|Monster")
    FGameplayAttributeData HealthRegain;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetMonster, HealthRegain)
#pragma endregion

#pragma region[Replication Notify]
private:
    UFUNCTION()
    void OnRep_GroggyGauge(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_MaxGroggyGauge(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_HealthRegain(const FGameplayAttributeData& OldValue);
#pragma endregion

#pragma region[Health Regain]
public:
    /* 리게인 규칙을 정하고 체력 변화를 구독한다 (서버. 초기 스탯을 넣은 뒤에 부른다) */
    void SetupHealthRegain(const FROPMonsterRegainData& InRegainData);

private:
    /* 체력이 줄면 리게인을 쌓고 회복을 미룬다 */
    void HandleHealthChanged(const FOnAttributeChangeData& Data);

    void BeginRegainRecovery();
    void TickRegainRecovery();
    void StopRegainRecovery();

    /* 회복 주기 (초) */
    static constexpr float RegainRecoveryInterval = 0.1f;

    FROPMonsterRegainData RegainData;
    FDelegateHandle HealthChangedHandle;
    FTimerHandle RegainRecoveryDelayHandle;
    FTimerHandle RegainRecoveryTickHandle;
#pragma endregion
};
