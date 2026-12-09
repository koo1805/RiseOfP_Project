// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_TargetLock.h"
#include <GlobalDefines/ROPGameplayTags.h>
#include <Character/Components/ROPTargetLockComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Player/Input/ROPInputComponent.h>
#include <Player/Input/ROPInputConfig.h>
#include <InputActionValue.h>

UROPGA_TargetLock::UROPGA_TargetLock()
{
    /* Ability 활성화 입력 트리거 지정 */
    SetActivateInputTrigger(ETriggerEvent::Triggered);

    /* 어빌리티 식별 태그 */
    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Mode_TargetLock));

    /* 잠긴 동안 부여되는 상태 태그. 이동 컴포넌트가 감시해 Focus 입력 플래그를 켜고 끈다 */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_TargetLock);

    /* 대상 찾기는 카메라가 있는 조작 중인 머신에서만 한다. 서버에는 컴포넌트가 대상을 따로 보낸다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;
}

void UROPGA_TargetLock::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    UROPTargetLockComponent* TargetLockComponent = GetTargetLockComponent();
    if (nullptr == TargetLockComponent || !TargetLockComponent->TryLockOn())
    {
        /* 잠글 대상이 없음 */
        EndAbility(Handle, ActorInfo, ActivationInfo, false, true);
        return;
    }

    LockedTargetChangedHandle = TargetLockComponent->OnLockedTargetChanged.AddUObject(this, &ThisClass::OnLockedTargetChanged);

    BindLockInput();
}

void UROPGA_TargetLock::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        UnbindLockInput();

        if (UROPTargetLockComponent* TargetLockComponent = GetTargetLockComponent())
        {
            /* 연결을 먼저 끊어서, 아래 해제 알림으로 EndAbility가 다시 불리지 않게 한다 */
            TargetLockComponent->OnLockedTargetChanged.Remove(LockedTargetChangedHandle);
            TargetLockComponent->ReleaseLock();
        }

        LockedTargetChangedHandle.Reset();
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UROPGA_TargetLock::OnNotifyAbilityInput(const FInputActionValue& InputActionValue, const FGameplayTag& InputTag, ETriggerEvent InputTrigger)
{
    Super::OnNotifyAbilityInput(InputActionValue, InputTag, InputTrigger);

    /* 잠긴 상태에서 한 번 더 누르면 해제 */
    if (ETriggerEvent::Triggered == InputTrigger)
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, false, false);
    }
}

UROPTargetLockComponent* UROPGA_TargetLock::GetTargetLockComponent() const
{
    return UROPGameplayFunctionLibrary::GetTargetLockComponent(GetAvatarActorFromActorInfo());
}

void UROPGA_TargetLock::BindLockInput()
{
    if (nullptr == LockInputConfig || LockInputHandles.Num() > 0)
    {
        return;
    }

    const APlayerController* PlayerController = CurrentActorInfo ? CurrentActorInfo->PlayerController.Get() : nullptr;
    UROPInputComponent* InputComponent = UROPGameplayFunctionLibrary::GetInputComponent(PlayerController);
    if (nullptr == InputComponent)
    {
        return;
    }

    /* 입력 설정에서 켠 트리거 이벤트는 모두 받아야 한다 (없는 이벤트를 켜면 바인딩에서 FindChecked 실패) */
    static const FROPInputBindFunctions<ThisClass> LockInputBindFunctions(
        {
            {ETriggerEvent::Started, &ThisClass::OnLockInputIgnored},
            {ETriggerEvent::Triggered, &ThisClass::OnLockInput},
            {ETriggerEvent::Completed, &ThisClass::OnLockInputIgnored},
            {ETriggerEvent::Ongoing, &ThisClass::OnLockInputIgnored},
            {ETriggerEvent::Canceled, &ThisClass::OnLockInputIgnored},
        }
    );

    InputComponent->BindingInputConfig(LockInputConfig, this, LockInputBindFunctions, LockInputBindFunctions, LockInputHandles);
}

void UROPGA_TargetLock::UnbindLockInput()
{
    if (nullptr == LockInputConfig)
    {
        return;
    }

    /* 바인딩한 적이 없으면 할 일 없음 */
    if (LockInputHandles.Num() == 0)
    {
        return;
    }

    const APlayerController* PlayerController = CurrentActorInfo ? CurrentActorInfo->PlayerController.Get() : nullptr;
    if (UROPInputComponent* InputComponent = UROPGameplayFunctionLibrary::GetInputComponent(PlayerController))
    {
        InputComponent->UnbindingInputMapping(LockInputConfig, LockInputHandles);
    }

    LockInputHandles.Reset();
}

void UROPGA_TargetLock::OnLockInput(const FInputActionValue& InputActionValue, FGameplayTag InInputTag)
{
    if (InInputTag != ROPGameplayTags::Input_Ability_TargetLock_Switch)
    {
        return;
    }

    /* Triggered만 연결한다 (축 입력은 움직이는 동안 매 프레임 Triggered, Started는 첫 프레임에 같은 값이 한 번 더 온다) */
    if (UROPTargetLockComponent* TargetLockComponent = GetTargetLockComponent())
    {
        TargetLockComponent->AddSwitchInput(InputActionValue.Get<FVector2D>().X);
    }
}

void UROPGA_TargetLock::OnLockedTargetChanged(AActor* OldTarget, AActor* NewTarget)
{
    if (nullptr == NewTarget && IsActive())
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, false, false);
    }
}
