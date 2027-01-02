// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelCharacterInfo.h"
#include <AbilitySystemComponent.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Player/Growth/ROPGrowthManagerComponent.h>
#include <UI/Data/ROPCharacterInfoUILayoutData.h>
#include <UI/Data/ROPGrowthUILayoutData.h>

#pragma region [Owner]
void UROPViewModelCharacterInfo::SetLayout(UROPGrowthUILayoutData* InGrowthLayout, UROPCharacterInfoUILayoutData* InInfoLayout)
{
    GrowthLayout = InGrowthLayout;
    InfoLayout = InInfoLayout;
}

void UROPViewModelCharacterInfo::BindPlayer(UROPGrowthManagerComponent* InGrowthManager, UAbilitySystemComponent* InASC)
{
    UnbindPlayer();

    GrowthManager = InGrowthManager;
    if (InGrowthManager)
    {
        InGrowthManager->OnGrowthChanged.AddUObject(this, &ThisClass::HandleGrowthChanged);
    }

    AbilitySystem = InASC;
    if (InASC)
    {
        for (const FGameplayAttribute& Attribute : GatherAttributes())
        {
            InASC->GetGameplayAttributeValueChangeDelegate(Attribute).AddUObject(this, &ThisClass::HandleAttributeChanged);
        }
    }

    Refresh();
}

void UROPViewModelCharacterInfo::UnbindPlayer()
{
    if (UROPGrowthManagerComponent* Growth = GrowthManager.Get())
    {
        Growth->OnGrowthChanged.RemoveAll(this);
    }

    if (UAbilitySystemComponent* ASC = AbilitySystem.Get())
    {
        for (const FGameplayAttribute& Attribute : GatherAttributes())
        {
            ASC->GetGameplayAttributeValueChangeDelegate(Attribute).RemoveAll(this);
        }
    }

    GrowthManager.Reset();
    AbilitySystem.Reset();
}

TArray<FGameplayAttribute> UROPViewModelCharacterInfo::GatherAttributes() const
{
    TArray<FGameplayAttribute> Attributes;
    if (!InfoLayout)
    {
        return Attributes;
    }

    for (const TArray<FROPCharacterStatLayout>* Layouts : { &InfoLayout->NormalStats, &InfoLayout->AttackStats, &InfoLayout->DefenseStats })
    {
        for (const FROPCharacterStatLayout& Layout : *Layouts)
        {
            if (Layout.Attribute.IsValid())
            {
                Attributes.AddUnique(Layout.Attribute);
            }
            if (Layout.MaxAttribute.IsValid())
            {
                Attributes.AddUnique(Layout.MaxAttribute);
            }
        }
    }
    return Attributes;
}
#pragma endregion

#pragma region [View]
void UROPViewModelCharacterInfo::BeginView()
{
    bViewing = true;

    if (!GrowthLayout || !InfoLayout || !GrowthManager.IsValid() || !AbilitySystem.IsValid())
    {
        UE_LOG(LogROPGame, Warning, TEXT("Character info window has missing data. GrowthLayout[%s] InfoLayout[%s] GrowthManager[%s] ASC[%s]"),
            *GetNameSafe(GrowthLayout), *GetNameSafe(InfoLayout), *GetNameSafe(GrowthManager.Get()), *GetNameSafe(AbilitySystem.Get()));
    }

    Refresh();
}

void UROPViewModelCharacterInfo::EndView()
{
    bViewing = false;
}
#pragma endregion

#pragma region [Refresh]
void UROPViewModelCharacterInfo::HandleGrowthChanged()
{
    if (bViewing)
    {
        RefreshGrowth();
    }
}

void UROPViewModelCharacterInfo::HandleAttributeChanged(const FOnAttributeChangeData& Data)
{
    if (bViewing)
    {
        RefreshAttributes();
    }
}

void UROPViewModelCharacterInfo::Refresh()
{
    if (bViewing)
    {
        RefreshGrowth();
        RefreshAttributes();
    }
}

void UROPViewModelCharacterInfo::RefreshGrowth()
{
    const UROPGrowthManagerComponent* Growth = GrowthManager.Get();

    /* 레벨 0은 아직 복제되지 않은 상태 */
    const int32 NewLevel = Growth ? Growth->GetLevel() : 0;
    const int64 NewRequiredErgo = NewLevel > 0 ? Growth->GetUpgradeCost(NewLevel, 1) : INDEX_NONE;
    UE_MVVM_SET_PROPERTY_VALUE(Level, NewLevel);
    UE_MVVM_SET_PROPERTY_VALUE(RequiredErgo, NewRequiredErgo);

    BaseStats.Reset();
    if (NewLevel > 0 && GrowthLayout)
    {
        for (const FROPGrowthUIStatLayout& Layout : GrowthLayout->Stats)
        {
            FROPStatRowData& Row = BaseStats.AddDefaulted_GetRef();
            Row.Label = Layout.Label;
            Row.Values.Add(FText::AsNumber(Growth->GetStat(Layout.StatTag)));
        }
    }
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(BaseStats);
}

void UROPViewModelCharacterInfo::RefreshAttributes()
{
    NormalStats.Reset();
    AttackStats.Reset();
    DefenseStats.Reset();

    if (InfoLayout)
    {
        BuildRows(InfoLayout->NormalStats, NormalStats);
        BuildRows(InfoLayout->AttackStats, AttackStats);
        BuildRows(InfoLayout->DefenseStats, DefenseStats);
    }

    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(NormalStats);
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(AttackStats);
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(DefenseStats);
}

void UROPViewModelCharacterInfo::BuildRows(const TArray<FROPCharacterStatLayout>& Layouts, TArray<FROPStatRowData>& OutRows) const
{
    const UAbilitySystemComponent* ASC = AbilitySystem.Get();
    if (!ASC)
    {
        return;
    }

    for (const FROPCharacterStatLayout& Layout : Layouts)
    {
        if (!Layout.Attribute.IsValid() || !ASC->HasAttributeSetForAttribute(Layout.Attribute))
        {
            continue;
        }

        const float Value = ASC->GetNumericAttribute(Layout.Attribute);
        const bool bHasMax = Layout.MaxAttribute.IsValid() && ASC->HasAttributeSetForAttribute(Layout.MaxAttribute);
        const float MaxValue = bHasMax ? ASC->GetNumericAttribute(Layout.MaxAttribute) : 0.f;
        const FText ValueText = FText::AsNumber(FMath::RoundToInt(Value));

        FROPStatRowData& Row = OutRows.AddDefaulted_GetRef();
        Row.Label = Layout.Label;

        switch (Layout.Format)
        {
        case EROPCharacterStatFormat::CurrentAndMax:
            Row.Values.Add(ValueText);
            Row.Values.Add(FText::AsNumber(FMath::RoundToInt(MaxValue)));
            break;

        case EROPCharacterStatFormat::PercentOfMax:
        {
            FNumberFormattingOptions Options;
            Options.SetMinimumFractionalDigits(1).SetMaximumFractionalDigits(1);
            const float Ratio = MaxValue > 0.f ? Value / MaxValue : 0.f;
            Row.Values.Add(FText::Format(INVTEXT("{0} ({1})"), ValueText, FText::AsPercent(Ratio, &Options)));
            break;
        }

        case EROPCharacterStatFormat::FableSlots:
            Row.FableCost = FMath::FloorToInt32(Value / UROPAttributeSetPlayer::FablePointsPerUnit);
            break;

        default:
            Row.Values.Add(ValueText);
            break;
        }
    }
}
#pragma endregion
