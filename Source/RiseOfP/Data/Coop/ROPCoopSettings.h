// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DeveloperSettings.h>
#include "ROPCoopSettings.generated.h"

class UROPCoopRules;

/* 협동 설정 (Project Settings > Game > RiseOfP Coop). 어떤 규칙 에셋을 쓸지만 정한다 (값은 UROPCoopRules). */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "RiseOfP Coop"))
class RISEOFP_API UROPCoopSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    virtual FName GetCategoryName() const override { return TEXT("Game"); }

    /**
     * 기본 규칙 에셋을 돌려준다 (처음 호출 때 동기 로드).
     * 설정이 비어 있거나 로드에 실패하면 UROPCoopRules 클래스 기본값(CDO)을 돌려주므로 null이 아니다.
     */
    static const UROPCoopRules* GetDefaultCoopRules();

    /* 판마다 따로 고르지 않았을 때 쓰는 규칙 (난이도가 생기면 난이도별 에셋 표를 여기에 추가) */
    UPROPERTY(Config, EditAnywhere, Category = "Coop")
    TSoftObjectPtr<UROPCoopRules> DefaultCoopRules;
};
