// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimInstance.h>
#include <Animation/Defines/ROPAnimEnums.h>
#include "ROPLinkedAnimLayer.generated.h"

class UROPAnimInstance;

/**
 * Linked Layer AnimInstance들을 위한 Base 클래스
 */
UCLASS()
class RISEOFP_API UROPLinkedAnimLayer : public UAnimInstance
{
	GENERATED_BODY()
	
public:
    UFUNCTION(BlueprintPure, meta = (BlueprintThreadSafe))
    UROPAnimInstance* GetOwnerCharacterAnimInstance() const;
};
