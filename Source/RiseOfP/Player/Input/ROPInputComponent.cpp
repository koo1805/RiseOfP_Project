// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPInputComponent.h"
#include <InputMappingContext.h>

void UROPInputComponent::UnbindingInputMapping(const UROPInputConfig* InInputConfig, const TArray<uint32>& InBindingHandles)
{
    checkf(InInputConfig, TEXT("Input config invalid, can not proceed with binding"));

    BoundInputConfigs.Remove(const_cast<UROPInputConfig*>(InInputConfig));

    for (const uint32 BindingHandle : InBindingHandles)
    {
        RemoveBindingByHandle(BindingHandle);
    }

    APlayerController* OwnerPlayerController = GetOwner<APlayerController>();
    if (OwnerPlayerController)
    {
        UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(OwnerPlayerController->GetLocalPlayer());
        if (Subsystem)
        {
            Subsystem->RemoveMappingContext(InInputConfig->MappingContext);
        }
    }

    OnBoundInputConfigsChanged.Broadcast();
}

const UInputAction* UROPInputComponent::FindInputActionByTag(const FGameplayTag& InputTag) const
{
    if (!InputTag.IsValid())
    {
        return nullptr;
    }

    /* 매핑 우선순위가 가장 높은 설정의 것을 쓴다 (Enhanced Input에서 실제로 우선하는 쪽) */
    const UInputAction* Found = nullptr;
    int32 FoundPriority = MIN_int32;
    for (const UROPInputConfig* InputConfig : BoundInputConfigs)
    {
        if (!InputConfig)
        {
            continue;
        }

        const FROPInputBindInfo* BindInfo = InputConfig->AbilityInputActions.Find(InputTag);
        if (!BindInfo)
        {
            BindInfo = InputConfig->NativeInputActions.Find(InputTag);
        }

        const int32 ConfigPriority = static_cast<int32>(InputConfig->MappingPriority);
        if (BindInfo && BindInfo->BindInputAction && ConfigPriority > FoundPriority)
        {
            Found = BindInfo->BindInputAction;
            FoundPriority = ConfigPriority;
        }
    }
    return Found;
}

FKey UROPInputComponent::FindMappedKey(FGameplayTag InputTag, bool bGamepad) const
{
    const UInputAction* InputAction = FindInputActionByTag(InputTag);
    const APlayerController* OwnerPlayerController = GetOwner<APlayerController>();
    const UEnhancedInputLocalPlayerSubsystem* Subsystem = OwnerPlayerController
        ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(OwnerPlayerController->GetLocalPlayer())
        : nullptr;
    if (!InputAction || !Subsystem)
    {
        return EKeys::Invalid;
    }

    for (const FKey& Key : Subsystem->QueryKeysMappedToAction(InputAction))
    {
        if (Key.IsValid() && Key.IsGamepadKey() == bGamepad)
        {
            return Key;
        }
    }

    /* 매핑 컨텍스트를 막 추가한 프레임에는 Enhanced Input이 실제 매핑 목록을 아직 다시 만들지 않아(다음 틱) 조회가 비어 있다.
       그때는 바인딩된 입력 설정의 매핑 컨텍스트에서 직접 찾는다 (우선순위 높은 설정 먼저) */
    TArray<const UROPInputConfig*> Configs;
    for (const UROPInputConfig* InputConfig : BoundInputConfigs)
    {
        if (InputConfig && InputConfig->MappingContext)
        {
            Configs.Add(InputConfig);
        }
    }
    Configs.StableSort([](const UROPInputConfig& A, const UROPInputConfig& B)
    {
        return static_cast<int32>(A.MappingPriority) > static_cast<int32>(B.MappingPriority);
    });

    for (const UROPInputConfig* InputConfig : Configs)
    {
        for (const FEnhancedActionKeyMapping& Mapping : InputConfig->MappingContext->GetMappings())
        {
            if (Mapping.Action == InputAction && Mapping.Key.IsValid() && Mapping.Key.IsGamepadKey() == bGamepad)
            {
                return Mapping.Key;
            }
        }
    }
    return EKeys::Invalid;
}
