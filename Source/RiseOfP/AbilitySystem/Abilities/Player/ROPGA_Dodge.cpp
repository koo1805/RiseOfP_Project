// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_Dodge.h"
#include <AbilitySystemComponent.h>
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <Animation/AnimMontage.h>
#include <GameplayEffect.h>
#include <AbilitySystem/Tasks/ROPAbilityTask_TrackInputWindow.h>
#include <GameplayPrediction.h>
#include <Engine/World.h>
#include <TimerManager.h>
#include <InputActionValue.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>
#include <AbilitySystem/Component/ROPAbilitySystemComponent.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <Character/Components/ROPTargetLockComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Components/ROPDefenseWindowComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <AbilitySystem/Defines/ROPComboNetDebug.h>

UROPGA_Dodge::UROPGA_Dodge()
{
    /* 질주와 같은 키를 짧게 눌렀다 뗄 때 발동한다. 입력 액션의 Tap 트리거가 떼는 순간 Triggered를 낸다 */
    SetActivateInputTrigger(ETriggerEvent::Triggered);

    /* 회피 방향을 발동 요청에 실어 서버도 같은 값으로 시작한다 (FillActivationEventData) */
    SetActivateWithInputEvent(true);

    /* 어빌리티 식별 태그 */
    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_Dodge));

    /* 어빌리티 실행 동안 지정되는 상태 태그.
       이동 컴포넌트가 State.UseAbility를 감시해서 가드 / 질주 상태를 끈다. (UROPCharacterMovementComponent::BindAbilitySystem) */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_UseAbility_Dodge);

    /* 행동(무기 교체 등) 중이거나 다른 전신 어빌리티 실행 중에는 발동하지 않는다 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Action);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_UseAbility);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Reaction);

    /* 공격 중이라도 그 공격 몽타주의 회피 구간(InputWindow.Apply.Dodge)이 열려 있으면 발동한다 (공격 -> 회피 캔슬).
       발동하면서 공격 어빌리티를 취소한다.
       (회피 중 다시 회피 / 구르기는 발동을 다시 하지 않고 이 어빌리티가 입력을 받아 직접 이어 간다. Chain 구역) */
    /* 착지 동작 중에도 같다 : 착지 몽타주의 회피 구간이 열려 있으면 착지를 끊고 발동한다 (착지 직후 0.15초, 약착지 끝, 강착지 1.5초 이후) */
    /* 피격 몽타주의 회피 구간에서도 같다 */
    FGameplayTagContainer LandingBypassTags;
    LandingBypassTags.AddTag(ROPGameplayTags::State_UseAbility_Attack);
    LandingBypassTags.AddTag(ROPGameplayTags::State_UseAbility_FableArt);
    LandingBypassTags.AddTag(ROPGameplayTags::State_Reaction_Landing);
    LandingBypassTags.AddTag(ROPGameplayTags::State_Reaction_Hit);
    SetActivationCancelWindow(FGameplayTagContainer(ROPGameplayTags::InputWindow_Apply_Dodge), LandingBypassTags);
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Action_Attack);
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Action_FableArt);
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Reaction_Land);
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Reaction_Hit);

    /* 공격의 예약 구간에서 미리 누른 회피는 회피 구간이 열릴 때 발동한다 */
    SetReserveInputWhenBlocked(true);

    /* 조작 중인 클라이언트에서 바로 몽타주를 재생하고 서버가 확정한다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

    /* 정상 종료는 서버가 자기 몽타주 끝에서 스스로 한다 (클라이언트와 같은 이동에서 끝난다) */
    SetServerDrivenEnd(true);

    /* 방향별 동작 이름 기본값 (원작 공용 동작 이름) */
    DirectionActions.Add(EROPDodgeDirection::FreeForward, TEXT("Dash_F"));
    DirectionActions.Add(EROPDodgeDirection::FreeBack, TEXT("Dash_B"));
    DirectionActions.Add(EROPDodgeDirection::LockForward, TEXT("LockOnDash_F"));
    DirectionActions.Add(EROPDodgeDirection::LockBack, TEXT("LockOnDash_B"));
    DirectionActions.Add(EROPDodgeDirection::LockLeft, TEXT("LockOnDash_L"));
    DirectionActions.Add(EROPDodgeDirection::LockRight, TEXT("LockOnDash_R"));
    DirectionActions.Add(EROPDodgeDirection::RollForward, TEXT("DoubleDash_F"));
    DirectionActions.Add(EROPDodgeDirection::RollBack, TEXT("DoubleDash_B"));
}

void UROPGA_Dodge::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    /* 회피 방향.
       입력으로 발동했으면 이벤트 데이터에 조작 중인 클라이언트가 정한 방향이 들어 있다 (서버와 클라이언트가 같은 값을 받는다).
       이벤트 데이터 없이 발동했으면(서버가 직접 발동 등) 지금 상태로 정한다. */
    EROPDodgeDirection Direction = EROPDodgeDirection::FreeBack;
    float DodgeYaw = 0.f;

    if (TriggerEventData && TriggerEventData->EventTag.IsValid())
    {
        /* 클라이언트가 보낸 값이므로, 이 Ability에 실제로 지정된 입력 태그이고 값이 범위 안일 때만 받아들인다 */
        const FGameplayAbilitySpec* Spec = GetCurrentAbilitySpec();
        if (!Spec || !Spec->GetDynamicSpecSourceTags().HasTagExact(TriggerEventData->EventTag) ||
            !ReadRequest(*TriggerEventData, Direction, DodgeYaw))
        {
            UE_LOG(LogROPAbility, Warning, TEXT("[%s] Invalid dodge request (Tag : %s)"),
                *GetName(), *TriggerEventData->EventTag.ToString());
            EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
            return;
        }
    }
    else
    {
        Direction = ResolveDirection(ActorInfo, DodgeYaw);
    }

    /* 발동으로 시작하는 회피에 구르기는 없다 (구르기는 회피 중에만 이어 갈 수 있다) */
    if (IsRollDirection(Direction) || !FindActionMontage(GetActionName(Direction)))
    {
        UE_LOG(LogROPAbility, Warning, TEXT("[%s] Dodge cannot start (direction : %d)"), *GetName(), static_cast<int32>(Direction));
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    /* InstancedPerActor라 이전 발동의 값이 남아 있을 수 있다 */
    OpenDefenseWindows.Reset();
    ChainCount = 0;
    bChainReserved = false;
    ClearPendingChainRequest();

    /* 서버 : 방어 구간(무적) 수신. 몽타주가 재생되자마자 구간이 열릴 수 있으므로 재생 전에 연결한다 */
    if (HasAuthority(&ActivationInfo))
    {
        BindDefenseWindowEvent();
    }

    /* 입력 구간 추적. 재생 직후 같은 프레임에 구간이 열릴 수 있으므로 몽타주보다 먼저 시작한다.
       추적할 몽타주는 StartDodge가 재생 직전에 지정한다 */
    InputWindowTask = UROPAbilityTask_TrackInputWindow::CreateTrackInputWindowTask(this);
    if (InputWindowTask)
    {
        InputWindowTask->OnInputWindowOpened.AddUObject(this, &ThisClass::HandleInputWindowOpened);
        InputWindowTask->ReadyForActivation();
    }

    if (!StartDodge(Direction, DodgeYaw))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    /* 서버의 원격 플레이어 어빌리티 : 조작 중인 클라이언트의 이어 가기 요청을 받는다 */
    if (ActorInfo && ActorInfo->IsNetAuthority() && !ActorInfo->IsLocallyControlled())
    {
        OnClientEventReceived.AddUObject(this, &ThisClass::HandleClientEvent);

        /* 어빌리티가 서버에서 발동하기 전에 먼저 도착한 요청 처리 */
        FlushPendingClientEvents();
    }
}

void UROPGA_Dodge::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("Dodge EndAbility cancelled=%d"), bWasCancelled ? 1 : 0);

        /* 방어 구간 : 수신 연결을 끊고, 열어 둔 구간과 무적 GE를 걷는다.
           (몽타주가 끊기면 노티파이가 닫힘을 보내지만, 어빌리티가 먼저 끝나면 받을 곳이 없으므로 여기서 닫는다) */
        UnbindDefenseWindowEvent();

        CloseAllDefenseWindows();

        SetBackDodgeTag(false);
        ClearPendingChainRequest();
        bChainReserved = false;

        /* 태스크는 어빌리티 종료와 함께 끝난다. InstancedPerActor라 다음 발동에 이전 태스크를 가리키지 않게 비운다 */
        DodgeMontageTask = nullptr;
        InputWindowTask = nullptr;
        DodgeMontage = nullptr;
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

bool UROPGA_Dodge::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, OUT FGameplayTagContainer* OptionalRelevantTags) const
{
    if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
    {
        return false;
    }

    /* 발동 전 확인은 인스턴스가 아니라 CDO에서 불릴 수 있으므로 넘겨받은 ActorInfo의 ASC를 쓴다 */
    return HasStaminaForDodge(ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr);
}

void UROPGA_Dodge::FillActivationEventData(const FGameplayAbilityActorInfo* ActorInfo, FGameplayEventData& EventData) const
{
    /* TargetData는 핸들이 소유한다 (핸들이 사라질 때 해제) */
    FROPGameplayAbilityTargetData_Dodge* DodgeData = new FROPGameplayAbilityTargetData_Dodge();
    DodgeData->Direction = ResolveDirection(ActorInfo, DodgeData->Yaw);

    EventData.TargetData.Add(DodgeData);
}

bool UROPGA_Dodge::IsInputWindowOpen(const FGameplayTag& WindowTag) const
{
    return InputWindowTask && InputWindowTask->IsInputWindowOpen(WindowTag);
}

#pragma region[Direction]

EROPDodgeDirection UROPGA_Dodge::ResolveDirection(const FGameplayAbilityActorInfo* ActorInfo, float& OutYaw) const
{
    OutYaw = 0.f;

    const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
    if (!Avatar)
    {
        return EROPDodgeDirection::FreeBack;
    }

    /* 지금 이동 입력 방향 (조작 중인 머신은 이동 컴포넌트의 가속도로 안다) */
    bool bHasInput = false;
    float InputYaw = Avatar->GetActorRotation().Yaw;

    if (const UROPCharacterMovementComponent* MoveComp = UROPGameplayFunctionLibrary::GetCharacterMovementComponent(Avatar))
    {
        const FVector Accel = MoveComp->GetCurrentAcceleration();
        if (Accel.Size2D() > MinInputAcceleration)
        {
            bHasInput = true;
            InputYaw = Accel.GetSafeNormal2D().Rotation().Yaw;
        }
    }

    /* 타겟잠금 중 : 대상 기준 앞 / 뒤 / 왼쪽 / 오른쪽 */
    if (const UROPTargetLockComponent* TargetLockComp = UROPGameplayFunctionLibrary::GetTargetLockComponent(Avatar))
    {
        const AActor* LockedTarget = TargetLockComp->GetLockedTarget();
        if (IsValid(LockedTarget))
        {
            /* 잠금 대시는 대상을 바라본 채로 앞 / 뒤 / 옆으로 움직이는 몽타주다. 시작할 때 대상 쪽으로 돌아서게 방향을 함께 넘긴다.
               (구르기는 입력 방향으로 돌아서므로, 구르기 뒤에 이어지는 잠금 대시는 대상을 등지고 시작할 수 있다) */
            const float TargetYaw = (LockedTarget->GetActorLocation() - Avatar->GetActorLocation()).GetSafeNormal2D().Rotation().Yaw;
            OutYaw = TargetYaw;

            if (!bHasInput)
            {
                return EROPDodgeDirection::LockBack;
            }

            /* 대상 방향을 0도로 본 입력 방향. 양수 = 오른쪽 */
            const float DeltaYaw = FMath::FindDeltaAngleDegrees(TargetYaw, InputYaw);
            const float AbsDeltaYaw = FMath::Abs(DeltaYaw);

            if (AbsDeltaYaw <= 45.f)
            {
                return EROPDodgeDirection::LockForward;
            }

            if (AbsDeltaYaw >= 135.f)
            {
                return EROPDodgeDirection::LockBack;
            }

            return DeltaYaw > 0.f ? EROPDodgeDirection::LockRight : EROPDodgeDirection::LockLeft;
        }
    }

    /* 타겟잠금 아님 : 입력 방향으로 앞 대시, 입력이 없으면 뒤 대시 */
    if (!bHasInput)
    {
        return EROPDodgeDirection::FreeBack;
    }

    OutYaw = InputYaw;
    return EROPDodgeDirection::FreeForward;
}

EROPDodgeDirection UROPGA_Dodge::ResolveRollDirection(const FGameplayAbilityActorInfo* ActorInfo, float& OutYaw) const
{
    OutYaw = 0.f;

    /* 입력 방향으로 돌아서 앞 구르기, 입력이 없으면 뒤 구르기 (타겟잠금 여부와 무관) */
    const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
    if (const UROPCharacterMovementComponent* MoveComp = UROPGameplayFunctionLibrary::GetCharacterMovementComponent(Avatar))
    {
        const FVector Accel = MoveComp->GetCurrentAcceleration();
        if (Accel.Size2D() > MinInputAcceleration)
        {
            OutYaw = Accel.GetSafeNormal2D().Rotation().Yaw;
            return EROPDodgeDirection::RollForward;
        }
    }

    return EROPDodgeDirection::RollBack;
}

bool UROPGA_Dodge::ReadRequest(const FGameplayEventData& EventData, EROPDodgeDirection& OutDirection, float& OutYaw)
{
    /* 회피 요청 데이터가 들어 있는지 (타입이 다른 TargetData는 받지 않는다) */
    const FGameplayAbilityTargetData* TargetData = EventData.TargetData.Get(0);
    if (!TargetData || TargetData->GetScriptStruct() != FROPGameplayAbilityTargetData_Dodge::StaticStruct())
    {
        return false;
    }

    const FROPGameplayAbilityTargetData_Dodge* DodgeData = static_cast<const FROPGameplayAbilityTargetData_Dodge*>(TargetData);

    /* 클라이언트가 보낸 값이다. 없는 방향이거나 숫자가 아닌 Yaw면 받지 않는다 */
    if (static_cast<uint8>(DodgeData->Direction) >= static_cast<uint8>(EROPDodgeDirection::Count) || !FMath::IsFinite(DodgeData->Yaw))
    {
        return false;
    }

    OutDirection = DodgeData->Direction;
    OutYaw = FRotator::NormalizeAxis(DodgeData->Yaw);
    return true;
}

bool UROPGA_Dodge::IsRollDirection(EROPDodgeDirection Direction)
{
    return Direction == EROPDodgeDirection::RollForward || Direction == EROPDodgeDirection::RollBack;
}

FName UROPGA_Dodge::GetActionName(EROPDodgeDirection Direction) const
{
    const FName* ActionName = DirectionActions.Find(Direction);

    return ActionName ? *ActionName : NAME_None;
}

#pragma endregion

#pragma region[Montage]

bool UROPGA_Dodge::StartDodge(EROPDodgeDirection Direction, float DodgeYaw)
{
    const FName ActionName = GetActionName(Direction);
    UAnimMontage* Montage = FindActionMontage(ActionName);
    if (!Montage)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("[%s] Dodge montage '%s' not found"), *GetName(), *ActionName.ToString());
        return false;
    }

    /* 이어 가는 회피 : 이전 몽타주의 대기를 먼저 끝낸다. 새 몽타주가 재생되면 이전 몽타주는 "중단됨"으로 보고되는데,
       그 신호로 어빌리티가 끝나지 않게 하기 위함이다. (EndTask는 몽타주 자체를 멈추지 않는다) */
    if (DodgeMontageTask)
    {
        DodgeMontageTask->OnCompleted.RemoveAll(this);
        DodgeMontageTask->OnInterrupted.RemoveAll(this);
        DodgeMontageTask->OnCancelled.RemoveAll(this);

        DodgeMontageTask->EndTask();
        DodgeMontageTask = nullptr;
    }

    /* 이전 회피에서 열어 둔 방어 구간(무적)과 회복 정지는 여기서 끝낸다.
       (이전 몽타주가 뒤늦게 보내는 닫힘은 받지 않는다. 새 몽타주의 노티파이가 다시 연다) */
    CloseAllDefenseWindows();
    RemoveStaminaRegenBlock();

    /* 뒤로 회피하는 동안 표시해 둔다. 회피 -> 공격의 시작 동작이 달라진다 (콤보 데이터의 시작 조건 태그) */
    SetBackDodgeTag(Direction == EROPDodgeDirection::FreeBack || Direction == EROPDodgeDirection::RollBack);

    /* 타겟잠금이 아닐 때의 앞 대시, 앞 구르기 : 입력 방향으로 돌아선 뒤 앞으로 나간다.
       잠금 대시 : 대상 쪽으로 돌아선 뒤 대상 기준 방향으로 움직인다.
       (서버의 원격 플레이어는 이후 이동 패킷의 시작 방향으로 다시 맞춰진다. UROPCharacterMovementComponent::OnMoveAutonomous_FacingUpdate) */
    if (Direction != EROPDodgeDirection::FreeBack && Direction != EROPDodgeDirection::RollBack)
    {
        if (AActor* Avatar = GetAvatarActorFromActorInfo())
        {
            Avatar->SetActorRotation(FRotator(0.f, DodgeYaw, 0.f));
        }
    }

    DodgeMontage = Montage;

    /* 새 회피가 시작됐다. 이전 회피에서 기억해 둔 입력은 버린다 */
    bChainReserved = false;

    /* 서버 : 스태미나 소모 (구르기는 소모량이 다르다) */
    if (HasAuthority(&CurrentActivationInfo))
    {
        ApplyStaminaCost(IsRollDirection(Direction) ? RollStaminaCost : StaminaCost);
    }

    /* 이제부터 이 몽타주의 입력 구간만 본다. 이전 회피에서 열려 있던 구간 목록은 여기서 비워진다 */
    if (InputWindowTask)
    {
        InputWindowTask->SetTrackedMontage(Montage);
    }

    /* 어빌리티는 블렌드 아웃이 시작될 때가 아니라 몽타주가 완전히 끝났을 때 끝난다 (OnCompleted).
       블렌드 아웃 구간에도 입력 구간이 살아 있어야 끝자락 입력을 캔슬(다시 회피 등)로 처리할 수 있다.
       마지막 인자(bAllowInterruptAfterBlendOut) : 블렌드 아웃 도중 다른 몽타주에 끊겨도 OnInterrupted를 받는다.
       꺼 두면 그 경우 아무 신호도 오지 않아 어빌리티가 끝나지 않고 남는다 */
    DodgeMontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Montage, DodgeMontagePlayRate, NAME_None, true, 1.f, 0.f, true);
    if (!DodgeMontageTask)
    {
        return false;
    }

    DodgeMontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnDodgeMontageFinished);
    DodgeMontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnDodgeMontageCancelled);
    DodgeMontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnDodgeMontageCancelled);
    DodgeMontageTask->ReadyForActivation();

    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("Dodge PlayMontage action=%s direction=%d yaw=%.1f chain=%d"),
        *ActionName.ToString(), static_cast<int32>(Direction), DodgeYaw, ChainCount);

    return true;
}

void UROPGA_Dodge::SetBackDodgeTag(bool bEnable)
{
    if (bBackDodgeTagAdded == bEnable)
    {
        return;
    }

    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!ASC)
    {
        return;
    }

    if (bEnable)
    {
        ASC->AddLooseGameplayTag(ROPGameplayTags::State_Dodge_Back);
    }
    else
    {
        ASC->RemoveLooseGameplayTag(ROPGameplayTags::State_Dodge_Back);
    }

    bBackDodgeTagAdded = bEnable;
}

void UROPGA_Dodge::OnDodgeMontageFinished()
{
    EndAbilityNormally();
}

void UROPGA_Dodge::OnDodgeMontageCancelled()
{
    CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
}

#pragma endregion

#pragma region[Chain]

void UROPGA_Dodge::OnNotifyAbilityInput(const FInputActionValue& InputActionValue, const FGameplayTag& InputTag, ETriggerEvent InputTrigger)
{
    Super::OnNotifyAbilityInput(InputActionValue, InputTag, InputTrigger);

    /* 회피 중에 회피 입력이 다시 들어왔다 (발동할 때와 같은 트리거) */
    if (InputTag == ROPGameplayTags::Input_Ability_Dodge && InputTrigger == GetActivateInputTrigger())
    {
        HandleDodgeInputPressed();
    }
}

void UROPGA_Dodge::ClearReservedInput()
{
    Super::ClearReservedInput();

    bChainReserved = false;
}

void UROPGA_Dodge::HandleDodgeInputPressed()
{
    /* 캐릭터를 직접 조종하는 머신에서만 처리한다 */
    if (!IsActive() || !IsLocallyControlled())
    {
        return;
    }

    /* 구르기 구간이면 바로 구르기 */
    if (IsInputWindowOpen(ROPGameplayTags::InputWindow_Apply_DoubleDodge))
    {
        bChainReserved = false;
        RequestChain(true);
        return;
    }

    /* 회피 구간이면 바로 보통 회피 */
    if (IsInputWindowOpen(ROPGameplayTags::InputWindow_Apply_Dodge))
    {
        bChainReserved = false;
        RequestChain(false);
        return;
    }

    /* 예약 구간이면 기억해 둔다. 회피 구간이 열리면 HandleInputWindowOpened에서 보통 회피로 이어 간다.
       (구르기는 구르기 구간 안에서 누른 입력으로만 나간다. 그 전에 미리 누른 입력은 보통 회피로 쓴다) */
    if (IsInputWindowOpen(ROPGameplayTags::InputWindow_Reserve))
    {
        bChainReserved = true;
        ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("Dodge Reserve chain input"));
    }
}

void UROPGA_Dodge::RequestChain(bool bRoll)
{
    const FGameplayAbilityActorInfo* ActorInfo = GetCurrentActorInfo();
    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!IsActive() || !ActorInfo || !ASC || !ActorInfo->IsLocallyControlled())
    {
        return;
    }

    if (!HasStaminaForDodge(ASC))
    {
        return;
    }

    float DodgeYaw = 0.f;
    const EROPDodgeDirection Direction = bRoll ? ResolveRollDirection(ActorInfo, DodgeYaw) : ResolveDirection(ActorInfo, DodgeYaw);

    /* 서버가 직접 조종하는 캐릭터(리슨 서버의 호스트 등)는 보낼 곳이 없으므로 바로 이어 간다 */
    if (ActorInfo->IsNetAuthority())
    {
        ChainTo(Direction, DodgeYaw);
        return;
    }

    /* 조작 중인 클라이언트 : 예측 구간을 열고 그 안에서 전송과 이어 가기(다음 몽타주 재생 등)를 함께 한다 */
    FScopedPredictionWindow ScopedPrediction(ASC, true);

    FROPDodgeChainPayload ChainPayload;
    ChainPayload.Direction = static_cast<uint8>(Direction);
    ChainPayload.Yaw = DodgeYaw;
    ChainPayload.ChainCount = ChainCount;

    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("Dodge Client RequestChain direction=%d count=%d roll=%d"),
        static_cast<int32>(Direction), ChainCount, bRoll ? 1 : 0);

    if (!SendClientEventToServer(ROPGameplayTags::Event_Ability_Dodge_Chain, FInstancedStruct::Make(ChainPayload)))
    {
        return;
    }

    ChainTo(Direction, DodgeYaw);
}

void UROPGA_Dodge::ChainTo(EROPDodgeDirection Direction, float DodgeYaw)
{
    ++ChainCount;

    if (!StartDodge(Direction, DodgeYaw))
    {
        CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
    }
}

void UROPGA_Dodge::HandleClientEvent(const FGameplayTag& EventTag, const FInstancedStruct& Payload)
{
    if (EventTag != ROPGameplayTags::Event_Ability_Dodge_Chain)
    {
        return;
    }

    /* 클라이언트가 보낸 값이다. 기대한 타입이 아니거나 범위를 벗어나면 받지 않는다 */
    const FROPDodgeChainPayload* ChainPayload = Payload.GetPtr<FROPDodgeChainPayload>();
    if (!ChainPayload || ChainPayload->Direction >= static_cast<uint8>(EROPDodgeDirection::Count) || !FMath::IsFinite(ChainPayload->Yaw))
    {
        RejectChain(TEXT("invalid payload"));
        return;
    }

    const EROPDodgeDirection Direction = static_cast<EROPDodgeDirection>(ChainPayload->Direction);
    const float DodgeYaw = FRotator::NormalizeAxis(ChainPayload->Yaw);
    const FGameplayTag WindowTag = GetChainWindowTag(Direction);

    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("Dodge Server RecvChain direction=%d clientCount=%d serverCount=%d window=%s open=%d pending=%d"),
        static_cast<int32>(Direction), ChainPayload->ChainCount, ChainCount, *WindowTag.ToString(),
        IsInputWindowOpen(WindowTag) ? 1 : 0, PendingChainRequest.IsSet() ? 1 : 0);

    /* 앞 요청이 아직 구간을 기다리는 중인데 또 왔다 */
    if (PendingChainRequest.IsSet())
    {
        RejectChain(TEXT("request while another one is pending"));
        return;
    }

    /* 클라이언트와 서버가 서로 다른 단계에 있다 */
    if (ChainPayload->ChainCount != ChainCount)
    {
        RejectChain(TEXT("chain count mismatch"));
        return;
    }

    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!ASC || !HasStaminaForDodge(ASC))
    {
        RejectChain(TEXT("no stamina"));
        return;
    }

    /* 서버에서도 그 구간이 열려 있으면 바로 이어 간다 (구르기 -> 구르기 구간, 보통 회피 -> 회피 구간) */
    if (IsInputWindowOpen(WindowTag))
    {
        ChainTo(Direction, DodgeYaw);
        return;
    }

    /* 아직 열리지 않았다. 조금 먼저 도착한 요청일 수 있으므로 보관하고 잠시 기다린다.
       지금은 클라이언트가 보낸 예측 키로 예측 구간이 열려 있으므로 그 키도 함께 보관한다 */
    UWorld* World = GetWorld();
    if (!World)
    {
        RejectChain(TEXT("outside window"));
        return;
    }

    PendingChainRequest = FPendingChainRequest{ Direction, DodgeYaw, ASC->ScopedPredictionKey };
    World->GetTimerManager().SetTimer(PendingChainTimer, this, &ThisClass::OnPendingChainTimeout, ChainWindowWaitTime, false);
}

void UROPGA_Dodge::HandleInputWindowOpened(const FGameplayTag& WindowTag)
{
    /* 측정 로그 (ROP.Debug.ComboNet) : 회피 몽타주의 입력 구간 열림 */
    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("Dodge Window OPEN %s"), *WindowTag.ToString());

    /* 조종하는 머신 : 기억해 둔 회피 입력이 있고 회피 구간이 열렸으면 보통 회피로 이어 간다 */
    if (bChainReserved && WindowTag == ROPGameplayTags::InputWindow_Apply_Dodge)
    {
        bChainReserved = false;
        RequestChain(false);
        return;
    }

    /* 서버 : 이 구간이 열리기를 기다리던 이어 가기 요청이 있으면 지금 이어 간다 */
    if (!PendingChainRequest.IsSet() || WindowTag != GetChainWindowTag(PendingChainRequest->Direction))
    {
        return;
    }

    const FPendingChainRequest Request = PendingChainRequest.GetValue();
    ClearPendingChainRequest();

    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("Dodge Server ResolvePendingChain (window opened after wait) direction=%d"), static_cast<int32>(Request.Direction));

    /* 요청을 받았을 때와 같은 예측 키로 처리한다 */
    FScopedPredictionWindow ScopedPrediction(GetAbilitySystemComponentFromActorInfo(), Request.PredictionKey);
    ChainTo(Request.Direction, Request.Yaw);
}

void UROPGA_Dodge::OnPendingChainTimeout()
{
    RejectChain(TEXT("outside window"));
}

void UROPGA_Dodge::ClearPendingChainRequest()
{
    PendingChainRequest.Reset();

    if (const UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(PendingChainTimer);
    }
}

void UROPGA_Dodge::RejectChain(const TCHAR* Reason)
{
    ClearPendingChainRequest();

    UE_LOG(LogROPAbility, Warning, TEXT("Dodge chain rejected : %s (Count : %d)"), Reason, ChainCount);
    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("Dodge Server RejectChain reason=%s"), Reason);

    /* 서버에서 취소하면 클라이언트로 복제되어 클라이언트가 먼저 재생한 다음 회피도 함께 멈춘다.
       (정상 플레이에서는 나오지 않아야 한다) */
    CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
}

FGameplayTag UROPGA_Dodge::GetChainWindowTag(EROPDodgeDirection Direction)
{
    return IsRollDirection(Direction) ? ROPGameplayTags::InputWindow_Apply_DoubleDodge : ROPGameplayTags::InputWindow_Apply_Dodge;
}

#pragma endregion

#pragma region[Defense Window]

void UROPGA_Dodge::BindDefenseWindowEvent()
{
    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!ASC || DefenseWindowEventHandle.IsValid())
    {
        return;
    }

    /* 태그 컨테이너 델리게이트는 하위 태그도 맞춰 주므로 부모 태그 하나로 Open / Close를 함께 받는다 */
    DefenseWindowEventHandle = ASC->AddGameplayEventTagContainerDelegate(
        FGameplayTagContainer(ROPGameplayTags::Event_DefenseWindow),
        FGameplayEventTagMulticastDelegate::FDelegate::CreateUObject(this, &ThisClass::OnDefenseWindowEvent));
}

void UROPGA_Dodge::UnbindDefenseWindowEvent()
{
    if (!DefenseWindowEventHandle.IsValid())
    {
        return;
    }

    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
    {
        ASC->RemoveGameplayEventTagContainerDelegate(FGameplayTagContainer(ROPGameplayTags::Event_DefenseWindow), DefenseWindowEventHandle);
    }

    DefenseWindowEventHandle.Reset();
}

void UROPGA_Dodge::OnDefenseWindowEvent(FGameplayTag EventTag, const FGameplayEventData* Payload)
{
    /* 이 어빌리티가 재생한 회피 몽타주가 보낸 구간만 받는다 (다른 어빌리티가 재생한 몽타주의 방어 구간은 그쪽이 처리한다) */
    if (!Payload || !DodgeMontage || Payload->OptionalObject.Get() != DodgeMontage)
    {
        return;
    }

    /* 어떤 방어 구간인지는 InstigatorTags에 들어 있다 (UROPAnimNotifyState_DefenseWindow) */
    const FGameplayTag WindowTag = Payload->InstigatorTags.First();
    if (!WindowTag.IsValid())
    {
        return;
    }

    UROPDefenseWindowComponent* DefenseWindowComp = GetDefenseWindowComponent();

    if (EventTag == ROPGameplayTags::Event_DefenseWindow_Close)
    {
        /* 이 발동에서 연 구간만 닫는다 */
        const int32 OpenIndex = OpenDefenseWindows.Find(WindowTag);
        if (OpenIndex == INDEX_NONE)
        {
            return;
        }

        OpenDefenseWindows.RemoveAtSwap(OpenIndex);

        if (DefenseWindowComp)
        {
            DefenseWindowComp->CloseDefenseWindow(WindowTag);
        }

        /* 열린 구간이 하나도 없으면 무적 GE를 걷는다 */
        if (OpenDefenseWindows.IsEmpty() && InvulnerableEffectHandle.IsValid())
        {
            if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
            {
                ASC->RemoveActiveGameplayEffect(InvulnerableEffectHandle);
            }

            InvulnerableEffectHandle.Invalidate();
        }

        /* 측정 로그 (ROP.Debug.ComboNet) : 방어 구간 닫힘과 그 뒤의 무적 태그 */
        if (const UAbilitySystemComponent* LogASC = GetAbilitySystemComponentFromActorInfo())
        {
            ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("DefenseWindow CLOSE %s invulnerable=%d"),
                *WindowTag.ToString(), LogASC->HasMatchingGameplayTag(ROPGameplayTags::State_Invulnerable_Dodge) ? 1 : 0);
        }

        return;
    }

    if (EventTag != ROPGameplayTags::Event_DefenseWindow_Open)
    {
        return;
    }

    OpenDefenseWindows.Add(WindowTag);

    if (DefenseWindowComp)
    {
        DefenseWindowComp->OpenDefenseWindow(WindowTag);
    }

    /* 무적 GE (이미 적용 중이면 그대로 둔다) */
    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();

    if (!InvulnerableEffectHandle.IsValid())
    {
        if (!InvulnerableEffectClass)
        {
            UE_LOG(LogROPAbility, Warning, TEXT("[%s] InvulnerableEffectClass is not set. State.Invulnerable.Dodge will not be granted."), *GetName());
        }
        else
        {
            const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(InvulnerableEffectClass, GetAbilityLevel());
            if (ASC && SpecHandle.IsValid())
            {
                InvulnerableEffectHandle = ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
            }
        }
    }

    /* 측정 로그 (ROP.Debug.ComboNet) : 방어 구간 열림과 그 뒤의 무적 태그 */
    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("DefenseWindow OPEN %s invulnerable=%d"),
        *WindowTag.ToString(), (ASC && ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Invulnerable_Dodge)) ? 1 : 0);
}

void UROPGA_Dodge::CloseAllDefenseWindows()
{
    if (UROPDefenseWindowComponent* DefenseWindowComp = GetDefenseWindowComponent())
    {
        for (const FGameplayTag& WindowTag : OpenDefenseWindows)
        {
            DefenseWindowComp->CloseDefenseWindow(WindowTag);
        }
    }

    OpenDefenseWindows.Reset();

    if (InvulnerableEffectHandle.IsValid())
    {
        if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
        {
            ASC->RemoveActiveGameplayEffect(InvulnerableEffectHandle);
        }

        InvulnerableEffectHandle.Invalidate();
    }
}

UROPDefenseWindowComponent* UROPGA_Dodge::GetDefenseWindowComponent() const
{
    return UROPGameplayFunctionLibrary::GetDefenseWindowComponent(GetAvatarActorFromActorInfo());
}

#pragma endregion

#pragma region[Stamina]

bool UROPGA_Dodge::HasStaminaForDodge(const UAbilitySystemComponent* ASC) const
{
    /* 스태미나를 쓰지 않는 회피 */
    if (!StaminaCostEffectClass)
    {
        return true;
    }

    if (!ASC || !ASC->HasAttributeSetForAttribute(UROPAttributeSetPlayer::GetStaminaAttribute()))
    {
        return true;
    }

    if (ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetStaminaAttribute()) > 0.f)
    {
        return true;
    }

    /* 서버 : 스태미나가 막 0이 된 직후에는 그 사실을 아직 모르는 클라이언트의 요청을 받아 준다 */
    const UROPAbilitySystemComponent* ROPASC = Cast<UROPAbilitySystemComponent>(ASC);
    return ROPASC && ROPASC->IsInStaminaExhaustGrace();
}

void UROPGA_Dodge::ApplyStaminaCost(float Cost)
{
    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();

    /* 회피 스태미나 감소율 (버프) 반영 */
    Cost = UROPAttributeSetPlayer::ApplyDodgeStaminaReduction(ASC, Cost);

    if (!StaminaCostEffectClass || Cost <= 0.f || !ASC)
    {
        return;
    }

    const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(StaminaCostEffectClass, GetAbilityLevel());
    if (!SpecHandle.IsValid())
    {
        return;
    }

    /* GE는 Stamina에 더하는 방식이므로 소모량을 음수로 넣는다. 스태미나가 소모량보다 적으면 0에서 멈춘다 (AttributeSet이 자른다) */
    SpecHandle.Data->SetSetByCallerMagnitude(ROPGameplayTags::Data_Stat_Player_Stamina, -Cost);
    ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

#pragma endregion
