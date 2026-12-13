// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include "ROPViewModelDepartureInfo.generated.h"

class UTexture2D;

/**
 * 출발 안내 ViewModel (호텔 로비에서 출발 준비 중 화면 오른쪽 아래에 뜨는 안내 패널)
 *
 * 채우는 쪽 : AROPHUD (로비 GameState의 출발 준비 내용·모인 인원·카운트다운 마감 시각을 보고 채운다)
 * 보는 쪽   : 출발 안내 위젯(UROPWidgetDepartureInfo)
 *
 *  - bIsActive        : 출발 준비 중인지 (패널 보이기·숨기기)
 *  - DestinationName  : 이동할 지역 이름
 *  - PreviewImage     : 지역 미리보기 그림
 *  - GatheredCount / PlayerCount : 별바라기 고리 안에 모인 인원 / 접속한 인원
 *  - bIsCounting      : 전원이 모여 출발 카운트다운 중인지
 *  - RemainingSeconds / TotalSeconds : 카운트다운 (카운트다운 중에는 AROPHUD Tick이 매 틱 RemainingSeconds를 갱신한다)
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelDepartureInfo : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    /* 남은 시간 비율 (0~1, 막대) */
    UFUNCTION(BlueprintPure, FieldNotify)
    float GetRemainingPercent() const { return TotalSeconds > 0.f ? FMath::Clamp(RemainingSeconds / TotalSeconds, 0.f, 1.f) : 0.f; }

public:
    /* 이동할 지역을 넣는다 (출발 준비가 시작될 때) */
    void SetDestination(const FText& InDestinationName, const TSoftObjectPtr<UTexture2D>& InPreviewImage);

    void SetIsActive(bool bNewValue);
    void SetHeadcount(int32 NewGatheredCount, int32 NewPlayerCount);
    void SetIsCounting(bool bNewValue);
    void SetRemainingSeconds(float NewValue);
    void SetTotalSeconds(float NewValue);

    bool GetIsActive() const { return bIsActive; }
    const FText& GetDestinationName() const { return DestinationName; }
    const TSoftObjectPtr<UTexture2D>& GetPreviewImage() const { return PreviewImage; }
    int32 GetGatheredCount() const { return GatheredCount; }
    int32 GetPlayerCount() const { return PlayerCount; }
    bool GetIsCounting() const { return bIsCounting; }
    float GetRemainingSeconds() const { return RemainingSeconds; }
    float GetTotalSeconds() const { return TotalSeconds; }

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsActive, meta = (AllowPrivateAccess = "true"))
    bool bIsActive = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetDestinationName, meta = (AllowPrivateAccess = "true"))
    FText DestinationName;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetPreviewImage, meta = (AllowPrivateAccess = "true"))
    TSoftObjectPtr<UTexture2D> PreviewImage;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetGatheredCount, meta = (AllowPrivateAccess = "true"))
    int32 GatheredCount = 0;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetPlayerCount, meta = (AllowPrivateAccess = "true"))
    int32 PlayerCount = 0;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsCounting, meta = (AllowPrivateAccess = "true"))
    bool bIsCounting = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetRemainingSeconds, meta = (AllowPrivateAccess = "true"))
    float RemainingSeconds = 0.f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetTotalSeconds, meta = (AllowPrivateAccess = "true"))
    float TotalSeconds = 0.f;
};
