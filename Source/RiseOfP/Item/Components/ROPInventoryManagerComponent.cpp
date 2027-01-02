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

namespace ROPInventory
{
    /* 기본 아이템인지 (Item.Categories.Consumable.Basic 하위).
     * 기본 아이템은 수량 0이어도 항목을 유지하고, 창고에 보관하지 않는다 */
    static bool IsBasicItem(const FROPItemBasicInfo& BasicInfo)
    {
        return BasicInfo.ItemCategory.MatchesTag(ROPGameplayTags::Item_Categories_Consumable_Basic);
    }
}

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

/* 내구도 로그 (서버) */
static TAutoConsoleVariable<int32> CVarROPDebugDurability(
    TEXT("ROP.Debug.Durability"),
    0,
    TEXT("1 : 무기 내구도가 바뀔 때 로그를 남긴다 (서버)"));

UROPInventoryManagerComponent::UROPInventoryManagerComponent()
{
    InventoryList.OwnerComponent = this;

    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
    
    QuickSlotRootTag = ROPGameplayTags::Item_EquipmentSlots_QuickSlots;
    InitialQuickSlotGroup = ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots;
}

void UROPInventoryManagerComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    /* 인벤토리는 소유 클라이언트에게만 복제한다 */
    DOREPLIFETIME_CONDITION(ThisClass, InventoryList, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ThisClass, ActiveSlots, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ThisClass, QuickSlotRequestId, COND_OwnerOnly);
}

void UROPInventoryManagerComponent::BeginPlay()
{
    Super::BeginPlay();

    InventoryList.OwnerComponent = this;

    if (HasAuthority())
    {
        /* 이전 맵에서 넘어온 인벤토리가 있으면 복원한다. 처음 접속했을 때 무엇으로 시작할지는 게임모드가 정한다 (UROPPlayerSaveComponent) */
        if (bHasTravelInventory)
        {
            RestoreTravelInventory();
        }
        else if (bStartingItemsRequested)
        {
            InitializeStartingItems();
        }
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

    const FROPItemBasicInfo& BasicInfo = ItemData->GetBasicInfo();

    /* 새 항목 생성 (서버: 복제 표시 + 추가 통지) */
    auto AddNewEntry = [this, &ItemId](int32 BagQuantity, int32 StorageQuantity)
    {
        FROPInventoryEntry& NewEntry = InventoryList.Entries.AddDefaulted_GetRef();
        NewEntry.EntryId = FGuid::NewGuid();
        NewEntry.ItemId = ItemId;
        NewEntry.Quantity = BagQuantity;
        NewEntry.StorageQuantity = StorageQuantity;

        InventoryList.MarkItemDirty(NewEntry);
        HandleEntryAdded(NewEntry);
    };

    switch (BasicInfo.StackType)
    {
        case EROPItemStackType::Instance:
        {
            /* 개체별 : 하나마다 새 항목. 창고로 가지 않는다 */
            for (int32 Count = 0; Count < Quantity; ++Count)
            {
                AddNewEntry(1, 0);
            }
    
            return Quantity;
        }
    
        case EROPItemStackType::Unique:
        {
            /* 단일 보유 : 이미 있으면 추가하지 않는다 (재사용 아이템은 수량이 줄지 않으므로 항상 1) */
            if (FindEntryByItemId(ItemId))
            {
                return 0;
            }
    
            AddNewEntry(1, 0);
            return 1;
        }
    
    case EROPItemStackType::Stackable:
    default:
        {
            /* 겹침 : 가방 항목은 ItemId당 하나. 최대치까지 가방에, 남는 수량은 같은 항목의 창고 수량으로.
               기본 아이템은 창고에 보관하지 않는다 : 가방에 들어가지 않는 수량은 버린다 (정상 획득으로는 생기지 않는 방어) */
            const int32 MaxStackCount = FMath::Max(1, BasicInfo.MaxStackCount);
            const bool bCanStore = !ROPInventory::IsBasicItem(BasicInfo);

            FROPInventoryEntry* Entry = FindEntryByItemIdMutable(ItemId);

            /* 가방에 남은 자리 (항목이 없으면 최대치 전부, 최대치가 줄어 이미 넘친 경우는 0) */
            const int32 CurrentBag = Entry ? Entry->Quantity : 0;
            const int32 BagCount = FMath::Clamp(MaxStackCount - CurrentBag, 0, Quantity);
            const int32 StorageCount = bCanStore ? Quantity - BagCount : 0;
            const int32 AddedCount = BagCount + StorageCount;

            if (AddedCount < Quantity)
            {
                UE_LOG(LogROPItem, Warning, TEXT("[%s] %s : 창고에 보관할 수 없는 아이템이 최대 수량(%d)을 넘어 %d개를 버렸습니다"),
                    ANSI_TO_TCHAR(__FUNCTION__), *ItemId.ToString(), MaxStackCount, Quantity - AddedCount);
            }

            if (AddedCount <= 0)
            {
                return 0;
            }

            if (!Entry)
            {
                AddNewEntry(BagCount, StorageCount);
                return AddedCount;
            }

            Entry->Quantity += BagCount;
            Entry->StorageQuantity += StorageCount;

            MarkEntryChanged(*Entry);
            return AddedCount;
        }
    }
}

bool UROPInventoryManagerComponent::GrantItems(const TArray<FROPDropItem>& Items)
{
    if (!HasAuthority())
    {
        return false;
    }

    TArray<FROPDropItem> AcquiredItems;
    for (const FROPDropItem& Item : Items)
    {
        /* 이미 가진 Unique, 가득 찬 기본 소모품은 0이 반환된다 → 알리지 않는다 */
        const int32 AddedQuantity = AddItem(Item.ItemId, Item.Quantity);
        if (AddedQuantity <= 0)
        {
            continue;
        }

        FROPDropItem& AcquiredItem = AcquiredItems.AddDefaulted_GetRef();
        AcquiredItem.ItemId = Item.ItemId;
        AcquiredItem.Quantity = AddedQuantity;
    }

    if (AcquiredItems.IsEmpty())
    {
        return false;
    }
    
    ClientNotifyItemsAcquired(AcquiredItems);
    return true;
}

bool UROPInventoryManagerComponent::CanGrantAnyItem(const TArray<FROPDropItem>& Items) const
{
    UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(this);
    if (!HasAuthority() || !ItemSubsystem)
    {
        return false;
    }

    for (const FROPDropItem& Item : Items)
    {
        const UROPItemData* ItemData = Item.Quantity > 0 ? ItemSubsystem->LoadItemDataSync(Item.ItemId) : nullptr;
        if (!ItemData)
        {
            continue;
        }

        const FROPItemBasicInfo& BasicInfo = ItemData->GetBasicInfo();
        const FROPInventoryEntry* Entry = FindEntryByItemId(Item.ItemId);

        bool bCanAdd = true;
        switch (BasicInfo.StackType)
        {
        case EROPItemStackType::Instance:
            break;

        case EROPItemStackType::Unique:
            bCanAdd = Entry == nullptr;
            break;

        case EROPItemStackType::Stackable:
        default:
            /* 기본 아이템만 창고로 넘어가지 않으므로 가방에 자리가 있어야 한다 */
            bCanAdd = !ROPInventory::IsBasicItem(BasicInfo)
                || !Entry
                || Entry->Quantity < FMath::Max(1, BasicInfo.MaxStackCount);
            break;
        }

        if (bCanAdd)
        {
            return true;
        }
    }

    return false;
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

    /* 수량이 남았거나, 0이어도 남겨야 하는 항목(창고 수량 / 기본 아이템)은 값만 갱신.
       장착도 유지한다 → 벨트에 흐리게 남고, 다시 얻으면 같은 칸에 채워진다 */
    if (Entry->Quantity > 0 || ShouldKeepEmptyEntry(*Entry))
    {
        MarkEntryChanged(*Entry);
        return RemoveCount;
    }
    
    /* 가방과 창고 모두 0이고 기본 아이템도 아니면 항목 제거. 장착 중이면 먼저 해제 */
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
    
    /* 그 슬롯에 장착 가능한 아이템인지 확인 (해제하기 전에 검사해야 실패해도 기존 장착이 유지된다) */
    const UROPItemData* ItemData = LoadItemData(Entry->ItemId);
    const FROPItemProperty_Equippable* EquippableProperty = ItemData ? ItemData->GetItemProperty<FROPItemProperty_Equippable>() : nullptr;
    if (!EquippableProperty || !EquippableProperty->AllowedEquipmentSlots.HasTagExact(SlotTag))
    {
        return false;
    }

    const FGameplayTag PreviousSlotTag = Entry->EquippedSlotTag;
    const FROPInventoryEntry* ReplacedEntry = GetEquippedEntry(SlotTag);
    const FGuid ReplacedEntryId = ReplacedEntry ? ReplacedEntry->EntryId : FGuid();

    /* 다른 슬롯에 있었으면 거기서 빼고, 대상 슬롯에 있던 아이템도 해제 */
    UnequipItem(PreviousSlotTag);
    UnequipItem(SlotTag);

    /* UnequipItem은 목록을 바꾸지 않으므로 Entry 포인터는 그대로 유효하다 */
    Entry->EquippedSlotTag = SlotTag;
    MarkEntryChanged(*Entry);

    HandleEquipped(*Entry);
    EnsureActiveQuickSlot(GetSlotGroupTag(SlotTag));
    EnsureActiveQuickSlot(GetSlotGroupTag(PreviousSlotTag));

    /* 목록이 바뀔 수 있으므로 마지막에. 이 뒤로 Entry를 쓰지 않는다 */
    RemoveDepletedEntry(ReplacedEntryId);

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

bool UROPInventoryManagerComponent::UseItem(const FGuid& EntryId, int32 Quantity)
{
    /* 가지고 있고 수량이 충분한 항목인지 (인벤토리 메뉴에서도 쓰므로 장착 여부는 보지 않는다) */
    const FROPInventoryEntry* Entry = FindEntry(EntryId);
    if (!HasAuthority() || !Entry || Quantity <= 0 || Entry->Quantity < Quantity)
    {
        return false;
    }

    /* 사용 아이템만. 장착 여부를 보지 않으므로 무기 등이 소모되지 않게 막는다 */
    const UROPItemData* ItemData = LoadItemData(Entry->ItemId);
    if (!ItemData || !ItemData->GetItemProperty<FROPItemProperty_SlotItem>())
    {
        return false;
    }

    /* 사용 순간 효과 (회복 등) */
    ItemEffectApplier.ApplyInstant(GetOwnerAbilitySystemComponent(), ItemData, EROPItemPropertyTrigger::OnUse);

    if (!IsItemConsumedOnUse(ItemData))
    {
        return true;
    }

    /* 수량 감소 (Entry는 이 뒤로 무효일 수 있으므로 묶음을 먼저 꺼낸다. 장착하지 않았으면 빈 태그) */
    const FGameplayTag GroupTag = GetSlotGroupTag(Entry->EquippedSlotTag);
    RemoveItem(EntryId, Quantity);

    /* 장착한 아이템을 써서 활성 슬롯이 비었으면 묶음 안 다음 아이템으로. 다음이 없으면 빈 슬롯 그대로 */
    if (GroupTag.IsValid() && !GetActiveEntry(GroupTag))
    {
        SwitchToNextSlot(GroupTag);
    }

    return true;
}

bool UROPInventoryManagerComponent::BeginUseItem(const FGuid& EntryId)
{
    const FROPInventoryEntry* Entry = FindEntry(EntryId);
    if (!HasAuthority() || !Entry || Entry->Quantity <= 0
        || !Entry->EquippedSlotTag.MatchesTag(QuickSlotRootTag))
    {
        return false;
    }

    /* OnUse 효과를 지속 적용 (Infinite + Period GE 등). 핸들은 항목별로 보관했다가 EndUseItem에서 제거한다 */
    ItemEffectApplier.Apply(GetOwnerAbilitySystemComponent(), EntryId, LoadItemData(Entry->ItemId), EROPItemPropertyTrigger::OnUse);

    return true;
}

void UROPInventoryManagerComponent::EndUseItem(const FGuid& EntryId, bool bConsume)
{
    if (!HasAuthority())
    {
        return;
    }

    /* 사용 중에 해제 / 제거됐으면 HandleUnequipped에서 이미 걷혔다 (Remove는 없으면 아무것도 안 한다) */
    ItemEffectApplier.Remove(GetOwnerAbilitySystemComponent(), EntryId, EROPItemPropertyTrigger::OnUse);

    const FROPInventoryEntry* Entry = FindEntry(EntryId);
    if (!bConsume || !Entry)
    {
        return;
    }
    
    const UROPItemData* ItemData = LoadItemData(Entry->ItemId);
    if (!IsItemConsumedOnUse(ItemData))
    {
        return;
    }


    /* UseItem과 같은 순서 : 묶음을 먼저 꺼내고 → 소모 → 활성 슬롯이 비었으면 다음 아이템으로 */
    const FGameplayTag GroupTag = GetSlotGroupTag(Entry->EquippedSlotTag);
    RemoveItem(EntryId, 1);

    if (!GetActiveEntry(GroupTag))
    {
        SwitchToNextSlot(GroupTag);
    }
}

bool UROPInventoryManagerComponent::SwitchQuickSlotGroup(const FGameplayTag& GroupTag)
{
    /* 퀵슬롯 묶음(루트의 바로 아래)인지. 빈 태그면 GetSlotGroupTag도 빈 태그라 false */
    if (!HasAuthority() || !GetSlotGroupTag(GroupTag).MatchesTagExact(QuickSlotRootTag))
    {
        return false;
    }

    /* 이미 선택된 묶음 → 묶음 안 다음 장착 슬롯 (빈 슬롯은 FindNextSlot이 건너뛴다) */
    if (GetActiveSlot(QuickSlotRootTag).MatchesTagExact(GroupTag))
    {
        return SwitchToNextSlot(GroupTag);
    }

    /* 다른 묶음 → ActiveSlots의 퀵슬롯 루트 항목 = 선택 묶음. 하위 묶음의 활성 슬롯(마지막으로 보던 슬롯)은 그대로다.
       SetActiveSlot은 EquipmentSlots에 있는 슬롯만 받고 장착 효과 / 장비 액터를 다루므로 쓰지 않고 직접 넣는다
       그 묶음의 슬롯이 비어 있으면 빈 슬롯으로 보이고 사용 어빌리티는 발동하지 않는다 */
    FROPActiveEquipmentSlot* SelectionSlot = ActiveSlots.FindByPredicate([this](const FROPActiveEquipmentSlot& Item)
    {
        return Item.GroupTag.MatchesTagExact(QuickSlotRootTag);
    });

    if (!SelectionSlot)
    {
        SelectionSlot = &ActiveSlots.AddDefaulted_GetRef();
        SelectionSlot->GroupTag = QuickSlotRootTag;
    }

    SelectionSlot->SlotTag = GroupTag;
    SetSelectedQuickSlotGroup(GroupTag);

    return true;
}

void UROPInventoryManagerComponent::ConsumeActiveWeaponDurability(float Amount, const TCHAR* Reason)
{
    if (Amount > 0.f)
    {
        ChangeActiveWeaponDurability(-Amount, Reason);
    }
}

void UROPInventoryManagerComponent::RepairActiveWeaponDurability(float Amount, const TCHAR* Reason)
{
    if (Amount > 0.f)
    {
        ChangeActiveWeaponDurability(Amount, Reason);
    }
}

void UROPInventoryManagerComponent::CopyFrom(const UROPInventoryManagerComponent* Other)
{
    /* 활성 슬롯이 없으면 이전 인벤토리가 구성되기 전이다 → 넘겨받을 것이 없다 (게임모드가 초기 아이템으로 구성한다) */
    if (!HasAuthority() || !Other || Other == this || Other->ActiveSlots.IsEmpty())
    {
        return;
    }

    TravelEntries = Other->InventoryList.Entries;
    for (FROPInventoryEntry& Entry : TravelEntries)
    {
        Entry.RemoveMapStates();
    }
    TravelActiveSlots = Other->ActiveSlots;
    bHasTravelInventory = true;

    /* 늦게 로딩된 클라이언트는 BeginPlay가 이미 끝났다 → 바로 교체. 아니면 BeginPlay에서 복원 */
    if (HasBegunPlay())
    {
        RestoreTravelInventory();
    }
}

void UROPInventoryManagerComponent::SetupStartingItems()
{
    if (!HasAuthority() || HasInventoryData())
    {
        return;
    }

    if (!HasBegunPlay())
    {
        bStartingItemsRequested = true;
        return;
    }

    InitializeStartingItems();
}

bool UROPInventoryManagerComponent::RestoreSavedInventory(const TArray<FROPInventoryEntry>& SavedEntries, const TArray<FROPActiveEquipmentSlot>& SavedActiveSlots, bool bRefill)
{
    if (!HasAuthority() || !HasBegunPlay())
    {
        return false;
    }

    /* 장착 슬롯 검사 : 지금 쓰는 슬롯이고, 그 아이템을 장착할 수 있고, 한 슬롯에 하나만 */
    TArray<FROPInventoryEntry> NewEntries = SavedEntries;
    FGameplayTagContainer UsedSlots;
    for (FROPInventoryEntry& Entry : NewEntries)
    {
        if (!Entry.IsEquipped())
        {
            continue;
        }

        const UROPItemData* ItemData = LoadItemData(Entry.ItemId);
        const FROPItemProperty_Equippable* EquippableProperty = ItemData ? ItemData->GetItemProperty<FROPItemProperty_Equippable>() : nullptr;
        if (!EquipmentSlots.Contains(Entry.EquippedSlotTag)
            || !EquippableProperty || !EquippableProperty->AllowedEquipmentSlots.HasTagExact(Entry.EquippedSlotTag)
            || UsedSlots.HasTagExact(Entry.EquippedSlotTag))
        {
            UE_LOG(LogROPItem, Warning, TEXT("[%s] Unequipped invalid slot : %s -> %s"), ANSI_TO_TCHAR(__FUNCTION__),
                *Entry.ItemId.ToString(), *Entry.EquippedSlotTag.ToString());
            Entry.EquippedSlotTag = FGameplayTag();
            continue;
        }

        UsedSlots.AddTag(Entry.EquippedSlotTag);
    }

    /* 활성 슬롯 검사 : 지금 쓰는 슬롯(선택 묶음 항목은 지금 쓰는 퀵슬롯 묶음)만 남긴다 */
    TArray<FROPActiveEquipmentSlot> NewActiveSlots;
    auto AddActiveSlot = [&NewActiveSlots](const FGameplayTag& GroupTag, const FGameplayTag& SlotTag)
    {
        const bool bExists = NewActiveSlots.ContainsByPredicate([&GroupTag](const FROPActiveEquipmentSlot& Item)
        {
            return Item.GroupTag.MatchesTagExact(GroupTag);
        });

        if (!bExists)
        {
            FROPActiveEquipmentSlot& NewSlot = NewActiveSlots.AddDefaulted_GetRef();
            NewSlot.GroupTag = GroupTag;
            NewSlot.SlotTag = SlotTag;
        }
    };

    for (const FROPActiveEquipmentSlot& ActiveSlot : SavedActiveSlots)
    {
        TArray<FGameplayTag> GroupSlots;
        const bool bSelectedGroup = ActiveSlot.GroupTag.MatchesTagExact(QuickSlotRootTag);
        GetGroupSlots(bSelectedGroup ? ActiveSlot.SlotTag : ActiveSlot.GroupTag, GroupSlots);

        const bool bValid = bSelectedGroup
            ? !GroupSlots.IsEmpty() && GetSlotGroupTag(ActiveSlot.SlotTag).MatchesTagExact(QuickSlotRootTag)
            : GroupSlots.Contains(ActiveSlot.SlotTag);
        if (bValid)
        {
            AddActiveSlot(ActiveSlot.GroupTag, ActiveSlot.SlotTag);
        }
    }

    /* 저장한 뒤에 새로 생긴 묶음 등 빠진 것을 채운다 */
    for (const FGameplayTag& SlotTag : EquipmentSlots)
    {
        AddActiveSlot(GetSlotGroupTag(SlotTag), SlotTag);
    }
    AddActiveSlot(QuickSlotRootTag, InitialQuickSlotGroup);

    /* 맵 이동과 같은 방법으로 교체 */
    const TArray<FROPActiveEquipmentSlot> PreviousActiveSlots = ActiveSlots;
    TravelEntries = MoveTemp(NewEntries);
    TravelActiveSlots = MoveTemp(NewActiveSlots);
    bHasTravelInventory = true;
    RestoreTravelInventory(bRefill);

    /* 교체 후 활성 아이템이 없는 묶음은 따로 알려야 캐릭터가 들고 있던 장비 액터가 사라진다 */
    for (const FROPActiveEquipmentSlot& PreviousSlot : PreviousActiveSlots)
    {
        if (!PreviousSlot.GroupTag.MatchesTagExact(QuickSlotRootTag) && !GetActiveEntry(PreviousSlot.GroupTag))
        {
            NotifyActiveItemChanged(PreviousSlot.GroupTag);
        }
    }

    return true;
}

bool UROPInventoryManagerComponent::GrantMissingStartingCostumes()
{
    /* 구성되기 전이면 시작 아이템 지급이나 복원이 처리한다 */
    if (!HasAuthority() || ActiveSlots.IsEmpty())
    {
        return false;
    }

    bool bChanged = false;
    for (const FROPInitialItemEntry& InitialItem : InitialItems)
    {
        const UROPItemData* ItemData = LoadItemData(InitialItem.ItemId);
        if (!ItemData || !ItemData->GetBasicInfo().ItemCategory.MatchesTag(ROPGameplayTags::Item_Categories_Equipment_Costume))
        {
            continue;
        }

        /* 의상은 단일 보유라 이미 있으면 0을 돌려준다 */
        const bool bGranted = AddItem(InitialItem.ItemId, InitialItem.Quantity) > 0;
        bChanged |= bGranted;

        /* 입고 있는 의상은 바꾸지 않는다 */
        const FGameplayTag& SlotTag = InitialItem.EquipSlotTag;
        if (!SlotTag.IsValid() || GetEquippedEntry(SlotTag))
        {
            continue;
        }

        /* 이미 가진 모자·안경은 일부러 벗은 것일 수 있으므로 다시 씌우지 않는다. 옷 칸은 비워 둘 수 없다 */
        if (!bGranted && !SlotTag.MatchesTag(ROPGameplayTags::Item_EquipmentSlots_Costume_Body))
        {
            continue;
        }

        const FROPInventoryEntry* Entry = FindEntryByItemId(InitialItem.ItemId);
        if (Entry && EquipItem(Entry->EntryId, SlotTag))
        {
            bChanged = true;
        }
        else
        {
            UE_LOG(LogROPItem, Warning, TEXT("[%s] Starting costume equip fail : %s -> %s"), ANSI_TO_TCHAR(__FUNCTION__),
                *InitialItem.ItemId.ToString(), *SlotTag.ToString());
        }
    }

    return bChanged;
}
#pragma endregion

#pragma region[Client Request Functions]
void UROPInventoryManagerComponent::RequestEquipItem(const FGuid& EntryId, const FGameplayTag& SlotTag)
{
    if (!AcceptsSlotRequest(SlotTag))
    {
        return;
    }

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
    /* 서버 RPC도 이 함수를 거치므로 클라이언트와 서버가 모두 검사한다 */
    if (!AcceptsSlotRequest(SlotTag) || !CanUnequipSlot(SlotTag))
    {
        return;
    }

    if (!HasAuthority())
    {
        ServerRequestUnequipItem(SlotTag);
        return;
    }

    const FROPInventoryEntry* Entry = GetEquippedEntry(SlotTag);
    const FGuid EntryId = Entry ? Entry->EntryId : FGuid();

    UnequipItem(SlotTag);
    EnsureActiveQuickSlot(GetSlotGroupTag(SlotTag));
    RemoveDepletedEntry(EntryId);
}

void UROPInventoryManagerComponent::RequestSwitchQuickSlotGroup(const FGameplayTag& GroupTag)
{
    if (!GetSlotGroupTag(GroupTag).MatchesTagExact(QuickSlotRootTag))
    {
        return;
    }

    /* 권한이 있으면(Standalone / 리슨 서버 호스트) 바로 적용. 예측 / 요청 번호 / 응답 대기는 필요 없다 */
    if (HasAuthority())
    {
        SwitchQuickSlotGroup(GroupTag);
        return;
    }

    /* 첫 복제 전 (서버의 선택 묶음을 아직 모른다) */
    if (!SelectedQuickSlotGroup.IsValid())
    {
        return;
    }

    /* 소유 연결이 아직 없으면 RPC가 버려져 응답이 영원히 오지 않는다 */
    if (!GetOwner() || !GetOwner()->GetNetConnection())
    {
        return;
    }

    /* 서버도 같은 규칙으로 판단한다 (요청은 보낸 순서대로 처리되므로 서버의 선택 묶음도 이 시점에 같다) */
    const bool bSwitchSlotInGroup = SelectedQuickSlotGroup.MatchesTagExact(GroupTag);

    /* 묶음 안에 넘어갈 장착 슬롯이 없으면 요청하지 않는다 */
    if (bSwitchSlotInGroup && !FindNextSlot(GroupTag).IsValid())
    {
        return;
    }

    ++LastQuickSlotRequestId;

    if (bSwitchSlotInGroup)
    {
        /* 활성 슬롯은 서버 권한이라 예측하지 않는다. 응답이 올 때까지 사용을 막는다 */
        bQuickSlotSwitchPending = true;
    }
    else
    {
        /* 묶음 선택은 예측 반영 (선택할 묶음 자체를 보내므로 어긋나도 응답에서 맞춰진다) */
        SetSelectedQuickSlotGroup(GroupTag);
    }

    ServerRequestSwitchQuickSlotGroup(GroupTag, LastQuickSlotRequestId);
}

void UROPInventoryManagerComponent::ServerRequestEquipItem_Implementation(FGuid EntryId, FGameplayTag SlotTag)
{
    /* 클라이언트가 검사를 건너뛰고 보낼 수 있으므로 서버에서도 본다 */
    if (!AcceptsSlotRequest(SlotTag))
    {
        return;
    }

    /* 소유 여부와 슬롯 검사는 EquipItem 안에서 한다 */
    EquipItem(EntryId, SlotTag);
}

void UROPInventoryManagerComponent::ServerRequestUnequipItem_Implementation(FGameplayTag SlotTag)
{
    RequestUnequipItem(SlotTag);
}

void UROPInventoryManagerComponent::ServerRequestSwitchQuickSlotGroup_Implementation(FGameplayTag GroupTag,
    uint8 RequestId)
{
    /* 검증은 SwitchQuickSlotGroup 안에서 한다 */
    SwitchQuickSlotGroup(GroupTag);

    /* 처리 결과와 상관없이 갱신 (예측 정리 / 전환 대기 해제). 같은 프레임에 바뀐 ActiveSlots와 함께 도착한다 */
    QuickSlotRequestId = RequestId;
}
#pragma endregion

#pragma region[Client Notify Functions]
void UROPInventoryManagerComponent::ClientNotifyItemsAcquired_Implementation(const TArray<FROPDropItem>& AcquiredItems)
{
    for (const FROPDropItem& Item : AcquiredItems)
    {
        ROP_SUBLOG(LogROPItem, Log, TEXT("[Drop] Acquired %s x%d"), *Item.ItemId.ToString(), Item.Quantity);
    }

    OnItemsAcquired.Broadcast(AcquiredItems);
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

void UROPInventoryManagerComponent::GetGroupSlots(const FGameplayTag& GroupTag, TArray<FGameplayTag>& OutSlots) const
{
    OutSlots.Reset();
    for (const FGameplayTag& SlotTag : EquipmentSlots)
    {
        if (GetSlotGroupTag(SlotTag).MatchesTagExact(GroupTag))
        {
            OutSlots.Add(SlotTag);
        }
    }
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

bool UROPInventoryManagerComponent::GetDurability(const FROPInventoryEntry& Entry, FROPDurabilityInfo& OutInfo) const
{
    const UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(this);
    const UROPItemData* ItemData = ItemSubsystem ? ItemSubsystem->GetItemData(Entry.ItemId) : nullptr;
    const FROPItemProperty_Weapon* WeaponProperty = ItemData ? ItemData->GetItemProperty<FROPItemProperty_Weapon>() : nullptr;
    if (!WeaponProperty || WeaponProperty->MaxDurability <= 0.f)
    {
        return false;
    }

    /* 상태가 없으면 아직 닳지 않은 무기 */
    const FROPItemState_Durability* Durability = Entry.GetState<FROPItemState_Durability>();
    OutInfo.Max = WeaponProperty->MaxDurability;
    OutInfo.Current = Durability ? Durability->GetCurrent() : OutInfo.Max;
    OutInfo.Stage = Durability ? Durability->GetStage(OutInfo.Max) : EROPDurabilityStage::Normal;
    return true;
}

bool UROPInventoryManagerComponent::GetActiveWeaponDurability(FROPDurabilityInfo& OutInfo) const
{
    const FROPInventoryEntry* Entry = GetActiveEntry(ROPGameplayTags::Item_EquipmentSlots_Weapons);
    return Entry && GetDurability(*Entry, OutInfo);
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
        ROP_SUBLOG(LogROPItem, Log, TEXT("  Item[%s] Quantity[%d] Storage[%d] Slot[%s] EntryId[%s]"),
            *Entry.ItemId.ToString(), Entry.Quantity, Entry.StorageQuantity, *Entry.EquippedSlotTag.ToString(), *Entry.EntryId.ToString());

        FROPDurabilityInfo Durability;
        if (GetDurability(Entry, Durability))
        {
            ROP_SUBLOG(LogROPItem, Log, TEXT("    Durability[%.0f / %.0f] Stage[%s]"),
                Durability.Current, Durability.Max, *UEnum::GetDisplayValueAsText(Durability.Stage).ToString());
        }
    }
    
    ROP_SUBLOG(LogROPItem, Log, TEXT("  QuickSlot Selected[%s] Request[%d/%d] Pending[%d]"),
        *SelectedQuickSlotGroup.ToString(), QuickSlotRequestId, LastQuickSlotRequestId, bQuickSlotSwitchPending ? 1 : 0);
}

const FROPInventoryEntry* UROPInventoryManagerComponent::FindEntryByItemId(const FPrimaryAssetId& ItemId) const
{
    return InventoryList.Entries.FindByPredicate([&ItemId](const FROPInventoryEntry& Item)
    {
        return Item.ItemId == ItemId;
    });
}

bool UROPInventoryManagerComponent::CanUnequipSlot(const FGameplayTag& SlotTag)
{
    return !SlotTag.MatchesTag(ROPGameplayTags::Item_EquipmentSlots_Costume_Body);
}
#pragma endregion

#pragma region[Member Functions]
bool UROPInventoryManagerComponent::HasAuthority() const
{
    const AActor* Owner = GetOwner();
    return Owner && Owner->HasAuthority();
}

bool UROPInventoryManagerComponent::AcceptsSlotRequest(const FGameplayTag& SlotTag) const
{
    if (!SlotTag.MatchesTag(ROPGameplayTags::Item_EquipmentSlots_LegionArm))
    {
        return true;
    }

    UE_LOG(LogROPItem, Log, TEXT("Legion arm slot request ignored : only the machine can change it. Owner[%s] Slot[%s]"), *GetNameSafe(GetOwner()), *SlotTag.ToString());
    return false;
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
    
    /* 퀵슬롯 묶음의 시작 활성 슬롯이 비어 있으면 아이템이 있는 다음 슬롯으로 (모두 비었으면 그대로) */
    for (const FGameplayTag& SlotTag : EquipmentSlots)
    {
        const FGameplayTag GroupTag = GetSlotGroupTag(SlotTag);
        if (GetSlotGroupTag(GroupTag).MatchesTagExact(QuickSlotRootTag) && !GetActiveEntry(GroupTag))
        {
            SwitchToNextSlot(GroupTag);
        }
    }
    
    /* 초기 선택 묶음 (루트 항목이 아직 없으므로 그 묶음이 선택된다) */
    if (!SwitchQuickSlotGroup(InitialQuickSlotGroup))
    {
        UE_LOG(LogROPItem, Warning, TEXT("[%s] Initial QuickSlot Group Fail : %s"), ANSI_TO_TCHAR(__FUNCTION__), *InitialQuickSlotGroup.ToString());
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

void UROPInventoryManagerComponent::ChangeActiveWeaponDurability(float Delta, const TCHAR* Reason)
{
    FROPInventoryEntry* Entry = GetEquippedEntryMutable(GetActiveSlot(ROPGameplayTags::Item_EquipmentSlots_Weapons));
    FROPDurabilityInfo Previous;
    if (!HasAuthority() || !Entry || !GetDurability(*Entry, Previous))
    {
        return;
    }

    /* 가득 찬 무기를 수리하면 바뀔 것이 없다 (상태도 만들지 않는다) */
    if (Delta >= 0.f && Previous.Current >= Previous.Max)
    {
        return;
    }

    bool bAdded = false;
    FROPItemState_Durability& Durability = Entry->FindOrAddState<FROPItemState_Durability>(bAdded);
    if (!Durability.SetCurrent(Previous.Current + Delta, Previous.Max) && !bAdded)
    {
        return;
    }

    if (CVarROPDebugDurability.GetValueOnGameThread() >= 1)
    {
        UE_LOG(LogROPItem, Log, TEXT("Durability (%s) : %s %s %.0f -> %.0f / %.0f (%s -> %s)"),
            Reason, *GetNameSafe(GetOwner()), *Entry->ItemId.PrimaryAssetName.ToString(), Previous.Current, Durability.GetCurrent(), Previous.Max,
            *UEnum::GetDisplayValueAsText(Previous.Stage).ToString(), *UEnum::GetDisplayValueAsText(Durability.GetStage(Previous.Max)).ToString());
    }

    /* 복제만 표시한다. OnInventoryEntryChanged를 부르면 저장하지 않는 값 때문에 로비에서 저장 요청이 간다 */
    InventoryList.MarkItemDirty(*Entry);
    RefreshWeaponBrokenEffect();
    OnItemDurabilityChanged.Broadcast(*Entry);
}

void UROPInventoryManagerComponent::RefreshWeaponBrokenEffect()
{
    UROPAbilitySystemComponent* AbilitySystemComponent = GetOwnerAbilitySystemComponent();
    if (!HasAuthority() || !AbilitySystemComponent || !WeaponBrokenEffectClass)
    {
        return;
    }

    FROPDurabilityInfo Durability;
    const bool bBroken = GetActiveWeaponDurability(Durability) && EROPDurabilityStage::Broken == Durability.Stage;
    if (bBroken == WeaponBrokenEffectHandle.IsValid())
    {
        return;
    }

    if (bBroken)
    {
        WeaponBrokenEffectHandle = AbilitySystemComponent->ApplyGameplayEffectToSelf(
            WeaponBrokenEffectClass->GetDefaultObject<UGameplayEffect>(), 1.f, AbilitySystemComponent->MakeEffectContext());
    }
    else
    {
        AbilitySystemComponent->RemoveActiveGameplayEffect(WeaponBrokenEffectHandle);
        WeaponBrokenEffectHandle.Invalidate();
    }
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
    /* Hold 사용 중에 해제 / 제거되면 사용 효과도 걷는다 */
    ItemEffectApplier.Remove(AbilitySystemComponent, Entry.EntryId, EROPItemPropertyTrigger::OnUse);
    ItemEffectApplier.ApplyInstant(AbilitySystemComponent, ItemData, EROPItemPropertyTrigger::OnUnequip);

    /* 그 묶음의 활성 아이템이 없어진 것을 알린다 */
    if (bWasActive)
    {
        NotifyActiveItemChanged(GroupTag);
    }
}

void UROPInventoryManagerComponent::EnsureActiveQuickSlot(const FGameplayTag& GroupTag)
{
    /* 무기 묶음은 대상이 아니다 */
    if (!HasAuthority() || !GetSlotGroupTag(GroupTag).MatchesTagExact(QuickSlotRootTag))
    {
        return;
    }

    /* 활성 슬롯이 아직 없으면(시작 아이템 구성 중) InitializeStartingItems가 정한다 */
    if (!GetActiveSlot(GroupTag).IsValid() || GetActiveEntry(GroupTag))
    {
        return;
    }

    SwitchToNextSlot(GroupTag);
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
    /* 퀵슬롯 아이템은 캐릭터에 장비 액터로 표시하지 않는다 */
    if (GetSlotGroupTag(GroupTag).MatchesTagExact(QuickSlotRootTag))
    {
        return;
    }
    
    OnActiveEquipmentItemChanged.Broadcast(GroupTag, GetActiveItemId(GroupTag));

    /* 무기를 바꾸면 새 무기의 파손 여부를 따른다 */
    if (GroupTag.MatchesTagExact(ROPGameplayTags::Item_EquipmentSlots_Weapons))
    {
        RefreshWeaponBrokenEffect();
    }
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

    /* 클라이언트 : 복제는 항목 단위라 무엇이 바뀌었는지 모른다 → 내구도가 있는 항목이면 함께 알린다 */
    if (!HasAuthority() && Entry.GetState<FROPItemState_Durability>())
    {
        OnItemDurabilityChanged.Broadcast(Entry);
    }
}

void UROPInventoryManagerComponent::SetSelectedQuickSlotGroup(const FGameplayTag& GroupTag)
{
    if (!GroupTag.IsValid() || SelectedQuickSlotGroup.MatchesTagExact(GroupTag))
    {
        return;
    }

    const FGameplayTag PreviousGroupTag = SelectedQuickSlotGroup;
    SelectedQuickSlotGroup = GroupTag;

    /* 선택 묶음 변경도 기존 활성 슬롯 변경 이벤트로 알린다 (GroupTag = 퀵슬롯 루트) */
    OnActiveSlotChanged.Broadcast(QuickSlotRootTag, PreviousGroupTag, GroupTag);
}

bool UROPInventoryManagerComponent::IsItemConsumedOnUse(const UROPItemData* ItemData) const
{
    const FROPItemProperty_SlotItem* SlotItemProperty = ItemData ? ItemData->GetItemProperty<FROPItemProperty_SlotItem>() : nullptr;
    return !SlotItemProperty || SlotItemProperty->bConsumedOnUse;
}

FROPInventoryEntry* UROPInventoryManagerComponent::FindEntryByItemIdMutable(const FPrimaryAssetId& ItemId)
{
    return InventoryList.Entries.FindByPredicate([&ItemId](const FROPInventoryEntry& Item)
    {
        return Item.ItemId == ItemId;
    });
}

bool UROPInventoryManagerComponent::ShouldKeepEmptyEntry(const FROPInventoryEntry& Entry) const
{
    /* 창고에 남아 있으면 유지 (출정 준비 때 창고에서 꺼내 채운다) */
    if (Entry.StorageQuantity > 0)
    {
        return true;
    }
    
    const UROPItemData* ItemData = LoadItemData(Entry.ItemId);
    if (!ItemData)
    {
        return false;
    }

    const FROPItemBasicInfo& BasicInfo = ItemData->GetBasicInfo();

    /* 퀵슬롯에 장착된 겹침 소모품은 다 써도 유지 (회색 + 0개, 다시 얻으면 같은 칸에 채워진다).
       Unique는 항목이 남아 있으면 AddItem이 재획득을 거절하므로 제외 */
    if (BasicInfo.StackType == EROPItemStackType::Stackable && Entry.EquippedSlotTag.MatchesTag(QuickSlotRootTag))
    {
        return true;
    }

    /* 기본 아이템은 다 써도 유지 */
    return ROPInventory::IsBasicItem(BasicInfo);
}

void UROPInventoryManagerComponent::RemoveDepletedEntry(const FGuid EntryId)
{
    const FROPInventoryEntry* Entry = FindEntry(EntryId);
    if (Entry && Entry->Quantity <= 0 && !ShouldKeepEmptyEntry(*Entry))
    {
        RemoveItem(EntryId, 1);
    }
}

void UROPInventoryManagerComponent::RestoreTravelInventory(bool bRefill)
{
    if (!HasAuthority() || !bHasTravelInventory)
    {
        return;
    }

    bHasTravelInventory = false;
    const TArray<FROPInventoryEntry> SavedEntries = MoveTemp(TravelEntries);
    const TArray<FROPActiveEquipmentSlot> SavedActiveSlots = MoveTemp(TravelActiveSlots);
    TravelEntries.Reset();
    TravelActiveSlots.Reset();

    /* 이미 지급된 시작 아이템과 그 효과를 걷는다 (BeginPlay에서 불렸으면 비어 있다) */
    ItemEffectApplier.RemoveAll(GetOwnerAbilitySystemComponent());
    for (const FROPInventoryEntry& Entry : InventoryList.Entries)
    {
        HandleEntryRemoved(Entry);
    }
    InventoryList.Entries.Reset();
    InventoryList.MarkArrayDirty();

    /* 활성 슬롯을 먼저 넣어야 HandleEquipped가 활성화 효과까지 적용한다 */
    ActiveSlots = SavedActiveSlots;

    InventoryList.Entries.Reserve(SavedEntries.Num());
    for (const FROPInventoryEntry& SavedEntry : SavedEntries)
    {
        FROPInventoryEntry& NewEntry = InventoryList.Entries.Add_GetRef(SavedEntry);
        InventoryList.MarkItemDirty(NewEntry);
        HandleEntryAdded(NewEntry);
    }
    
    /* 기본 아이템은 맵 이동 시 시작 수량까지 보충 */
    for (const FROPInitialItemEntry& InitialItem : InitialItems)
    {
        if (!bRefill)
        {
            break;
        }

        const UROPItemData* ItemData = LoadItemData(InitialItem.ItemId);
        FROPInventoryEntry* Entry = FindEntryByItemIdMutable(InitialItem.ItemId);
        if (!ItemData || !Entry || !ROPInventory::IsBasicItem(ItemData->GetBasicInfo()))
        {
            continue;
        }

        /* 시작 수량이 최대 수량보다 커도 넘기지 않는다 (AddItem과 같은 기준) */
        const int32 RefillQuantity = FMath::Min(InitialItem.Quantity, FMath::Max(1, ItemData->GetBasicInfo().MaxStackCount));
        if (Entry->Quantity < RefillQuantity)
        {
            Entry->Quantity = RefillQuantity;
            MarkEntryChanged(*Entry);
        }
    }
    
    /* 보관함에 남은 수량으로 가방을 채운다 */
    if (bRefill)
    {
        RefillFromStorage();
    }

    /* 새 ASC에 장착 / 활성화 효과를 다시 적용 */
    for (const FROPInventoryEntry& Entry : InventoryList.Entries)
    {
        if (Entry.IsEquipped())
        {
            HandleEquipped(Entry);
        }
    }

    /* 서버는 OnRep이 오지 않으므로 직접 알린다. 루트 항목(선택 묶음)은 아래에서 처리 */
    for (const FROPActiveEquipmentSlot& ActiveSlot : ActiveSlots)
    {
        if (!ActiveSlot.GroupTag.MatchesTagExact(QuickSlotRootTag))
        {
            OnActiveSlotChanged.Broadcast(ActiveSlot.GroupTag, FGameplayTag(), ActiveSlot.SlotTag);
        }
    }
    SetSelectedQuickSlotGroup(GetActiveSlot(QuickSlotRootTag));

    DumpInventory();
}

void UROPInventoryManagerComponent::RefillFromStorage()
{
    if (!HasAuthority())
    {
        return;
    }

    for (FROPInventoryEntry& Entry : InventoryList.Entries)
    {
        if (Entry.StorageQuantity <= 0)
        {
            continue;
        }

        const UROPItemData* ItemData = LoadItemData(Entry.ItemId);
        if (!ItemData || ItemData->GetBasicInfo().StackType != EROPItemStackType::Stackable)
        {
            continue;
        }

        /* 가방의 빈 자리와 보관함 수량 중 작은 쪽만큼 옮긴다 (최대 수량 기준은 AddItem과 같다) */
        const int32 MaxStackCount = FMath::Max(1, ItemData->GetBasicInfo().MaxStackCount);
        const int32 MoveCount = FMath::Min(MaxStackCount - Entry.Quantity, Entry.StorageQuantity);
        if (MoveCount <= 0)
        {
            continue;
        }

        Entry.Quantity += MoveCount;
        Entry.StorageQuantity -= MoveCount;
        MarkEntryChanged(Entry);
    }
}

void UROPInventoryManagerComponent::OnRep_ActiveSlots(const TArray<FROPActiveEquipmentSlot>& PreviousActiveSlots)
{
    /* 이전 값과 비교해 활성 슬롯이 바뀐 묶음만 통지한다 */
    for (const FROPActiveEquipmentSlot& ActiveSlot : ActiveSlots)
    {
        /* 퀵슬롯 루트 항목 = 선택 묶음. 서버의 중간 값으로 UI가 깜빡이지 않도록 여기서는 알리지 않고,
           보낸 요청이 모두 처리된 상태일 때만 반영한다 (첫 복제, 요청 없이 바뀐 경우).
           요청에 대한 응답은 OnRep_QuickSlotRequestId에서 처리한다 */
        if (ActiveSlot.GroupTag.MatchesTagExact(QuickSlotRootTag))
        {
            if (QuickSlotRequestId == LastQuickSlotRequestId)
            {
                SetSelectedQuickSlotGroup(ActiveSlot.SlotTag);
            }
            continue;
        }
        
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

void UROPInventoryManagerComponent::OnRep_QuickSlotRequestId()
{
    /* 아직 처리되지 않은 내 요청이 있다. 그 요청이 반영되기 전의 중간 값이므로 무시한다 */
    if (QuickSlotRequestId != LastQuickSlotRequestId)
    {
        return;
    }

    /* 보낸 요청이 모두 처리됐다 : 서버 확정값으로 맞추고 전환 대기를 푼다.
       RepNotify는 받은 값을 모두 적용한 뒤에 불리므로 ActiveSlots는 이미 갱신되어 있다 */
    SetSelectedQuickSlotGroup(GetActiveSlot(QuickSlotRootTag));
    bQuickSlotSwitchPending = false;
}
#pragma endregion
