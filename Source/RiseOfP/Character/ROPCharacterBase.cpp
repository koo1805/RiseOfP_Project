// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPCharacterBase.h"
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <Character/Components/ROPCapsuleComponent.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <Character/Components/ROPDefenseWindowComponent.h>
#include <Character/Components/ROPMaterialVaryingComponent.h>
#include <Materials/MaterialInstanceDynamic.h>
#include <Item/Data/ROPItemData.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <MotionWarpingComponent.h>
#include <Components/CapsuleComponent.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Components/SkeletalMeshComponent.h>
#include <Components/StaticMeshComponent.h>
#include <Animation/AnimMontage.h>
#include <LegionArm/ROPLegionArmBase.h>


AROPCharacterBase::AROPCharacterBase(const FObjectInitializer& ObjectInitializer)
    :Super(ObjectInitializer
        .SetDefaultSubobjectClass<UROPCharacterMovementComponent>(ACharacter::CharacterMovementComponentName)
        .SetDefaultSubobjectClass<UROPCapsuleComponent>(ACharacter::CapsuleComponentName))
{
    MotionWarpingComponent = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarpingComponent"));
    checkf(MotionWarpingComponent, TEXT("Invalid MotionWarpingComponent"));

    EquipmentActorComponent = CreateDefaultSubobject<UROPEquipmentActorComponent>(TEXT("EquipmentActorComponent"));
    checkf(EquipmentActorComponent, TEXT("Invalid EquipmentActorComponent"));

    ActionGroupComponent = CreateDefaultSubobject<UROPActionGroupComponent>(TEXT("ActionGroupComponent"));
    checkf(ActionGroupComponent, TEXT("Invalid ActionGroupComponent"));

    DefenseWindowComponent = CreateDefaultSubobject<UROPDefenseWindowComponent>(TEXT("DefenseWindowComponent"));
    checkf(DefenseWindowComponent, TEXT("Invalid DefenseWindowComponent"));

    MaterialVaryingComponent = CreateDefaultSubobject<UROPMaterialVaryingComponent>(TEXT("MaterialVaryingComponent"));
    checkf(MaterialVaryingComponent, TEXT("Invalid MaterialVaryingComponent"));

	PrimaryActorTick.bCanEverTick = false;
}

#pragma region[Interfaces]
UAbilitySystemComponent* AROPCharacterBase::GetAbilitySystemComponent() const
{
    return nullptr;
}

void AROPCharacterBase::GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const
{
    TagContainer.Reset();

    if (const UAbilitySystemComponent* ASC =
        GetAbilitySystemComponent())
    {
        ASC->GetOwnedGameplayTags(TagContainer);
    }
}
#pragma endregion

#pragma region[Parent Functions Override]
void AROPCharacterBase::BeginPlay()
{
    // Mesh 플래그에 따라 값 초기화
    // Hurtbox컴포넌트의 안전장치보다 먼저 Mesh설정
    ApplyServerBoneRefresh();

    Super::BeginPlay();
}

void AROPCharacterBase::PostInitializeComponents()
{
    Super::PostInitializeComponents();

    //에디터가 아닌 실제 인게임에서만 호출되는 로직 실행
    if (GetWorld() && GetWorld()->IsGameWorld())
    {
        /* 장비 액터가 바뀌면(서버 / 모든 클라이언트) 그 장비에 맞는 ActionGroup을 적용한다 */
        if (EquipmentActorComponent)
        {
            EquipmentActorComponent->OnEquipmentActorChanged.AddUObject(this, &ThisClass::OnHandleEquipmentActorChanged);
            EquipmentActorComponent->OnWeaponSheathedChanged.AddUObject(this, &ThisClass::OnHandleWeaponSheathedChanged);
        }
    }
}
#pragma endregion

#pragma region[Member Functions]
UMotionWarpingComponent* AROPCharacterBase::GetMotionWarpingComponent() const
{
    return MotionWarpingComponent;
}

UROPEquipmentActorComponent* AROPCharacterBase::GetEquipmentActorComponent() const
{
    return EquipmentActorComponent;
}

UROPMaterialVaryingComponent* AROPCharacterBase::GetMaterialVaryingComponent() const
{
    return MaterialVaryingComponent;
}

float AROPCharacterBase::GetHealth() const
{
    const UROPAttributeSetCommon* Common = GetCommonAttributeSet();
    return Common ? Common->GetHealth() : 0.f;
}

float AROPCharacterBase::GetMaxHealth() const
{
    const UROPAttributeSetCommon* Common = GetCommonAttributeSet();
    return Common ? Common->GetMaxHealth() : 0.f;
}

bool AROPCharacterBase::IsDownedOrDead() const
{
    const UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
    return ASC && (ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed) || ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Dead));
}

void AROPCharacterBase::SetIgnorePawnWhileDowned(bool bIgnore)
{
    if (UROPCapsuleComponent* CapsuleComp = GetROPCapsuleComponent())
    {
        CapsuleComp->SetIgnorePawnWhileDowned(bIgnore);
    }
}

void AROPCharacterBase::PushMoveCollisionDisable(int32 SourceId)
{
    if (UROPCapsuleComponent* CapsuleComp = GetROPCapsuleComponent())
    {
        CapsuleComp->PushMoveCollisionDisable(SourceId);
    }
}

void AROPCharacterBase::PopMoveCollisionDisable(int32 SourceId)
{
    if (UROPCapsuleComponent* CapsuleComp = GetROPCapsuleComponent())
    {
        CapsuleComp->PopMoveCollisionDisable(SourceId);
    }
}

UROPCapsuleComponent* AROPCharacterBase::GetROPCapsuleComponent() const
{
    return Cast<UROPCapsuleComponent>(GetCapsuleComponent());
}

void AROPCharacterBase::PushHideMesh(int32 SourceId)
{
    HideMeshSources.Add(SourceId);
    RefreshMeshHidden();
}

void AROPCharacterBase::SetActorHiddenInGame(bool bNewHidden)
{
    Super::SetActorHiddenInGame(bNewHidden);

    if (EquipmentActorComponent)
    {
        EquipmentActorComponent->RefreshEquipmentActorsHidden();
    }
}

void AROPCharacterBase::PopHideMesh(int32 SourceId)
{
    if (HideMeshSources.RemoveSingle(SourceId) > 0)
    {
        RefreshMeshHidden();
    }
}

void AROPCharacterBase::RefreshMeshHidden()
{
    const bool bShouldHide = HideMeshSources.Num() > 0;

    if (bShouldHide)
    {
        /* 몸 메시와 몸에 붙은 메시(머리카락·얼굴 등). 분신은 루트에 붙으므로 여기에 들어오지 않는다 */
        if (MeshesHiddenByNotify.IsEmpty())
        {
            /* GetChildrenComponents는 배열을 먼저 비우므로 몸 메시는 뒤에 넣는다 */
            TArray<USceneComponent*> Targets;
            GetMesh()->GetChildrenComponents(true, Targets);
            Targets.Add(GetMesh());

            for (USceneComponent* Target : Targets)
            {
                /* 몸에 붙은 장비 액터의 컴포넌트는 아래 장비 숨김이 맡는다 */
                UMeshComponent* MeshComp = Cast<UMeshComponent>(Target);
                if (MeshComp && MeshComp->GetOwner() == this && !MeshComp->bHiddenInGame)
                {
                    MeshComp->SetHiddenInGame(true);
                    MeshesHiddenByNotify.Add(MeshComp);
                }
            }
        }

        /* 장비 액터 (무기 등) : 장비 컴포넌트의 숨김 요청 횟수로 */
        if (!bEquipmentHiddenByNotify && EquipmentActorComponent)
        {
            for (const FROPEquipmentActorEntry& Entry : EquipmentActorComponent->GetEquipmentActorEntries())
            {
                EquipmentActorComponent->SetEquipmentActorHidden(Entry.SlotTag, true);
            }
            bEquipmentHiddenByNotify = true;
        }
        return;
    }

    for (const TWeakObjectPtr<UMeshComponent>& MeshComp : MeshesHiddenByNotify)
    {
        if (MeshComp.IsValid())
        {
            MeshComp->SetHiddenInGame(false);
        }
    }
    MeshesHiddenByNotify.Reset();

    if (bEquipmentHiddenByNotify && EquipmentActorComponent)
    {
        for (const FROPEquipmentActorEntry& Entry : EquipmentActorComponent->GetEquipmentActorEntries())
        {
            EquipmentActorComponent->SetEquipmentActorHidden(Entry.SlotTag, false);
        }
    }
    bEquipmentHiddenByNotify = false;
}

void AROPCharacterBase::BeginCopyMeshAnimation(int32 SourceId, UAnimMontage* Montage, UMaterialInterface* OverrideMaterial)
{
    /* 순수 연출 : 데디케이티드 서버는 그리지 않으므로 만들지 않는다 */
    USkeletalMeshComponent* Body = GetMesh();
    if (!Montage || !Body || IsNetMode(NM_DedicatedServer))
    {
        return;
    }

    FROPCopyMeshInstance& Instance = CopyMeshInstances.AddDefaulted_GetRef();
    Instance.SourceId = SourceId;

    /* 몸 복사본 : 루트에 붙여 캐릭터를 따라가게 하고, 지금 몸 메시와 같은 자리에서 시작 */
    USkeletalMeshComponent* BodyCopy = CreateAppearanceCopy(GetRootComponent(), Body->GetComponentTransform(), OverrideMaterial, Instance.Components, FGameplayTag());
    if (!BodyCopy)
    {
        return;
    }

    /* 분신 몽타주 재생 (단일 노드 재생 : 분신 노티파이는 분신 메시에서 불린다) */
    BodyCopy->PlayAnimation(Montage, false);

    /* 몽타주가 분신을 지우는 시점보다 조금 먼저 끝나도 마지막 자세로 멈춰 있게 한다 (안 하면 사라지기 직전에 기본 자세(T자)로 돌아간다) */
    UAnimInstance* CopyAnimInstance = BodyCopy->GetAnimInstance();
    if (FAnimMontageInstance* MontageInstance = CopyAnimInstance ? CopyAnimInstance->GetActiveInstanceForMontage(Montage) : nullptr)
    {
        MontageInstance->bEnableAutoBlendOut = false;
    }

    /* 첫 프레임부터 몽타주 자세로 보이게 바로 계산한다 (안 하면 한두 프레임 동안 기본 자세(T자)로 그려진다) */
    BodyCopy->TickAnimation(0.f, false);
    BodyCopy->RefreshBoneTransforms();
}

USkeletalMeshComponent* AROPCharacterBase::CreateAppearanceCopy(USceneComponent* AttachParent, const FTransform& BodyTransform, UMaterialInterface* OverrideMaterial, TArray<TObjectPtr<UMeshComponent>>& OutComponents, const FGameplayTag& ExcludedSlotTag) const
{
    const USkeletalMeshComponent* Body = GetMesh();
    if (!Body || !AttachParent || !AttachParent->GetOwner())
    {
        return nullptr;
    }

    AActor* CopyOwner = AttachParent->GetOwner();
    USkeletalMeshComponent* BodyCopy = Cast<USkeletalMeshComponent>(CreateCopyMeshComponent(CopyOwner, Body, OverrideMaterial));
    if (!BodyCopy)
    {
        return nullptr;
    }

    BodyCopy->SetWorldTransform(BodyTransform);
    BodyCopy->AttachToComponent(AttachParent, FAttachmentTransformRules::KeepWorldTransform);
    BodyCopy->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
    BodyCopy->RegisterComponent();
    OutComponents.Add(BodyCopy);

    TArray<UMeshComponent*> BodyMeshes;
    TArray<UMeshComponent*> EquipmentMeshes;
    GetAppearanceMeshes(BodyMeshes, EquipmentMeshes, ExcludedSlotTag);

    /* 몸에 붙은 메시(머리카락·얼굴 등) : 같은 소켓·상대 위치로 분신에 붙이고 스켈레탈 메시는 분신 포즈를 따라가게 */
    for (const UMeshComponent* SourceMesh : BodyMeshes)
    {
        UMeshComponent* ChildCopy = CreateCopyMeshComponent(CopyOwner, SourceMesh, OverrideMaterial);
        if (!ChildCopy)
        {
            continue;
        }
        ChildCopy->SetRelativeTransform(SourceMesh->GetRelativeTransform());
        ChildCopy->AttachToComponent(BodyCopy, FAttachmentTransformRules::KeepRelativeTransform, SourceMesh->GetAttachSocketName());
        ChildCopy->RegisterComponent();
        if (USkeletalMeshComponent* SkeletalChildCopy = Cast<USkeletalMeshComponent>(ChildCopy))
        {
            SkeletalChildCopy->SetLeaderPoseComponent(BodyCopy);
        }
        OutComponents.Add(ChildCopy);
    }

    /* 장비 액터의 메시 (무기 등) : 지금 몸의 부착 소켓 기준 위치 그대로 분신의 같은 소켓에 붙인다 (포즈는 기본 자세).
       리전암은 몸의 일부라 몸에 붙은 메시처럼 분신 포즈를 따라가게 한다 */
    for (const UMeshComponent* SourceMesh : EquipmentMeshes)
    {
        const AActor* EquipmentActor = SourceMesh->GetOwner();
        const AROPLegionArmBase* LegionArm = Cast<AROPLegionArmBase>(EquipmentActor);
        const FName AttachSocket = EquipmentActor->GetAttachParentSocketName();

        UMeshComponent* EquipmentCopy = CreateCopyMeshComponent(CopyOwner, SourceMesh, OverrideMaterial);
        if (!EquipmentCopy)
        {
            continue;
        }
        EquipmentCopy->SetRelativeTransform(SourceMesh->GetComponentTransform().GetRelativeTransform(Body->GetSocketTransform(AttachSocket)));
        EquipmentCopy->AttachToComponent(BodyCopy, FAttachmentTransformRules::KeepRelativeTransform, AttachSocket);
        EquipmentCopy->RegisterComponent();
        if (LegionArm && SourceMesh == LegionArm->GetArmMeshComponent())
        {
            CastChecked<USkeletalMeshComponent>(EquipmentCopy)->SetLeaderPoseComponent(BodyCopy);
        }
        OutComponents.Add(EquipmentCopy);
    }

    return BodyCopy;
}

void AROPCharacterBase::GetAppearanceMeshes(TArray<UMeshComponent*>& OutBodyMeshes, TArray<UMeshComponent*>& OutEquipmentMeshes, const FGameplayTag& ExcludedSlotTag) const
{
    const USkeletalMeshComponent* Body = GetMesh();
    if (!Body)
    {
        return;
    }

    TArray<USceneComponent*> BodyChildren;
    Body->GetChildrenComponents(false, BodyChildren);
    for (USceneComponent* Child : BodyChildren)
    {
        /* 몸에 붙은 장비 액터의 컴포넌트는 아래에서 따로 모은다 */
        UMeshComponent* ChildMesh = Cast<UMeshComponent>(Child);
        if (ChildMesh && ChildMesh->GetOwner() == this && ChildMesh->GetVisibleFlag())
        {
            OutBodyMeshes.Add(ChildMesh);
        }
    }

    if (!EquipmentActorComponent)
    {
        return;
    }

    for (const FROPEquipmentActorEntry& Entry : EquipmentActorComponent->GetEquipmentActorEntries())
    {
        const AActor* EquipmentActor = Entry.Actor;
        if (!EquipmentActor || EquipmentActor->GetAttachParentActor() != this || (ExcludedSlotTag.IsValid() && Entry.SlotTag == ExcludedSlotTag))
        {
            continue;
        }

        TInlineComponentArray<UMeshComponent*> ActorMeshes(EquipmentActor);
        for (UMeshComponent* ActorMesh : ActorMeshes)
        {
            if (ActorMesh && ActorMesh->GetVisibleFlag() && !ActorMesh->bHiddenInGame)
            {
                OutEquipmentMeshes.Add(ActorMesh);
            }
        }
    }
}

void AROPCharacterBase::EndCopyMeshAnimation(int32 SourceId)
{
    const int32 Index = CopyMeshInstances.IndexOfByPredicate([SourceId](const FROPCopyMeshInstance& Instance)
    {
        return Instance.SourceId == SourceId;
    });
    if (Index == INDEX_NONE)
    {
        return;
    }

    for (UMeshComponent* Component : CopyMeshInstances[Index].Components)
    {
        if (Component)
        {
            Component->DestroyComponent();
        }
    }
    CopyMeshInstances.RemoveAt(Index);
}

void AROPCharacterBase::GetCopyMeshComponents(TArray<UMeshComponent*>& OutComponents) const
{
    for (const FROPCopyMeshInstance& Instance : CopyMeshInstances)
    {
        for (UMeshComponent* Component : Instance.Components)
        {
            if (Component)
            {
                OutComponents.Add(Component);
            }
        }
    }
}

UMeshComponent* AROPCharacterBase::CreateCopyMeshComponent(UObject* CopyOuter, const UMeshComponent* Source, UMaterialInterface* OverrideMaterial) const
{
    UMeshComponent* Copy = nullptr;

    if (const USkeletalMeshComponent* SourceSkeletal = Cast<USkeletalMeshComponent>(Source))
    {
        if (!SourceSkeletal->GetSkeletalMeshAsset())
        {
            return nullptr;
        }
        USkeletalMeshComponent* SkeletalCopy = NewObject<USkeletalMeshComponent>(CopyOuter, NAME_None, RF_Transient);
        SkeletalCopy->SetSkeletalMeshAsset(SourceSkeletal->GetSkeletalMeshAsset());
        Copy = SkeletalCopy;
    }
    else if (const UStaticMeshComponent* SourceStatic = Cast<UStaticMeshComponent>(Source))
    {
        if (!SourceStatic->GetStaticMesh())
        {
            return nullptr;
        }
        UStaticMeshComponent* StaticCopy = NewObject<UStaticMeshComponent>(CopyOuter, NAME_None, RF_Transient);
        StaticCopy->SetStaticMesh(SourceStatic->GetStaticMesh());
        Copy = StaticCopy;
    }

    if (!Copy)
    {
        return nullptr;
    }

    for (int32 MaterialIndex = 0; MaterialIndex < Source->GetNumMaterials(); ++MaterialIndex)
    {
        /* 본체가 머티리얼 연출로 동적 인스턴스를 쓰고 있으면 그 부모를 쓴다 (분신과 본체가 같은 인스턴스를 나눠 쓰지 않게) */
        UMaterialInterface* SourceMaterial = Source->GetMaterial(MaterialIndex);
        if (const UMaterialInstanceDynamic* DynamicMaterial = Cast<UMaterialInstanceDynamic>(SourceMaterial))
        {
            SourceMaterial = DynamicMaterial->Parent;
        }
        Copy->SetMaterial(MaterialIndex, OverrideMaterial ? OverrideMaterial : SourceMaterial);
    }
    Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Copy->SetGenerateOverlapEvents(false);
    Copy->SetCanEverAffectNavigation(false);
    Copy->SetCastShadow(Source->CastShadow);
    Copy->SetLightingChannels(Source->LightingChannels.bChannel0, Source->LightingChannels.bChannel1, Source->LightingChannels.bChannel2);
    return Copy;
}

void AROPCharacterBase::ApplyServerBoneRefresh()
{
    // 판정은 권한이 있는 쪽에서 처리함
    if (false == bServerBoneRefresh || GetNetMode() == NM_Client)
    {
        return;
    }

    USkeletalMeshComponent* MeshComp = GetMesh();
    if (nullptr == MeshComp)
    {
        return;
    }

    // AlwaysTickPose는 애니메이션 시간만 흐르고 Bone은 갱신하지 않음 -> 서버에는 화면이 없어 Bone이 멈춤
    MeshComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

    // URO가 켜져 있으면 화면에 안보이는 Mesh의 Bone 갱신이 몇프레임씩 건너뛰어짐
    MeshComp->bEnableUpdateRateOptimizations = false;

    ROP_LOG(LogROPCharacter, Log, TEXT("[%s] Server bone refresh : AlwaysTickPoseAndRefreshBones, URO off"), *GetName());
}

const UROPAttributeSetCommon* AROPCharacterBase::GetCommonAttributeSet() const
{
    const UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
    return ASC ? ASC->GetSet<UROPAttributeSetCommon>() : nullptr;
}

UROPActionGroupComponent* AROPCharacterBase::GetActionGroupComponent() const
{
    return ActionGroupComponent;
}

UROPDefenseWindowComponent* AROPCharacterBase::GetDefenseWindowComponent() const
{
    return DefenseWindowComponent;
}

void AROPCharacterBase::OnHandleEquipmentActorChanged(const FGameplayTag& SlotTag, const FPrimaryAssetId& ItemId, const UROPItemData* ItemData)
{                 
    /* ActionGroup은 무기 묶음의 장비만 바꾼다 */
    if (SlotTag.MatchesTagExact(ROPGameplayTags::Item_EquipmentSlots_Weapons))
    {
        RefreshActionGroup();
    }
}

void AROPCharacterBase::OnHandleWeaponSheathedChanged(bool bSheathed)
{
    RefreshActionGroup();
}

void AROPCharacterBase::RefreshActionGroup()
{
    if (!ActionGroupComponent || !EquipmentActorComponent)
    {
        return;
    }

    if (EquipmentActorComponent->IsWeaponSheathed() && ActionGroupComponent->GetSheathedActionGroup())
    {
        ActionGroupComponent->SetActionGroup(ActionGroupComponent->GetSheathedActionGroup());
        return;
    }

    /* 무기가 없거나 Weapon 속성 / ActionGroup이 없으면 nullptr → 기본 그룹으로 돌아간다 */
    const FROPItemProperty_Weapon* WeaponProperty = UROPGameplayFunctionLibrary::GetEquippedWeaponProperty(this);
    ActionGroupComponent->SetActionGroup(WeaponProperty ? WeaponProperty->ActionGroup.Get() : nullptr);
}
#pragma endregion
