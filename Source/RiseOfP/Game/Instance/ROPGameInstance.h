// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/GameInstance.h>
#include "ROPGameInstance.generated.h"

class UROPWidgetLoading;
class UTexture2D;

/**
 * 게임 인스턴스.
 * 로딩 화면 설정만 들고 있고, 표시는 UROPLoadingScreenSubsystem이 한다.
 */
UCLASS()
class RISEOFP_API UROPGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
    TSubclassOf<UROPWidgetLoading> GetFirstLoadingScreenWidgetClass() const { return FirstLoadingScreenWidgetClass; }
    TSubclassOf<UROPWidgetLoading> GetLoadingScreenWidgetClass() const { return LoadingScreenWidgetClass; }
    const TArray<TSoftObjectPtr<UTexture2D>>& GetLoadingScreenImages() const { return LoadingScreenImages; }
    const TArray<FText>& GetLoadingScreenTips() const { return LoadingScreenTips; }
    float GetLoadingScreenMinimumDisplayTime() const { return LoadingScreenMinimumDisplayTime; }
    float GetFirstLoadingScreenMinimumDisplayTime() const { return FirstLoadingScreenMinimumDisplayTime; }
    float GetLoadingScreenHoldTime() const { return LoadingScreenHoldTime; }
    int32 GetLoadingScreenZOrder() const { return LoadingScreenZOrder; }

private:
    /* 게임을 켜고 처음 맵을 읽을 때 한 번 쓰는 로딩 위젯 (비우면 LoadingScreenWidgetClass) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading")
    TSubclassOf<UROPWidgetLoading> FirstLoadingScreenWidgetClass;

    /* 그 밖의 모든 로딩 위젯 (UIW_Loading) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading")
    TSubclassOf<UROPWidgetLoading> LoadingScreenWidgetClass;

    /* 로딩 화면 장소 사진 후보 (UROPLoadingScreenSubsystem이 게임 시작 때 미리 읽고, 띄울 때 무작위로 하나를 위젯에 넘김) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading")
    TArray<TSoftObjectPtr<UTexture2D>> LoadingScreenImages;

    /* 로딩 화면 팁 문구 후보 (띄울 때 무작위로 하나). 원작 Loading_Tip_001~127 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading", meta = (MultiLine = "true"))
    TArray<FText> LoadingScreenTips;

    /* 첫 로딩 화면 최소 표시 시간(초). 안내 문구를 읽을 시간 (MoviePlayer 화면부터 세며, 이어지는 뷰포트 화면과 합쳐서 한 번) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading", meta = (ClampMin = "0.0"))
    float FirstLoadingScreenMinimumDisplayTime = 5.0f;

    /* 로딩 화면 최소 표시 시간(초) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading", meta = (ClampMin = "0.0"))
    float LoadingScreenMinimumDisplayTime = 1.0f;

    /* 준비가 끝난 뒤 로딩 화면을 더 유지하는 시간(초). 텍스처 스트리밍 등을 가린다 */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading", meta = (ClampMin = "0.0"))
    float LoadingScreenHoldTime = 0.5f;

    /* 뷰포트 ZOrder (HUD보다 위) */
    UPROPERTY(EditDefaultsOnly, Category = "UI|Loading")
    int32 LoadingScreenZOrder = 10000;
};
