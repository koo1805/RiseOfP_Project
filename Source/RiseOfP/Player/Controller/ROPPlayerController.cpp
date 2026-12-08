// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPPlayerController.h"
#include <AbilitySystemInterface.h>
#include <Kismet/KismetMathLibrary.h>
#include <Player/Input/ROPInputComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Game/Instance/ROPGameInstance.h>
#include <Character/Components/ROPTargetLockComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

#pragma region [Member Functions]
void AROPPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();

    UROPInputComponent* LOPInputComponent = CastChecked<UROPInputComponent>(InputComponent);
    CachedPlayerInputComponent = LOPInputComponent;

    static const FROPInputBindFunctions<ThisClass> NativeInputBindFunctions(
        {
            {ETriggerEvent::Started, &ThisClass::OnNativeActionInput_Started},
            {ETriggerEvent::Triggered, &ThisClass::OnNativeActionInput_Triggered},
            {ETriggerEvent::Completed, &ThisClass::OnNativeActionInput_Completed},
            {ETriggerEvent::Ongoing, &ThisClass::OnNativeActionInput_Ongoing},
            {ETriggerEvent::Canceled, &ThisClass::OnNativeActionInput_Canceled},
        }
        );

    static const FROPInputBindFunctions<ThisClass> AbilityInputBindFunctions(
        {
            {ETriggerEvent::Started, &ThisClass::OnAbilityInput_Started},
            {ETriggerEvent::Triggered, &ThisClass::OnAbilityInput_Triggered},
            {ETriggerEvent::Completed, &ThisClass::OnAbilityInput_Completed},
            {ETriggerEvent::Ongoing, &ThisClass::OnAbilityInput_Ongoing},
            {ETriggerEvent::Canceled, &ThisClass::OnAbilityInput_Canceled},
        }
        );

    /* Base 입력 설정 */
    BindingBaseInputHandles.Empty();
    LOPInputComponent->BindingInputConfig(BaseInputConfig, this, NativeInputBindFunctions, AbilityInputBindFunctions, BindingBaseInputHandles);
}

void AROPPlayerController::PreClientTravel(const FString& PendingURL, ETravelType TravelType, bool bIsSeamlessTravel)
{
    ROP_LOG(LogROPPlayer, Log, TEXT("Begin"));

    Super::PreClientTravel(PendingURL, TravelType, bIsSeamlessTravel);

    ROP_LOG(LogROPPlayer, Log, TEXT("End"));
}

void AROPPlayerController::SeamlessTravelTo(class APlayerController* NewPC)
{
    ROP_LOG(LogROPPlayer, Log, TEXT("Begin"));

    Super::SeamlessTravelTo(NewPC);

    ROP_LOG(LogROPPlayer, Log, TEXT("End"));
}

void AROPPlayerController::SeamlessTravelFrom(class APlayerController* OldPC)
{
    ROP_LOG(LogROPPlayer, Log, TEXT("Begin"));

    Super::SeamlessTravelFrom(OldPC);

    ROP_LOG(LogROPPlayer, Log, TEXT("End"));
}

void AROPPlayerController::PostSeamlessTravel()
{
    ROP_LOG(LogROPPlayer, Log, TEXT("Begin"));

    Super::PostSeamlessTravel();

    ROP_LOG(LogROPPlayer, Log, TEXT("End"));
}

void AROPPlayerController::NotifyLoadedWorld(FName WorldPackageName, bool bFinalDest)
{
    ROP_LOG(LogROPPlayer, Log, TEXT("Begin, WorldPackageName[%s], bFinalDest[%s]"), *WorldPackageName.ToString(), bFinalDest ? TEXT("TRUE") : TEXT("FALSE"));

    Super::NotifyLoadedWorld(WorldPackageName, bFinalDest);

    if (IsLocalPlayerController() && !bFinalDest)
    {
        if (UROPGameInstance* ROPGameInstance = GetGameInstance<UROPGameInstance>())
        {
            ROPGameInstance->ShowLoadingScreen();
        }
    }

    ROP_LOG(LogROPPlayer, Log, TEXT("End"));
}

void AROPPlayerController::UpdateRotation(float DeltaTime)
{
    /* 잠금 중에는 컨트롤 회전을 직접 정하고 시점 입력은 버린다.
       Super는 그대로 불러 카메라 매니저의 Pitch 제한, 폰 회전 처리를 거치게 한다 */
    if (UpdateTargetLockRotation(DeltaTime))
    {
        RotationInput = FRotator::ZeroRotator;
    }

    Super::UpdateRotation(DeltaTime);
}
#pragma endregion

#pragma region [Target Lock]
UROPTargetLockComponent* AROPPlayerController::GetTargetLockComponent() const
{
    return UROPGameplayFunctionLibrary::GetTargetLockComponent(GetPawn());
}

bool AROPPlayerController::UpdateTargetLockRotation(float DeltaTime)
{
    if (!IsLocalController())
    {
        return false;
    }

    const APawn* ControlledPawn = GetPawn();
    const UROPTargetLockComponent* TargetLockComponent = GetTargetLockComponent();

    FVector TargetLocation;
    if (nullptr == ControlledPawn || nullptr == TargetLockComponent || !TargetLockComponent->GetLockedTargetLocation(TargetLocation))
    {
        return false;
    }

    const FVector ViewPivot = ControlledPawn->GetActorLocation() + FVector(0.f, 0.f, TargetLockViewHeight);
    FRotator DesiredRotation = UKismetMathLibrary::FindLookAtRotation(ViewPivot, TargetLocation);
    DesiredRotation.Pitch = FMath::Clamp(DesiredRotation.Pitch - TargetLockPitchOffset, TargetLockPitchMin, TargetLockPitchMax);
    DesiredRotation.Roll = 0.f;

    const FRotator NewRotation = FMath::RInterpTo(GetControlRotation(), DesiredRotation, DeltaTime, TargetLockRotationInterpSpeed);
    SetControlRotation(FRotator(NewRotation.Pitch, NewRotation.Yaw, 0.f));

    return true;
}

float AROPPlayerController::GetMovementBasisYaw() const
{
    const APawn* ControlledPawn = GetPawn();
    const UROPTargetLockComponent* TargetLockComponent = GetTargetLockComponent();

    FVector TargetLocation;
    if (ControlledPawn && TargetLockComponent && TargetLockComponent->GetLockedTargetLocation(TargetLocation))
    {
        const FVector ToTarget = (TargetLocation - ControlledPawn->GetActorLocation()).GetSafeNormal2D();
        if (!ToTarget.IsNearlyZero())
        {
            return ToTarget.Rotation().Yaw;
        }
    }

    return GetControlRotation().Yaw;
}

#pragma endregion

#pragma region [Input Callbacks]
void AROPPlayerController::OnNativeActionInput_Started(const FInputActionValue& InputActionValue, FGameplayTag InInputTag)
{

}

void AROPPlayerController::OnNativeActionInput_Triggered(const FInputActionValue& InputActionValue, FGameplayTag InInputTag)
{
    if (InInputTag == ROPGameplayTags::Input_Native_Move)
    {
        OnInput_MoveHeld(InputActionValue);
    }
    else if (InInputTag == ROPGameplayTags::Input_Native_Look)
    {
        OnInput_LookHeld(InputActionValue);
    }
}

void AROPPlayerController::OnNativeActionInput_Completed(const FInputActionValue& InputActionValue, FGameplayTag InInputTag)
{

}

void AROPPlayerController::OnNativeActionInput_Ongoing(const FInputActionValue& InputActionValue, FGameplayTag InInputTag)
{

}

void AROPPlayerController::OnNativeActionInput_Canceled(const FInputActionValue& InputActionValue, FGameplayTag InInputTag)
{

}

void AROPPlayerController::OnAbilityInput_Started(const FInputActionValue& InputActionValue, FGameplayTag InInputTag)
{
    OnAbilityInputEvent_Started.Broadcast(InputActionValue, InInputTag);
}

void AROPPlayerController::OnAbilityInput_Triggered(const FInputActionValue& InputActionValue, FGameplayTag InInputTag)
{
    OnAbilityInputEvent_Triggered.Broadcast(InputActionValue, InInputTag);
}

void AROPPlayerController::OnAbilityInput_Completed(const FInputActionValue& InputActionValue, FGameplayTag InInputTag)
{
    OnAbilityInputEvent_Completed.Broadcast(InputActionValue, InInputTag);
}

void AROPPlayerController::OnAbilityInput_Ongoing(const FInputActionValue& InputActionValue, FGameplayTag InInputTag)
{
    OnAbilityInputEvent_Ongoing.Broadcast(InputActionValue, InInputTag);
}

void AROPPlayerController::OnAbilityInput_Canceled(const FInputActionValue& InputActionValue, FGameplayTag InInputTag)
{
    OnAbilityInputEvent_Canceled.Broadcast(InputActionValue, InInputTag);
}

void AROPPlayerController::OnInput_MoveHeld(const FInputActionValue& InputActionValue)
{
    APawn* ControllerPawn = GetPawn();
    if (!ControllerPawn)
    {
        return;
    }

    const FVector2D MovementVector = InputActionValue.Get<FVector2D>();
    const FRotator MovementRotation(0.f, GetMovementBasisYaw(), 0.f);

    if (MovementVector.Y != 0.f)
    {
        const FVector ForwardDirection = MovementRotation.RotateVector(FVector::ForwardVector);

        ControllerPawn->AddMovementInput(ForwardDirection, MovementVector.Y);
    }

    if (MovementVector.X != 0.f)
    {
        const FVector RightDirection = MovementRotation.RotateVector(FVector::RightVector);

        ControllerPawn->AddMovementInput(RightDirection, MovementVector.X);
    }
}

void AROPPlayerController::OnInput_LookHeld(const FInputActionValue& InputActionValue)
{
    const FVector2D LookAxisVector = InputActionValue.Get<FVector2D>();

    /* 타겟잠금 중에는 카메라를 돌리지 않고 가로 입력을 타겟 전환에 쓴다 */
    if (UROPTargetLockComponent* TargetLockComponent = GetTargetLockComponent())
    {
        if (TargetLockComponent->HasLockedTarget())
        {
            TargetLockComponent->AddSwitchInput(LookAxisVector.X);
            return;
        }
    }

    AddYawInput(LookAxisVector.X * MouseInputYawScale);
    AddPitchInput(LookAxisVector.Y * MouseInputPitchScale);
}
#pragma endregion