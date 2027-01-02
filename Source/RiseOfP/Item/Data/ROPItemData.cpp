// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPItemData.h"
#include <GlobalDefines/ROPGameplayTags.h>
#include <Misc/DataValidation.h>


FPrimaryAssetId UROPItemData::GetPrimaryAssetId() const
{
    return MakeItemId(GetFName());
}

#if WITH_EDITOR

EDataValidationResult UROPItemData::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);

    //아이템 고유 속성 중복 여부 확인
    TSet<const UScriptStruct*> PropertyTypes;
    for (const auto& Property : Properties)
    {
        const UScriptStruct* StructType = Property.GetScriptStruct();
        if (!StructType)
        {
            Context.AddError(FText::FromString(TEXT("Invalid Item Property")));

            Result = EDataValidationResult::Invalid;
            continue;
        }

        if (PropertyTypes.Contains(StructType))
        {
            Context.AddError(FText::Format(
                NSLOCTEXT("ROPItem", "DuplicateProperty",
                    "Duplicated Item Property: {0}"),
                FText::FromString(StructType->GetName())));

            Result = EDataValidationResult::Invalid;
            continue;
        }

        PropertyTypes.Add(StructType);
    }
    
    //의상 아이템 설정 확인
    if (const FROPItemProperty_Costume* CostumeProperty = GetItemProperty<FROPItemProperty_Costume>())
    {
        if (CostumeProperty->Mesh.IsNull())
        {
            Context.AddError(NSLOCTEXT("ROPItem", "CostumeNoMesh", "Costume : Mesh is empty"));
            Result = EDataValidationResult::Invalid;
        }

        const FROPItemProperty_Equippable* EquippableProperty = GetItemProperty<FROPItemProperty_Equippable>();
        if (!EquippableProperty || !EquippableProperty->AllowedEquipmentSlots.HasTag(ROPGameplayTags::Item_EquipmentSlots_Costume))
        {
            Context.AddError(NSLOCTEXT("ROPItem", "CostumeNoSlot", "Costume : Equippable needs an Item.EquipmentSlots.Costume slot"));
            Result = EDataValidationResult::Invalid;
        }

        if (!BasicInfo.ItemCategory.MatchesTag(ROPGameplayTags::Item_Categories_Equipment_Costume))
        {
            Context.AddError(NSLOCTEXT("ROPItem", "CostumeCategory", "Costume : ItemCategory must be under Item.Categories.Equipment.Costume"));
            Result = EDataValidationResult::Invalid;
        }

        if (BasicInfo.StackType != EROPItemStackType::Unique)
        {
            Context.AddError(NSLOCTEXT("ROPItem", "CostumeStackType", "Costume : StackType must be Unique"));
            Result = EDataValidationResult::Invalid;
        }
    }

    return Result;
}

#endif