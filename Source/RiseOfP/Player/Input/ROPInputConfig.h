// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include <GameplayTagContainer.h>
#include <Player/Input/Defines/ROPInputEnums.h>
#include <Player/Input/Defines/ROPInputStructs.h>
#include "ROPInputConfig.generated.h"

class UInputMappingContext;

/**
 * 플레이어 입력 설정 
 */
UCLASS()
class RISEOFP_API UROPInputConfig : public UDataAsset
{
	GENERATED_BODY()
	
public:
    /* 입력 매핑 우선순위 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    EROPInputMappingLayout MappingPriority = EROPInputMappingLayout::Base;

    /* 입력 매핑 컨텍스트 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    TObjectPtr<UInputMappingContext> MappingContext;

    /* Native 입력 액션 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (Categories = "Input.Native"))
    TMap<FGameplayTag, FROPInputBindInfo> NativeInputActions;

    /* Ability 입력 액션 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (Categories = "Input.Ability"))
    TMap<FGameplayTag, FROPInputBindInfo> AbilityInputActions;
};
