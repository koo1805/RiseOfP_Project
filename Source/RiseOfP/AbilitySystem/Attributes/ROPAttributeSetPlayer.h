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
#pragma endregion
};
