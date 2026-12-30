// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelGrowth.h"
#include <AbilitySystemComponent.h>
#include <Engine/World.h>
#include <Data/Growth/ROPGrowthData.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Player/Currency/ROPCurrencyManagerComponent.h>
#include <Player/Growth/ROPGrowthManagerComponent.h>
#include <UI/Data/ROPGrowthUILayoutData.h>

#pragma region [Owner]
void UROPViewModelGrowth::SetLayout(UROPGrowthUILayoutData* InLayoutData)
{
    LayoutData = InLayoutData;
}

void UROPViewModelGrowth::BindGrowth(UROPGrowthManagerComponent* InGrowthManager, UROPCurrencyManagerComponent* InCurrencyManager, UAbilitySystemComponent* InASC)
{
    if (InGrowthManager && GrowthManager.Get() == InGrowthManager && AbilitySystem.Get() == InASC)
    {
        return;
    }

    UnbindGrowth();

    if (!InGrowthManager)
    {
        return;
    }

    GrowthManager = InGrowthManager;
    InGrowthManager->OnGrowthChanged.AddUObject(this, &ThisClass::HandleGrowthChanged);
    InGrowthManager->OnUpgradeResult.AddUObject(this, &ThisClass::HandleUpgradeResult);
    LastLevel = InGrowthManager->GetLevel();

    CurrencyManager = InCurrencyManager;
    if (InCurrencyManager)
    {
        InCurrencyManager->OnCurrencyChanged.AddUObject(this, &ThisClass::HandleCurrencyChanged);
    }

    /* 레벨보다 능력치가 늦게 복제돼도 현재값이 맞도록 미리보기에 쓰는 Attribute를 구독한다 */
    AbilitySystem = InASC;
    if (InASC && LayoutData)
    {
        for (const FROPGrowthUIPreviewLayout& Row : LayoutData->PreviewRows)
        {
            if (Row.Attribute.IsValid())
            {
                InASC->GetGameplayAttributeValueChangeDelegate(Row.Attribute).AddUObject(this, &ThisClass::HandleAttributeChanged);
            }
        }
    }

    Refresh();
}

void UROPViewModelGrowth::UnbindGrowth()
{
    if (UROPGrowthManagerComponent* Growth = GrowthManager.Get())
    {
        Growth->OnGrowthChanged.RemoveAll(this);
        Growth->OnUpgradeResult.RemoveAll(this);
    }
    if (UROPCurrencyManagerComponent* Currency = CurrencyManager.Get())
    {
        Currency->OnCurrencyChanged.RemoveAll(this);
    }

    UAbilitySystemComponent* ASC = AbilitySystem.Get();
    if (ASC && LayoutData)
    {
        for (const FROPGrowthUIPreviewLayout& Row : LayoutData->PreviewRows)
        {
            if (Row.Attribute.IsValid())
            {
                ASC->GetGameplayAttributeValueChangeDelegate(Row.Attribute).RemoveAll(this);
            }
        }
    }

    GrowthManager.Reset();
    CurrencyManager.Reset();
    AbilitySystem.Reset();
    LastLevel = 0;

    /* 요청을 보낸 PlayerState가 없어졌으므로 응답도 오지 않는다 */
    PlannedIncreases.Reset();
    FinishRequest(EROPGrowthNotice::None);
}
#pragma endregion

#pragma region [View]
void UROPViewModelGrowth::BeginEdit()
{
    bEditing = true;
    PlannedIncreases.Reset();
    SetNotice(EROPGrowthNotice::None);

    if (!LayoutData || !GrowthManager.IsValid() || !GrowthManager->GetGrowthData())
    {
        UE_LOG(LogROPGame, Warning, TEXT("Growth window has nothing to show. Layout[%s] GrowthManager[%s]"),
            *GetNameSafe(LayoutData), *GetNameSafe(GrowthManager.Get()));
    }

    Refresh();
}

void UROPViewModelGrowth::EndEdit()
{
    bEditing = false;
    PlannedIncreases.Reset();
    SetNotice(EROPGrowthNotice::None);
}

bool UROPViewModelGrowth::StepStat(FGameplayTag StatTag, int32 Delta)
{
    const FROPGrowthStatView* Stat = Stats.FindByPredicate([&StatTag](const FROPGrowthStatView& Each)
    {
        return Each.StatTag == StatTag;
    });

    if (!bEditing || !Stat || Delta == 0 || !(Delta > 0 ? Stat->bCanIncrease : Stat->bCanDecrease))
    {
        return false;
    }

    const int32 NewIncrease = GetPlannedIncrease(StatTag) + FMath::Sign(Delta);
    if (NewIncrease > 0)
    {
        PlannedIncreases.Add(StatTag, NewIncrease);
    }
    else
    {
        PlannedIncreases.Remove(StatTag);
    }

    SetNotice(EROPGrowthNotice::None);
    Refresh();
    return true;
}

bool UROPViewModelGrowth::Confirm()
{
    UROPGrowthManagerComponent* Growth = GrowthManager.Get();
    if (!bEditing || !Growth || bWaitingResponse || Summary.ConfirmState != EROPGrowthConfirmState::Ready)
    {
        return false;
    }

    TArray<FROPGrowthStatEntry> Increases;
    for (const TPair<FGameplayTag, int32>& Pair : PlannedIncreases)
    {
        FROPGrowthStatEntry& Entry = Increases.AddDefaulted_GetRef();
        Entry.StatTag = Pair.Key;
        Entry.Value = Pair.Value;
    }

    /* 호스트에서는 요청 안에서 결과까지 바로 오므로 대기 상태를 먼저 만든다 */
    bWaitingResponse = true;
    SetNotice(EROPGrowthNotice::None);
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(RequestTimeoutHandle, this, &ThisClass::HandleRequestTimeout, RequestTimeout, false);
    }
    Refresh();

    Growth->ServerRequestUpgrade(Increases, LastLevel);
    return true;
}
#pragma endregion

#pragma region [Events]
void UROPViewModelGrowth::HandleGrowthChanged()
{
    const UROPGrowthManagerComponent* Growth = GrowthManager.Get();
    const int32 NewLevel = Growth ? Growth->GetLevel() : 0;
    if (NewLevel == LastLevel)
    {
        Refresh();
        return;
    }

    LastLevel = NewLevel;

    /* 비용의 기준이 달라졌으므로 임시 편집은 버린다. 내가 요청한 것이 아닌데 편집 중이었으면 알린다 */
    const bool bUnexpected = !bWaitingResponse && !PlannedIncreases.IsEmpty();
    PlannedIncreases.Reset();
    FinishRequest(bUnexpected ? EROPGrowthNotice::LevelChanged : EROPGrowthNotice::None);
}

void UROPViewModelGrowth::HandleUpgradeResult(bool bAccepted)
{
    /* 성공은 레벨 변경으로 끝낸다 (알림이 레벨 복제보다 먼저 오면 이전 레벨로 다시 편집할 수 있게 되므로) */
    if (!bAccepted && bWaitingResponse)
    {
        FinishRequest(EROPGrowthNotice::Rejected);
    }
}

void UROPViewModelGrowth::HandleRequestTimeout()
{
    /* 늦게 처리되더라도 레벨이 바뀌므로, 다시 보낸 요청은 서버의 ExpectedLevel 검사에서 걸러진다 */
    if (bWaitingResponse)
    {
        FinishRequest(EROPGrowthNotice::Timeout);
    }
}

void UROPViewModelGrowth::FinishRequest(EROPGrowthNotice InNotice)
{
    bWaitingResponse = false;
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(RequestTimeoutHandle);
    }

    SetNotice(bEditing ? InNotice : EROPGrowthNotice::None);
    Refresh();
}

void UROPViewModelGrowth::HandleCurrencyChanged(const FGameplayTag& CurrencyTag, int32 NewAmount, int32 OldAmount)
{
    if (CurrencyTag == ROPGameplayTags::Currency_Ergo)
    {
        Refresh();
    }
}

void UROPViewModelGrowth::HandleAttributeChanged(const FOnAttributeChangeData& Data)
{
    Refresh();
}
#pragma endregion

#pragma region [Refresh]
void UROPViewModelGrowth::Refresh()
{
    if (!bEditing)
    {
        return;
    }

    const UROPGrowthManagerComponent* Growth = GrowthManager.Get();
    const UROPGrowthData* Data = Growth ? Growth->GetGrowthData() : nullptr;
    /* 레벨 0은 아직 복제되지 않은 상태 */
    if (!Data || !LayoutData || Growth->GetLevel() <= 0)
    {
        Stats.Reset();
        PreviewRows.Reset();
        WeaponPreviewRows.Reset();
        Summary = FROPGrowthSummary();
    }
    else
    {
        const int32 PlannedCount = GetPlannedLevelCount();
        RefreshStats(*Growth, *Data, CanAfford(*Growth, PlannedCount + 1));
        RefreshPreview(*Growth, *Data);
        RefreshWeaponPreview();

        /* 상한까지 남은 양 (임시 편집 반영) */
        int32 RemainingPoints = 0;
        for (const FROPGrowthStatView& Stat : Stats)
        {
            RemainingPoints += FMath::Max(0, Data->GetMaxStatValue() - Stat.PlannedValue);
        }

        Summary.Level = Growth->GetLevel();
        Summary.PlannedLevel = Summary.Level + PlannedCount;
        Summary.OwnedErgo = GetOwnedErgo();
        Summary.RequiredErgo = (PlannedCount > 0 || RemainingPoints > 0)
            ? Growth->GetUpgradeCost(Summary.Level, FMath::Max(1, PlannedCount))
            : INDEX_NONE;

        Summary.AffordableLevels = 0;
        int64 RemainErgo = Summary.OwnedErgo - (PlannedCount > 0 ? Summary.RequiredErgo : 0);
        while (Summary.AffordableLevels < RemainingPoints)
        {
            const int64 NextCost = Growth->GetUpgradeCost(Summary.PlannedLevel + Summary.AffordableLevels, 1);
            if (NextCost < 0 || NextCost > RemainErgo)
            {
                break;
            }
            RemainErgo -= NextCost;
            ++Summary.AffordableLevels;
        }

        if (bWaitingResponse)
        {
            Summary.ConfirmState = EROPGrowthConfirmState::Waiting;
        }
        else if (PlannedCount == 0)
        {
            Summary.ConfirmState = EROPGrowthConfirmState::NoChange;
        }
        else
        {
            Summary.ConfirmState = CanAfford(*Growth, PlannedCount) ? EROPGrowthConfirmState::Ready : EROPGrowthConfirmState::NotEnoughErgo;
        }
    }

    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Stats);
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(PreviewRows);
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(WeaponPreviewRows);
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Summary);
}

void UROPViewModelGrowth::RefreshStats(const UROPGrowthManagerComponent& Growth, const UROPGrowthData& Data, bool bCanAffordNext)
{
    Stats.Reset();
    for (const FROPGrowthUIStatLayout& Layout : LayoutData->Stats)
    {
        const int32 Increase = GetPlannedIncrease(Layout.StatTag);

        FROPGrowthStatView& Stat = Stats.AddDefaulted_GetRef();
        Stat.StatTag = Layout.StatTag;
        Stat.Label = Layout.Label;
        Stat.Icon = Layout.Icon;
        Stat.CurrentValue = Growth.GetStat(Layout.StatTag);
        Stat.PlannedValue = Stat.CurrentValue + Increase;
        Stat.bCanIncrease = !bWaitingResponse && bCanAffordNext && Stat.PlannedValue < Data.GetMaxStatValue();
        Stat.bCanDecrease = !bWaitingResponse && Increase > 0;
    }
}

void UROPViewModelGrowth::RefreshPreview(const UROPGrowthManagerComponent& Growth, const UROPGrowthData& Data)
{
    PreviewRows.Reset();

    const UAbilitySystemComponent* ASC = AbilitySystem.Get();
    if (!ASC)
    {
        return;
    }

    for (const FROPGrowthUIPreviewLayout& Layout : LayoutData->PreviewRows)
    {
        if (!Layout.Attribute.IsValid() || !ASC->HasAttributeSetForAttribute(Layout.Attribute))
        {
            continue;
        }

        /* 여러 스탯이 같은 능력치를 올리면 모두 더한다 */
        bool bLinked = false;
        float BonusDelta = 0.f;
        for (const FROPGrowthAttributeLink& Link : Data.GetAttributeLinks())
        {
            if (Link.DataTag != Layout.DataTag)
            {
                continue;
            }

            bLinked = true;
            const int32 InitialValue = Growth.GetInitialStat(Link.StatTag);
            const int32 CurrentValue = Growth.GetStat(Link.StatTag);
            const int32 PlannedValue = CurrentValue + GetPlannedIncrease(Link.StatTag);
            BonusDelta += Data.CalculateBonus(Link, InitialValue, PlannedValue) - Data.CalculateBonus(Link, InitialValue, CurrentValue);
        }

        /* 성장 데이터에 연결이 없는 능력치는 올려도 변하지 않으므로 보이지 않는다 */
        if (!bLinked)
        {
            continue;
        }

        FROPGrowthPreviewRow& Row = PreviewRows.AddDefaulted_GetRef();
        Row.Label = Layout.Label;
        Row.CurrentValue = ASC->GetNumericAttribute(Layout.Attribute);
        Row.ExpectedValue = Row.CurrentValue + BonusDelta;
    }
}

void UROPViewModelGrowth::RefreshWeaponPreview()
{
    /* 3단계(무기 보정)에서 채운다 */
    WeaponPreviewRows.Reset();
}

bool UROPViewModelGrowth::CanAfford(const UROPGrowthManagerComponent& Growth, int32 LevelCount) const
{
    const int64 Cost = Growth.GetUpgradeCost(Growth.GetLevel(), LevelCount);
    return Cost >= 0 && Cost <= GetOwnedErgo();
}

int32 UROPViewModelGrowth::GetPlannedIncrease(const FGameplayTag& StatTag) const
{
    return PlannedIncreases.FindRef(StatTag);
}

int32 UROPViewModelGrowth::GetPlannedLevelCount() const
{
    int32 Count = 0;
    for (const TPair<FGameplayTag, int32>& Pair : PlannedIncreases)
    {
        Count += Pair.Value;
    }
    return Count;
}

int64 UROPViewModelGrowth::GetOwnedErgo() const
{
    const UROPCurrencyManagerComponent* Currency = CurrencyManager.Get();
    return Currency ? Currency->GetCurrency(ROPGameplayTags::Currency_Ergo) : 0;
}

void UROPViewModelGrowth::SetNotice(EROPGrowthNotice NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(Notice, NewValue);
}
#pragma endregion