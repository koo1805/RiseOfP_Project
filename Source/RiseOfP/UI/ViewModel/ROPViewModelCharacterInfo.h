// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include <UI/Widget/Common/ROPWidgetStatRow.h>
#include "ROPViewModelCharacterInfo.generated.h"

class UAbilitySystemComponent;
class UROPCharacterInfoUILayoutData;
class UROPGrowthManagerComponent;
class UROPGrowthUILayoutData;
struct FGameplayAttribute;
struct FOnAttributeChangeData;
struct FROPCharacterStatLayout;

/**
 * 캐릭터 정보 창 ViewModel (HUD와 같은 수명, 전역 컬렉션 "CharacterInfo")
 *
 * 채우는 쪽 : AROPHUD (SetLayout 1회, PlayerState가 정해지면 BindPlayer)
 * 보는 쪽   : UROPWidgetCharacterInfo (열릴 때 BeginView, 닫힐 때 EndView)
 *
 * 값은 모두 복제된 Attribute와 강화 컴포넌트에서 읽기만 한다. 창이 열려 있는 동안에만 다시 계산한다.
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelCharacterInfo : public UMVVMViewModelBase
{
    GENERATED_BODY()

#pragma region [Owner]
public:
    void SetLayout(UROPGrowthUILayoutData* InGrowthLayout, UROPCharacterInfoUILayoutData* InInfoLayout);

    /* 구독한다. 둘 다 nullptr이면 해제만 한다 */
    void BindPlayer(UROPGrowthManagerComponent* InGrowthManager, UAbilitySystemComponent* InASC);
    void UnbindPlayer();
#pragma endregion

#pragma region [View]
public:
    void BeginView();
    void EndView();

    int32 GetLevel() const { return Level; }
    int64 GetRequiredErgo() const { return RequiredErgo; }
    const TArray<FROPStatRowData>& GetBaseStats() const { return BaseStats; }
    const TArray<FROPStatRowData>& GetNormalStats() const { return NormalStats; }
    const TArray<FROPStatRowData>& GetAttackStats() const { return AttackStats; }
    const TArray<FROPStatRowData>& GetDefenseStats() const { return DefenseStats; }
#pragma endregion

private:
    void HandleGrowthChanged();
    void HandleAttributeChanged(const FOnAttributeChangeData& Data);

    /* 줄에 쓰는 Attribute 목록 (중복 없음) */
    TArray<FGameplayAttribute> GatherAttributes() const;

    void Refresh();
    void RefreshGrowth();
    void RefreshAttributes();
    void BuildRows(const TArray<FROPCharacterStatLayout>& Layouts, TArray<FROPStatRowData>& OutRows) const;

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetLevel, meta = (AllowPrivateAccess = "true"))
    int32 Level = 0;

    /* 다음 레벨까지 필요한 에르고. 더 올릴 수 없으면 음수 */
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetRequiredErgo, meta = (AllowPrivateAccess = "true"))
    int64 RequiredErgo = INDEX_NONE;

    /* 줄 목록은 통째로 다시 만들고 알린다 */
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetBaseStats, meta = (AllowPrivateAccess = "true"))
    TArray<FROPStatRowData> BaseStats;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetNormalStats, meta = (AllowPrivateAccess = "true"))
    TArray<FROPStatRowData> NormalStats;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetAttackStats, meta = (AllowPrivateAccess = "true"))
    TArray<FROPStatRowData> AttackStats;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetDefenseStats, meta = (AllowPrivateAccess = "true"))
    TArray<FROPStatRowData> DefenseStats;

    UPROPERTY(Transient)
    TObjectPtr<UROPGrowthUILayoutData> GrowthLayout;

    UPROPERTY(Transient)
    TObjectPtr<UROPCharacterInfoUILayoutData> InfoLayout;

    TWeakObjectPtr<UROPGrowthManagerComponent> GrowthManager;
    TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;

    bool bViewing = false;
};
