// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPEquipmentActorComponent.h"
#include <Net/UnrealNetwork.h>
#include <Engine/World.h>
#include <GameFramework/Character.h>
#include <Components/SkeletalMeshComponent.h>
#include <Item/Data/ROPItemData.h>
#include <Item/Subsystem/ROPItemSubsystem.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>

UROPEquipmentActorComponent::UROPEquipmentActorComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UROPEquipmentActorComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    /* 다른 플레이어도 어떤 장비를 들었는지 알아야 하므로 모두에게 복제한다 */
    DOREPLIFETIME(ThisClass, EquipmentActors);
    DOREPLIFETIME(ThisClass, bWeaponSheathed);
}

void UROPEquipmentActorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    /* 캐릭터가 사라질 때는 통지 없이 액터만 정리한다 */
    if (HasAuthority())
    {
        for (FROPEquipmentActorEntry& Entry : EquipmentActors)
        {
            if (IsValid(Entry.Actor))
            {
                Entry.Actor->Destroy();
            }
        }

        EquipmentActors.Reset();
    }

    Super::EndPlay(EndPlayReason);
}

#pragma region[Server Functions]
bool UROPEquipmentActorComponent::SetEquipmentActor(const FGameplayTag& SlotTag, const FPrimaryAssetId& ItemId)
{
    if (!HasAuthority() || !SlotTag.IsValid())
    {
        return false;
    }

    if (!ItemId.IsValid())
    {
        ClearEquipmentActor(SlotTag);
        return true;
    }

    /* 이미 같은 장비가 붙어 있음 */
    if (const FROPEquipmentActorEntry* CurrentEntry = FindEntry(SlotTag))
    {
        if (CurrentEntry->ItemId == ItemId)
        {
            return true;
        }
    }

    UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(this);
    const UROPItemData* ItemData = ItemSubsystem ? ItemSubsystem->LoadItemDataSync(ItemId) : nullptr;
    if (!ItemData)
    {
        ROP_SUBLOG(LogROPItem, Error, TEXT("Invalid ItemData : %s"), *ItemId.ToString());
        return false;
    }

    /* 그 종류의 항목이 없으면 새로 만든다 */
    FROPEquipmentActorEntry* Entry = FindEntryMutable(SlotTag);
    if (!Entry)
    {
        Entry = &EquipmentActors.AddDefaulted_GetRef();
        Entry->SlotTag = SlotTag;
    }

    /* 기존 액터 제거 */
    if (IsValid(Entry->Actor))
    {
        Entry->Actor->Destroy();
    }

    Entry->Actor = nullptr;
    Entry->ItemId = ItemId;

    /* AttachActor 속성이 없는 아이템은 액터 없이 ID만 지정된다 */
    if (const FROPItemProperty_AttachActor* AttachActorProperty = ItemData->GetItemProperty<FROPItemProperty_AttachActor>())
    {
        Entry->Actor = SpawnAndAttachActor(AttachActorProperty->ActorClass, AttachActorProperty->AttachSocketName);
        if (!Entry->Actor)
        {
            ROP_SUBLOG(LogROPItem, Warning, TEXT("Equipment Actor Spawn Fail : %s"), *ItemId.ToString());
        }
    }

    /* 숨김 구간 중에 바뀐 액터에도 숨김 상태 적용 */
    ApplyEquipmentActorHidden(*Entry);

    NotifyEquipmentActorChanged(SlotTag);

    return true;
}

void UROPEquipmentActorComponent::ClearEquipmentActor(const FGameplayTag& SlotTag)
{
    if (!HasAuthority())
    {
        return;
    }

    const int32 EntryIndex = EquipmentActors.IndexOfByPredicate([&SlotTag](const FROPEquipmentActorEntry& Entry)
    {
        return Entry.SlotTag.MatchesTagExact(SlotTag);
    });

    if (!EquipmentActors.IsValidIndex(EntryIndex))
    {
        return;
    }

    if (IsValid(EquipmentActors[EntryIndex].Actor))
    {
        EquipmentActors[EntryIndex].Actor->Destroy();
    }

    /* SlotTag가 배열 안의 값을 가리킬 수 있으므로 지우기 전에 복사해 둔다 */
    const FGameplayTag RemovedSlotTag = SlotTag;
    EquipmentActors.RemoveAt(EntryIndex);

    NotifyEquipmentActorChanged(RemovedSlotTag);
}

void UROPEquipmentActorComponent::ClearAllEquipmentActors()
{
    if (!HasAuthority())
    {
        return;
    }

    TArray<FGameplayTag> SlotTags;
    for (const FROPEquipmentActorEntry& Entry : EquipmentActors)
    {
        SlotTags.Add(Entry.SlotTag);
    }

    for (const FGameplayTag& SlotTag : SlotTags)
    {
        ClearEquipmentActor(SlotTag);
    }
}

void UROPEquipmentActorComponent::SetPendingReveal(const FGameplayTag& SlotTag, bool bPendingReveal)
{
    if (!HasAuthority() || !SlotTag.IsValid())
    {
        return;
    }

    FROPEquipmentActorEntry* Entry = FindEntryMutable(SlotTag);
    if (!Entry)
    {
        /* 끄는 요청인데 항목이 없으면 할 일이 없다 */
        if (!bPendingReveal)
        {
            return;
        }

        /* 아직 장비가 없는 종류면 표시만 가진 항목을 만들어 둔다 (곧 SetEquipmentActor가 채운다) */
        Entry = &EquipmentActors.AddDefaulted_GetRef();
        Entry->SlotTag = SlotTag;
    }

    if (Entry->bPendingReveal == bPendingReveal)
    {
        return;
    }

    Entry->bPendingReveal = bPendingReveal;
    ApplyEquipmentActorHidden(*Entry);
}

void UROPEquipmentActorComponent::SetWeaponSheathed(bool bSheathed)
{
    if (!HasAuthority() || bWeaponSheathed == bSheathed)
    {
        return;
    }

    bWeaponSheathed = bSheathed;
    HandleWeaponSheathedChanged();

    /* 넣고 꺼내는 동작과 시점이 맞도록 바로 보낸다 */
    GetOwner()->ForceNetUpdate();
}
#pragma endregion

#pragma region[Query Functions]
AActor* UROPEquipmentActorComponent::GetEquipmentActor(const FGameplayTag& SlotTag) const
{
    const FROPEquipmentActorEntry* Entry = FindEntry(SlotTag);
    return Entry ? Entry->Actor : nullptr;
}

FPrimaryAssetId UROPEquipmentActorComponent::GetEquipmentItemId(const FGameplayTag& SlotTag) const
{
    const FROPEquipmentActorEntry* Entry = FindEntry(SlotTag);
    return Entry ? Entry->ItemId : FPrimaryAssetId();
}
#pragma endregion

#pragma region[Local Functions]
void UROPEquipmentActorComponent::SetEquipmentActorHidden(const FGameplayTag& SlotTag, bool bHidden)
{
    if (!SlotTag.IsValid())
    {
        return;
    }

    int32& HiddenRequestCount = HiddenRequestCounts.FindOrAdd(SlotTag);
    HiddenRequestCount = FMath::Max(0, HiddenRequestCount + (bHidden ? 1 : -1));

    /* 서버 : 숨김 구간이 끝났으면 다른 클라이언트의 보이기 대기도 해제한다 */
    if (HiddenRequestCount == 0 && HasAuthority())
    {
        if (FROPEquipmentActorEntry* MutableEntry = FindEntryMutable(SlotTag))
        {
            MutableEntry->bPendingReveal = false;
        }
    }

    if (const FROPEquipmentActorEntry* Entry = FindEntry(SlotTag))
    {
        ApplyEquipmentActorHidden(*Entry);
    }
}

bool UROPEquipmentActorComponent::IsEquipmentActorHidden(const FGameplayTag& SlotTag) const
{
    const int32* HiddenRequestCount = HiddenRequestCounts.Find(SlotTag);
    return HiddenRequestCount && *HiddenRequestCount > 0;
}

void UROPEquipmentActorComponent::SetPredictedItem(const FGameplayTag& SlotTag, const FPrimaryAssetId& ItemId)
{
    if (!SlotTag.IsValid() || !ItemId.IsValid())
    {
        return;
    }

    /* 이미 그 아이템이 붙어 있으면 예측할 것이 없다 */
    const FROPEquipmentActorEntry* Entry = FindEntry(SlotTag);
    if (Entry && Entry->ItemId == ItemId)
    {
        PredictedItemIds.Remove(SlotTag);
    }
    else
    {
        PredictedItemIds.Add(SlotTag, ItemId);
    }

    if (Entry)
    {
        ApplyEquipmentActorHidden(*Entry);
    }
}

void UROPEquipmentActorComponent::ClearPredictedItem(const FGameplayTag& SlotTag)
{
    if (PredictedItemIds.Remove(SlotTag) <= 0)
    {
        return;
    }

    if (const FROPEquipmentActorEntry* Entry = FindEntry(SlotTag))
    {
        ApplyEquipmentActorHidden(*Entry);
    }
}
#pragma endregion

#pragma region[Member Functions]
bool UROPEquipmentActorComponent::HasAuthority() const
{
    const AActor* Owner = GetOwner();
    return Owner && Owner->HasAuthority();
}

const FROPEquipmentActorEntry* UROPEquipmentActorComponent::FindEntry(const FGameplayTag& SlotTag) const
{
    return EquipmentActors.FindByPredicate([&SlotTag](const FROPEquipmentActorEntry& Entry)
    {
        return Entry.SlotTag.MatchesTagExact(SlotTag);
    });
}

FROPEquipmentActorEntry* UROPEquipmentActorComponent::FindEntryMutable(const FGameplayTag& SlotTag)
{
    return EquipmentActors.FindByPredicate([&SlotTag](const FROPEquipmentActorEntry& Entry)
    {
        return Entry.SlotTag.MatchesTagExact(SlotTag);
    });
}

AActor* UROPEquipmentActorComponent::SpawnAndAttachActor(TSubclassOf<AActor> ActorClass, const FName& AttachSocketName)
{
    AActor* Owner = GetOwner();
    UWorld* World = GetWorld();
    if (!Owner || !World || !ActorClass)
    {
        return nullptr;
    }

    /* 붙일 대상 : 캐릭터 메시 (캐릭터가 아니면 첫 번째 스켈레탈 메시) */
    const ACharacter* OwnerCharacter = Cast<ACharacter>(Owner);
    USkeletalMeshComponent* AttachMesh = OwnerCharacter ? OwnerCharacter->GetMesh() : Owner->FindComponentByClass<USkeletalMeshComponent>();
    if (!AttachMesh)
    {
        return nullptr;
    }

    FActorSpawnParameters SpawnParameters;
    SpawnParameters.Owner = Owner;
    SpawnParameters.Instigator = Cast<APawn>(Owner);
    SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    AActor* SpawnedActor = World->SpawnActor<AActor>(ActorClass, Owner->GetActorTransform(), SpawnParameters);
    if (!SpawnedActor)
    {
        return nullptr;
    }

    if (!AttachSocketName.IsNone() && !AttachMesh->DoesSocketExist(AttachSocketName))
    {
        ROP_SUBLOG(LogROPItem, Warning, TEXT("Socket [%s] Not Found On [%s]"), *AttachSocketName.ToString(), *GetNameSafe(AttachMesh->GetSkeletalMeshAsset()));
    }

    SpawnedActor->AttachToComponent(AttachMesh, FAttachmentTransformRules::SnapToTargetIncludingScale, AttachSocketName);

    return SpawnedActor;
}

void UROPEquipmentActorComponent::NotifyEquipmentActorChanged(const FGameplayTag& SlotTag)
{
    const FPrimaryAssetId ItemId = GetEquipmentItemId(SlotTag);
    if (!ItemId.IsValid())
    {
        OnEquipmentActorChanged.Broadcast(SlotTag, ItemId, nullptr);
        return;
    }

    /* ItemData가 준비된 뒤에 알린다 (이미 로드돼 있으면 이 안에서 바로 불린다) */
    if (UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(this))
    {
        ItemSubsystem->RequestItemData(ItemId,
            FROPOnItemDataLoaded::CreateUObject(this, &ThisClass::OnEquipmentItemDataLoaded, SlotTag));
    }
}

void UROPEquipmentActorComponent::OnEquipmentItemDataLoaded(const FPrimaryAssetId& ItemId, const UROPItemData* ItemData, FGameplayTag SlotTag)
{
    /* 로드되는 사이에 그 종류의 장비가 또 바뀌었으면 무시 */
    if (GetEquipmentItemId(SlotTag) != ItemId)
    {
        return;
    }

    OnEquipmentActorChanged.Broadcast(SlotTag, ItemId, ItemData);
}

void UROPEquipmentActorComponent::OnRep_WeaponSheathed()
{
    HandleWeaponSheathedChanged();
}

void UROPEquipmentActorComponent::RefreshEquipmentActorsHidden() const
{
    for (const FROPEquipmentActorEntry& Entry : EquipmentActors)
    {
        ApplyEquipmentActorHidden(Entry);
    }
}

void UROPEquipmentActorComponent::HandleWeaponSheathedChanged()
{
    RefreshEquipmentActorsHidden();

    OnWeaponSheathedChanged.Broadcast(bWeaponSheathed);
}

void UROPEquipmentActorComponent::ApplyEquipmentActorHidden(const FROPEquipmentActorEntry& Entry) const
{
    if (!IsValid(Entry.Actor))
    {
        return;
    }

    /*
     * 로컬 숨김 요청(이 머신의 노티파이)이 있거나, 서버의 보이기 대기 표시가 켜져 있으면 숨긴다.
     * 조작 중인 캐릭터는 몽타주를 먼저 재생하므로(예측) 서버 표시를 따르면 늦게 보인다 → 로컬 요청만 따른다.
     */
    const bool bHiddenByServer = Entry.bPendingReveal && !IsOwnerLocallyControlled();

    /* 예측한 아이템과 다른 액터(= 곧 사라질 이전 장비)는 서버의 교체가 도착할 때까지 숨긴다 */
    const FPrimaryAssetId* PredictedItemId = PredictedItemIds.Find(Entry.SlotTag);
    const bool bStaleByPrediction = PredictedItemId && *PredictedItemId != Entry.ItemId;

    /* 무기를 넣고 있으면 양손 무기를 숨긴다 (리전암 등 다른 장비는 그대로) */
    const bool bWeaponSlot = Entry.SlotTag == ROPGameplayTags::Item_EquipmentSlots_Weapons || Entry.SlotTag == ROPGameplayTags::Item_EquipmentSlots_WeaponSub;
    const bool bHiddenBySheath = bWeaponSheathed && bWeaponSlot;

    /* 캐릭터 액터가 통째로 숨겨져 있으면 같이 숨긴다 (맵 이동 연출. 붙어 있는 액터는 엔진이 숨기지 않는다) */
    const bool bOwnerHidden = GetOwner() && GetOwner()->IsHidden();

    Entry.Actor->SetActorHiddenInGame(bOwnerHidden || bHiddenBySheath || IsEquipmentActorHidden(Entry.SlotTag) || bHiddenByServer || bStaleByPrediction);
}

bool UROPEquipmentActorComponent::IsOwnerLocallyControlled() const
{
    const APawn* OwnerPawn = Cast<APawn>(GetOwner());
    return OwnerPawn && OwnerPawn->IsLocallyControlled();
}

void UROPEquipmentActorComponent::OnRep_EquipmentActors(const TArray<FROPEquipmentActorEntry>& PreviousEquipmentActors)
{
    /* 새로 도착했거나 바뀐 액터, 서버의 보이기 대기 표시 변경에 맞춰 숨김 상태 적용 */
    for (const FROPEquipmentActorEntry& Entry : EquipmentActors)
    {
        /* 예측한 아이템이 실제로 도착했으면 예측 해제 */
        const FPrimaryAssetId* PredictedItemId = PredictedItemIds.Find(Entry.SlotTag);
        if (PredictedItemId && *PredictedItemId == Entry.ItemId)
        {
            PredictedItemIds.Remove(Entry.SlotTag);
        }

        ApplyEquipmentActorHidden(Entry);
    }

    /* 이전 값과 비교해 아이템이 바뀐 장비 종류만 통지한다 (액터 포인터만 늦게 도착한 경우는 통지하지 않는다) */
    TArray<FGameplayTag> ChangedSlotTags;

    for (const FROPEquipmentActorEntry& Entry : EquipmentActors)
    {
        const FROPEquipmentActorEntry* PreviousEntry = PreviousEquipmentActors.FindByPredicate([&Entry](const FROPEquipmentActorEntry& Previous)
        {
            return Previous.SlotTag.MatchesTagExact(Entry.SlotTag);
        });

        if (!PreviousEntry || PreviousEntry->ItemId != Entry.ItemId)
        {
            ChangedSlotTags.AddUnique(Entry.SlotTag);
        }
    }

    /* 없어진 장비 종류 */
    for (const FROPEquipmentActorEntry& PreviousEntry : PreviousEquipmentActors)
    {
        if (!FindEntry(PreviousEntry.SlotTag))
        {
            ChangedSlotTags.AddUnique(PreviousEntry.SlotTag);
        }
    }

    for (const FGameplayTag& SlotTag : ChangedSlotTags)
    {
        NotifyEquipmentActorChanged(SlotTag);
    }
}
#pragma endregion
