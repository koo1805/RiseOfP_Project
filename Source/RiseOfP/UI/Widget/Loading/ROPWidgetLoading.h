// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <Game/Defines/ROPLoadingScreenTypes.h>
#include "ROPWidgetLoading.generated.h"

class UImage;
class UTextBlock;
class URichTextBlock;
class UTexture2D;

/**
 * 로딩 위젯 베이스 클래스 (UROPLoadingScreenSubsystem이 만들고 갱신한다).
 * 원작 UIW_Loading의 위젯 이름과 같으면 자동으로 연결된다(없어도 됨).
 */
UCLASS()
class RISEOFP_API UROPWidgetLoading : public UROPUserWidget
{
	GENERATED_BODY()

public:
    /* 로딩 화면을 띄울 때 한 번. 서브시스템이 고른 장소 사진(없으면 nullptr = 위젯에 있는 그대로)과 팁 문구 */
    void InitLoadingScreen(UTexture2D* LoadingImage, const FText& LoadingTip);

    /* 진행률(0~1)과 단계 */
    void SetLoadingProgress(float Progress, EROPLoadingStage Stage);

    UFUNCTION(BlueprintPure, Category = "Loading")
    float GetLoadingProgress() const { return LoadingProgress; }

protected:
    UFUNCTION(BlueprintImplementableEvent, Category = "Loading")
    void OnLoadingScreenInitialized(UTexture2D* LoadingImage);

    /* 진행률이 바뀔 때마다 (게이지 연출은 BP에서) */
    UFUNCTION(BlueprintImplementableEvent, Category = "Loading")
    void OnLoadingProgressChanged(float Progress, EROPLoadingStage Stage);

protected:
    /* 장소 사진 */
    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Loading;

    /* "NN%" */
    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Progress;

    /* 팁 문구 (서브시스템이 고른 것) */
    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
    TObjectPtr<URichTextBlock> Text;

    /* 원작의 "키를 눌러 계속" 버튼 (쓰지 않음 → 숨긴다) */
    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Btn_Next;

    /* 피노키오 코 게이지 (캔버스 슬롯의 가로 크기를 진행률에 따라 늘린다. 디자이너에 둔 크기 = 100%일 때 길이) */
    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_ChNose;

    /* 진행률 0%일 때 코 길이 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loading", meta = (ClampMin = "0.0"))
    float NoseMinLength = 30.f;

public:
    /*
     * 위젯이 스스로 진행률을 채워 가게 한다 (MoviePlayer 맵 로드 중 : 게임 스레드가 멈춰 서브시스템이 갱신할 수 없지만 위젯 틱은 돈다).
     * StartProgress에서 시작해 TargetProgress 쪽으로 점점 느려지며 다가간다(닿지는 않음).
     */
    void StartAutoProgress(float StartProgress, float TargetProgress, EROPLoadingStage Stage);

protected:
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
    void UpdateNoseLength();

private:
    bool bAutoProgress = false;
    float AutoProgressTarget = 0.f;
    EROPLoadingStage AutoProgressStage = EROPLoadingStage::None;

    float LoadingProgress = 0.f;
    int32 LastPercent = -1;

    /* 디자이너에 둔 코 슬롯 크기 (처음 한 번 읽음, 음수 = 아직) */
    FVector2D NoseFullSize = FVector2D(-1.f, -1.f);
};
