// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Attributes/ROPAttributeSetBase.h>
#include "ROPAttributeSetCommon.generated.h"

/**
 * 공통 Attribute (플레이어·몬스터 모두 가진다).
 *
 * IncomingDamage는 메타 Attribute: 피해 GameplayEffect가 여기에 값을 더하면
 * PostGameplayEffectExecute에서 Health를 깎고 0으로 되돌린다(리플리케이트 안 함).
 * IncomingTough도 메타 Attribute: GE가 더하면 ApplyToughDamage로 Tough를 깎는다 (피격 판정은 ApplyToughDamage를 바로 부름).
 */
UCLASS()
class RISEOFP_API UROPAttributeSetCommon : public UROPAttributeSetBase
{
    GENERATED_BODY()

public:
    UROPAttributeSetCommon();

#pragma region[Parent Functions Override]
public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
    virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;
    virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;
#pragma endregion

#pragma region[Attributes]
public:
    /* 현재 체력 */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Health, Category = "Attributes|Common")
    FGameplayAttributeData Health;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetCommon, Health)

    /* 최대 체력 */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxHealth, Category = "Attributes|Common")
    FGameplayAttributeData MaxHealth;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetCommon, MaxHealth)

    /* 공격력 */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_AttackPower, Category = "Attributes|Common")
    FGameplayAttributeData AttackPower;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetCommon, AttackPower)

    /* 방어력 */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Defense, Category = "Attributes|Common")
    FGameplayAttributeData Defense;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetCommon, Defense)

    /* 메타 Attribute - 받은 피해 (서버에서만 계산, 리플리케이트 안 함) */
    UPROPERTY(BlueprintReadOnly, Category = "Attributes|Meta")
    FGameplayAttributeData IncomingDamage;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetCommon, IncomingDamage)

    /* 현재 강인도 (0 이하가 되면 깨짐 -> 피격 몽타주, 최대치로 다시 채움) */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Tough, Category = "Attributes|Tough")
    FGameplayAttributeData Tough;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetCommon, Tough)

    /* 최대 강인도 */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxTough, Category = "Attributes|Tough")
    FGameplayAttributeData MaxTough;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetCommon, MaxTough)

    /* 초당 강인도 회복량 (서버만 씀, 리플리케이트 안 함) */
    UPROPERTY(BlueprintReadOnly, Category = "Attributes|Tough")
    FGameplayAttributeData ToughRestore;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetCommon, ToughRestore)

    /* 마지막으로 강인도가 깎인 뒤 회복 시작까지 지연 (초, 서버만 씀) */
    UPROPERTY(BlueprintReadOnly, Category = "Attributes|Tough")
    FGameplayAttributeData ToughRecoveryDelay;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetCommon, ToughRecoveryDelay)

    /* 메타 Attribute - 받은 강인도 피해 (서버에서만 계산, 리플리케이트 안 함) */
    UPROPERTY(BlueprintReadOnly, Category = "Attributes|Meta")
    FGameplayAttributeData IncomingTough;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetCommon, IncomingTough)
#pragma endregion

#pragma region[Health Depleted]
private:
    bool IsDownedOrDead() const;

    /**
     * 체력이 0이 되면 소유 액터(ASC)로 Event.Character.Health.Depleted를 보낸다 (서버).
     * 이후 처리(바로 사망 / 기절 후 소생 대기)는 이 이벤트로 발동하는 공통 체력 0 처리 어빌리티가 맡는다.
     */
    void SendHealthDepletedEvent(const FGameplayEffectModCallbackData& Data, float Damage) const;
#pragma endregion

#pragma region[Damage Event]
private:
    /* 피해가 확정되면 월드 피해 이벤트(UROPDamageEventSubsystem)로 알린다 (서버). 가해자 쪽 처리(피해 숫자 등)가 받는다 */
    void BroadcastDamageApplied(const FGameplayEffectModCallbackData& Data, float Damage) const;
#pragma endregion

#pragma region[Tough]
public:
    /* 강인도 피해 반영 (서버) : 0 이하면 깨짐 -> 최대치로 다시 채우고 true / 남으면 회복 타이머 다시 시작하고 false
       피격 판정(UROPGA_HitReact)이 바로 부르고, IncomingTough 메타 Attribute도 여기로 온다 */
    bool ApplyToughDamage(float ToughDamage);

private:
    /* 회복 : 지연 시간 뒤 ToughRecoveryInterval마다 ToughRestore x 간격만큼 채움 (서버) */
    void StartToughRecovery();
    void BeginToughRecovery();
    void TickToughRecovery();
    void StopToughRecovery();

private:
    static constexpr float ToughRecoveryInterval = 0.1f;

    FTimerHandle ToughRecoveryDelayHandle;
    FTimerHandle ToughRecoveryTickHandle;
#pragma endregion

#pragma region[Replication Notify]
private:
    UFUNCTION()
    void OnRep_Health(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_AttackPower(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_Defense(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_Tough(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_MaxTough(const FGameplayAttributeData& OldValue);
#pragma endregion
};
