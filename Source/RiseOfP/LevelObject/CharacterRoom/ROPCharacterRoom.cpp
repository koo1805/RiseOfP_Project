// Fill out your copyright notice in the Description page of Project Settings.


#include "LevelObject/CharacterRoom/ROPCharacterRoom.h"

#include <Animation/AnimNotifies/AnimNotify_PlaySound.h>
#include <Animation/AnimSequenceBase.h>
#include <Camera/PlayerCameraManager.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <Character/ROPCharacterBase.h>
#include <CineCameraComponent.h>
#include <Components/SkeletalMeshComponent.h>
#include <Components/StaticMeshComponent.h>
#include <Engine/SkeletalMesh.h>
#include <Engine/StaticMesh.h>
#include <GameFramework/PlayerController.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Item/Data/ROPItemData.h>
#include <Item/Subsystem/ROPItemSubsystem.h>
#include <Kismet/GameplayStatics.h>

AROPCharacterRoom::AROPCharacterRoom()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    bReplicates = false;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    SetRootComponent(SceneRoot);

    CharacterPoint = CreateDefaultSubobject<USceneComponent>(TEXT("CharacterPoint"));
    CharacterPoint->SetupAttachment(SceneRoot);

    EquipmentCamera = CreateDefaultSubobject<UCineCameraComponent>(TEXT("EquipmentCamera"));
    EquipmentCamera->SetupAttachment(SceneRoot);

    LegionArmCamera = CreateDefaultSubobject<UCineCameraComponent>(TEXT("LegionArmCamera"));
    LegionArmCamera->SetupAttachment(SceneRoot);

    CharacterInfoCamera = CreateDefaultSubobject<UCineCameraComponent>(TEXT("CharacterInfoCamera"));
    CharacterInfoCamera->SetupAttachment(SceneRoot);
}

#pragma region [Override]
void AROPCharacterRoom::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    /* 떠 있는 동안 장비 교체가 도착하면 다시 복사한다 (장비 액터는 아이템 정보보다 늦게 복제될 수 있어 실제 메시를 본다) */
    TArray<TObjectKey<UObject>> Appearance;
    GatherAppearance(Appearance);
    if (Appearance != CopiedAppearance)
    {
        RebuildCharacter();
    }
    else if (CurrentView == EROPCharacterRoomView::Equipment && WeaponActorItemId != GetShownWeaponId())
    {
        RefreshWeaponActor();
        PlayPose();
    }

    TickLegionArmIntro(DeltaSeconds);
}

void AROPCharacterRoom::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Hide();

    Super::EndPlay(EndPlayReason);
}
#pragma endregion

#pragma region [Member Functions]
void AROPCharacterRoom::Show(APlayerController* InViewer, EROPCharacterRoomView InView)
{
    if (!InViewer || InView == EROPCharacterRoomView::None)
    {
        Hide();
        return;
    }

    if (CurrentView == InView && Viewer == InViewer)
    {
        return;
    }

    const bool bWasShown = IsShown();
    CurrentView = InView;
    Viewer = InViewer;

    IntroArmId = FPrimaryAssetId();
    LegionArmIntro = nullptr;

    CharacterYaw = 0.f;
    CharacterPoint->SetRelativeRotation(FRotator::ZeroRotator);
    ApplyCamera();

    /* 무기를 보이는 방식이 화면마다 달라 이미 보이는 중이어도 다시 만든다 */
    RebuildCharacter();

    if (!bWasShown)
    {
        SetActorTickEnabled(true);
        EnterView();
    }
}

void AROPCharacterRoom::Hide()
{
    if (!IsShown())
    {
        return;
    }

    LeaveView();
    ClearCharacter();
    CopiedAppearance.Reset();
    SelectedWeaponId.Reset();

    SetActorTickEnabled(false);

    CurrentView = EROPCharacterRoomView::None;
    Viewer = nullptr;
}

void AROPCharacterRoom::DragCharacter(float DragDistance)
{
    if (!IsShown())
    {
        return;
    }

    const bool bLegionArm = CurrentView == EROPCharacterRoomView::LegionArm;
    CharacterYaw -= DragDistance / (bLegionArm ? LegionArmDragDistancePerDegree : EquipmentDragDistancePerDegree);
    CharacterYaw = bLegionArm ? FMath::Clamp(CharacterYaw, LegionArmYawRange.X, LegionArmYawRange.Y) : FRotator::NormalizeAxis(CharacterYaw);
    CharacterPoint->SetRelativeRotation(FRotator(0.f, CharacterYaw, 0.f));
}

void AROPCharacterRoom::ApplyCamera()
{
    EquipmentCamera->SetActive(CurrentView == EROPCharacterRoomView::Equipment);
    LegionArmCamera->SetActive(CurrentView == EROPCharacterRoomView::LegionArm);
    CharacterInfoCamera->SetActive(CurrentView == EROPCharacterRoomView::CharacterInfo);
}

void AROPCharacterRoom::EnterView()
{
    APlayerController* PlayerController = Viewer.Get();
    if (!PlayerController)
    {
        return;
    }

    /* 클라이언트는 자기 카메라 위치를 서버에 보내고, 서버는 그 위치에서 가까운 액터를 복제한다.
       카메라가 방에 있는 동안 보내면 내 주변의 액터가 멀리 있는 것으로 계산되므로 멈춘다 (서버는 마지막 위치를 계속 쓴다) */
    if (PlayerController->PlayerCameraManager)
    {
        PlayerController->PlayerCameraManager->bUseClientSideCameraUpdates = false;
    }

    PlayerController->SetViewTarget(this);

    /* 소리는 계속 내 캐릭터 자리에서 듣는다 */
    if (const APawn* Pawn = PlayerController->GetPawn())
    {
        PlayerController->SetAudioListenerOverride(Pawn->GetRootComponent(), FVector::ZeroVector, FRotator::ZeroRotator);
    }
}

void AROPCharacterRoom::LeaveView()
{
    APlayerController* PlayerController = Viewer.Get();
    if (!PlayerController)
    {
        return;
    }

    PlayerController->ClearAudioListenerOverride();

    /* 그사이 다른 곳에서 시점을 바꿨으면 건드리지 않는다 */
    if (PlayerController->GetViewTarget() == this)
    {
        AActor* PawnTarget = PlayerController->GetPawn();
        PlayerController->SetViewTarget(PawnTarget ? PawnTarget : PlayerController);
    }

    if (PlayerController->PlayerCameraManager)
    {
        PlayerController->PlayerCameraManager->bUseClientSideCameraUpdates = GetDefault<APlayerCameraManager>(PlayerController->PlayerCameraManager->GetClass())->bUseClientSideCameraUpdates;
    }
}

void AROPCharacterRoom::RebuildCharacter()
{
    ClearCharacter();
    GatherAppearance(CopiedAppearance);

    const AROPCharacterBase* Character = GetViewerCharacter();
    if (!Character || !Character->GetMesh())
    {
        return;
    }

    /* 발이 CharacterPoint에 닿게 세운다. 몸 메시의 회전은 캐릭터 앞(+X)을 보게 하는 값이라 그대로 쓴다 */
    const FTransform BodyTransform = FTransform(Character->GetMesh()->GetRelativeRotation()) * CharacterPoint->GetComponentTransform();
    CopiedBody = Character->CreateAppearanceCopy(CharacterPoint, BodyTransform, nullptr, CopiedMeshes, GetExcludedSlotTag());
    if (!CopiedBody)
    {
        return;
    }

    for (UMeshComponent* Mesh : CopiedMeshes)
    {
        UseBestDetail(Mesh);
    }

    RefreshWeaponActor();
    PlayPose();
}

void AROPCharacterRoom::UseBestDetail(UMeshComponent* Mesh)
{
    if (USkeletalMeshComponent* SkeletalMesh = Cast<USkeletalMeshComponent>(Mesh))
    {
        SkeletalMesh->SetForcedLOD(1);
    }
    else if (UStaticMeshComponent* StaticMesh = Cast<UStaticMeshComponent>(Mesh))
    {
        StaticMesh->SetForcedLodModel(1);
    }
    Mesh->bForceMipStreaming = true;
}

void AROPCharacterRoom::SetSelectedWeapon(const FPrimaryAssetId& ItemId)
{
    SelectedWeaponId = ItemId;

    if (CurrentView == EROPCharacterRoomView::Equipment && CopiedBody && WeaponActorItemId != ItemId)
    {
        RefreshWeaponActor();
        PlayPose();
    }
}

FPrimaryAssetId AROPCharacterRoom::GetShownWeaponId() const
{
    if (SelectedWeaponId.IsSet())
    {
        return SelectedWeaponId.GetValue();
    }

    const AROPCharacterBase* Character = GetViewerCharacter();
    const UROPEquipmentActorComponent* Equipment = Character ? Character->GetEquipmentActorComponent() : nullptr;
    return Equipment ? Equipment->GetEquipmentItemId(ROPGameplayTags::Item_EquipmentSlots_Weapons) : FPrimaryAssetId();
}

FGameplayTag AROPCharacterRoom::GetExcludedSlotTag() const
{
    /* 장비 창은 무기를 따로 만들고, 캐릭터 정보 창은 무기 없이 서 있는다 */
    return CurrentView == EROPCharacterRoomView::LegionArm ? FGameplayTag() : FGameplayTag(ROPGameplayTags::Item_EquipmentSlots_Weapons);
}

void AROPCharacterRoom::RefreshWeaponActor()
{
    if (WeaponActor)
    {
        WeaponActor->Destroy();
        WeaponActor = nullptr;
    }

    WeaponActorItemId = CurrentView == EROPCharacterRoomView::Equipment ? GetShownWeaponId() : FPrimaryAssetId();
    if (!CopiedBody || !WeaponActorItemId.IsValid())
    {
        return;
    }

    /* 인벤토리에 있는 아이템이라 데이터는 이미 불러와 있다 (무기 액터 클래스도 데이터가 붙잡고 있다) */
    const UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(this);
    const UROPItemData* ItemData = ItemSubsystem ? ItemSubsystem->GetItemData(WeaponActorItemId) : nullptr;
    const FROPItemProperty_AttachActor* AttachActor = ItemData ? ItemData->GetItemProperty<FROPItemProperty_AttachActor>() : nullptr;
    if (!AttachActor || !AttachActor->ActorClass)
    {
        UE_LOG(LogROPItem, Warning, TEXT("Character room weapon not shown (item data not loaded or no actor) : %s"), *WeaponActorItemId.ToString());
        return;
    }

    FActorSpawnParameters SpawnParameters;
    SpawnParameters.Owner = this;
    SpawnParameters.OverrideLevel = GetLevel();
    SpawnParameters.ObjectFlags |= RF_Transient;
    SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    WeaponActor = GetWorld()->SpawnActor<AActor>(AttachActor->ActorClass, CopiedBody->GetSocketTransform(AttachActor->AttachSocketName), SpawnParameters);
    if (!WeaponActor)
    {
        return;
    }

    WeaponActor->SetReplicates(false);
    WeaponActor->AttachToComponent(CopiedBody, FAttachmentTransformRules::SnapToTargetIncludingScale, AttachActor->AttachSocketName);

    TInlineComponentArray<UMeshComponent*> WeaponMeshes(WeaponActor);
    for (UMeshComponent* Mesh : WeaponMeshes)
    {
        UseBestDetail(Mesh);
    }
}

void AROPCharacterRoom::ClearCharacter()
{
    /* 무기 액터는 몸에 붙어 있으므로 먼저 지운다 */
    if (WeaponActor)
    {
        WeaponActor->Destroy();
        WeaponActor = nullptr;
    }
    WeaponActorItemId = FPrimaryAssetId();

    for (UMeshComponent* Mesh : CopiedMeshes)
    {
        if (Mesh)
        {
            Mesh->DestroyComponent();
        }
    }
    CopiedMeshes.Reset();
    CopiedBody = nullptr;
}

void AROPCharacterRoom::PlayPose()
{
    const AROPCharacterBase* Character = GetViewerCharacter();
    const UROPEquipmentActorComponent* Equipment = Character ? Character->GetEquipmentActorComponent() : nullptr;
    if (CurrentView != EROPCharacterRoomView::LegionArm || !Equipment)
    {
        LegionArmIntro = nullptr;
        PlayAnimationOnCopy(FindPose(), true);
        return;
    }

    const FPrimaryAssetId ArmId = Equipment->GetEquipmentItemId(ROPGameplayTags::Item_EquipmentSlots_LegionArm);
    if (ArmId != IntroArmId)
    {
        const TObjectPtr<UAnimSequenceBase>* Intro = LegionArmIntros.Find(ArmId);
        IntroArmId = ArmId;
        LegionArmIntro = Intro ? *Intro : nullptr;
        LegionArmIntroTime = 0.f;
    }

    if (LegionArmIntro)
    {
        PlayAnimationOnCopy(LegionArmIntro, false, LegionArmIntroTime);
    }
    else
    {
        PlayAnimationOnCopy(FindPose(), true);
    }
}

void AROPCharacterRoom::PlayAnimationOnCopy(UAnimSequenceBase* Animation, bool bLooping, float StartTime)
{
    if (!CopiedBody || !Animation)
    {
        return;
    }

    CopiedBody->PlayAnimation(Animation, bLooping);
    if (StartTime > 0.f)
    {
        CopiedBody->SetPosition(StartTime, false);
    }

    /* 첫 프레임부터 이 자세로 보이게 바로 계산한다 (안 하면 한두 프레임 동안 기본 자세(T자)로 그려진다) */
    CopiedBody->TickAnimation(0.f, false);
    CopiedBody->RefreshBoneTransforms();
}

void AROPCharacterRoom::TickLegionArmIntro(float DeltaSeconds)
{
    if (!LegionArmIntro)
    {
        return;
    }

    const float PreviousTime = LegionArmIntroTime;
    LegionArmIntroTime += DeltaSeconds;

    /* 동작에 달린 소리는 방 안에서 나서 내 캐릭터 자리까지 들리지 않는다 → 같은 시각에 화면 소리로 낸다 */
    for (const FAnimNotifyEvent& NotifyEvent : LegionArmIntro->Notifies)
    {
        const UAnimNotify_PlaySound* SoundNotify = Cast<UAnimNotify_PlaySound>(NotifyEvent.Notify);
        const float TriggerTime = NotifyEvent.GetTriggerTime();
        if (SoundNotify && SoundNotify->Sound && TriggerTime >= PreviousTime && TriggerTime < LegionArmIntroTime)
        {
            UGameplayStatics::PlaySound2D(this, SoundNotify->Sound, SoundNotify->VolumeMultiplier, SoundNotify->PitchMultiplier);
        }
    }

    if (LegionArmIntroTime >= LegionArmIntro->GetPlayLength())
    {
        LegionArmIntro = nullptr;
        PlayAnimationOnCopy(FindPose(), true);
    }
}

UAnimSequenceBase* AROPCharacterRoom::FindPose() const
{
    if (CurrentView == EROPCharacterRoomView::LegionArm)
    {
        return DefaultLegionArmPose;
    }
    if (CurrentView == EROPCharacterRoomView::CharacterInfo)
    {
        return CharacterInfoPose;
    }

    const TObjectPtr<UAnimSequenceBase>* Pose = WeaponPoses.Find(GetShownWeaponId());
    return Pose ? *Pose : DefaultWeaponPose;
}

AROPCharacterBase* AROPCharacterRoom::GetViewerCharacter() const
{
    const APlayerController* PlayerController = Viewer.Get();
    return PlayerController ? Cast<AROPCharacterBase>(PlayerController->GetPawn()) : nullptr;
}

void AROPCharacterRoom::GatherAppearance(TArray<TObjectKey<UObject>>& OutAppearance) const
{
    OutAppearance.Reset();

    const AROPCharacterBase* Character = GetViewerCharacter();
    if (!Character || !Character->GetMesh())
    {
        return;
    }

    /* 복사할 때와 같은 목록으로 본다. 장비 액터가 몸에 붙는 것과 장비 목록에 적히는 것은 따로 도착하므로,
       붙은 것만 보면 목록보다 먼저 복사해 장비가 빠진 채로 남는다 */
    TArray<UMeshComponent*> Meshes;
    TArray<UMeshComponent*> EquipmentMeshes;
    Character->GetAppearanceMeshes(Meshes, EquipmentMeshes, GetExcludedSlotTag());
    Meshes.Append(EquipmentMeshes);
    Meshes.Add(Character->GetMesh());

    for (const UMeshComponent* Component : Meshes)
    {
        /* 장비 액터가 새로 붙으면 같은 메시라도 다시 복사하도록 컴포넌트도 넣는다 */
        const UObject* Asset = nullptr;
        if (const USkeletalMeshComponent* SkeletalMesh = Cast<USkeletalMeshComponent>(Component))
        {
            Asset = SkeletalMesh->GetSkeletalMeshAsset();
        }
        else if (const UStaticMeshComponent* StaticMesh = Cast<UStaticMeshComponent>(Component))
        {
            Asset = StaticMesh->GetStaticMesh();
        }

        if (Asset)
        {
            OutAppearance.Add(Component);
            OutAppearance.Add(Asset);
        }
    }
}
#pragma endregion
