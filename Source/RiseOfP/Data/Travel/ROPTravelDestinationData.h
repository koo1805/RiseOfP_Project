// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include <Data/Travel/ROPTravelStructs.h>
#include "ROPTravelDestinationData.generated.h"

/**
 * 이동할 수 있는 지역 목록 (에셋 하나에 챕터 - 지역 2단으로 전부).
 *
 *  - 별바라기(AROPStargazer::TravelDestinations)가 이 에셋을 가리킨다
 *  - 이동 화면(UROPViewModelTravel / UROPWidgetTravel)이 챕터를 탭으로, 선택한 챕터의 지역을 목록으로 보여 준다
 *  - 지역을 고르면 FROPTravelDestinationId(챕터 이름 + 지역 이름)가 전달된다 → FindDestination으로 다시 찾는다
 *  - 지역을 늘릴 때는 이 에셋에 칸만 추가한다 (코드·태그는 건드리지 않는다)
 *
 * 위치 : /Game/Data/Travel/DA_TravelDestinations
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPTravelDestinationData : public UDataAsset
{
    GENERATED_BODY()

public:
    /* 이름으로 챕터를 찾는다. 없으면 nullptr (돌려준 포인터는 보관하지 않는다) */
    const FROPTravelChapter* FindChapter(FName ChapterId) const;

    /* 챕터 이름 + 지역 이름으로 지역을 찾는다. 없으면 nullptr (돌려준 포인터는 보관하지 않는다) */
    const FROPTravelDestination* FindDestination(const FROPTravelDestinationId& DestinationId) const;

#if WITH_EDITOR
    /* 이름표가 비었거나 겹치는 챕터·지역을 오류로 표시한다 */
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

public:
    /* 챕터 (이동 화면 탭에 보이는 순서) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Travel", meta = (TitleProperty = "ChapterId"))
    TArray<FROPTravelChapter> Chapters;
};
