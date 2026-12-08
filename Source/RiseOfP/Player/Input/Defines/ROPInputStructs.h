// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <InputTriggers.h>
#include "ROPInputStructs.generated.h"

class UInputAction;
struct FInputActionValue;
struct FGameplayTag;

/* 입력 - Input Bind Functions */
template <class UserClass>
struct FROPInputBindFunctions
{
    using BindFunctionType = void (UserClass::*)(const FInputActionValue&, FGameplayTag);

public:
    const TMap<ETriggerEvent, BindFunctionType> BindFunctions;

public:
    FROPInputBindFunctions(const std::initializer_list<TPairInitializer<const ETriggerEvent&, const BindFunctionType&>>& InArguments)
        :BindFunctions(InArguments)
    {

    }
};

/* 입력 - InputAction 바인딩 정보 */
USTRUCT(BlueprintType)
struct FROPInputBindInfo
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (Bitmask, BitmaskEnum = "/Script/EnhancedInput.ETriggerEvent"))
    int32 BindTriggerEventFlags = 0;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    TObjectPtr<UInputAction> BindInputAction = nullptr;

public:
    bool IsTriggerEventFlagOn(const ETriggerEvent InCheckEvent) const
    {
        return (BindTriggerEventFlags & static_cast<int32>(InCheckEvent)) != 0;
    }
};
