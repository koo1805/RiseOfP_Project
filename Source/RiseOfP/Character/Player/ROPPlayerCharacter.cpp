// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPPlayerCharacter.h"
#include <Character/Components/ROPMaterialVaryingComponent.h>
#include <TimerManager.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Components/CapsuleComponent.h>
#include <Character/Components/ROPSpringArmComponent.h>
#include <Camera/CameraComponent.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <Character/Components/ROPTargetLockComponent.h>
#include <Character/Components/ROPInteractorComponent.h>
#include <Character/Components/ROPInteractableComponent.h>
#include <GameFramework/PlayerState.h>
#include <GameFramework/GameModeBase.h>
#include <AbilitySystemComponent.h>
#include <GlobalDefines/ROPGlobalEnums.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Components/ROPHurtboxComponent.h>
#include <Character/Components/ROPPendingHitComponent.h>
#include <Character/Components/ROPHeadTagComponent.h>
#include <Character/Components/ROPCostumeComponent.h>


static TAutoConsoleVariable<int32> CVarROPInteractionDebug(
    TEXT("ROP.Debug.Interaction"),
    0,
    TEXT("1 = 상호작용 대상이 바뀔 때 로그 (조작 중인 머신)"),
    ECVF_Default);


AROPPlayerCharacter::AROPPlayerCharacter(const FObjectInitializer& ObjectInitializer)
    :AROPCharacterBase(ObjectInitializer)
{
    /* 스프링 암 컴포넌트 생성 및 설정 */
    CameraBoom = CreateDefaultSubobject<UROPSpringArmComponent>(TEXT("CameraBoom"));
    check(nullptr != CameraBoom);
    CameraBoom->SetupAttachment(RootComponent);
    CameraBoom->TargetArmLength = 500.0f;
    CameraBoom->bUsePawnControlRotation = true;// 컨트롤러의 회전을 따라가도록 설정
    CameraBoom->SetUsingAbsoluteRotation(true); // 캐릭터 회전을 물려받지 않음 (회피로 갑자기 돌 때 카메라가 한 프레임 같이 도는 것 방지)
    CameraBoom->bEnableCameraLag = true; // 카메라 지연 활성화
    CameraBoom->bEnableCameraRotationLag = true; // 카메라 회전 지연 활성화
    CameraBoom->CameraLagSpeed = 3.f;
    CameraBoom->CameraLagMaxDistance = 100.f;
    CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 75.f));

    /* 카메라 컴포넌트 생성 및 설정 */
    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    check(nullptr != FollowCamera);
    FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
    FollowCamera->FieldOfView = 60.f;
    FollowCamera->bUsePawnControlRotation = false; // 카메라는 캐릭터 회전에 따라 회전하지 않음

    /* 타겟잠금 컴포넌트 (대상 찾기·전환·서버 전달) */
    TargetLockComponent = CreateDefaultSubobject<UROPTargetLockComponent>(TEXT("TargetLockComponent"));
    check(nullptr != TargetLockComponent);

    /* 상호작용자 캡슐 (조작 중인 머신에서만 감지를 켠다) */
    InteractorComponent = CreateDefaultSubobject<UROPInteractorComponent>(TEXT("InteractorComponent"));
    check(nullptr != InteractorComponent);
    InteractorComponent->SetupAttachment(RootComponent);

    /* 상호작용 대상 트리거 (기절해 있을 때만 켠다, UpdateInteractionState) */
    InteractableComponent = CreateDefaultSubobject<UROPInteractableComponent>(TEXT("InteractableComponent"));
    check(nullptr != InteractableComponent);
    InteractableComponent->SetupAttachment(RootComponent);
    InteractableComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    /* Hurtbox (맞는 판정) -> 서버 판정 대상이라 서버에서 본을 매 프레임 갱신한다 */
    HurtboxComponent = CreateDefaultSubobject<UROPHurtboxComponent>(TEXT("HurtboxComponent"));
    check(nullptr != HurtboxComponent);

    /* 방어 유예(피해 보류) -> 몬스터 공격의 데미지를 피격자 화면 기준으로 확정 (서버) */
    PendingHitComponent = CreateDefaultSubobject<UROPPendingHitComponent>(TEXT("PendingHitComponent"));
    check(nullptr != PendingHitComponent);

    /* 머리 위 이름표 (원작에는 없음, 원작 조력자 E_ALWAYS처럼 항상 표시). 내 캐릭터에는 안 띄우고 40 m 밖이면 숨긴다 */
    NameplateComponent = CreateDefaultSubobject<UROPHeadTagComponent>(TEXT("Nameplate"));
    check(nullptr != NameplateComponent);
    NameplateComponent->SetupAttachment(GetCapsuleComponent());
    NameplateComponent->SetDisplayRules(true, true, 4000.f);
    
    /* 의상 (장비 컴포넌트가 복제한 의상을 각 머신에서 메시에 적용) */
    CostumeComponent = CreateDefaultSubobject<UROPCostumeComponent>(TEXT("CostumeComponent"));
    check(nullptr != CostumeComponent);

    bServerBoneRefresh = true;

    /* 충돌체 초기 설정 */
    UCapsuleComponent* CapsuleComp = GetCapsuleComponent();
    check(nullptr != CapsuleComp);
    CapsuleComp->InitCapsuleSize(56.f, 97.0f);

    /* 이동 컴포넌트 초기 설정 */
    UROPCharacterMovementComponent* CharacterMovementComponent = GetCharacterMovement<UROPCharacterMovementComponent>();
    check(nullptr != CharacterMovementComponent);

    /* 이동 방향에 대한 회전 설정 */
    CharacterMovementComponent->bOrientRotationToMovement = true;
    CharacterMovementComponent->RotationRate = FRotator(0.0f, 580.0f, 0.0f);

    /* 이동컴포넌트 속성 값 */
    CharacterMovementComponent->GravityScale = 1.6f;
    CharacterMovementComponent->MaxStepHeight = 40.f;
    CharacterMovementComponent->JumpZVelocity = 50.f;
    CharacterMovementComponent->MaxWalkSpeed = 400.f;
    CharacterMovementComponent->SetWalkableFloorAngle(40.f);
    //CharacterMovementComponent->SetWalkableFloorZ(0.76604444f);
    CharacterMovementComponent->BrakingFrictionFactor = 1.f;
    CharacterMovementComponent->AirControl = 1.f;
    CharacterMovementComponent->AirControlBoostMultiplier = 0.f;
    CharacterMovementComponent->AirControlBoostVelocityThreshold = 0.f;
    CharacterMovementComponent->FallingLateralFriction = 0.5f;
    CharacterMovementComponent->PerchRadiusThreshold = 36.f;
    CharacterMovementComponent->PerchAdditionalHeight = 20.f;
    CharacterMovementComponent->LedgeCheckThreshold = 50.f;

    /*CharacterMovementComponent->MinAnalogWalkSpeed = 20.f;
    CharacterMovementComponent->BrakingDecelerationWalking = 2000.f;
    CharacterMovementComponent->BrakingDecelerationFalling = 1500.0f;*/

    // 컨트롤러 회전 사용 여부 설정
    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = false;
    bUseControllerRotationRoll = false;

    SetGenericTeamId(static_cast<uint8>(TeamId::Player));
}

UAbilitySystemComponent* AROPPlayerCharacter::GetAbilitySystemComponent() const
{
    return CachedAbilitySystemComponent.Get();
}

#pragma region[Parent Functions Override]
void AROPPlayerCharacter::PostInitializeComponents()
{
    Super::PostInitializeComponents();

    //에디터가 아닌 실제 인게임에서만 호출되는 로직 실행
    if (GetWorld() && GetWorld()->IsGameWorld())
    {
        if (InteractorComponent)
        {
            InteractorComponent->OnInteractionTargetChanged.AddDynamic(this, &ThisClass::HandleInteractionTargetChanged);
        }
    }
}

void AROPPlayerCharacter::SetActorHiddenInGame(bool bNewHidden)
{
    Super::SetActorHiddenInGame(bNewHidden);

    USkeletalMeshComponent* BodyMesh = GetMesh();
    const UWorld* World = GetWorld();
    if (!BodyMesh || !World || !World->IsGameWorld())
    {
        return;
    }

    /* 다시 보일 때 : 떠나는 연출이 남긴 값(다 흩어진 몸)을 되돌린다. 맵 이동에 실패해 제자리로 돌아올 때 투명한 채로 남지 않게 */
    if (!bNewHidden)
    {
        if (UROPMaterialVaryingComponent* MaterialVarying = GetMaterialVaryingComponent())
        {
            MaterialVarying->ClearRemainingValues();
        }
    }

    /* 서버는 ApplyServerBoneRefresh가 항상 갱신하게 해 둔다 → 바꾸지도, 되돌리지도 않는다 */
    if (bServerBoneRefresh && GetNetMode() != NM_Client)
    {
        return;
    }

    if (bNewHidden)
    {
        World->GetTimerManager().ClearTimer(RestoreBodyAnimTickTimerHandle);

        if (BodyMesh->VisibilityBasedAnimTickOption != EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones)
        {
            SavedBodyAnimTickOption = BodyMesh->VisibilityBasedAnimTickOption;
            BodyMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        }
    }
    else if (SavedBodyAnimTickOption.IsSet())
    {
        /* 다시 그려지기 시작한 뒤에 되돌린다 */
        const float RestoreDelay = 0.5f;
        World->GetTimerManager().SetTimer(RestoreBodyAnimTickTimerHandle, this, &ThisClass::RestoreBodyAnimTickOption, RestoreDelay, false);
    }
}

void AROPPlayerCharacter::RestoreBodyAnimTickOption()
{
    if (SavedBodyAnimTickOption.IsSet() && GetMesh())
    {
        GetMesh()->VisibilityBasedAnimTickOption = SavedBodyAnimTickOption.GetValue();
    }
    SavedBodyAnimTickOption.Reset();
}

void AROPPlayerCharacter::FellOutOfWorld(const UDamageType& DmgType)
{
    /* 엔진 기본 동작(액터 파괴)을 하지 않는다. 클라이언트는 서버의 위치 보정을 기다린다 */
    if (!HasAuthority())
    {
        return;
    }

    UROPCharacterMovementComponent* ROPMovementComponent = GetCharacterMovement<UROPCharacterMovementComponent>();

    /* 되돌릴 자리 : 마지막 안전 지점 -> 없으면 플레이어 시작 지점 */
    FVector SafeLocation = FVector::ZeroVector;
    FRotator SafeRotation = FRotator::ZeroRotator;
    bool bHasSafeTransform = ROPMovementComponent && ROPMovementComponent->GetLastSafeGroundTransform(SafeLocation, SafeRotation);

    if (!bHasSafeTransform)
    {
        const UWorld* World = GetWorld();
        AGameModeBase* GameMode = World ? World->GetAuthGameMode() : nullptr;
        if (const AActor* PlayerStart = GameMode ? GameMode->FindPlayerStart(GetController()) : nullptr)
        {
            SafeLocation = PlayerStart->GetActorLocation();
            SafeRotation = PlayerStart->GetActorRotation();
            bHasSafeTransform = true;
        }
    }

    if (!bHasSafeTransform)
    {
        ROP_LOG(LogROPCharacter, Warning, TEXT("FellOutOfWorld : no safe ground record and no player start (%s)"), *GetName());
        return;
    }

    ROP_LOG(LogROPCharacter, Log, TEXT("FellOutOfWorld : %s (%s) -> safe ground (%s)"), *GetName(), *GetActorLocation().ToCompactString(), *SafeLocation.ToCompactString());

    if (ROPMovementComponent)
    {
        ROPMovementComponent->StopMovementImmediately();
    }

    /* 서버가 옮기면 조작 중인 클라이언트는 다음 이동에서 위치 보정을 받아 따라온다 */
    TeleportTo(SafeLocation, FRotator(0.0, SafeRotation.Yaw, 0.0), false, false);

    /* 낙사 피해 (낙하 피해 Ability가 받는다. 이미 쓰러져 있으면 그 Ability가 발동하지 않아 자리만 옮겨진다) */
    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
    {
        FGameplayEventData Payload;
        Payload.EventTag = ROPGameplayTags::Event_Character_Movement_FellOut;
        Payload.Instigator = this;
        Payload.Target = this;

        ASC->HandleGameplayEvent(ROPGameplayTags::Event_Character_Movement_FellOut, &Payload);
    }
}

void AROPPlayerCharacter::OnPlayerStateChanged(APlayerState* NewPlayerState, APlayerState* OldPlayerState)
{
    if (NewPlayerState)
    {
        /* 특정 PlayerState가 설정되었을 때(Possess 등) */
        OnSetPlayerState();
    }
    else
    {
        /* PlayerState가 리셋되었을 때(Unpossess 등) */
        OnResetPlayerState();
    }
}

void AROPPlayerCharacter::OnSetPlayerState_Implementation()
{
    IAbilitySystemInterface* OwnerAbilitySystemInterface = Cast<IAbilitySystemInterface>(GetPlayerState());
    UAbilitySystemComponent* OwnerASC = OwnerAbilitySystemInterface ? OwnerAbilitySystemInterface->GetAbilitySystemComponent() : nullptr;
    checkf(OwnerASC, TEXT("[%s], Invalid OwnerASC"), LOG_CALLINFO);

    CachedAbilitySystemComponent = OwnerASC;

    /* 이동 컴포넌트가 ASC의 이동 관련 태그 변화를 받도록 연결 */
    if (UROPCharacterMovementComponent* ROPMovementComponent = GetCharacterMovement<UROPCharacterMovementComponent>())
    {
        ROPMovementComponent->BindAbilitySystem(OwnerASC);
    }

    /* 기절·사망 태그로 상호작용 상태(대상 트리거, 내 상호작용 대상) 갱신 */
    BindInteractionStateTags(OwnerASC);
}

void AROPPlayerCharacter::OnResetPlayerState_Implementation()
{
    if (UROPCharacterMovementComponent* ROPMovementComponent = GetCharacterMovement<UROPCharacterMovementComponent>())
    {
        ROPMovementComponent->UnbindAbilitySystem();
    }

    UnbindInteractionStateTags();

    CachedAbilitySystemComponent.Reset();

    UpdateInteractionState();
}
#pragma endregion

#pragma region[Interaction]
FGameplayTag AROPPlayerCharacter::GetInteractionEventTag(const AActor* Interactor) const
{
    const UAbilitySystemComponent* ASC = CachedAbilitySystemComponent.Get();
    if (!ASC || !IsValid(Interactor) || Interactor == this)
    {
        return FGameplayTag();
    }

    /* 다른 동료가 이미 일으키는 중이면 대상이 아니다 */
    const bool bDowned = ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed)
        && ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed_Settled)
        && !ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed_BeingRevived)
        && !ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Dead);
    if (!bDowned || UROPGameplayFunctionLibrary::IsDownedOrDead(Interactor))
    {
        return FGameplayTag();
    }

    return ROPGameplayTags::Event_Interact_Revive;
}

void AROPPlayerCharacter::BindInteractionStateTags(UAbilitySystemComponent* ASC)
{
    UnbindInteractionStateTags();

    if (!ASC)
    {
        return;
    }

    DownedTagChangedHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::HandleInteractionStateTagChanged);
    DeadTagChangedHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::HandleInteractionStateTagChanged);
    /* 기절 몽타주가 끝나야(서버가 복제하는 State.Downed.Settled) 동료가 일으킬 수 있다 */
    DownedSettledTagChangedHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed_Settled, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::HandleInteractionStateTagChanged);
    /* 동료가 일으키는 동안은 다른 동료의 대상에서 빠진다 (서버가 복제하는 State.Downed.BeingRevived) */
    BeingRevivedTagChangedHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed_BeingRevived, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::HandleInteractionStateTagChanged);

    /* 연결 시점의 상태 반영 */
    UpdateInteractionState();
}

void AROPPlayerCharacter::UnbindInteractionStateTags()
{
    if (UAbilitySystemComponent* ASC = CachedAbilitySystemComponent.Get())
    {
        if (DownedTagChangedHandle.IsValid())
        {
            ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed, EGameplayTagEventType::NewOrRemoved).Remove(DownedTagChangedHandle);
        }
        if (DeadTagChangedHandle.IsValid())
        {
            ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved).Remove(DeadTagChangedHandle);
        }
        if (DownedSettledTagChangedHandle.IsValid())
        {
            ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed_Settled, EGameplayTagEventType::NewOrRemoved).Remove(DownedSettledTagChangedHandle);
        }
        if (BeingRevivedTagChangedHandle.IsValid())
        {
            ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed_BeingRevived, EGameplayTagEventType::NewOrRemoved).Remove(BeingRevivedTagChangedHandle);
        }
    }

    DownedTagChangedHandle.Reset();
    DeadTagChangedHandle.Reset();
    DownedSettledTagChangedHandle.Reset();
    BeingRevivedTagChangedHandle.Reset();
}

void AROPPlayerCharacter::HandleInteractionStateTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    UpdateInteractionState();
}

void AROPPlayerCharacter::UpdateInteractionState()
{
    const UAbilitySystemComponent* ASC = CachedAbilitySystemComponent.Get();
    /* 기절 몽타주가 끝나 자리 잡은 뒤에만 일으킬 수 있다 */
    const bool bCanBeRevived = ASC
        && ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed)
        && ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed_Settled)
        && !ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed_BeingRevived)
        && !ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Dead);

    /* 대상 트리거 : 기절 몽타주가 끝나 자리 잡은 뒤에만 켠다 (켜고 끌 때 겹침 시작·끝이 다른 플레이어 캡슐에 전달된다) */
    const bool bTriggerEnabled = InteractableComponent->GetCollisionEnabled() != ECollisionEnabled::NoCollision;
    if (bTriggerEnabled != bCanBeRevived)
    {
        InteractableComponent->SetInteractionEnabled(bCanBeRevived);
    }

    /* 상호작용자 캡슐 : 내가 기절·사망한 동안은 감지를 끈다 (다른 대상과 상호작용할 수 없음) */
    InteractorComponent->SetDetectionBlocked(IsDownedOrDead());

    /* 캐릭터 캡슐 : 기절·사망한 동안은 Pawn(다른 플레이어·몬스터 캡슐)을 통과시킨다 */
    SetIgnorePawnWhileDowned(IsDownedOrDead());
}

void AROPPlayerCharacter::HandleInteractionTargetChanged(AActor* OldTarget, AActor* NewTarget)
{
    if (CVarROPInteractionDebug.GetValueOnGameThread() == 0)
    {
        return;
    }

    ROP_LOG(LogROPCharacter, Log, TEXT("Interaction target : %s -> %s (Event : %s)"),
        *GetNameSafe(OldTarget), *GetNameSafe(NewTarget), *InteractorComponent->GetCurrentEventTag().ToString());
}
#pragma endregion
