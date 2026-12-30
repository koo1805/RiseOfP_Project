// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include <MVVMViewModelBase.h>
#include <TimerManager.h>
#include "ROPViewModelGrowth.generated.h"

class UAbilitySystemComponent;
class UROPCurrencyManagerComponent;
class UROPGrowthData;
class UROPGrowthManagerComponent;
class UROPGrowthUILayoutData;
class UTexture2D;
struct FOnAttributeChangeData;

/* 확정 버튼의 상태 */
UENUM(BlueprintType)
enum class EROPGrowthConfirmState : uint8
{
    // 성장 컴포넌트·데이터가 없다
    Unavailable,
    // 올린 스탯이 없다
    NoChange,
    NotEnoughErgo,
    Ready,
    // 서버 응답 대기
    Waiting,
};

/* 창에 잠깐 알릴 내용 */
UENUM(BlueprintType)
enum class EROPGrowthNotice : uint8
{
    None,
    // 서버가 거절했다
    Rejected,
    // 응답이 오지 않았다
    Timeout,
    // 편집 중 레벨이 바뀌어 임시 편집을 비웠다
    LevelChanged,
};

/* 스탯 한 줄 */
USTRUCT(BlueprintType)
struct FROPGrowthStatView
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Growth")
    FGameplayTag StatTag;

    UPROPERTY(BlueprintReadOnly, Category = "Growth")
    FText Label;

    UPROPERTY(BlueprintReadOnly, Category = "Growth")
    TSoftObjectPtr<UTexture2D> Icon;

    UPROPERTY(BlueprintReadOnly, Category = "Growth")
    int32 CurrentValue = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Growth")
    int32 PlannedValue = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Growth")
    bool bCanIncrease = false;

    UPROPERTY(BlueprintReadOnly, Category = "Growth")
    bool bCanDecrease = false;
};

/* 능력치 미리보기 한 줄 */
USTRUCT(BlueprintType)
struct FROPGrowthPreviewRow
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Growth")
    FText Label;

    UPROPERTY(BlueprintReadOnly, Category = "Growth")
    float CurrentValue = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Growth")
    float ExpectedValue = 0.f;
};

/* 레벨·에르고 요약 */
USTRUCT(BlueprintType)
struct FROPGrowthSummary
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Growth")
    int32 Level = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Growth")
    int32 PlannedLevel = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Growth")
    int64 OwnedErgo = 0;

    /* 올린 만큼의 비용. 올린 것이 없으면 다음 1레벨의 비용. 더 올릴 수 없으면 음수 */
    UPROPERTY(BlueprintReadOnly, Category = "Growth")
    int64 RequiredErgo = INDEX_NONE;

    /* 지금 편집에 더해 앞으로 더 올릴 수 있는 레벨 수 */
    UPROPERTY(BlueprintReadOnly, Category = "Growth")
    int32 AffordableLevels = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Growth")
    EROPGrowthConfirmState ConfirmState = EROPGrowthConfirmState::Unavailable;

    bool HasPlan() const { return PlannedLevel > Level; }
};

/**
 * 강화 창 ViewModel (HUD와 같은 수명, 전역 컬렉션 "Growth")
 *
 * 채우는 쪽 : AROPHUD (SetLayout 1회, PlayerState가 정해지면 BindGrowth)
 * 보는 쪽   : UROPWidgetGrowth (열릴 때 BeginEdit, 닫힐 때 EndEdit)
 *
 *  - 임시 편집(PlannedIncreases)은 이 클라이언트에만 있다. 확정하면 ServerRequestUpgrade를 한 번 부른다
 *  - 응답 대기는 레벨 변경(성공), 거절 알림, RequestTimeout 중 먼저 온 것으로 끝난다. 창을 닫아도 대기는 이어진다
 *  - 레벨이 바뀌면 비용의 기준이 달라지므로 임시 편집을 비운다. 에르고만 바뀌면 편집은 두고 확정 가능 여부만 다시 정한다
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelGrowth : public UMVVMViewModelBase
{
    GENERATED_BODY()

#pragma region [Owner]
public:
    void SetLayout(UROPGrowthUILayoutData* InLayoutData);

    /* 구독하고 현재 값으로 채운다. InGrowthManager가 nullptr이면 해제만 한다 */
    void BindGrowth(UROPGrowthManagerComponent* InGrowthManager, UROPCurrencyManagerComponent* InCurrencyManager, UAbilitySystemComponent* InASC);
    void UnbindGrowth();
#pragma endregion

#pragma region [View]
public:
    /* 창이 열림 / 닫힘. 닫으면 임시 편집을 버린다 */
    void BeginEdit();
    void EndEdit();

    /* 임시로 1 올리거나 내린다 (Delta의 부호만 쓴다). 바뀌었으면 true */
    UFUNCTION(BlueprintCallable, Category = "Growth")
    bool StepStat(FGameplayTag StatTag, int32 Delta);

    /* 서버에 강화를 요청한다. Ready가 아니면 아무것도 하지 않고 false */
    UFUNCTION(BlueprintCallable, Category = "Growth")
    bool Confirm();
#pragma endregion

#pragma region Getters
public:
    const TArray<FROPGrowthStatView>& GetStats() const { return Stats; }
    const TArray<FROPGrowthPreviewRow>& GetPreviewRows() const { return PreviewRows; }
    const TArray<FROPGrowthPreviewRow>& GetWeaponPreviewRows() const { return WeaponPreviewRows; }
    const FROPGrowthSummary& GetSummary() const { return Summary; }
    EROPGrowthNotice GetNotice() const { return Notice; }
#pragma endregion

private:
    void HandleGrowthChanged();
    void HandleUpgradeResult(bool bAccepted);
    void HandleCurrencyChanged(const FGameplayTag& CurrencyTag, int32 NewAmount, int32 OldAmount);
    void HandleAttributeChanged(const FOnAttributeChangeData& Data);
    void HandleRequestTimeout();

    /* 응답 대기를 끝낸다 */
    void FinishRequest(EROPGrowthNotice InNotice);

    /* 지금 상태로 화면 값을 모두 다시 계산한다 (창이 열려 있을 때만) */
    void Refresh();
    void RefreshStats(const UROPGrowthManagerComponent& Growth, const UROPGrowthData& Data, bool bCanAffordNext);
    void RefreshPreview(const UROPGrowthManagerComponent& Growth, const UROPGrowthData& Data);
    void RefreshWeaponPreview();

    /* 비어 있거나 계산할 수 없는 비용은 살 수 없는 것으로 본다 */
    bool CanAfford(const UROPGrowthManagerComponent& Growth, int32 LevelCount) const;

    int32 GetPlannedIncrease(const FGameplayTag& StatTag) const;
    int32 GetPlannedLevelCount() const;
    int64 GetOwnedErgo() const;

    void SetNotice(EROPGrowthNotice NewValue);

private:
    /* 묶음 값은 통째로 다시 만들고 알린다 */
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetStats, meta = (AllowPrivateAccess = "true"))
    TArray<FROPGrowthStatView> Stats;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetPreviewRows, meta = (AllowPrivateAccess = "true"))
    TArray<FROPGrowthPreviewRow> PreviewRows;

    /* 무기 예상 공격력 (비어 있으면 위젯이 영역을 숨긴다) */
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetWeaponPreviewRows, meta = (AllowPrivateAccess = "true"))
    TArray<FROPGrowthPreviewRow> WeaponPreviewRows;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetSummary, meta = (AllowPrivateAccess = "true"))
    FROPGrowthSummary Summary;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetNotice, meta = (AllowPrivateAccess = "true"))
    EROPGrowthNotice Notice = EROPGrowthNotice::None;

    UPROPERTY(Transient)
    TObjectPtr<UROPGrowthUILayoutData> LayoutData;

    /* 임시로 올린 양 (0인 항목은 두지 않는다) */
    TMap<FGameplayTag, int32> PlannedIncreases;

    TWeakObjectPtr<UROPGrowthManagerComponent> GrowthManager;
    TWeakObjectPtr<UROPCurrencyManagerComponent> CurrencyManager;
    TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;

    bool bEditing = false;
    bool bWaitingResponse = false;

    /* 마지막으로 확인한 레벨 (바뀌었는지 비교) */
    int32 LastLevel = 0;

    FTimerHandle RequestTimeoutHandle;

    /* 응답을 기다리는 최대 시간 (초) */
    static constexpr float RequestTimeout = 5.f;
};