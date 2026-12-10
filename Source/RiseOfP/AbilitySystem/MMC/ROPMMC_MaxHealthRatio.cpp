// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPMMC_MaxHealthRatio.h"

#include "AbilitySystem/Attributes/ROPAttributeSetCommon.h"
#include "GlobalDefines/ROPGameplayTags.h"

UROPMMC_MaxHealthRatio::UROPMMC_MaxHealthRatio()
{
    // 어떤 Attribute를 캡처할 것인가 (최대 체력)
    MaxHealthDef.AttributeToCapture = UROPAttributeSetCommon::GetMaxHealthAttribute();
    // 어떤 대상의 최대 체력을 사용할 것인가 (회복 받을 이의 최대 체력)
    MaxHealthDef.AttributeSource = EGameplayEffectAttributeCaptureSource::Target;
    // true면 처음 생성 값(스펙을 만든 시점)을, false면 캡처 당시 값(계산 적용 시점)을 사용
    MaxHealthDef.bSnapshot = false;
    
    RelevantAttributesToCapture.Add(MaxHealthDef);
}

float UROPMMC_MaxHealthRatio::CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& Spec) const
{
    /* Aggregator: 어트리뷰트 하나의 현재 값을 계산하는 객체
     * Attribute -> 두 계층으로 구성됨 (기본 값인 BaseValue와 GE모디파이어를 모두 합친 CurrentValue) 
     */
    
    // 효과를 건 쪽이 갖는 태그와 효과를 받는 쪽이 갖는 태그를 저장
    // 태그에 따라 효과가 달라지는 경우가 있을 수 있기 때문 (ex. 특정 상태 시 보너스 적용)
    FAggregatorEvaluateParameters EvaluateParameters;
    EvaluateParameters.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
    EvaluateParameters.TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();
    
    float MaxHealth = 0.0f;
    
    // 어트리뷰트 캡처에 대한 정의에서 캡처한 어티리뷰트 값을 MaxHealth에 적용
    // EvaluateParameters에서 저장한 태그와 Spec에서 전달하는 Modifier를 기준으로 최종 Attribute값을 전달
    if (!GetCapturedAttributeMagnitude(MaxHealthDef, Spec, EvaluateParameters, MaxHealth))
    {
        return 0.0f;
    }
    // 최대 체력값이 음수가 되지 않도록 제한
    MaxHealth = FMath::Max(MaxHealth, 0.0f);
    
    // Spec에 SetByCaller로 회복할 비율을 전달
    const float Ratio = Spec.GetSetByCallerMagnitude(ROPGameplayTags::Data_HealRatio, true, 0.0f);
    
    return MaxHealth * Ratio;
}
