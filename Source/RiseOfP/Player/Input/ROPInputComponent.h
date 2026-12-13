// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <EnhancedInputComponent.h>
#include <EnhancedInputSubsystems.h>
#include <Player/Input/ROPInputConfig.h>
#include "ROPInputComponent.generated.h"

/* 바인딩된 입력 설정 목록이 바뀜 (입력 설정 바인딩·해제 직후) */
DECLARE_MULTICAST_DELEGATE(FROPOnBoundInputConfigsChanged);

/**
 * 
 */
UCLASS()
class RISEOFP_API UROPInputComponent : public UEnhancedInputComponent
{
	GENERATED_BODY()
	
public:
    template<class UserClass>
    void BindingInputConfig(UROPInputConfig* InInputConfig,
                            UserClass* InContextObject,
                            const FROPInputBindFunctions<UserClass>& InNativeInputBindFunctions,
                            const FROPInputBindFunctions<UserClass>& InAbilityInputBindFunctions,
                            TArray<uint32>& OutBindingHandles);

    void UnbindingInputMapping(const UROPInputConfig* InInputConfig, const TArray<uint32>& InBindingHandles);

public:
    /**
     * 지금 바인딩된 입력 설정들에서 입력 태그(Input.Native.* / Input.Ability.*)에 연결된 입력 액션을 찾는다.
     * 같은 태그가 여러 설정에 있으면 MappingPriority가 높은 설정(실제 입력이 우선하는 쪽)을 먼저 본다. 없으면 nullptr.
     */
    const UInputAction* FindInputActionByTag(const FGameplayTag& InputTag) const;

    /**
     * 입력 태그의 입력 액션에 지금 매핑된 키 (Enhanced Input 기준, 키 설정 변경 반영).
     * bGamepad = false면 키보드·마우스 키, true면 패드 키 중 첫 번째. 없으면 EKeys::Invalid.
     */
    UFUNCTION(BlueprintCallable, Category = "Input")
    FKey FindMappedKey(FGameplayTag InputTag, bool bGamepad = false) const;

    /**
     * 입력 설정을 바인딩·해제한 직후 (FindMappedKey 결과가 바뀔 수 있음).
     * 키 안내 문구처럼 매핑된 키를 표시하는 쪽이 다시 그릴 때 쓴다
     * (예: 셀프 소생 입력이 복제된 State.Downed.Settled 태그보다 늦게 바인딩되는 클라이언트)
     */
    FROPOnBoundInputConfigsChanged OnBoundInputConfigsChanged;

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

private:
    /* 지금 바인딩된 입력 설정 (BindingInputConfig에서 추가, UnbindingInputMapping에서 제거) */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UROPInputConfig>> BoundInputConfigs;
};

/*
    InputConfig 기반으로 MappingContext를 등록하고
    Native / Ability 입력을 분리하여 바인딩
*/
template<class UserClass>
void UROPInputComponent::BindingInputConfig(
    UROPInputConfig* InInputConfig,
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

    /* 바인딩된 설정 기록 (태그 → 입력 액션·키 조회용) */
    BoundInputConfigs.AddUnique(InInputConfig);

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

    OnBoundInputConfigsChanged.Broadcast();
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
