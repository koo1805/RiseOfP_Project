// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPItemData.h"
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

    return Result;
}

#endif