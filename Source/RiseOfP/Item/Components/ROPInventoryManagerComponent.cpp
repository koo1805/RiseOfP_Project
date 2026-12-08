// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPInventoryManagerComponent.h"
#include <Net/UnrealNetwork.h>
#include <Engine/World.h>
#include <GameFramework/GameStateBase.h>
#include <GameFramework/PlayerState.h>
#include <HAL/IConsoleManager.h>
#include <AbilitySystemGlobals.h>
#include <AbilitySystem/Component/ROPAbilitySystemComponent.h>
#include <Item/Data/ROPItemData.h>
#include <Item/Subsystem/ROPItemSubsystem.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

/* 콘솔 명령 : 명령을 입력한 월드의 모든 PlayerState 인벤토리를 로그로 출력 (클라이언트는 자기 것만 내용이 있다) */
static FAutoConsoleCommandWithWorld GROPDumpInventoryCommand(
    TEXT("ROP.DumpInventory"),
    TEXT("Dump inventory entries of every PlayerState in this world to the log."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
    {
        const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
        if (!GameState)
        {
            return;
        }

        for (const APlayerState* PlayerState : GameState->PlayerArray)
        {
            if (!PlayerState)
            {
                continue;
            }

            if (const UROPInventoryManagerComponent* Inventory = PlayerState->FindComponentByClass<UROPInventoryManagerComponent>())
            {
                Inventory->DumpInventory();
            }
        }
    }));

UROPInventoryManagerComponent::UROPInventoryManagerComponent()
{
    InventoryList.OwnerComponent = this;

    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UROPInventoryManagerComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    /* 인벤토리는 소유 클라이언트에게만 복제한다 */
    DOREPLIFETIME_CONDITION(ThisClass, InventoryList, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ThisClass, ActiveSlots, COND_OwnerOnly);
}

void UROPInventoryManagerComponent::BeginPlay()
{
    Super::BeginPlay();

    InventoryList.OwnerComponent = this;

    if (HasAuthority())
    {
        InitializeStartingItems();
    }
}

#pragma region[Server Functions]
int32 UROPInventoryManagerComponent::AddItem(const FPrimaryAssetId& ItemId, int32 Quantity)
{
    if (!HasAuthority() || Quantity <= 0)
    {
        return 0;
    }

    UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(this);
    const UROPItemData* ItemData = ItemSubsystem ? ItemSubsystem->LoadItemDataSync(ItemId) : nullptr;
    if (!ItemData)
    {
        UE_LOG(LogROPItem, Error, TEXT("[%s] Invalid ItemData : %s"), ANSI_TO_TCHAR(__FUNCTION__), *ItemId.ToString());
        return 0;
    }

    const int32 MaxStackCount = FMath::Max(1, ItemData->GetBasicInfo().MaxStackCount);
    int32 Remaining = Quantity;

    /* 기존 항목에 중첩 가능한 만큼 채우기 */
    for (FROPInventoryEntry& Entry : InventoryList.Entries)
    {
        if (Remaining <= 0)
        {
            break;
        }

        if (Entry.ItemId != ItemId || Entry.Quantity >= MaxStackCount)
        {
            continue;
        }

        const int32 AddCount = FMath::Min(Remaining, MaxStackCount - Entry.Quantity);
        Entry.Quantity += AddCount;
        Remaining -= AddCount;

        MarkEntryChanged(Entry);
    }

    /* 남은 수량은 새 항목으로 */
    while (Remaining > 0)
    {
        const int32 AddCount = FMath::Min(Remaining, MaxStackCount);
        Remaining -= AddCount;

        FROPInventoryEntry& NewEntry = InventoryList.Entries.AddDefaulted_GetRef();
        NewEntry.EntryId = FGuid::NewGuid();
        NewEntry.ItemId = ItemId;
        NewEntry.Quantity = AddCount;

        InventoryList.MarkItemDirty(NewEntry);
        HandleEntryAdded(NewEntry);
    }

    return Quantity;
}

int32 UROPInventoryManagerComponent::RemoveItem(const FGuid& EntryId, int32 Quantity)
{
    if (!HasAuthority() || Quantity <= 0)
    {
        return 0;
    }

    FROPInventoryEntry* Entry = FindEntryMutable(EntryId);
    if (!Entry)
    {
        return 0;
    }

    const int32 RemoveCount = FMath::Min(Quantity, Entry->Quantity);
    Entry->Quantity -= RemoveCount;

    if (Entry->Quantity > 0)
    {
        MarkEntryChanged(*Entry);
        return RemoveCount;
    }

    /* 수량이 0이면 항목 제거. 장착 중이면 먼저 해제 */
    if (Entry->IsEquipped())
    {
        UnequipItem(Entry->EquippedSlotTag);
    }

    const int32 EntryIndex = InventoryList.Entries.IndexOfByPredicate([&EntryId](const FROPInventoryEntry& Item)
    {
        return Item.EntryId == EntryId;
    });

    if (InventoryList.Entries.IsValidIndex(EntryIndex))
    {
        HandleEntryRemoved(InventoryList.Entries[EntryIndex]);

        InventoryList.Entries.RemoveAt(EntryIndex);
        InventoryList.MarkArrayDirty();
    }

    return RemoveCount;
}

bool UROPInventoryManagerComponent::EquipItem(const FGuid& EntryId, const FGameplayTag& SlotTag)
{
    if (!HasAuthority())
    {
        return false;
    }

    /* 사용 중인 장비 슬롯인지 확인 */
    if (!EquipmentSlots.Contains(SlotTag))
    {
        return false;
    }

    FROPInventoryEntry* Entry = FindEntryMutable(EntryId);
    if (!Entry)
    {
        return false;
    }

    /* 이미 그 슬롯에 장착됨 */
    if (Entry->EquippedSlotTag.MatchesTagExact(SlotTag))
    {
        return true;
    }

    /* 다른 슬롯에 장착 중인 아이템은 먼저 해제해야 한다 */
    if (Entry->IsEquipped())
    {
        return false;
    }

    /* 그 슬롯에 장착 가능한 아이템인지 확인 */
    UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(this);
    const UROPItemData* ItemData = ItemSubsystem ? ItemSubsystem->LoadItemDataSync(Entry->ItemId) : nullptr;
    const FROPItemProperty_Equippable* EquippableProperty = ItemData ? ItemData->GetItemProperty<FROPItemProperty_Equippable>() : nullptr;
    if (!EquippableProperty || !EquippableProperty->AllowedEquipmentSlots.HasTagExact(SlotTag))
    {
        return false;
    }

    /* 그 슬롯에 있던 아이템 해제 */
    UnequipItem(SlotTag);

    /* UnequipItem은 목록을 바꾸지 않으므로 Entry 포인터는 그대로 유효하다 */
    Entry->EquippedSlotTag = SlotTag;
    MarkEntryChanged(*Entry);

    HandleEquipped(*Entry);

    return true;
}

bool UROPInventoryManagerComponent::UnequipItem(const FGameplayTag& SlotTag)
{
    if (!HasAuthority())
    {
        return false;
    }

    FROPInventoryEntry* Entry = GetEquippedEntryMutable(SlotTag);
    if (!Entry)
    {
        return false;
    }

    const FGameplayTag PreviousSlotTag = Entry->EquippedSlotTag;
    Entry->EquippedSlotTag = FGameplayTag::EmptyTag;
    MarkEntryChanged(*Entry);

    HandleUnequipped(*Entry, PreviousSlotTag);

    return true;
}

bool UROPInventoryManagerComponent::SetActiveSlot(const FGameplayTag& NewSlotTag)
{
    if (!HasAuthority())
    {
        return false;
    }

    /* 사용 중인 장비 슬롯인지 확인 */
    if (!EquipmentSlots.Contains(NewSlotTag))
    {
        return false;
    }

    const FGameplayTag GroupTag = GetSlotGroupTag(NewSlotTag);
    if (!GroupTag.IsValid())
    {
        return false;
    }

    /* 그 묶음의 활성 슬롯 정보가 없으면 새로 만든다 */
    FROPActiveEquipmentSlot* ActiveSlot = ActiveSlots.FindByPredicate([&GroupTag](const FROPActiveEquipmentSlot& Item)
    {
        return Item.GroupTag.MatchesTagExact(GroupTag);
    });

    if (!ActiveSlot)
    {
        ActiveSlot = &ActiveSlots.AddDefaulted_GetRef();
        ActiveSlot->GroupTag = GroupTag;
    }

    if (ActiveSlot->SlotTag.MatchesTagExact(NewSlotTag))
    {
        return true;
    }

    const FGameplayTag PreviousSlotTag = ActiveSlot->SlotTag;
    ActiveSlot->SlotTag = NewSlotTag;

    /* 이전 활성 슬롯의 아이템은 비활성화, 새 활성 슬롯의 아이템은 활성화 효과 적용 */
    if (const FROPInventoryEntry* PreviousEntry = GetEquippedEntry(PreviousSlotTag))
    {
        ApplyDeactivateEffects(*PreviousEntry);
    }

    if (const FROPInventoryEntry* NewEntry = GetEquippedEntry(NewSlotTag))
    {
        ApplyActivateEffects(*NewEntry);
    }

    OnActiveSlotChanged.Broadcast(GroupTag, PreviousSlotTag, NewSlotTag);
    NotifyActiveItemChanged(GroupTag);

    return true;
}

bool UROPInventoryManagerComponent::SwitchToNextSlot(const FGameplayTag& GroupTag)
{
    if (!HasAuthority())
    {
        return false;
    }

    const FGameplayTag NextSlotTag = FindNextSlot(GroupTag);
    return NextSlotTag.IsValid() ? SetActiveSlot(NextSlotTag) : false;
}
#pragma endregion

#pragma region[Client Request Functions]
void UROPInventoryManagerComponent::RequestEquipItem(const FGuid& EntryId, const FGameplayTag& SlotTag)
{
    if (HasAuthority())
    {
        EquipItem(EntryId, SlotTag);
    }
    else
    {
        ServerRequestEquipItem(EntryId, SlotTag);
    }
}

void UROPInventoryManagerComponent::RequestUnequipItem(const FGameplayTag& SlotTag)
{
    if (HasAuthority())
    {
        UnequipItem(SlotTag);
    }
    else
    {
        ServerRequestUnequipItem(SlotTag);
    }
}

void UROPInventoryManagerComponent::ServerRequestEquipItem_Implementation(FGuid EntryId, FGameplayTag SlotTag)
{
    /* 소유 여부와 슬롯 검사는 EquipItem 안에서 한다 */
    EquipItem(EntryId, SlotTag);
}

void UROPInventoryManagerComponent::ServerRequestUnequipItem_Implementation(FGameplayTag SlotTag)
{
    UnequipItem(SlotTag);
}
#pragma endregion

#pragma region[Query Functions]
const FROPInventoryEntry* UROPInventoryManagerComponent::FindEntry(const FGuid& EntryId) const
{
    return InventoryList.Entries.FindByPredicate([&EntryId](const FROPInventoryEntry& Entry)
    {
        return Entry.EntryId == EntryId;
    });
}

const FROPInventoryEntry* UROPInventoryManagerComponent::GetEquippedEntry(const FGameplayTag& SlotTag) const
{
    if (!SlotTag.IsValid())
    {
        return nullptr;
    }

    return InventoryList.Entries.FindByPredicate([&SlotTag](const FROPInventoryEntry& Entry)
    {
        return Entry.EquippedSlotTag.MatchesTagExact(SlotTag);
    });
}

FGameplayTag UROPInventoryManagerComponent::GetSlotGroupTag(const FGameplayTag& SlotTag)
{
    return SlotTag.IsValid() ? SlotTag.RequestDirectParent() : FGameplayTag();
}

FGameplayTag UROPInventoryManagerComponent::GetActiveSlot(const FGameplayTag& GroupTag) const
{
    const FROPActiveEquipmentSlot* ActiveSlot = ActiveSlots.FindByPredicate([&GroupTag](const FROPActiveEquipmentSlot& Item)
    {
        return Item.GroupTag.MatchesTagExact(GroupTag);
    });

    return ActiveSlot ? ActiveSlot->SlotTag : FGameplayTag();
}

FGameplayTag UROPInventoryManagerComponent::FindNextSlot(const FGameplayTag& GroupTag) const
{
    /* 그 묶음에 속한 슬롯들 (EquipmentSlots에 적힌 순서) */
    TArray<FGameplayTag> GroupSlots;
    for (const FGameplayTag& SlotTag : EquipmentSlots)
    {
        if (GetSlotGroupTag(SlotTag).MatchesTagExact(GroupTag))
        {
            GroupSlots.Add(SlotTag);
        }
    }

    const int32 NumSlots = GroupSlots.Num();
    if (NumSlots == 0)
    {
        return FGameplayTag();
    }

    const int32 CurrentIndex = GroupSlots.IndexOfByKey(GetActiveSlot(GroupTag));

    /* 다음 슬롯부터 돌면서 아이템이 장착된 슬롯 찾기 (현재 슬롯 제외) */
    for (int32 Offset = 1; Offset < NumSlots; ++Offset)
    {
        const int32 NextIndex = (CurrentIndex + Offset + NumSlots) % NumSlots;
        if (GetEquippedEntry(GroupSlots[NextIndex]))
        {
            return GroupSlots[NextIndex];
        }
    }

    return FGameplayTag();
}

const FROPInventoryEntry* UROPInventoryManagerComponent::GetActiveEntry(const FGameplayTag& GroupTag) const
{
    return GetEquippedEntry(GetActiveSlot(GroupTag));
}

FPrimaryAssetId UROPInventoryManagerComponent::GetActiveItemId(const FGameplayTag& GroupTag) const
{
    const FROPInventoryEntry* ActiveEntry = GetActiveEntry(GroupTag);
    return ActiveEntry ? ActiveEntry->ItemId : FPrimaryAssetId();
}

int32 UROPInventoryManagerComponent::GetTotalQuantity(const FPrimaryAssetId& ItemId) const
{
    int32 Total = 0;
    for (const FROPInventoryEntry& Entry : InventoryList.Entries)
    {
        if (Entry.ItemId == ItemId)
        {
            Total += Entry.Quantity;
        }
    }

    return Total;
}

void UROPInventoryManagerComponent::DumpInventory() const
{
    ROP_SUBLOG(LogROPItem, Log, TEXT("Owner[%s] Entries[%d] ActiveSlots[%d]"),
        *GetNameSafe(GetOwner()), InventoryList.Entries.Num(), ActiveSlots.Num());

    for (const FROPActiveEquipmentSlot& ActiveSlot : ActiveSlots)
    {
        ROP_SUBLOG(LogROPItem, Log, TEXT("  ActiveSlot Group[%s] Slot[%s]"), *ActiveSlot.GroupTag.ToString(), *ActiveSlot.SlotTag.ToString());
    }

    for (const FROPInventoryEntry& Entry : InventoryList.Entries)
    {
        ROP_SUBLOG(LogROPItem, Log, TEXT("  Item[%s] Quantity[%d] Slot[%s] EntryId[%s]"),
            *Entry.ItemId.ToString(), Entry.Quantity, *Entry.EquippedSlotTag.ToString(), *Entry.EntryId.ToString());
    }
}
#pragma endregion

#pragma region[Member Functions]
bool UROPInventoryManagerComponent::HasAuthority() const
{
    const AActor* Owner = GetOwner();
    return Owner && Owner->HasAuthority();
}

void UROPInventoryManagerComponent::InitializeStartingItems()
{
    for (const FROPInitialItemEntry& InitialItem : InitialItems)
    {
        if (AddItem(InitialItem.ItemId, InitialItem.Quantity) <= 0)
        {
            continue;
        }

        if (!InitialItem.EquipSlotTag.IsValid())
        {
            continue;
        }

        /* 방금 추가한 아이템 중 장착되지 않은 항목을 지정 슬롯에 장착 */
        const FROPInventoryEntry* EquipTarget = InventoryList.Entries.FindByPredicate([&InitialItem](const FROPInventoryEntry& Entry)
        {
            return Entry.ItemId == InitialItem.ItemId && !Entry.IsEquipped();
        });

        if (!EquipTarget || !EquipItem(EquipTarget->EntryId, InitialItem.EquipSlotTag))
        {
            UE_LOG(LogROPItem, Warning, TEXT("[%s] Initial Equip Fail : %s -> %s"), ANSI_TO_TCHAR(__FUNCTION__),
                *InitialItem.ItemId.ToString(), *InitialItem.EquipSlotTag.ToString());
        }
    }

    /* 지정된 초기 활성 슬롯 적용 */
    for (const FGameplayTag& InitialActiveSlot : InitialActiveSlots)
    {
        if (!SetActiveSlot(InitialActiveSlot))
        {
            UE_LOG(LogROPItem, Warning, TEXT("[%s] Initial Active Slot Fail : %s"), ANSI_TO_TCHAR(__FUNCTION__), *InitialActiveSlot.ToString());
        }
    }

    /* 활성 슬롯이 지정되지 않은 묶음은 그 묶음의 첫 슬롯을 활성화 */
    for (const FGameplayTag& SlotTag : EquipmentSlots)
    {
        if (!GetActiveSlot(GetSlotGroupTag(SlotTag)).IsValid())
        {
            SetActiveSlot(SlotTag);
        }
    }

    /* 서버 쪽 초기 구성 결과 확인용 */
    DumpInventory();
}

FROPInventoryEntry* UROPInventoryManagerComponent::FindEntryMutable(const FGuid& EntryId)
{
    return InventoryList.Entries.FindByPredicate([&EntryId](const FROPInventoryEntry& Entry)
    {
        return Entry.EntryId == EntryId;
    });
}

FROPInventoryEntry* UROPInventoryManagerComponent::GetEquippedEntryMutable(const FGameplayTag& SlotTag)
{
    if (!SlotTag.IsValid())
    {
        return nullptr;
    }

    return InventoryList.Entries.FindByPredicate([&SlotTag](const FROPInventoryEntry& Entry)
    {
        return Entry.EquippedSlotTag.MatchesTagExact(SlotTag);
    });
}

void UROPInventoryManagerComponent::MarkEntryChanged(FROPInventoryEntry& Entry)
{
    InventoryList.MarkItemDirty(Entry);
    HandleEntryChanged(Entry);
}

void UROPInventoryManagerComponent::HandleEquipped(const FROPInventoryEntry& Entry)
{
    UROPAbilitySystemComponent* AbilitySystemComponent = GetOwnerAbilitySystemComponent();
    const UROPItemData* ItemData = LoadItemData(Entry.ItemId);

    /* 장착 효과 (슬롯에 있는 동안 유지) */
    ItemEffectApplier.Apply(AbilitySystemComponent, Entry.EntryId, ItemData, EROPItemPropertyTrigger::OnEquip);

    /* 묶음의 활성 슬롯에 장착했으면 활성화 효과도 적용하고, 그 묶음의 활성 아이템이 바뀐 것을 알린다 */
    const FGameplayTag GroupTag = GetSlotGroupTag(Entry.EquippedSlotTag);
    if (GetActiveSlot(GroupTag).MatchesTagExact(Entry.EquippedSlotTag))
    {
        ApplyActivateEffects(Entry);
        NotifyActiveItemChanged(GroupTag);
    }
}

void UROPInventoryManagerComponent::HandleUnequipped(const FROPInventoryEntry& Entry, const FGameplayTag& PreviousSlotTag)
{
    UROPAbilitySystemComponent* AbilitySystemComponent = GetOwnerAbilitySystemComponent();
    const UROPItemData* ItemData = LoadItemData(Entry.ItemId);

    /* 묶음의 활성 슬롯에서 해제했으면 활성화 효과부터 걷는다 */
    const FGameplayTag GroupTag = GetSlotGroupTag(PreviousSlotTag);
    const bool bWasActive = GetActiveSlot(GroupTag).MatchesTagExact(PreviousSlotTag);
    if (bWasActive)
    {
        ApplyDeactivateEffects(Entry);
    }

    /* 장착 효과 제거 + 해제 순간 효과 */
    ItemEffectApplier.Remove(AbilitySystemComponent, Entry.EntryId, EROPItemPropertyTrigger::OnEquip);
    ItemEffectApplier.ApplyInstant(AbilitySystemComponent, ItemData, EROPItemPropertyTrigger::OnUnequip);

    /* 그 묶음의 활성 아이템이 없어진 것을 알린다 */
    if (bWasActive)
    {
        NotifyActiveItemChanged(GroupTag);
    }
}

void UROPInventoryManagerComponent::ApplyActivateEffects(const FROPInventoryEntry& Entry)
{
    ItemEffectApplier.Apply(GetOwnerAbilitySystemComponent(), Entry.EntryId, LoadItemData(Entry.ItemId), EROPItemPropertyTrigger::OnActivate);
}

void UROPInventoryManagerComponent::ApplyDeactivateEffects(const FROPInventoryEntry& Entry)
{
    UROPAbilitySystemComponent* AbilitySystemComponent = GetOwnerAbilitySystemComponent();

    /* 활성화 때 적용한 것을 걷고, 비활성화 순간 효과를 적용 */
    ItemEffectApplier.Remove(AbilitySystemComponent, Entry.EntryId, EROPItemPropertyTrigger::OnActivate);
    ItemEffectApplier.ApplyInstant(AbilitySystemComponent, LoadItemData(Entry.ItemId), EROPItemPropertyTrigger::OnDeactive);
}

UROPAbilitySystemComponent* UROPInventoryManagerComponent::GetOwnerAbilitySystemComponent() const
{
    /* 플레이어의 AbilitySystemComponent는 인벤토리와 같은 PlayerState에 있다 */
    return Cast<UROPAbilitySystemComponent>(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()));
}

const UROPItemData* UROPInventoryManagerComponent::LoadItemData(const FPrimaryAssetId& ItemId) const
{
    UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(this);
    return ItemSubsystem ? ItemSubsystem->LoadItemDataSync(ItemId) : nullptr;
}

void UROPInventoryManagerComponent::NotifyActiveItemChanged(const FGameplayTag& GroupTag)
{
    OnActiveEquipmentItemChanged.Broadcast(GroupTag, GetActiveItemId(GroupTag));
}

void UROPInventoryManagerComponent::HandleEntryAdded(const FROPInventoryEntry& Entry)
{
    /* 클라이언트 : 새로 받은 아이템의 ItemData를 미리 로드해 둔다 (UI 표시용) */
    if (!HasAuthority())
    {
        if (UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(this))
        {
            ItemSubsystem->RequestItemData(Entry.ItemId, FROPOnItemDataLoaded());
        }
    }

    OnInventoryEntryAdded.Broadcast(Entry);
}

void UROPInventoryManagerComponent::HandleEntryRemoved(const FROPInventoryEntry& Entry)
{
    OnInventoryEntryRemoved.Broadcast(Entry);
}

void UROPInventoryManagerComponent::HandleEntryChanged(const FROPInventoryEntry& Entry)
{
    OnInventoryEntryChanged.Broadcast(Entry);
}

void UROPInventoryManagerComponent::OnRep_ActiveSlots(const TArray<FROPActiveEquipmentSlot>& PreviousActiveSlots)
{
    /* 이전 값과 비교해 활성 슬롯이 바뀐 묶음만 통지한다 */
    for (const FROPActiveEquipmentSlot& ActiveSlot : ActiveSlots)
    {
        const FROPActiveEquipmentSlot* PreviousActiveSlot = PreviousActiveSlots.FindByPredicate([&ActiveSlot](const FROPActiveEquipmentSlot& Previous)
        {
            return Previous.GroupTag.MatchesTagExact(ActiveSlot.GroupTag);
        });

        const FGameplayTag PreviousSlotTag = PreviousActiveSlot ? PreviousActiveSlot->SlotTag : FGameplayTag();
        if (!PreviousSlotTag.MatchesTagExact(ActiveSlot.SlotTag))
        {
            OnActiveSlotChanged.Broadcast(ActiveSlot.GroupTag, PreviousSlotTag, ActiveSlot.SlotTag);
        }
    }
}
#pragma endregion
