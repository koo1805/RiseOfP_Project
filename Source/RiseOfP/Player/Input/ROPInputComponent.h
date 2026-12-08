// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <EnhancedInputComponent.h>
#include <EnhancedInputSubsystems.h>
#include <Player/Input/ROPInputConfig.h>
#include "ROPInputComponent.generated.h"

/**
 * 
 */
UCLASS()
class RISEOFP_API UROPInputComponent : public UEnhancedInputComponent
{
	GENERATED_BODY()
	
public:
    template<class UserClass>
    void BindingInputConfig(const UROPInputConfig* InInputConfig,
                            UserClass* InContextObject,
                            const FROPInputBindFunctions<UserClass>& InNativeInputBindFunctions,
                            const FROPInputBindFunctions<UserClass>& InAbilityInputBindFunctions,
                            TArray<uint32>& OutBindingHandles);

    void UnbindingInputMapping(const UROPInputConfig* InInputConfig, const TArray<uint32>& InBindingHandles);

private:
    template<class UserClass>
    void BindInputFunctions(UserClass* InContextObject,
        const TMap<FGameplayTag, FROPInputBindInfo>& InMapInputActions,
        const FROPInputBindFunctions<UserClass>& InInputBindFunctions,
        TArray<uint32>& OutBindingHandles);

    template<class UserClass>
    uint32 BindFunctionToAction(UserClass* InContextObject,
        const FROPInputBindInfo& InBindInfo,
        const FROPInputBindFunctions<UserClass>& InBindFunctions,
        const ETriggerEvent InTriggerEvent,
        const FGameplayTag& InInputTag);
};

/*
    InputConfig 기반으로 MappingContext를 등록하고
    Native / Ability 입력을 분리하여 바인딩
*/
template<class UserClass>
void UROPInputComponent::BindingInputConfig(
    const UROPInputConfig* InInputConfig,
    UserClass* InContextObject,
    const FROPInputBindFunctions<UserClass>& InNativeInputBindFunctions,
    const FROPInputBindFunctions<UserClass>& InAbilityInputBindFunctions,
    TArray<uint32>& OutBindingHandles)
{
    checkf(InInputConfig, TEXT("Input config invalid, can not proceed with binding"));
    checkf(InContextObject, TEXT("InContextObject invalid, can not proceed with binding"));

    APlayerController* OwnerPlayerController = GetOwner<APlayerController>();
    checkf(OwnerPlayerController, TEXT("PlayerController invalid, can not proceed with binding"));

    //ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();

    UEnhancedInputLocalPlayerSubsystem* InputLocalSubsystem =
        ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(OwnerPlayerController->GetLocalPlayer());
    checkf(InputLocalSubsystem, TEXT("Invalid EnhancedInput Subsystem, can not Input binding"));

    /* Input Mapping Context 추가 */
    InputLocalSubsystem->AddMappingContext(InInputConfig->MappingContext, static_cast<int32>(InInputConfig->MappingPriority));

    //Native Input Actions Binding
    BindInputFunctions(InContextObject,
        InInputConfig->NativeInputActions,
        InNativeInputBindFunctions,
        OutBindingHandles);

    //Ability Input Actions Binding
    BindInputFunctions(InContextObject,
        InInputConfig->AbilityInputActions,
        InAbilityInputBindFunctions,
        OutBindingHandles);
}

template<class UserClass>
void UROPInputComponent::BindInputFunctions(
    UserClass* InContextObject,
    const TMap<FGameplayTag, FROPInputBindInfo>& InMapInputActions,
    const FROPInputBindFunctions<UserClass>& InInputBindFunctions,
    TArray<uint32>& OutBindingHandles)
{
    auto CallBindFunctionLambda = [&](UserClass* InContextObject,
        const FROPInputBindInfo& InBindInfo,
        const FROPInputBindFunctions<UserClass>& InBindFunctions,
        const ETriggerEvent InTriggerEvent,
        const FGameplayTag& InInputTag)
        {
            const uint32 BindingInputHandle = BindFunctionToAction(InContextObject, InBindInfo, InInputBindFunctions, InTriggerEvent, InInputTag);
            if (0 == BindingInputHandle)
            {
                return;
            }

            checkf(INDEX_NONE == OutBindingHandles.Find(BindingInputHandle),
                TEXT("[%s] - Already Binding Input Handle, InputTag[%s], HandleIndex[%d]"),
                ANSI_TO_TCHAR(__FUNCTION__),
                *InInputTag.ToString(),
                BindingInputHandle
            );

            OutBindingHandles.AddUnique(BindingInputHandle);
        };

    for (const TPair<FGameplayTag, FROPInputBindInfo>& MapInputPair : InMapInputActions)
    {
        const FGameplayTag& InputTag = MapInputPair.Key;
        const FROPInputBindInfo& InputBindInfo = MapInputPair.Value;

        CallBindFunctionLambda(InContextObject, InputBindInfo, InInputBindFunctions, ETriggerEvent::Started, InputTag);
        CallBindFunctionLambda(InContextObject, InputBindInfo, InInputBindFunctions, ETriggerEvent::Triggered, InputTag);
        CallBindFunctionLambda(InContextObject, InputBindInfo, InInputBindFunctions, ETriggerEvent::Completed, InputTag);
        CallBindFunctionLambda(InContextObject, InputBindInfo, InInputBindFunctions, ETriggerEvent::Ongoing, InputTag);
        CallBindFunctionLambda(InContextObject, InputBindInfo, InInputBindFunctions, ETriggerEvent::Canceled, InputTag);
    }
}

template<class UserClass>
uint32 UROPInputComponent::BindFunctionToAction(
    UserClass* InContextObject,
    const FROPInputBindInfo& InBindInfo,
    const FROPInputBindFunctions<UserClass>& InBindFunctions,
    const ETriggerEvent InTriggerEvent,
    const FGameplayTag& InInputTag)
{
    if (!InBindInfo.IsTriggerEventFlagOn(InTriggerEvent))
    {
        return 0;
    }

    void (UserClass::* const& BindingFunc)(const FInputActionValue&, FGameplayTag) = InBindFunctions.BindFunctions.FindChecked(InTriggerEvent);
    const FEnhancedInputActionEventBinding& BindingInfo = BindAction(InBindInfo.BindInputAction, InTriggerEvent, InContextObject, BindingFunc, InInputTag);

    return BindingInfo.GetHandle();
}
