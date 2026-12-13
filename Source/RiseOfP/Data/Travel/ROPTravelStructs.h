// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPTravelStructs.generated.h"

class UTexture2D;
class UWorld;

/**
 * 지역 하나를 가리키는 값 (챕터 이름 + 지역 이름).
 * 이동 화면에서 고른 지역은 이 값으로 전달되고, 받는 쪽은 UROPTravelDestinationData::FindDestination으로 다시 찾는다.
 */
USTRUCT(BlueprintType)
struct FROPTravelDestinationId
{
    GENERATED_BODY()

    FROPTravelDestinationId() = default;
    FROPTravelDestinationId(FName InChapterId, FName InLocationId)
        : ChapterId(InChapterId)
        , LocationId(InLocationId)
    {
    }

    bool IsValid() const { return !ChapterId.IsNone() && !LocationId.IsNone(); }

    /* 로그용 ("챕터.지역") */
    FString ToString() const { return FString::Printf(TEXT("%s.%s"), *ChapterId.ToString(), *LocationId.ToString()); }

    bool operator==(const FROPTravelDestinationId& Other) const { return ChapterId == Other.ChapterId && LocationId == Other.LocationId; }
    bool operator!=(const FROPTravelDestinationId& Other) const { return !(*this == Other); }

    /* 지역이 속한 챕터 (FROPTravelChapter::ChapterId) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel")
    FName ChapterId;

    /* 챕터 안의 지역 (FROPTravelDestination::LocationId) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel")
    FName LocationId;
};

/* 이동할 수 있는 지역 하나 (원작 ContentInfo/InfoAsset/TeleportObjectInfo.json의 행 하나에 해당) */
USTRUCT(BlueprintType)
struct FROPTravelDestination
{
    GENERATED_BODY()

    /* 지역 이름표 (같은 챕터 안에서 겹치지 않게. 예 : ForestHut) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel")
    FName LocationId;

    /* 목록에 보이는 지역 이름 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel")
    FText DisplayName;

    /* 이동 화면 오른쪽 미리보기 그림 (원작 UIT_Location_*). 없으면 미리보기를 숨긴다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel")
    TSoftObjectPtr<UTexture2D> PreviewImage;

    /* 이 지역의 맵 (서버가 이동할 곳. 출발 처리가 붙으면 쓴다) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel")
    TSoftObjectPtr<UWorld> Map;
};

/* 챕터 하나 = 이동 화면의 탭 하나 (원작 TeleportObjectInfo의 _torsioncoil_category로 묶인 지역들) */
USTRUCT(BlueprintType)
struct FROPTravelChapter
{
    GENERATED_BODY()

    /* 챕터 이름표 (에셋 안에서 겹치지 않게. 예 : WinterSea) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel")
    FName ChapterId;

    /* 챕터 이름 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel")
    FText DisplayName;

    /* 탭에 보이는 그림 (원작 UIT_TorsionCoil_Tab_01 ~ : 로마 숫자) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel")
    TSoftObjectPtr<UTexture2D> TabIcon;

    /* 이 챕터의 지역 (이동 화면에 보이는 순서) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel", meta = (TitleProperty = "DisplayName"))
    TArray<FROPTravelDestination> Destinations;
};

