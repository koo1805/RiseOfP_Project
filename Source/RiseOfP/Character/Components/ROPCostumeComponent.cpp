// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPCostumeComponent.h"
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <Character/ROPCharacterBase.h>
#include <Components/SkeletalMeshComponent.h>
#include <Engine/AssetManager.h>
#include <Engine/SkeletalMesh.h>
#include <Engine/StreamableManager.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Item/Data/Property/ROPItemProperty.h>
#include <Item/Data/ROPItemData.h>
#include <Item/Subsystem/ROPItemSubsystem.h>
#include <Materials/MaterialInstanceDynamic.h>

UROPCostumeComponent::UROPCostumeComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

#pragma region[Parent Functions Override]
void UROPCostumeComponent::BeginPlay()
{
    Super::BeginPlay();

    /* 순수 모습 : 데디케이티드 서버는 그리지 않는다 */
    if (IsNetMode(NM_DedicatedServer))
    {
        return;
    }

    const AROPCharacterBase* Character = Cast<AROPCharacterBase>(GetOwner());
    UROPEquipmentActorComponent* EquipmentComp = Character ? Character->GetEquipmentActorComponent() : nullptr;
    if (!EquipmentComp)
    {
        return;
    }

    BodyPart = MakePart(Character->GetMesh());
    HeadPart = MakePart(FindMeshComponent(HeadComponentName));
    EyewearPart = MakePart(FindMeshComponent(EyewearComponentName));
    HairComponent = FindMeshComponent(HairComponentName);

    EquipmentActorComponent = EquipmentComp;
    EquipmentComp->OnEquipmentActorChanged.AddUObject(this, &ThisClass::HandleEquipmentActorChanged);

    /* 연결하기 전에 이미 입고 있던 의상 (늦은 접속 등) */
    UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(this);
    if (!ItemSubsystem)
    {
        return;
    }

    for (const FROPEquipmentActorEntry& Entry : EquipmentComp->GetEquipmentActorEntries())
    {
        if (Entry.ItemId.IsValid() && Entry.SlotTag.MatchesTag(ROPGameplayTags::Item_EquipmentSlots_Costume))
        {
            ItemSubsystem->RequestItemData(Entry.ItemId,
                FROPOnItemDataLoaded::CreateUObject(this, &ThisClass::HandleInitialItemDataLoaded, Entry.SlotTag));
        }
    }
}

void UROPCostumeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (MeshLoadHandle.IsValid())
    {
        MeshLoadHandle->CancelHandle();
        MeshLoadHandle.Reset();
    }

    if (UROPEquipmentActorComponent* EquipmentComp = EquipmentActorComponent.Get())
    {
        EquipmentComp->OnEquipmentActorChanged.RemoveAll(this);
    }

    Super::EndPlay(EndPlayReason);
}
#pragma endregion

#pragma region[Member Functions]
void UROPCostumeComponent::HandleEquipmentActorChanged(const FGameplayTag& SlotTag, const FPrimaryAssetId& ItemId, const UROPItemData* ItemData)
{
    if (!SlotTag.MatchesTag(ROPGameplayTags::Item_EquipmentSlots_Costume))
    {
        return;
    }

    if (ItemData)
    {
        EquippedCostumes.Add(SlotTag, ItemData);
    }
    else
    {
        EquippedCostumes.Remove(SlotTag);
    }

    RefreshCostume();
}

void UROPCostumeComponent::HandleInitialItemDataLoaded(const FPrimaryAssetId& ItemId, const UROPItemData* ItemData, FGameplayTag SlotTag)
{
    /* 로드되는 사이에 의상이 또 바뀌었으면 무시 (바뀐 것은 장비 변경 알림으로 온다) */
    const UROPEquipmentActorComponent* EquipmentComp = EquipmentActorComponent.Get();
    if (EquipmentComp && EquipmentComp->GetEquipmentItemId(SlotTag) == ItemId)
    {
        HandleEquipmentActorChanged(SlotTag, ItemId, ItemData);
    }
}

void UROPCostumeComponent::RefreshCostume()
{
    /* 이전 로드는 버린다 : 마지막에 고른 의상만 적용된다 */
    if (MeshLoadHandle.IsValid())
    {
        MeshLoadHandle->CancelHandle();
        MeshLoadHandle.Reset();
    }

    TArray<FSoftObjectPath> MeshPaths;
    bool bAllLoaded = true;
    for (const TPair<FGameplayTag, TObjectPtr<const UROPItemData>>& Pair : EquippedCostumes)
    {
        const FROPItemProperty_Costume* Costume = FindCostume(Pair.Key);
        if (Costume && !Costume->Mesh.IsNull())
        {
            MeshPaths.Add(Costume->Mesh.ToSoftObjectPath());
            bAllLoaded &= Costume->Mesh.IsValid();
        }
    }

    if (bAllLoaded)
    {
        ApplyCostume();
        return;
    }

    /* 로드가 끝날 때까지는 이전 모습을 유지한다 */
    MeshLoadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(MeshPaths,
        FStreamableDelegate::CreateUObject(this, &ThisClass::ApplyCostume));
}

void UROPCostumeComponent::ApplyCostume()
{
    const FROPItemProperty_Costume* HeadCostume = FindCostume(ROPGameplayTags::Item_EquipmentSlots_Costume_Head);

    USkeletalMesh* BodyMesh = ResolveMesh(FindCostume(ROPGameplayTags::Item_EquipmentSlots_Costume_Body));
    USkeletalMesh* HeadMesh = ResolveMesh(HeadCostume);
    USkeletalMesh* EyewearMesh = ResolveMesh(FindCostume(ROPGameplayTags::Item_EquipmentSlots_Costume_Eyewear));

    /* 몸은 재생 중인 몽타주가 있으므로 애니메이션을 유지한다 */
    SetPartMesh(BodyPart, BodyMesh, true);
    SetPartMesh(HeadPart, HeadMesh, false);
    SetPartMesh(EyewearPart, EyewearMesh, false);

    /* 몽타주의 숨김 구간은 HiddenInGame을 쓰므로, 서로 덮어쓰지 않게 여기서는 Visibility를 쓴다.
       모자를 실제로 쓸 수 있을 때만 숨긴다 (로드에 실패했는데 머리카락만 사라지지 않게) */
    const bool bWearingHead = HeadMesh && HeadPart.MeshComponent;
    if (HairComponent)
    {
        HairComponent->SetVisibility(!(bWearingHead && HeadCostume->bHideHair));
    }
    if (EyewearPart.MeshComponent)
    {
        EyewearPart.MeshComponent->SetVisibility(!(bWearingHead && HeadCostume->bHideEyewear));
    }
}

const FROPItemProperty_Costume* UROPCostumeComponent::FindCostume(const FGameplayTag& SlotTag) const
{
    const TObjectPtr<const UROPItemData>* ItemData = EquippedCostumes.Find(SlotTag);
    return ItemData && *ItemData ? (*ItemData)->GetItemProperty<FROPItemProperty_Costume>() : nullptr;
}

USkeletalMesh* UROPCostumeComponent::ResolveMesh(const FROPItemProperty_Costume* Costume) const
{
    if (!Costume)
    {
        return nullptr;
    }

    USkeletalMesh* Mesh = Costume->Mesh.Get();
    if (!Mesh)
    {
        ROP_SUBLOG(LogROPItem, Warning, TEXT("Costume mesh load fail : %s"), *Costume->Mesh.ToString());
    }
    return Mesh;
}

void UROPCostumeComponent::SetPartMesh(const FROPCostumePart& Part, USkeletalMesh* NewMesh, bool bKeepAnimation) const
{
    USkeletalMeshComponent* Component = Part.MeshComponent;
    if (!Component)
    {
        if (NewMesh)
        {
            ROP_SUBLOG(LogROPItem, Warning, TEXT("No mesh component for costume : %s"), *GetNameSafe(NewMesh));
        }
        return;
    }

    USkeletalMesh* TargetMesh = NewMesh ? NewMesh : Part.DefaultMesh.Get();
    if (Component->GetSkeletalMeshAsset() == TargetMesh)
    {
        return;
    }

    /* 머티리얼 연출이 이전 메시의 슬롯에 넣어 둔 동적 인스턴스가 새 메시에 남지 않게 한다 */
    Component->EmptyOverrideMaterials();

    if (bKeepAnimation)
    {
        Component->SetSkeletalMeshWithoutResettingAnimation(TargetMesh);

        /* 옷마다 PostProcess ABP가 달라 교체 순간 기준 자세가 된다. 시간은 흘리지 않고 지금 자세를 바로 계산한다 */
        if (TargetMesh)
        {
            Component->TickAnimation(0.f, false);
            Component->RefreshBoneTransforms();
        }
    }
    else
    {
        Component->SetSkeletalMeshAsset(TargetMesh);
    }

    /* 기본 모습으로 돌아왔으면 캐릭터 BP에서 바꿔 둔 머티리얼도 되돌린다 */
    if (TargetMesh == Part.DefaultMesh)
    {
        for (int32 Index = 0; Index < Part.DefaultMaterials.Num(); ++Index)
        {
            if (Part.DefaultMaterials[Index])
            {
                Component->SetMaterial(Index, Part.DefaultMaterials[Index]);
            }
        }
    }
}

FROPCostumePart UROPCostumeComponent::MakePart(USkeletalMeshComponent* Component) const
{
    FROPCostumePart Part;
    Part.MeshComponent = Component;
    if (!Component)
    {
        return Part;
    }

    Part.DefaultMesh = Component->GetSkeletalMeshAsset();
    for (UMaterialInterface* Material : Component->OverrideMaterials)
    {
        /* 이미 연출이 시작돼 동적 인스턴스가 들어 있으면 그 부모가 원래 머티리얼이다 */
        const UMaterialInstanceDynamic* DynamicMaterial = Cast<UMaterialInstanceDynamic>(Material);
        Part.DefaultMaterials.Add(DynamicMaterial ? DynamicMaterial->Parent.Get() : Material);
    }
    return Part;
}

USkeletalMeshComponent* UROPCostumeComponent::FindMeshComponent(const FName& ComponentName) const
{
    const AActor* Owner = GetOwner();
    TInlineComponentArray<USkeletalMeshComponent*> MeshComponents(Owner);
    for (USkeletalMeshComponent* MeshComponent : MeshComponents)
    {
        if (MeshComponent && MeshComponent->GetFName() == ComponentName)
        {
            return MeshComponent;
        }
    }

    ROP_SUBLOG(LogROPItem, Warning, TEXT("[%s] Costume mesh component not found : %s"), *GetNameSafe(Owner), *ComponentName.ToString());
    return nullptr;
}
#pragma endregion