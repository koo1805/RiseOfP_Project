// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPTravelDestinationData.h"

#if WITH_EDITOR
#include <Misc/DataValidation.h>
#endif

const FROPTravelChapter* UROPTravelDestinationData::FindChapter(FName ChapterId) const
{
    if (ChapterId.IsNone())
    {
        return nullptr;
    }

    return Chapters.FindByPredicate([ChapterId](const FROPTravelChapter& Chapter)
        {
            return Chapter.ChapterId == ChapterId;
        });
}

const FROPTravelDestination* UROPTravelDestinationData::FindDestination(const FROPTravelDestinationId& DestinationId) const
{
    if (!DestinationId.IsValid())
    {
        return nullptr;
    }

    const FROPTravelChapter* Chapter = FindChapter(DestinationId.ChapterId);
    if (!Chapter)
    {
        return nullptr;
    }

    const FName LocationId = DestinationId.LocationId;
    return Chapter->Destinations.FindByPredicate([LocationId](const FROPTravelDestination& Destination)
        {
            return Destination.LocationId == LocationId;
        });
}

#if WITH_EDITOR
EDataValidationResult UROPTravelDestinationData::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);

    TSet<FName> SeenChapterIds;
    for (int32 ChapterIndex = 0; ChapterIndex < Chapters.Num(); ++ChapterIndex)
    {
        const FROPTravelChapter& Chapter = Chapters[ChapterIndex];
        if (Chapter.ChapterId.IsNone())
        {
            Context.AddError(FText::FromString(FString::Printf(TEXT("Chapters[%d] : ChapterId is empty."), ChapterIndex)));
            Result = EDataValidationResult::Invalid;
        }
        else
        {
            bool bAlreadySeen = false;
            SeenChapterIds.Add(Chapter.ChapterId, &bAlreadySeen);
            if (bAlreadySeen)
            {
                Context.AddError(FText::FromString(FString::Printf(TEXT("Chapters[%d] : ChapterId [%s] is duplicated."), ChapterIndex, *Chapter.ChapterId.ToString())));
                Result = EDataValidationResult::Invalid;
            }
        }

        /* 지역 이름표는 같은 챕터 안에서만 겹치지 않으면 된다 */
        TSet<FName> SeenLocationIds;
        for (int32 LocationIndex = 0; LocationIndex < Chapter.Destinations.Num(); ++LocationIndex)
        {
            const FName LocationId = Chapter.Destinations[LocationIndex].LocationId;
            if (LocationId.IsNone())
            {
                Context.AddError(FText::FromString(FString::Printf(TEXT("Chapters[%d].Destinations[%d] : LocationId is empty."), ChapterIndex, LocationIndex)));
                Result = EDataValidationResult::Invalid;
                continue;
            }

            bool bAlreadySeen = false;
            SeenLocationIds.Add(LocationId, &bAlreadySeen);
            if (bAlreadySeen)
            {
                Context.AddError(FText::FromString(FString::Printf(TEXT("Chapters[%d].Destinations[%d] : LocationId [%s] is duplicated."), ChapterIndex, LocationIndex, *LocationId.ToString())));
                Result = EDataValidationResult::Invalid;
            }
        }
    }

    return Result;
}
#endif
