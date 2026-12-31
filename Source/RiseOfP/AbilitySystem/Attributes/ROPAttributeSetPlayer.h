// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Attributes/ROPAttributeSetBase.h>
#include "ROPAttributeSetPlayer.generated.h"

/**
 * 플레이어 전용 Attribute. ROPPlayerState에 둔다.
 */
UCLASS()
class RISEOFP_API UROPAttributeSetPlayer : public UROPAttributeSetBase
{
    GENERATED_BODY()

public:
    UROPAttributeSetPlayer();

#pragma region[Parent Functions Override]
public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
    virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;
    virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;
#pragma endregion

#pragma region[Attributes]
public:
    /* 현재 스태미나 */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Stamina, Category = "Attributes|Player")
    FGameplayAttributeData Stamina;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetPlayer, Stamina)

    /* 최대 스태미나 */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxStamina, Category = "Attributes|Player")
    FGameplayAttributeData MaxStamina;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetPlayer, MaxStamina)

    /* 현재 페이블 */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Fable, Category = "Attributes|Player")
    FGameplayAttributeData Fable;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetPlayer, Fable)

    /* 최대 페이블 */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxFable, Category = "Attributes|Player")
    FGameplayAttributeData MaxFable;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetPlayer, MaxFable)

    /* 현재 리전암 게이지 (원작 SlaveMagazine) */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_LegionGauge, Category = "Attributes|Player")
    FGameplayAttributeData LegionGauge;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetPlayer, LegionGauge)

    /* 최대 리전암 게이지 */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxLegionGauge, Category = "Attributes|Player")
    FGameplayAttributeData MaxLegionGauge;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetPlayer, MaxLegionGauge)

    /* 공격 스태미나 소모 감소율 (0 ~ 1, 기본 0). 소모량 x (1 - 이 값). 버프 GE가 더한다 (원작 ATTACK_STAMINA_REDUCTION_RATIO / 10000) */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_AttackStaminaReduction, Category = "Attributes|Player")
    FGameplayAttributeData AttackStaminaReduction;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetPlayer, AttackStaminaReduction)

    /* 회피 스태미나 소모 감소율 (0 ~ 1, 기본 0). 소모량 x (1 - 이 값). 버프 GE가 더한다 (원작 DASH_STAMINA_REDUCTION_RATIO / 10000) */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_DodgeStaminaReduction, Category = "Attributes|Player")
    FGameplayAttributeData DodgeStaminaReduction;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetPlayer, DodgeStaminaReduction)

    /* 현재 가드 리게인 (원작 GUARD_REGAIN_POINT_CURRENT). 가드로 깎인 체력만큼 쌓이고, 공격을 맞히면 이 안에서 체력을 회복한다 */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_GuardRegain, Category = "Attributes|Player")
    FGameplayAttributeData GuardRegain;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetPlayer, GuardRegain)

    /* 최대 가드 리게인 (원작 GUARD_REGAIN_POINT_MAX). 기본값은 DA_PlayerStats, 활력을 올리면 늘고, 회복량 계산의 기준이 된다 */
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxGuardRegain, Category = "Attributes|Player")
    FGameplayAttributeData MaxGuardRegain;
    ROP_ATTRIBUTE_ACCESSORS(UROPAttributeSetPlayer, MaxGuardRegain)
#pragma endregion

#pragma region[Stamina]
public:
    /* 감소율을 반영한 스태미나 소모량. ASC에 플레이어 속성이 없으면(몬스터) 그대로 돌려준다 */
    static float ApplyAttackStaminaReduction(const UAbilitySystemComponent* ASC, float Cost);
    static float ApplyDodgeStaminaReduction(const UAbilitySystemComponent* ASC, float Cost);

private:
    static float ApplyStaminaReduction(const UAbilitySystemComponent* ASC, const FGameplayAttribute& ReductionAttribute, float Cost);
#pragma endregion

#pragma region[Fable]
public:
    /* 페이블 한 칸의 점수 (원작 PCInfo._max_frenzy_gauge_per_unit) */
    static constexpr float FablePointsPerUnit = 4000.f;

    /* 기본 칸 수 (원작 PCInfo._frenzy_unit_count) -> MaxFable = 칸 수 x FablePointsPerUnit */
    static constexpr int32 DefaultFableUnitCount = 3;

    /* 지금 찬 칸 수 (덜 찬 칸은 세지 않음) */
    int32 GetFableUnits() const { return FMath::FloorToInt32(GetFable() / FablePointsPerUnit); }

    /* 최대 칸 수 */
    int32 GetMaxFableUnits() const { return FMath::FloorToInt32(GetMaxFable() / FablePointsPerUnit); }
#pragma endregion

#pragma region[Legion Arm]
public:
    /* 리전암 게이지 기본 최대값 (원작 PCInfo._slave_magazine_point). 기본 팔은 한 번에 36을 쓴다 */
    static constexpr float DefaultMaxLegionGauge = 172.f;
#pragma endregion

#pragma region[Guard Regain]
public:
    /* 가드 리게인 처리 (서버). ASC에 플레이어 속성이 없으면(몬스터) 아무것도 하지 않는다. Reason은 로그용 (ROP.Debug.GuardRegain 1) */

    /* 가드로 잃은 체력만큼 쌓는다. 최대 가드 리게인까지 */
    static void AddGuardRegain(UAbilitySystemComponent* ASC, float LostHealth, const TCHAR* Reason);

    /* 최대 가드 리게인 x HealRatio 만큼 체력을 회복하고, 회복한 만큼 리게인을 줄인다.
       쌓인 리게인과 잃은 체력을 넘지 않는다. 회복한 양을 돌려준다 */
    static float RecoverHealthFromGuardRegain(UAbilitySystemComponent* ASC, float HealRatio, const TCHAR* Reason);

    /* 쌓인 리게인을 모두 버린다 (가드하지 못하고 맞음, 기절) */
    static void ClearGuardRegain(UAbilitySystemComponent* ASC, const TCHAR* Reason);
#pragma endregion

#pragma region[Replication Notify]
private:
    UFUNCTION()
    void OnRep_Stamina(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_MaxStamina(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_Fable(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_MaxFable(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_LegionGauge(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_MaxLegionGauge(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_AttackStaminaReduction(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_DodgeStaminaReduction(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_GuardRegain(const FGameplayAttributeData& OldValue);

    UFUNCTION()
    void OnRep_MaxGuardRegain(const FGameplayAttributeData& OldValue);
#pragma endregion
};
