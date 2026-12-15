// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPInventoryUILayoutData.h"

#if WITH_EDITOR
#include <Misc/DataValidation.h>
#endif

int32 UROPInventoryUILayoutData::FindTabIndex(const FGameplayTag& ItemCategory) const
{
    if (!ItemCategory.IsValid())
    {
        return INDEX_NONE;
    }

    return Tabs.IndexOfByPredicate([&ItemCategory](const FROPInventoryUITabLayout& Tab)
        {
            return ItemCategory.MatchesTag(Tab.CategoryTag);
        });
}

int32 UROPInventoryUILayoutData::FindSectionIndex(int32 TabIndex, const FGameplayTag& ItemCategory) const
{
    if (!Tabs.IsValidIndex(TabIndex) || !ItemCategory.IsValid())
    {
        return INDEX_NONE;
    }

    return Tabs[TabIndex].Sections.IndexOfByPredicate([&ItemCategory](const FROPInventoryUISectionLayout& Section)
        {
            return ItemCategory.MatchesTag(Section.CategoryTag);
        });
}

#if WITH_EDITOR
EDataValidationResult UROPInventoryUILayoutData::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);

    for (int32 TabIndex = 0; TabIndex < Tabs.Num(); ++TabIndex)
    {
        const FROPInventoryUITabLayout& Tab = Tabs[TabIndex];
        if (!Tab.CategoryTag.IsValid())
        {
            Context.AddError(FText::FromString(FString::Printf(TEXT("Tabs[%d] : CategoryTag is empty."), TabIndex)));
            Result = EDataValidationResult::Invalid;
            continue;
        }

        /* 앞 탭의 태그가 이 탭의 부모이거나 같으면 이 탭에는 아무것도 들어오지 않는다 */
        for (int32 PrevIndex = 0; PrevIndex < TabIndex; ++PrevIndex)
        {
            if (Tab.CategoryTag.MatchesTag(Tabs[PrevIndex].CategoryTag))
            {
                Context.AddError(FText::FromString(FString::Printf(
                    TEXT("Tabs[%d] (%s) is hidden by Tabs[%d] (%s)."),
                    TabIndex, *Tab.CategoryTag.ToString(), PrevIndex, *Tabs[PrevIndex].CategoryTag.ToString())));
                Result = EDataValidationResult::Invalid;
            }
        }

        if (Tab.Sections.IsEmpty())
        {
            Context.AddWarning(FText::FromString(FString::Printf(
                TEXT("Tabs[%d] (%s) : no sections. Every item goes to the fallback section."), TabIndex, *Tab.CategoryTag.ToString())));
        }

        for (int32 SectionIndex = 0; SectionIndex < Tab.Sections.Num(); ++SectionIndex)
        {
            const FROPInventoryUISectionLayout& Section = Tab.Sections[SectionIndex];
            if (!Section.CategoryTag.IsValid())
            {
                Context.AddError(FText::FromString(FString::Printf(
                    TEXT("Tabs[%d].Sections[%d] : CategoryTag is empty."), TabIndex, SectionIndex)));
                Result = EDataValidationResult::Invalid;
                continue;
            }

            /* 탭 태그 밖의 섹션에는 아이템이 들어올 수 없다 */
            if (!Section.CategoryTag.MatchesTag(Tab.CategoryTag))
            {
                Context.AddWarning(FText::FromString(FString::Printf(
                    TEXT("Tabs[%d].Sections[%d] (%s) is outside the tab tag (%s)."),
                    TabIndex, SectionIndex, *Section.CategoryTag.ToString(), *Tab.CategoryTag.ToString())));
            }

            /* 앞 섹션이 이 섹션의 부모 태그면 이 섹션은 늘 비어 있다 */
            for (int32 PrevIndex = 0; PrevIndex < SectionIndex; ++PrevIndex)
            {
                if (Section.CategoryTag.MatchesTag(Tab.Sections[PrevIndex].CategoryTag))
                {
                    Context.AddWarning(FText::FromString(FString::Printf(
                        TEXT("Tabs[%d].Sections[%d] (%s) is hidden by Sections[%d] (%s)."),
                        TabIndex, SectionIndex, *Section.CategoryTag.ToString(),
                        PrevIndex, *Tab.Sections[PrevIndex].CategoryTag.ToString())));
                }
            }
        }
    }

    return Result;
}
#endif