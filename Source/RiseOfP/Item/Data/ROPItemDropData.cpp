// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPItemDropData.h"
#include <Misc/DataValidation.h>

void UROPItemDropData::RollDrops(TArray<FROPDropItem>& OutDirectItems, TArray<FROPDropItem>& OutPickupItems) const
{
    OutDirectItems.Reset();
    OutPickupItems.Reset();

    /* 확정 드랍 */
    TArray<FROPDropItem>& GuaranteedResult = bGrantGuaranteedDirectly ? OutDirectItems : OutPickupItems;
    for (const FROPDropItem& Item : GuaranteedItems)
    {
        AddDropItem(GuaranteedResult, Item);
    }

    /* 확률 드랍 */
    for (int32 Count = 0; Count < MaxDropCount; ++Count)
    {
        const FROPDropGroup* Group = RollGroup();
        if (const FROPDropItem* Item = Group ? RollItem(*Group) : nullptr)
        {
            AddDropItem(OutPickupItems, *Item);
        }
    }
}

const FROPDropGroup* UROPItemDropData::RollGroup() const
{
    /* 난수 하나를 누적 확률과 비교한다 → 설정한 DropChance가 그대로 실제 확률이 된다 */
    const float Roll = FMath::FRand();
    float AccumulatedChance = 0.f;

    for (const FROPDropGroup& Group : DropGroups)
    {
        if (Group.DropChance <= 0.f)
        {
            continue;
        }

        AccumulatedChance += Group.DropChance;
        if (Roll <= AccumulatedChance)
        {
            return &Group;
        }
    }

    return nullptr;
}

const FROPDropItem* UROPItemDropData::RollItem(const FROPDropGroup& Group)
{
    float TotalWeight = 0.f;
    for (const FROPWeightedDropItem& Candidate : Group.Items)
    {
        TotalWeight += FMath::Max(0.f, Candidate.Weight);
    }

    const float Roll = FMath::FRand() * TotalWeight;
    float AccumulatedWeight = 0.f;
    const FROPDropItem* Selected = nullptr;

    for (const FROPWeightedDropItem& Candidate : Group.Items)
    {
        if (Candidate.Weight <= 0.f)
        {
            continue;
        }

        /* 소수점 오차로 끝까지 넘어가면 마지막 후보가 남는다 */
        Selected = &Candidate.Item;
        AccumulatedWeight += Candidate.Weight;
        if (Roll <= AccumulatedWeight)
        {
            break;
        }
    }

    return Selected;
}

void UROPItemDropData::AddDropItem(TArray<FROPDropItem>& OutItems, const FROPDropItem& NewItem)
{
    if (!NewItem.ItemId.IsValid() || NewItem.Quantity <= 0)
    {
        return;
    }

    FROPDropItem* Existing = OutItems.FindByPredicate([&NewItem](const FROPDropItem& Item)
    {
        return Item.ItemId == NewItem.ItemId;
    });

    if (Existing)
    {
        Existing->Quantity += NewItem.Quantity;
    }
    else
    {
        OutItems.Add(NewItem);
    }
}

#if WITH_EDITOR
EDataValidationResult UROPItemDropData::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);

    auto AddValidationError = [&Context, &Result](const FString& Message)
    {
        Context.AddError(FText::FromString(Message));
        Result = EDataValidationResult::Invalid;
    };

    for (int32 Index = 0; Index < GuaranteedItems.Num(); ++Index)
    {
        if (!GuaranteedItems[Index].ItemId.IsValid())
        {
            AddValidationError(FString::Printf(TEXT("GuaranteedItems[%d] : ItemId가 비어 있습니다."), Index));
        }
    }

    float TotalChance = 0.f;
    for (int32 GroupIndex = 0; GroupIndex < DropGroups.Num(); ++GroupIndex)
    {
        const FROPDropGroup& Group = DropGroups[GroupIndex];
        TotalChance += Group.DropChance;

        float TotalWeight = 0.f;
        for (int32 ItemIndex = 0; ItemIndex < Group.Items.Num(); ++ItemIndex)
        {
            const FROPWeightedDropItem& Candidate = Group.Items[ItemIndex];
            TotalWeight += FMath::Max(0.f, Candidate.Weight);

            if (!Candidate.Item.ItemId.IsValid())
            {
                AddValidationError(FString::Printf(TEXT("DropGroups[%d].Items[%d] : ItemId가 비어 있습니다."), GroupIndex, ItemIndex));
            }
        }

        if (TotalWeight <= 0.f)
        {
            AddValidationError(FString::Printf(TEXT("DropGroups[%d] : 뽑을 수 있는 아이템이 없습니다."), GroupIndex));
        }
    }

    if (TotalChance > 1.f + KINDA_SMALL_NUMBER)
    {
        AddValidationError(FString::Printf(TEXT("DropChance 합이 1을 넘습니다. (%.3f)"), TotalChance));
    }

    return Result;
}
#endif