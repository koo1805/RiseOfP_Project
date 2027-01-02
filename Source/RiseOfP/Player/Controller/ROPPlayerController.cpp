// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPPlayerController.h"
#include <Game/Instance/ROPGameInstance.h>
#include <Game/Instance/ROPLoadingScreenSubsystem.h>
#include <TimerManager.h>
#include <AbilitySystemInterface.h>
#include <Camera/ROPPlayerCameraManager.h>
#include <GameFramework/PlayerState.h>
#include <GameFramework/DamageType.h>
#include <Kismet/KismetMathLibrary.h>
#include <Player/Input/ROPInputComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Game/Instance/ROPGameInstance.h>
#include <Character/Components/ROPTargetLockComponent.h>
#include <Character/Components/ROPSpringArmComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <AbilitySystemBlueprintLibrary.h>
#include <GameplayEffect.h>
#include <Character/Monster/ROPMonsterBase.h>
#include <EngineUtils.h>

#include <Item/Components/ROPInventoryManagerComponent.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <Item/Data/ROPItemData.h>
#include <Item/Data/Property/ROPItemProperty.h>
#include <Item/Subsystem/ROPItemSubsystem.h>
#include <Player/HUD/ROPHUD.h>
#include <AbilitySystem/Subsystem/ROPDamageEventSubsystem.h>
#include <Character/Components/ROPHeadTagComponent.h>
#include <AbilitySystem/Defines/ROPComboNetDebug.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>
#include <NiagaraFunctionLibrary.h>
#include <NiagaraSystem.h>

/* 디버깅 명령어용으로 추가한 include 구문 */
#include "AbilitySystem/Attributes/ROPAttributeSetCommon.h"
#include "Engine/AssetManager.h"
#include "Player/Currency/ROPCurrencyManagerComponent.h"
#include "Player/Growth/ROPGrowthManagerComponent.h"

#pragma region [Member Functions]
struct FROPGrowthStatEntry;

AROPPlayerController::AROPPlayerController()
{
    PlayerCameraManagerClass = AROPPlayerCameraManager::StaticClass();
}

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

    /* 로딩 화면은 UROPLoadingScreenSubsystem이 맵 전환 상태를 보고 직접 띄운다 */
    Super::NotifyLoadedWorld(WorldPackageName, bFinalDest);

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

void AROPPlayerController::InitPlayerState()
{
    /* 서버·스탠드얼론에서만 불린다(클라이언트는 복제된 PlayerState를 OnRep으로 받음) */
    Super::InitPlayerState();

    NotifyPlayerStateChanged();
}

void AROPPlayerController::CleanupPlayerState()
{
    /* 컨트롤러 파괴 시 서버에서 불린다. Super가 PlayerState를 nullptr로 비운다 */
    Super::CleanupPlayerState();

    NotifyPlayerStateChanged();
}

void AROPPlayerController::OnRep_PlayerState()
{
    /* 이 시점에 PlayerState는 이미 새 값이다(nullptr이면 해제) */
    Super::OnRep_PlayerState();

    NotifyPlayerStateChanged();
}
#pragma endregion

#pragma region [PlayerState]
void AROPPlayerController::NotifyPlayerStateChanged()
{
    APlayerState* PrevPlayerState = NotifiedPlayerState.Get();
    APlayerState* CurrentPlayerState = PlayerState;

    /* 같은 값으로 두 번 오는 경우(리슨 서버의 Init + 복제 등)는 무시 */
    if (PrevPlayerState == CurrentPlayerState)
    {
        return;
    }

    NotifiedPlayerState = CurrentPlayerState;

    ROP_LOG(LogROPPlayer, Log, TEXT("PlayerState changed : [%s] -> [%s]"), *GetNameSafe(PrevPlayerState), *GetNameSafe(CurrentPlayerState));

    OnSetPlayerStateDelegate.Broadcast(PrevPlayerState, CurrentPlayerState);
}
#pragma endregion

#pragma region [Damage Event]
void AROPPlayerController::BeginPlay()
{
    Super::BeginPlay();

    /* 피해는 서버에서 확정되므로 서버(리슨 호스트 포함)에서만 듣는다 */
    if (HasAuthority())
    {
        if (UROPDamageEventSubsystem* DamageEventSubsystem = GetWorld()->GetSubsystem<UROPDamageEventSubsystem>())
        {
            DamageAppliedHandle = DamageEventSubsystem->OnDamageApplied.AddUObject(this, &ThisClass::HandleDamageApplied);
        }
    }
}

void AROPPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (DamageAppliedHandle.IsValid())
    {
        if (UROPDamageEventSubsystem* DamageEventSubsystem = GetWorld() ? GetWorld()->GetSubsystem<UROPDamageEventSubsystem>() : nullptr)
        {
            DamageEventSubsystem->OnDamageApplied.Remove(DamageAppliedHandle);
        }
        DamageAppliedHandle.Reset();
    }

    if (LoadingScreenHiddenHandle.IsValid())
    {
        if (UROPLoadingScreenSubsystem* LoadingScreen = UGameInstance::GetSubsystem<UROPLoadingScreenSubsystem>(GetGameInstance()))
        {
            LoadingScreen->OnLoadingScreenHidden.Remove(LoadingScreenHiddenHandle);
        }
        LoadingScreenHiddenHandle.Reset();
    }

    Super::EndPlay(EndPlayReason);
}

void AROPPlayerController::HandleDamageApplied(const FROPDamageEvent& DamageEvent)
{
    /* 가해자 = 피해 GE를 만든 ASC의 주인. 플레이어 ASC는 PlayerState에 있다 */
    if (nullptr == PlayerState || DamageEvent.Instigator != PlayerState || nullptr == DamageEvent.Target)
    {
        return;
    }

    ClientNotifyDamageDealt(DamageEvent.Target, DamageEvent.Damage);
}

void AROPPlayerController::ClientWasKicked_Implementation(const FText& KickReason)
{
    Super::ClientWasKicked_Implementation(KickReason);

    ROP_LOG(LogROPPlayer, Log, TEXT("Kicked by server : %s"), *KickReason.ToString());

    if (UROPGameInstance* GameInstance = GetGameInstance<UROPGameInstance>())
    {
        GameInstance->SetKickReason(KickReason);
    }
}

void AROPPlayerController::ClientNotifyDamageDealt_Implementation(AActor* Target, float Damage)
{
    /* 클라이언트에 대상이 아직 없거나 이미 사라졌으면 null로 온다 */
    if (nullptr == Target)
    {
        return;
    }

    /* 지금 보스면 보스 체력바의 숫자로 (보스는 머리 위 체력바를 쓰지 않는다) */
    if (AROPHUD* ROPHUD = GetHUD<AROPHUD>())
    {
        if (ROPHUD->NotifyBossDamageDealt(Target, Damage))
        {
            return;
        }
    }

    if (UROPHeadTagComponent* HeadTag = UROPGameplayFunctionLibrary::GetHeadTagComponent(Target))
    {
        HeadTag->AddDealtDamage(Damage);
    }
}
#pragma endregion

#pragma region [Travel Arrival]
void AROPPlayerController::PrepareTravelArrival(APawn* ArrivingPawn)
{
    if (!HasAuthority() || !ArrivingPawn)
    {
        return;
    }

    /* 숨김 값은 엔진이 복제한다. 클라이언트는 숨겨진 캐릭터를 받으면 도착 중으로 본다 */
    ArrivingPawn->SetActorHiddenInGame(true);
    bAwaitingArrival = true;
    GetWorldTimerManager().SetTimer(ArrivalTimerHandle, this, &ThisClass::StartArrivalMotion, FMath::Max(ArrivalTimeout, 0.1f), false);
}

void AROPPlayerController::AcknowledgePossession(APawn* P)
{
    Super::AcknowledgePossession(P);

    if (IsLocalController() && P && P->IsHidden() && !bTravelArriving)
    {
        BeginTravelArrival();
    }
}

void AROPPlayerController::BeginTravelArrival()
{
    ROP_LOG(LogROPPlayer, Log, TEXT("Travel arrival : begin (Pawn[%s])"), *GetNameSafe(GetPawn()));

    bTravelArriving = true;
    bTravelCovered = true;
    DisableInput(this);
    RefreshHUDTravelArrival();

    UROPLoadingScreenSubsystem* LoadingScreen = UGameInstance::GetSubsystem<UROPLoadingScreenSubsystem>(GetGameInstance());
    if (LoadingScreen && LoadingScreen->IsLoadingScreenShown())
    {
        LoadingScreenHiddenHandle = LoadingScreen->OnLoadingScreenHidden.AddUObject(this, &ThisClass::HandleLoadingScreenHidden);
    }
    else
    {
        HandleLoadingScreenHidden();
    }
}

void AROPPlayerController::HandleLoadingScreenHidden()
{
    if (UROPLoadingScreenSubsystem* LoadingScreen = UGameInstance::GetSubsystem<UROPLoadingScreenSubsystem>(GetGameInstance()))
    {
        LoadingScreen->OnLoadingScreenHidden.Remove(LoadingScreenHiddenHandle);
    }
    LoadingScreenHiddenHandle.Reset();

    if (!bTravelCovered)
    {
        return;
    }

    ROP_LOG(LogROPPlayer, Log, TEXT("Travel arrival : loading screen closed"));

    /* 가림막을 걷는다. 캐릭터는 아직 없다 */
    bTravelCovered = false;
    RefreshHUDTravelArrival();

    /* 이미 등장했으면(서버가 기다리다 먼저 시작한 경우) 알릴 필요가 없다 */
    if (bTravelArriving)
    {
        FTimerHandle DelayHandle;
        GetWorldTimerManager().SetTimer(DelayHandle, this, &ThisClass::RequestArrivalMotion, FMath::Max(ArrivalMotionDelay, 0.01f), false);
    }
}

void AROPPlayerController::RequestArrivalMotion()
{
    if (bTravelArriving)
    {
        ServerNotifyArrivalReady();
    }
}

void AROPPlayerController::FinishTravelArrival()
{
    if (!bTravelArriving)
    {
        return;
    }

    bTravelArriving = false;
    EnableInput(this);
    RefreshHUDTravelArrival();
}

void AROPPlayerController::RefreshHUDTravelArrival() const
{
    if (AROPHUD* ROPHUD = GetHUD<AROPHUD>())
    {
        ROPHUD->RefreshTravelArrival();
    }
}

void AROPPlayerController::ServerNotifyArrivalReady_Implementation()
{
    StartArrivalMotion();
}

void AROPPlayerController::StartArrivalMotion()
{
    if (!bAwaitingArrival)
    {
        return;
    }
    bAwaitingArrival = false;
    GetWorldTimerManager().ClearTimer(ArrivalTimerHandle);

    APawn* ArrivingPawn = GetPawn();
    if (!ArrivingPawn)
    {
        return;
    }

    FGameplayEventData EventData;
    EventData.EventTag = ROPGameplayTags::Event_Character_Travel_Arrive;
    EventData.Instigator = ArrivingPawn;
    EventData.Target = ArrivingPawn;
    UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(ArrivingPawn, EventData.EventTag, EventData);

    const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(ArrivingPawn);
    const bool bStarted = ASC && ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Reaction_Travel);
    ROP_LOG(LogROPPlayer, Log, TEXT("Travel arrival : motion %s (Pawn[%s])"), bStarted ? TEXT("started") : TEXT("NOT started, show directly"), *GetNameSafe(ArrivingPawn));

    /* 도착 Ability가 없거나 발동하지 못했으면 숨은 채로 남지 않게 바로 보여 준다 */
    if (!bStarted)
    {
        ArrivingPawn->SetActorHiddenInGame(false);
        ClientCancelTravelArrival();
    }
}

void AROPPlayerController::ClientCancelTravelArrival_Implementation()
{
    FinishTravelArrival();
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

    UROPSpringArmComponent* SpringArm = UROPGameplayFunctionLibrary::GetSpringArmComponent(ControlledPawn);

    FVector TargetLocation;
    if (nullptr == ControlledPawn || nullptr == TargetLockComponent || !TargetLockComponent->GetLockedTargetLocation(TargetLocation))
    {
        /* 잠금이 풀리면 스프링 암 회전 지연도 원래대로 */
        if (nullptr != SpringArm)
        {
            SpringArm->SetMinRotationLagSpeed(0.f);
        }

        return false;
    }

    const FVector ViewPivot = ControlledPawn->GetActorLocation() + FVector(0.f, 0.f, TargetLockViewHeight);
    FRotator DesiredRotation = UKismetMathLibrary::FindLookAtRotation(ViewPivot, TargetLocation);
    DesiredRotation.Pitch = FMath::Clamp(DesiredRotation.Pitch - TargetLockPitchOffset, TargetLockPitchMin, TargetLockPitchMax);
    DesiredRotation.Roll = 0.f;

    /* Yaw : 대상 방향과의 차이가 클수록 빨리 돈다 (원작 표). 차이가 작으면 거의 따라가지 않는다 */
    const FRotator CurrentRotation = GetControlRotation();
    const float YawDelta = FMath::FindDeltaAngleDegrees(CurrentRotation.Yaw, DesiredRotation.Yaw);
    const float YawInterpSpeed = TargetLockMaxYawInterpSpeed * EvaluateTargetLockYawSpeedRatio(FMath::Abs(YawDelta));

    /* 컨트롤 회전만 빨리 돌려도 스프링 암의 회전 지연이 다시 늦추므로 그쪽도 같은 속도까지 올린다 (원래 지연 속도보다 느리면 영향 없음) */
    if (nullptr != SpringArm)
    {
        SpringArm->SetMinRotationLagSpeed(YawInterpSpeed);
    }

    /* 보간 함수는 속도가 0이면 목표로 바로 건너뛰므로, 속도가 없으면 Yaw는 그대로 둔다 */
    const float NewYaw = YawInterpSpeed > UE_KINDA_SMALL_NUMBER
        ? CurrentRotation.Yaw + FMath::FInterpTo(0.f, YawDelta, DeltaTime, YawInterpSpeed)
        : CurrentRotation.Yaw;

    /* Pitch : 표와 무관하게 일정한 속도로 따라간다 */
    const float CurrentPitch = FRotator::NormalizeAxis(CurrentRotation.Pitch);
    const float NewPitch = FMath::FInterpTo(CurrentPitch, DesiredRotation.Pitch, DeltaTime, TargetLockRotationInterpSpeed);

    SetControlRotation(FRotator(NewPitch, NewYaw, 0.f));

    return true;
}

float AROPPlayerController::EvaluateTargetLockYawSpeedRatio(float YawDifference) const
{
    if (TargetLockYawSpeedSections.IsEmpty())
    {
        return 1.f;
    }

    /* 표의 첫 각도보다 작으면 첫 값, 마지막 각도보다 크면 마지막 값 */
    if (YawDifference <= TargetLockYawSpeedSections[0].Yaw)
    {
        return TargetLockYawSpeedSections[0].Speed;
    }

    for (int32 Index = 1; Index < TargetLockYawSpeedSections.Num(); ++Index)
    {
        const FROPTargetLockYawSpeedSection& Prev = TargetLockYawSpeedSections[Index - 1];
        const FROPTargetLockYawSpeedSection& Next = TargetLockYawSpeedSections[Index];
        if (YawDifference <= Next.Yaw)
        {
            return FMath::GetMappedRangeValueClamped(FVector2D(Prev.Yaw, Next.Yaw), FVector2D(Prev.Speed, Next.Speed), YawDifference);
        }
    }

    return TargetLockYawSpeedSections.Last().Speed;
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

#pragma region [Input]
UROPInputComponent* AROPPlayerController::GetInputComponent() const
{
    return CachedPlayerInputComponent.Get();
}

void AROPPlayerController::OnNativeActionInput_Started(const FInputActionValue& InputActionValue, FGameplayTag InInputTag)
{
    /* ESC : 메뉴 열기 (UI만 다루므로 이 머신에서 바로 처리한다. 메뉴가 뜬 뒤의 닫기 키는 메뉴 위젯이 받는다) */
    if (InInputTag == ROPGameplayTags::Input_Native_GameMenu)
    {
        if (AROPHUD* ROPHUD = GetHUD<AROPHUD>())
        {
            ROPHUD->OpenGameMenu();
        }
        return;
    }

    /* 퀵슬롯 전환 관련 인풋 태그를 보고 어떤 슬롯을 전환할지 선택 */
    FGameplayTag QuickSlotGroupTag;
    if (InInputTag == ROPGameplayTags::Input_Native_QuickSlot_Upper)
    {
        QuickSlotGroupTag = ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots;
    }
    else if (InInputTag == ROPGameplayTags::Input_Native_QuickSlot_Lower)
    {
        QuickSlotGroupTag = ROPGameplayTags::Item_EquipmentSlots_QuickSlots_LowerSlots;
    }
    
    /* 다른 묶음이면 그 묶음 선택, 선택된 묶음이면 묶음 안 다음 슬롯 (판단 / 예측 / 서버 요청은 인벤토리가 한다) */
    if (QuickSlotGroupTag.IsValid())
    {
        if (UROPInventoryManagerComponent* InventoryManagerComponent = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(PlayerState))
        {
            InventoryManagerComponent->RequestSwitchQuickSlotGroup(QuickSlotGroupTag);
        }
    }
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
    /* 측정 로그 (ROP.Debug.ComboNet) : 입력이 컨트롤러까지 왔는지, 받아 줄 ASC가 연결돼 있는지 */
    ROP_COMBO_NET_LOG(GetPawn(), TEXT("Input STARTED %s (ascBound=%d)"), *InInputTag.ToString(), OnAbilityInputEvent_Started.IsBound() ? 1 : 0);

    OnAbilityInputEvent_Started.Broadcast(InputActionValue, InInputTag);
}

void AROPPlayerController::OnAbilityInput_Triggered(const FInputActionValue& InputActionValue, FGameplayTag InInputTag)
{
    /* 측정 로그 : 락온은 Triggered로 발동한다 (누르고 있는 동안 매 프레임 오므로 락온만 찍는다) */
    if (InInputTag == ROPGameplayTags::Input_Ability_TargetLock)
    {
        ROP_COMBO_NET_LOG(GetPawn(), TEXT("Input TRIGGERED %s (ascBound=%d)"), *InInputTag.ToString(), OnAbilityInputEvent_Triggered.IsBound() ? 1 : 0);
    }

    OnAbilityInputEvent_Triggered.Broadcast(InputActionValue, InInputTag);
}

void AROPPlayerController::OnAbilityInput_Completed(const FInputActionValue& InputActionValue, FGameplayTag InInputTag)
{
    ROP_COMBO_NET_LOG(GetPawn(), TEXT("Input COMPLETED %s"), *InInputTag.ToString());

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

    /* 타겟잠금 중에는 카메라를 돌리지 않는다. 전환 입력은 잠금 어빌리티(ROPGA_TargetLock)의 전용 입력 설정이 받는다
       (그 매핑 컨텍스트가 같은 키를 소비하면 여기까지 오지 않는다. 소비하지 않는 키가 남아도 카메라와 다투지 않게 버린다) */
    if (const UROPTargetLockComponent* TargetLockComponent = GetTargetLockComponent())
    {
        if (TargetLockComponent->HasLockedTarget())
        {
            return;
        }
    }

    AddYawInput(LookAxisVector.X * MouseInputYawScale);
    AddPitchInput(LookAxisVector.Y * MouseInputPitchScale);
}
#pragma endregion
#pragma region [Test Commands]
void AROPPlayerController::ROPDamageSelf(float Amount)
{
#if !UE_BUILD_SHIPPING
    /* 콘솔에서 값을 빼고 입력하면 0으로 들어온다 */
    Amount = Amount > 0.f ? Amount : 30.f;

    if (ForwardTestCommandToServer(FString::Printf(TEXT("ROPDamageSelf %f"), Amount)))
    {
        return;
    }

    ApplyTestDamage(GetPawn(), Amount);
#endif
}

void AROPPlayerController::ROPToggleWeaponSheath()
{
#if !UE_BUILD_SHIPPING
    if (ForwardTestCommandToServer(TEXT("ROPToggleWeaponSheath")))
    {
        return;
    }

    if (UROPEquipmentActorComponent* EquipmentActorComponent = UROPGameplayFunctionLibrary::GetEquipmentActorComponent(GetPawn()))
    {
        EquipmentActorComponent->SetWeaponSheathed(!EquipmentActorComponent->IsWeaponSheathed());
    }
#endif
}

void AROPPlayerController::ROPDamageTarget(float Amount)
{
#if !UE_BUILD_SHIPPING
    Amount = Amount > 0.f ? Amount : 30.f;

    if (ForwardTestCommandToServer(FString::Printf(TEXT("ROPDamageTarget %f"), Amount)))
    {
        return;
    }

    AActor* Target = FindTestDamageTarget();
    if (!Target)
    {
        ClientMessage(TEXT("ROPDamageTarget : no target"));
        return;
    }

    ApplyTestDamage(Target, Amount);
#endif
}

void AROPPlayerController::ROPKillSelf()
{
#if !UE_BUILD_SHIPPING
    if (ForwardTestCommandToServer(TEXT("ROPKillSelf")))
    {
        return;
    }

    const AROPCharacterBase* MyCharacter = GetPawn<AROPCharacterBase>();
    if (MyCharacter)
    {
        /* 방어력 등 계산이 생겨도 확실히 0이 되도록 넉넉히 */
        ApplyTestDamage(GetPawn(), FMath::Max(MyCharacter->GetMaxHealth(), 1.f) * 10.f);
    }
#endif
}

void AROPPlayerController::ROPFellOutSelf()
{
#if !UE_BUILD_SHIPPING
    if (ForwardTestCommandToServer(TEXT("ROPFellOutSelf")))
    {
        return;
    }

    if (APawn* MyPawn = GetPawn())
    {
        MyPawn->FellOutOfWorld(*GetDefault<UDamageType>());
    }
#endif
}

void AROPPlayerController::ROPAddFable(float Amount)
{
#if !UE_BUILD_SHIPPING
    /* 콘솔에서 값을 빼고 입력하면 0으로 들어온다 -> 한 칸 */
    Amount = FMath::IsNearlyZero(Amount) ? UROPAttributeSetPlayer::FablePointsPerUnit : Amount;

    if (ForwardTestCommandToServer(FString::Printf(TEXT("ROPAddFable %f"), Amount)))
    {
        return;
    }

    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(PlayerState);
    const UROPAttributeSetPlayer* PlayerSet = ASC ? ASC->GetSet<UROPAttributeSetPlayer>() : nullptr;
    if (nullptr == PlayerSet)
    {
        ClientMessage(TEXT("ROPAddFable : no player attribute set"));
        return;
    }

    /* 시험용이라 GE 없이 기본값에 바로 더한다 (AttributeSet의 PreAttributeChange가 0 ~ MaxFable로 자른다) */
    ASC->ApplyModToAttribute(UROPAttributeSetPlayer::GetFableAttribute(), EGameplayModOp::AddBase, Amount);

    ClientMessage(FString::Printf(TEXT("ROPAddFable : %+.0f -> Fable %.0f / %.0f (%d / %d units)"),
        Amount, PlayerSet->GetFable(), PlayerSet->GetMaxFable(), PlayerSet->GetFableUnits(), PlayerSet->GetMaxFableUnits()));
#endif
}

void AROPPlayerController::ROPAddDurability(float Percent)
{
#if !UE_BUILD_SHIPPING
    /* 콘솔에서 값을 빼고 입력하면 0으로 들어온다 -> 가득 */
    Percent = FMath::IsNearlyZero(Percent) ? 100.f : Percent;

    if (ForwardTestCommandToServer(FString::Printf(TEXT("ROPAddDurability %f"), Percent)))
    {
        return;
    }

    UROPInventoryManagerComponent* Inventory = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(PlayerState);
    FROPDurabilityInfo Durability;
    if (nullptr == Inventory || !Inventory->GetActiveWeaponDurability(Durability))
    {
        ClientMessage(TEXT("ROPAddDurability : the active weapon has no durability"));
        return;
    }

    const float Amount = Durability.Max * Percent * 0.01f;
    Inventory->ConsumeActiveWeaponDurability(-Amount, TEXT("Test"));
    Inventory->RepairActiveWeaponDurability(Amount, TEXT("Test"));
    Inventory->GetActiveWeaponDurability(Durability);

    ClientMessage(FString::Printf(TEXT("ROPAddDurability : %+.1f%% -> %.0f / %.0f (%s)"),
        Percent, Durability.Current, Durability.Max, *UEnum::GetDisplayValueAsText(Durability.Stage).ToString()));
#endif
}

void AROPPlayerController::ROPEquipItem(const FString& ItemAssetName)
{
#if !UE_BUILD_SHIPPING
    if (ForwardTestCommandToServer(FString::Printf(TEXT("ROPEquipItem %s"), *ItemAssetName)))
    {
        return;
    }

    const FPrimaryAssetId ItemId = UROPItemData::MakeItemId(FName(*ItemAssetName));
    UROPInventoryManagerComponent* Inventory = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(PlayerState);
    UROPItemSubsystem* ItemSubsystem = GetGameInstance() ? GetGameInstance()->GetSubsystem<UROPItemSubsystem>() : nullptr;
    const UROPItemData* ItemData = ItemSubsystem ? ItemSubsystem->LoadItemDataSync(ItemId) : nullptr;
    const FROPItemProperty_Equippable* Equippable = ItemData ? ItemData->GetItemProperty<FROPItemProperty_Equippable>() : nullptr;
    if (nullptr == Inventory || nullptr == Equippable || Equippable->AllowedEquipmentSlots.IsEmpty())
    {
        ClientMessage(FString::Printf(TEXT("ROPEquipItem : %s is not an equippable item"), *ItemAssetName));
        return;
    }

    if (nullptr == Inventory->FindEntryByItemId(ItemId))
    {
        Inventory->AddItem(ItemId);
    }

    /* AddItem이 목록을 바꾸므로 항목은 그 뒤에 찾는다 */
    const FROPInventoryEntry* Entry = Inventory->FindEntryByItemId(ItemId);
    const FGameplayTag SlotTag = Equippable->AllowedEquipmentSlots.First();
    const bool bEquipped = Entry && Inventory->EquipItem(Entry->EntryId, SlotTag);
    ClientMessage(FString::Printf(TEXT("ROPEquipItem : %s -> %s (%s)"), *ItemAssetName, *SlotTag.ToString(), bEquipped ? TEXT("equipped") : TEXT("failed")));
#endif
}

void AROPPlayerController::ROPAddItem(const FString& ItemAssetName)
{
#if !UE_BUILD_SHIPPING
    /* 빈 이름은 모든 아이템과 맞으므로 막는다 */
    if (ItemAssetName.IsEmpty())
    {
        ClientMessage(TEXT("ROPAddItem : item name is empty"));
        return;
    }

    if (ForwardTestCommandToServer(FString::Printf(TEXT("ROPAddItem %s"), *ItemAssetName)))
    {
        return;
    }

    UROPInventoryManagerComponent* Inventory = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(PlayerState);
    const UAssetManager* AssetManager = UAssetManager::GetIfInitialized();
    if (nullptr == Inventory || nullptr == AssetManager)
    {
        ClientMessage(TEXT("ROPAddItem : no inventory"));
        return;
    }

    /* 정확한 이름이 있으면 하나만, 없으면 그 글자로 시작하는 아이템 전부 */
    TArray<FPrimaryAssetId> ItemIds;
    const FPrimaryAssetId ExactId = UROPItemData::MakeItemId(FName(*ItemAssetName));
    if (AssetManager->GetPrimaryAssetPath(ExactId).IsValid())
    {
        ItemIds.Add(ExactId);
    }
    else
    {
        const FString Prefix = ItemAssetName.StartsWith(TEXT("DA_")) ? ItemAssetName : TEXT("DA_") + ItemAssetName;
        AssetManager->GetPrimaryAssetIdList(UROPItemData::GetItemAssetType(), ItemIds);
        ItemIds.RemoveAll([&Prefix](const FPrimaryAssetId& ItemId)
            {
                return !ItemId.PrimaryAssetName.ToString().StartsWith(Prefix);
            });
    }

    /* 이미 가진 단일 보유 아이템(의상 등)은 AddItem이 0을 돌려준다 */
    int32 AddedCount = 0;
    for (const FPrimaryAssetId& ItemId : ItemIds)
    {
        AddedCount += Inventory->AddItem(ItemId);
    }

    ClientMessage(FString::Printf(TEXT("ROPAddItem : %s -> %d found, %d added"), *ItemAssetName, ItemIds.Num(), AddedCount));
#endif
}

void AROPPlayerController::ROPAddErgo(int32 Amount)
{
#if !UE_BUILD_SHIPPING
    if (ForwardTestCommandToServer(FString::Printf(TEXT("ROPAddErgo %d"), Amount)))
    {
        return;
    }

    const AROPPlayerState* ROPPlayerState = GetPlayerState<AROPPlayerState>();
    UROPCurrencyManagerComponent* Currency = ROPPlayerState ? ROPPlayerState->GetCurrencyManagerComponent() : nullptr;
    if (nullptr == Currency)
    {
        ClientMessage(TEXT("ROPAddErgo : no currency component"));
        return;
    }

    if (Amount >= 0)
    {
        Currency->AddCurrency(ROPGameplayTags::Currency_Ergo, Amount);
    }
    else
    {
        /* 가진 것보다 많이 빼면 0까지만 */
        const int64 SpendAmount = FMath::Min<int64>(-static_cast<int64>(Amount), Currency->GetCurrency(ROPGameplayTags::Currency_Ergo));
        Currency->TrySpendCurrency(ROPGameplayTags::Currency_Ergo, static_cast<int32>(SpendAmount));
    }

    ClientMessage(FString::Printf(TEXT("ROPAddErgo : %+d -> %d"), Amount, Currency->GetCurrency(ROPGameplayTags::Currency_Ergo)));
#endif
}

void AROPPlayerController::ROPGrowthUpgrade(const FString& StatName, int32 Count, int32 Repeat)
{
#if !UE_BUILD_SHIPPING
    /* 서버로 넘기지 않고 이 클라이언트에서 RPC를 부른다 (실제 강화 화면과 같은 경로) */
    const AROPPlayerState* ROPPlayerState = GetPlayerState<AROPPlayerState>();
    UROPGrowthManagerComponent* Growth = ROPPlayerState ? ROPPlayerState->GetGrowthManagerComponent() : nullptr;
    if (nullptr == Growth)
    {
        ClientMessage(TEXT("ROPGrowthUpgrade : no growth component"));
        return;
    }

    /* 콘솔에서 값을 빼고 입력하면 0으로 들어온다 -> 1 */
    Count = Count == 0 ? 1 : Count;
    Repeat = FMath::Clamp(Repeat, 1, 10);

    TArray<FROPGrowthStatEntry> Increases;
    if (StatName.Equals(TEXT("All"), ESearchCase::IgnoreCase))
    {
        for (const FROPGrowthStatEntry& Stat : Growth->GetStats())
        {
            FROPGrowthStatEntry& Increase = Increases.AddDefaulted_GetRef();
            Increase.StatTag = Stat.StatTag;
            Increase.Value = Count;
        }
    }
    else
    {
        /* 없는 이름이면 빈 태그가 가고 서버가 거절한다 (태그 검증 시험용) */
        FROPGrowthStatEntry& Increase = Increases.AddDefaulted_GetRef();
        Increase.StatTag = FGameplayTag::RequestGameplayTag(FName(*FString::Printf(TEXT("Growth.Stat.%s"), *StatName)), false);
        Increase.Value = Count;
    }

    const int32 ExpectedLevel = Growth->GetLevel();
    for (int32 Index = 0; Index < Repeat; ++Index)
    {
        Growth->ServerRequestUpgrade(Increases, ExpectedLevel);
    }

    ClientMessage(FString::Printf(TEXT("ROPGrowthUpgrade : sent %s %+d x%d (level %d)"), *StatName, Count, Repeat, ExpectedLevel));
#endif
}

void AROPPlayerController::ROPGrowthInfo()
{
#if !UE_BUILD_SHIPPING
    const AROPPlayerState* ROPPlayerState = GetPlayerState<AROPPlayerState>();
    const UROPGrowthManagerComponent* Growth = ROPPlayerState ? ROPPlayerState->GetGrowthManagerComponent() : nullptr;
    const UROPCurrencyManagerComponent* Currency = ROPPlayerState ? ROPPlayerState->GetCurrencyManagerComponent() : nullptr;
    const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(PlayerState);
    if (nullptr == Growth || nullptr == Currency || nullptr == ASC)
    {
        ClientMessage(TEXT("ROPGrowthInfo : no growth, currency or ability system component"));
        return;
    }

    FString StatText;
    for (const FROPGrowthStatEntry& Stat : Growth->GetStats())
    {
        StatText += FString::Printf(TEXT(" %s=%d"), *Stat.StatTag.GetTagLeafName().ToString(), Stat.Value);
    }

    ClientMessage(FString::Printf(TEXT("Growth : level %d, next cost %lld, ergo %d |%s"),
        Growth->GetLevel(), Growth->GetUpgradeCost(Growth->GetLevel(), 1), Currency->GetCurrency(ROPGameplayTags::Currency_Ergo), *StatText));
    ClientMessage(FString::Printf(TEXT("Growth : HP %.1f / %.1f, Stamina %.1f / %.1f, Legion %.1f / %.1f, Defense %.1f"),
        ASC->GetNumericAttribute(UROPAttributeSetCommon::GetHealthAttribute()),
        ASC->GetNumericAttribute(UROPAttributeSetCommon::GetMaxHealthAttribute()),
        ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetStaminaAttribute()),
        ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetMaxStaminaAttribute()),
        ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetLegionGaugeAttribute()),
        ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetMaxLegionGaugeAttribute()),
        ASC->GetNumericAttribute(UROPAttributeSetCommon::GetDefenseAttribute())));
#endif
}

void AROPPlayerController::ROPAddLegionGauge(float Amount)
{
#if !UE_BUILD_SHIPPING
    if (ForwardTestCommandToServer(FString::Printf(TEXT("ROPAddLegionGauge %f"), Amount)))
    {
        return;
    }

    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(PlayerState);
    const UROPAttributeSetPlayer* PlayerSet = ASC ? ASC->GetSet<UROPAttributeSetPlayer>() : nullptr;
    if (nullptr == PlayerSet)
    {
        ClientMessage(TEXT("ROPAddLegionGauge : no player attribute set"));
        return;
    }

    /* 콘솔에서 값을 빼고 입력하면 0으로 들어온다 -> 가득 채우기 */
    Amount = FMath::IsNearlyZero(Amount) ? PlayerSet->GetMaxLegionGauge() : Amount;

    /* 시험용이라 GE 없이 기본값을 바로 바꾼다. PreAttributeChange는 현재값만 자르므로 기본값이 최대를 넘지 않게 여기서 자른다 */
    const float NewGauge = FMath::Clamp(PlayerSet->GetLegionGauge() + Amount, 0.f, PlayerSet->GetMaxLegionGauge());
    ASC->SetNumericAttributeBase(UROPAttributeSetPlayer::GetLegionGaugeAttribute(), NewGauge);

    ClientMessage(FString::Printf(TEXT("ROPAddLegionGauge : %+.0f -> %.0f / %.0f"),
        Amount, PlayerSet->GetLegionGauge(), PlayerSet->GetMaxLegionGauge()));
#endif
}

void AROPPlayerController::ROPTestFx(const FString& SystemName, float Interval)
{
#if !UE_BUILD_SHIPPING
    GetWorldTimerManager().ClearTimer(TestFxTimerHandle);
    TestFxSystem = nullptr;

    if (SystemName.IsEmpty())
    {
        ClientMessage(TEXT("ROPTestFx : stopped"));
        return;
    }

    /* 경로를 넣었으면 그대로, 이름만 넣었으면 폴더 목록에서 찾는다 */
    TArray<FString> Candidates;
    if (SystemName.StartsWith(TEXT("/")))
    {
        Candidates.Add(SystemName);
    }
    else
    {
        for (const FString& Folder : TestFxSearchFolders)
        {
            Candidates.Add(Folder / SystemName);
        }
    }

    for (const FString& Candidate : Candidates)
    {
        const FString ObjectPath = Candidate.Contains(TEXT(".")) ? Candidate : FString::Printf(TEXT("%s.%s"), *Candidate, *FPaths::GetBaseFilename(Candidate));
        TestFxSystem = Cast<UNiagaraSystem>(StaticLoadObject(UNiagaraSystem::StaticClass(), nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet));
        if (TestFxSystem)
        {
            break;
        }
    }

    if (nullptr == TestFxSystem)
    {
        ClientMessage(FString::Printf(TEXT("ROPTestFx : not found : %s"), *SystemName));
        return;
    }

    /* 콘솔에서 간격을 빼고 입력하면 0으로 들어온다 -> 1.5초 */
    const float SafeInterval = Interval > 0.f ? FMath::Max(Interval, 0.2f) : 1.5f;
    GetWorldTimerManager().SetTimer(TestFxTimerHandle, this, &AROPPlayerController::SpawnTestFx, SafeInterval, true, 0.f);
    ClientMessage(FString::Printf(TEXT("ROPTestFx : %s every %.2f s (no name = stop)"), *TestFxSystem->GetName(), SafeInterval));
#endif
}

void AROPPlayerController::ROPOpenWindow(const FString& WindowName)
{
#if !UE_BUILD_SHIPPING
    if (AROPHUD* ROPHUD = GetHUD<AROPHUD>())
    {
        ROPHUD->OpenWindow(FName(*WindowName));
    }
#endif
}

void AROPPlayerController::SpawnTestFx()
{
#if !UE_BUILD_SHIPPING
    const APawn* MyPawn = GetPawn();
    if (!MyPawn || !TestFxSystem)
    {
        return;
    }

    /* 캐릭터 앞, 캡슐 중심 높이. FX의 +X가 캐릭터 쪽을 향한다 */
    FVector Forward = MyPawn->GetActorForwardVector();
    Forward.Z = 0.f;
    Forward = Forward.GetSafeNormal();
    const FVector Location = MyPawn->GetActorLocation() + Forward * TestFxDistance;
    const FRotator Rotation = (-Forward).Rotation();

    UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, TestFxSystem, Location, Rotation);
#endif
}

void AROPPlayerController::ROPReviveSelf()
{
#if !UE_BUILD_SHIPPING
    if (ForwardTestCommandToServer(TEXT("ROPReviveSelf")))
    {
        return;
    }

    APawn* MyPawn = GetPawn();
    if (!MyPawn)
    {
        return;
    }

    FGameplayEventData EventData;
    EventData.EventTag = ROPGameplayTags::Event_Character_Revive;
    EventData.Instigator = MyPawn;
    EventData.Target = MyPawn;

    UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(MyPawn, ROPGameplayTags::Event_Character_Revive, EventData);
#endif
}

bool AROPPlayerController::ForwardTestCommandToServer(const FString& Command)
{
    if (HasAuthority())
    {
        return false;
    }

    ServerExec(Command);
    return true;
}

void AROPPlayerController::ApplyTestDamage(AActor* Target, float Amount)
{
    if (!TestDamageEffectClass)
    {
        ClientMessage(TEXT("ROP test damage : TestDamageEffectClass is not set (BP_PlayerController)"));
        return;
    }

    UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
    if (!TargetASC || Amount <= 0.f)
    {
        ClientMessage(FString::Printf(TEXT("ROP test damage : invalid target or amount (%s, %.1f)"), *GetNameSafe(Target), Amount));
        return;
    }

    /* 가해자 ASC = 내 PlayerState의 ASC (없으면 대상 자신) */
    UAbilitySystemComponent* SourceASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(PlayerState);
    if (!SourceASC)
    {
        SourceASC = TargetASC;
    }

    FGameplayEffectContextHandle Context = SourceASC->MakeEffectContext();
    Context.AddInstigator(PlayerState, GetPawn());

    const FGameplayEffectSpecHandle SpecHandle = SourceASC->MakeOutgoingSpec(TestDamageEffectClass, 1.f, Context);
    if (!SpecHandle.IsValid())
    {
        return;
    }

    SpecHandle.Data->SetSetByCallerMagnitude(ROPGameplayTags::Data_Damage, Amount);
    SourceASC->ApplyGameplayEffectSpecToTarget(*SpecHandle.Data.Get(), TargetASC);

    const AROPCharacterBase* TargetCharacter = Cast<AROPCharacterBase>(Target);
    ClientMessage(FString::Printf(TEXT("ROP test damage : %s -%.1f -> HP %.1f / %.1f"),
        *GetNameSafe(Target), Amount,
        TargetCharacter ? TargetCharacter->GetHealth() : -1.f,
        TargetCharacter ? TargetCharacter->GetMaxHealth() : -1.f));
}

AActor* AROPPlayerController::FindTestDamageTarget() const
{
    /* 1. 타겟잠금 대상 */
    if (const UROPTargetLockComponent* TargetLockComponent = GetTargetLockComponent())
    {
        if (AActor* LockedTarget = TargetLockComponent->GetLockedTarget())
        {
            return LockedTarget;
        }
    }

    /* 2. 가장 가까운 살아 있는 몬스터 */
    const APawn* MyPawn = GetPawn();
    if (!MyPawn)
    {
        return nullptr;
    }

    AActor* Nearest = nullptr;
    double NearestDistSq = FMath::Square(static_cast<double>(TestDamageTargetRange));

    for (TActorIterator<AROPMonsterBase> It(GetWorld()); It; ++It)
    {
        AROPMonsterBase* Monster = *It;
        if (!IsValid(Monster) || Monster->GetHealth() <= 0.f)
        {
            continue;
        }

        const double DistSq = FVector::DistSquared(MyPawn->GetActorLocation(), Monster->GetActorLocation());
        if (DistSq < NearestDistSq)
        {
            Nearest = Monster;
            NearestDistSq = DistSq;
        }
    }

    return Nearest;
}
#pragma endregion
