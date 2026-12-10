// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayModMagnitudeCalculation.h"
#include "ROPMMC_MaxHealthRatio.generated.h"

/**
 * 체력 회복 GE의 회복량을 결정하기 위한 커스텀 ModMagnitudeCalculation
 * 최대 체력을 캡처하고 Caller로 정해진 비율을 회복량으로 사용한다.
 * 회복량 -> 최대체력의 n%, n=SetByCaller로 정한 값
 */
UCLASS()
class RISEOFP_API UROPMMC_MaxHealthRatio : public UGameplayModMagnitudeCalculation
{
    GENERATED_BODY()
    
public:
    // 생성자에서 캡처할 어트리뷰트 지정
    UROPMMC_MaxHealthRatio();
    
public:
    // 캡처한 값과 스펙 정보로 숫자를 반환하는 함수 오버라이드 -> 계산을 진행
    virtual float CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& Spec) const override;
    
private:
    // 어떤 어트리뷰트를 어떻게 캡처할지에 대한 정의를 저장
    FGameplayEffectAttributeCaptureDefinition MaxHealthDef;
};
