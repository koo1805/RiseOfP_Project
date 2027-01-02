// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <ActiveGameplayEffectHandle.h>
#include <Components/ActorComponent.h>
#include <GameplayTagContainer.h>
#include <Item/Inventory/ROPInventoryContainer.h>
#include <Item/Inventory/ROPItemState_Durability.h>
#include <Item/Defines/ROPItemStructs.h>
#include <Item/Effect/ROPItemEffectApplier.h>
#include "ROPInventoryManagerComponent.generated.h"

class UGameplayEffect;
class UROPAbilitySystemComponent;
class UROPItemData;

/* 항목이 추가되었을 때 */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnInventoryEntryAdded, const FROPInventoryEntry& /* Entry */);

/* 항목이 제거되기 직전 */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnInventoryEntryRemoved, const FROPInventoryEntry& /* Entry */);

/* 항목의 값(수량, 장착 슬롯, 고유 상태)이 바뀌었을 때 */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnInventoryEntryChanged, const FROPInventoryEntry& /* Entry */);

/* 항목의 내구도가 바뀌었을 때. 저장 대상이 아니므로 서버에서는 OnInventoryEntryChanged 대신 이것만 알린다 */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnItemDurabilityChanged, const FROPInventoryEntry& /* Entry */);

/* 슬롯 묶음 하나의 활성 슬롯 정보 */
USTRUCT()
struct FROPActiveEquipmentSlot
{
    GENERATED_BODY()

public:
    /* 슬롯 묶음 태그 (예: Item.EquipmentSlots.Weapons). 슬롯 태그의 바로 위 태그 */
    UPROPERTY()
    FGameplayTag GroupTag;

    /* 그 묶음에서 현재 활성화된 슬롯 (예: Item.EquipmentSlots.Weapons.1) */
    UPROPERTY()
    FGameplayTag SlotTag;
};

/* 슬롯 묶음의 활성 슬롯이 바뀌었을 때 (서버와 소유 클라이언트에서 발생) */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FROPOnActiveSlotChanged, const FGameplayTag& /* GroupTag */, const FGameplayTag& /* PreviousSlotTag */, const FGameplayTag& /* NewSlotTag */);

/*
 * 슬롯 묶음의 활성 아이템이 바뀌었을 때 (서버에서만 발생)
 * 활성 슬롯 변경, 활성 슬롯에 장착 / 해제 모두 포함한다. 활성 아이템이 없어지면 빈 ID
 */
DECLARE_MULTICAST_DELEGATE_TwoParams(FROPOnActiveEquipmentItemChanged, const FGameplayTag& /* GroupTag */, const FPrimaryAssetId& /* ItemId */);

/* 아이템을 획득했을 때 (소유 클라이언트에서만 발생. Quantity는 실제로 추가된 수량) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnItemsAcquired, const TArray<FROPDropItem>& /* AcquiredItems */);

/**
 * 인벤토리 관리 컴포넌트 (PlayerState에 붙인다)
 *
 * 아이템 보유, 장비 슬롯, 슬롯 묶음별 활성 슬롯을 관리한다.
 *  - 슬롯 묶음 = 슬롯 태그의 바로 위 태그 (Weapons.1, Weapons.2 → Weapons / LegionArm.1 → LegionArm).
 *    묶음마다 활성 슬롯이 하나이고, 활성 슬롯에 장착된 아이템만 캐릭터에 표시된다.
 *  - 값은 서버에서만 바뀌고, 소유 클라이언트에게만 복제된다 (다른 플레이어는 남의 인벤토리를 받지 않는다).
 *  - 클라이언트(UI)는 Request 함수로 요청하고, 서버가 검사한 뒤 적용한다.
 *  - 항목은 EntryId로 가리킨다. 정적 정보는 항목의 ItemId로 UROPItemSubsystem에서 받는다.
 *
 * 아이템 속성의 Ability / GameplayEffect는 FROPItemEffectApplier로 적용한다 (서버).
 *  - OnEquip : 슬롯에 장착된 동안 / OnActivate : 묶음의 활성 슬롯인 동안 / OnUnequip, OnDeactive : 그 순간 한 번
 * 무기 액터와 ActionGroup은 여기서 다루지 않는다 (OnActiveEquipmentItemChanged를 받은 쪽이 처리).
 * 아직 없는 것: 사용 아이템 슬롯과 OnUse.
 */
UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class RISEOFP_API UROPInventoryManagerComponent : public UActorComponent
{
    GENERATED_BODY()

    /* 복제 콜백(HandleEntry...)을 넘겨받기 위함 */
    friend struct FROPInventoryEntry;

public:
    UROPInventoryManagerComponent();

#pragma region[Parent Functions Override]
public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    virtual void BeginPlay() override;
#pragma endregion

#pragma region[Server Functions]
public:
    /* 아이템 추가. 실제로 추가된 수량 반환. 보유 방식(StackType)에 따라
     * - Stackable : 가방 항목은 ItemId당 하나(없으면 생성). MaxStackCount까지 채우고 남는 수량은 그 항목의 StorageQuantity로.
     *                단, 기본 아이템(Consumable.Basic)은 창고에 보관하지 않고 남는 수량을 버린다
     *  - Unique    : 항목이 없을 때만 수량 1로 생성. 이미 있으면 추가하지 않고 0 반환
     *  - Instance  : 수량만큼 수량 1인 새 항목
     */
    int32 AddItem(const FPrimaryAssetId& ItemId, int32 Quantity = 1);
    
    /* 아이템 여러 개를 추가하고, 실제로 추가된 것만 소유 클라이언트에 알린다 (드랍 직접 지급, 픽업)
     * 획득 알림이 필요 없는 추가(초기 아이템 등)는 AddItem을 쓴다 */
    bool GrantItems(const TArray<FROPDropItem>& Items);
    
    /* 서버 : 하나라도 받을 수 있는 아이템이 있는지. 인벤토리는 바꾸지 않는다 (판단 기준은 AddItem과 같아야 한다) */
    bool CanGrantAnyItem(const TArray<FROPDropItem>& Items) const;

    /* 항목 수량 감소. 실제로 줄어든 수량 반환
     * 0이 되면 창고 수량이 남아 있거나 기본 아이템이면 수량 0으로 유지(장착도 유지),
     * 그 외에는 항목 제거(장착 중이면 해제 후) */
    int32 RemoveItem(const FGuid& EntryId, int32 Quantity = 1);

    /* 장비 슬롯에 장착. 그 슬롯에 있던 아이템은 해제된다 */
    bool EquipItem(const FGuid& EntryId, const FGameplayTag& SlotTag);

    /* 장비 슬롯 해제 */
    bool UnequipItem(const FGameplayTag& SlotTag);

    /* 해당 슬롯을 그 슬롯이 속한 묶음의 활성 슬롯으로 지정 */
    bool SetActiveSlot(const FGameplayTag& NewSlotTag);

    /* 묶음 안에서 아이템이 장착된 다음 슬롯으로 변경 (무기 전환 Ability 등). 순서는 EquipmentSlots에 적힌 순서 */
    bool SwitchToNextSlot(const FGameplayTag& GroupTag);
    
    /* 사용 아이템 처리 : 보유 수량을 확인하고 OnUse 효과 적용 + 수량 감소 (퀵슬롯에 없는 아이템도 된다) */
    bool UseItem(const FGuid& EntryId, int32 Quantity = 1);
    
    /* 그라인더와 같은 Hold 방식의 아이템 사용 시작과 종료) */
    bool BeginUseItem(const FGuid& EntryId);
    void EndUseItem(const FGuid& EntryId, bool bConsume);
    
    /* 퀵슬롯 그룹을 전환 Upper와 Lower간 전환, 같은 그룹 내이면 다음 슬롯으로 전환(ex. Upper.1 -> Upper.2) */
    bool SwitchQuickSlotGroup(const FGameplayTag& GroupTag);
    
    /* 활성 무기의 내구도를 깎는다 / 채운다. 내구도가 없는 무기(MaxDurability 0)와 맨손은 무시한다. Reason은 로그용 (ROP.Debug.Durability 1) */
    void ConsumeActiveWeaponDurability(float Amount, const TCHAR* Reason);
    void RepairActiveWeaponDurability(float Amount, const TCHAR* Reason);

    /* 맵 이동 : 이전 PlayerState의 인벤토리(보유 / 장착 / 활성 슬롯)를 이어받는다 */
    void CopyFrom(const UROPInventoryManagerComponent* Other);

    /* 초기 보유 / 장착 아이템으로 시작한다 (게임모드가 접속할 때 부른다). 이미 구성됐으면 아무것도 하지 않는다. BeginPlay 전이면 BeginPlay에서 구성한다 */
    void SetupStartingItems();

    /* 저장해 둔 인벤토리로 교체한다 (저장소에서 불러온 플레이어 데이터). bRefill : 맵 이동처럼 기본 아이템과 가방을 보충할지
     * 장착할 수 없는 슬롯은 해제하고, 활성 슬롯이 없거나 잘못된 묶음은 첫 슬롯을 활성화한다. BeginPlay 전이면 false */
    bool RestoreSavedInventory(const TArray<FROPInventoryEntry>& SavedEntries, const TArray<FROPActiveEquipmentSlot>& SavedActiveSlots, bool bRefill);
    
    /* 저장된 인벤토리에 빠진 기본 의상(InitialItems의 의상)을 채운다. 저장한 뒤에 기본 의상이 추가된 계정을 위한 것
     * 입고 있는 의상은 바꾸지 않는다. 지급하거나 장착한 것이 있으면 true */
    bool GrantMissingStartingCostumes();
#pragma endregion

#pragma region[Client Request Functions]
public:
    /* 장착 요청 (서버에서 부르면 바로 적용) */
    void RequestEquipItem(const FGuid& EntryId, const FGameplayTag& SlotTag);

    /* 장착 해제 요청 (서버에서 부르면 바로 적용) */
    void RequestUnequipItem(const FGameplayTag& SlotTag);
    
    /* 퀵슬롯 그룹 전환 요청 (ex. Upper에서 Lower로 전환) / 같은 묶음 내에서 호출되면 다음 슬롯으로 전환 (서버에서 부르면 바로 적용) */
    void RequestSwitchQuickSlotGroup(const FGameplayTag& GroupTag);

private:
    UFUNCTION(Server, Reliable)
    void ServerRequestEquipItem(FGuid EntryId, FGameplayTag SlotTag);

    UFUNCTION(Server, Reliable)
    void ServerRequestUnequipItem(FGameplayTag SlotTag);
    
    UFUNCTION(Server, Reliable)
    void ServerRequestSwitchQuickSlotGroup(FGameplayTag GroupTag, uint8 RequestId);
#pragma endregion
    
#pragma region[Client Notify Functions]
private:
    /* 획득 알림. Quantity는 실제로 추가된 수량 (창고로 간 수량 포함) */
    UFUNCTION(Client, Reliable)
    void ClientNotifyItemsAcquired(const TArray<FROPDropItem>& AcquiredItems);
#pragma endregion

#pragma region[Query Functions]
public:
    /* 항목 조회. 없으면 nullptr. 반환된 포인터는 보관하지 않는다 (목록이 바뀌면 무효) */
    const FROPInventoryEntry* FindEntry(const FGuid& EntryId) const;

    /* 해당 슬롯에 장착된 항목. 빈 슬롯이면 nullptr */
    const FROPInventoryEntry* GetEquippedEntry(const FGameplayTag& SlotTag) const;

    /* 슬롯이 속한 묶음 태그 (슬롯 태그의 바로 위 태그) */
    static FGameplayTag GetSlotGroupTag(const FGameplayTag& SlotTag);
    
    /* 묶음에 속한 슬롯 (EquipmentSlots에 적힌 순서 = 전환 순서). 클라이언트에서도 쓸 수 있다 */
    void GetGroupSlots(const FGameplayTag& GroupTag, TArray<FGameplayTag>& OutSlots) const;

    /* 묶음의 현재 활성 슬롯. 없으면 빈 태그 */
    FGameplayTag GetActiveSlot(const FGameplayTag& GroupTag) const;

    /* 묶음 안에서 전환될 다음 슬롯 (아이템이 장착된 슬롯 중 현재 슬롯 다음 것). 없으면 빈 태그. 클라이언트에서도 쓸 수 있다 */
    FGameplayTag FindNextSlot(const FGameplayTag& GroupTag) const;

    /* 묶음의 활성 슬롯에 장착된 항목. 없으면 nullptr */
    const FROPInventoryEntry* GetActiveEntry(const FGameplayTag& GroupTag) const;

    /* 묶음의 활성 슬롯에 장착된 아이템 ID. 없으면 빈 ID */
    FPrimaryAssetId GetActiveItemId(const FGameplayTag& GroupTag) const;

    /* 전체 묶음의 활성 슬롯 정보 */
    const TArray<FROPActiveEquipmentSlot>& GetActiveSlots() const { return ActiveSlots; }

    /* 전체 항목 */
    const TArray<FROPInventoryEntry>& GetEntries() const { return InventoryList.Entries; }

    /* 항목의 내구도. 내구도가 없는 아이템이거나 아이템 데이터가 아직 로드되지 않았으면 false */
    bool GetDurability(const FROPInventoryEntry& Entry, FROPDurabilityInfo& OutInfo) const;

    /* 활성 무기의 내구도 */
    bool GetActiveWeaponDurability(FROPDurabilityInfo& OutInfo) const;

    /* 해당 아이템의 보유 수량 합계 */
    int32 GetTotalQuantity(const FPrimaryAssetId& ItemId) const;

    /* 인벤토리가 구성되었거나, 이전 맵에서 넘어온 값이 복원을 기다리는 중인지 */
    bool HasInventoryData() const { return !ActiveSlots.IsEmpty() || bHasTravelInventory; }

    /* 현재 인벤토리 내용을 로그로 출력 (디버그용. 콘솔 명령 ROP.DumpInventory) */
    void DumpInventory() const;
    
    /* 현재 선택된 퀵슬롯 그룹 */
    const FGameplayTag& GetSelectedQuickSlotGroup() const {return SelectedQuickSlotGroup; }
    
    /* 퀵슬롯 전환 응답을 기다리는 중인지 확인*/
    bool IsQuickSlotSwitchPending() const {return bQuickSlotSwitchPending; }
    
    /* 해당 아이템의 첫 항목 (Stackable / Unique는 ItemId당 항목이 하나뿐). 없으면 nullptr. 반환된 포인터는 보관하지 않는다 
     * -> 맴버 함수 FindEntryByItemIdMutable와 같은 동작
     */
    const FROPInventoryEntry* FindEntryByItemId(const FPrimaryAssetId& ItemId) const;
    
    /* 창에서 해제해 비워 둘 수 있는 슬롯인지. 옷은 다른 옷으로 바꾸기만 한다 (장비 창의 해제 버튼 표시도 이 값을 본다) */
    static bool CanUnequipSlot(const FGameplayTag& SlotTag);
#pragma endregion

#pragma region[Member Functions]
private:
    bool HasAuthority() const;

    /* 창(가방 / 장비)에서 온 장착, 해제 요청을 받는 슬롯인지. 리전 암은 호텔의 공작 기계에서만 바꾸므로 받지 않는다 (UROPGA_UseLegionArmMachine) */
    bool AcceptsSlotRequest(const FGameplayTag& SlotTag) const;

    /* 초기 보유 / 장착 아이템 구성 (서버) */
    void InitializeStartingItems();

    /* 항목 조회 (수정용) */
    FROPInventoryEntry* FindEntryMutable(const FGuid& EntryId);
    FROPInventoryEntry* GetEquippedEntryMutable(const FGameplayTag& SlotTag);

    /* 항목 값 변경 통지 (서버: 복제 표시 + 이벤트) */
    void MarkEntryChanged(FROPInventoryEntry& Entry);

    /* 활성 무기의 내구도를 Delta만큼 바꾼다 (서버) */
    void ChangeActiveWeaponDurability(float Delta, const TCHAR* Reason);

    /* 활성 무기가 파손 상태면 WeaponBrokenEffectClass를 적용하고, 아니면 제거한다 (서버). 내구도나 활성 무기가 바뀔 때 부른다 */
    void RefreshWeaponBrokenEffect();

    /* 장착 / 해제 직후 처리 (서버). 장착 효과 적용 / 제거, 활성 슬롯이면 활성 아이템 변경 통지 */
    void HandleEquipped(const FROPInventoryEntry& Entry);
    void HandleUnequipped(const FROPInventoryEntry& Entry, const FGameplayTag& PreviousSlotTag);

    /* 퀵슬롯 묶음의 활성 슬롯이 비어 있으면 아이템이 있는 다음 슬롯으로 옮긴다. 모두 비었으면 그대로 (서버) */
    void EnsureActiveQuickSlot(const FGameplayTag& GroupTag);

    /* 항목이 묶음의 활성 아이템이 되었을 때 / 아니게 되었을 때의 효과 적용 (서버) */
    void ApplyActivateEffects(const FROPInventoryEntry& Entry);
    void ApplyDeactivateEffects(const FROPInventoryEntry& Entry);

    /* 소유 액터(PlayerState)의 AbilitySystemComponent */
    UROPAbilitySystemComponent* GetOwnerAbilitySystemComponent() const;

    /* ItemData 동기 로드 (서버) */
    const UROPItemData* LoadItemData(const FPrimaryAssetId& ItemId) const;

    /* 묶음의 활성 아이템 변경 통지 (서버) */
    void NotifyActiveItemChanged(const FGameplayTag& GroupTag);

    /* 목록 변경 통지. 서버는 직접 부르고, 클라이언트는 복제 콜백에서 불린다 */
    void HandleEntryAdded(const FROPInventoryEntry& Entry);
    void HandleEntryRemoved(const FROPInventoryEntry& Entry);
    void HandleEntryChanged(const FROPInventoryEntry& Entry);
    
    /* 이 머신의 선택 묶음 갱신 및 통지 */
    void SetSelectedQuickSlotGroup(const FGameplayTag& GroupTag);
    
    /* 아이템 속성에 사용 후 수량 제거 속성인지 검사 */
    bool IsItemConsumedOnUse(const UROPItemData* ItemData) const;
    
    /* 이미 해당 아이템이 항목에 있는지 찾기 위한 함수 
     * AddItem 시 Entry를 새로 만들 수 없는 경우 이 아이템이 인벤토리 내에 있는지 검사해야함 */
    FROPInventoryEntry* FindEntryByItemIdMutable(const FPrimaryAssetId& ItemId);
    
    /* 가방 수량이 0이 된 항목을 남길지 (창고 수량이 남아 있거나, 기본 아이템이면 유지) */
    bool ShouldKeepEmptyEntry(const FROPInventoryEntry& Entry) const;
    
    /* 퀵슬롯에서 빠진 수량 0 항목 정리 (창고 수량이 있거나 기본 아이템이면 남는다) */
    void RemoveDepletedEntry(const FGuid EntryId);
    
    /* 보관해 둔 이전 맵의 인벤토리로 교체 (서버). bRefill : 기본 아이템과 가방을 보충할지 */
    void RestoreTravelInventory(bool bRefill = true);
    
    /* 보관함 수량을 꺼내 가방을 최대 수량까지 채운다 (서버) */
    void RefillFromStorage();

private:
    UFUNCTION()
    void OnRep_ActiveSlots(const TArray<FROPActiveEquipmentSlot>& PreviousActiveSlots);
    
    UFUNCTION()
    void OnRep_QuickSlotRequestId();
#pragma endregion

public:
    /* 인벤토리에 특정 아이템이 추가될 때 */
    FROPOnInventoryEntryAdded OnInventoryEntryAdded;

    /* 인벤토리에 특정 아이템이 제거될 때 */
    FROPOnInventoryEntryRemoved OnInventoryEntryRemoved;

    /* 인벤토리에 특정 아이템의 속성이 변경될 때 */
    FROPOnInventoryEntryChanged OnInventoryEntryChanged;
    
    /* 내구도가 바뀔 때 (서버, 소유 클라이언트) */
    FROPOnItemDurabilityChanged OnItemDurabilityChanged;

    /* 드랍 지급, 픽업으로 아이템을 획득했을 때 (소유 클라이언트). 획득 팝업이 받는다 */
    FROPOnItemsAcquired OnItemsAcquired;

    /* 슬롯 묶음의 활성 슬롯이 변경될 때 */
    FROPOnActiveSlotChanged OnActiveSlotChanged;

    /* 슬롯 묶음의 활성 아이템이 변경될 때 (서버). 캐릭터 쪽 장비 액터 갱신은 이 이벤트를 받아서 한다 */
    FROPOnActiveEquipmentItemChanged OnActiveEquipmentItemChanged;

private:
    /* 보유 아이템 목록 */
    UPROPERTY(Replicated)
    FROPInventoryContainer InventoryList;

    /* 슬롯 묶음별 활성 슬롯 (묶음이 몇 개 안 되므로 배열로 둔다) */
    UPROPERTY(ReplicatedUsing = OnRep_ActiveSlots)
    TArray<FROPActiveEquipmentSlot> ActiveSlots;
    
    /* 서버가 마지막으로 처리한 퀵슬롯 묶음 키 요청 번호 (소유 클라이언트에게만 복제)
       같은 프레임에 바뀐 ActiveSlots와 함께 도착한다 */
    UPROPERTY(ReplicatedUsing = OnRep_QuickSlotRequestId)
    uint8 QuickSlotRequestId = 0;
    
    /* 이전 맵에서 넘어온 값. 복원하면 비운다 */
    UPROPERTY(Transient)
    TArray<FROPInventoryEntry> TravelEntries;

    UPROPERTY(Transient)
    TArray<FROPActiveEquipmentSlot> TravelActiveSlots;

private:
    /* 사용할 장비 슬롯 목록. 같은 묶음 안에서는 여기 적힌 순서가 슬롯 전환 순서가 된다 */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory|Initial", meta = (Categories = "Item.EquipmentSlots"))
    TArray<FGameplayTag> EquipmentSlots;

    /* 초기 활성 슬롯 (묶음마다 하나). 지정하지 않은 묶음은 EquipmentSlots에서 그 묶음의 첫 슬롯이 활성화된다 */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory|Initial", meta = (Categories = "Item.EquipmentSlots"))
    TArray<FGameplayTag> InitialActiveSlots;

    /* 초기 보유 아이템 */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory|Initial")
    TArray<FROPInitialItemEntry> InitialItems;
    
    /* 퀵슬롯 묶음들의 부모 태그. 이 태그 바로 아래 묶음만 선택 / 사용 대상 */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory|QuickSlot", meta = (Categories = "Item.EquipmentSlots"))
    FGameplayTag QuickSlotRootTag;

    /* 시작 선택 묶음 */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory|QuickSlot", meta = (Categories = "Item.EquipmentSlots"))
    FGameplayTag InitialQuickSlotGroup;

    /* 활성 무기가 파손된 동안 유지되는 효과 (공격력 감소, 무한 지속) */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory|Durability")
    TSubclassOf<UGameplayEffect> WeaponBrokenEffectClass;

private:
    /* 적용 중인 파손 효과 (서버) */
    FActiveGameplayEffectHandle WeaponBrokenEffectHandle;

private:
    /* 아이템 속성(Ability / GameplayEffect) 적용 헬퍼. 적용한 핸들을 항목별로 보관한다 (서버에서만 값이 있다) */
    FROPItemEffectApplier ItemEffectApplier;
    
private:
    /* 이 머신의 선택 묶음 (클라이언트는 예측값).
      예측값을 ActiveSlots에 직접 쓰지 않는다 : 예측이 어긋났는데 서버 값이 그대로면 그 값은 다시 오지 않는다 */
    FGameplayTag SelectedQuickSlotGroup;
    
    /* 소유 클라이언트 : 마지막으로 보낸 요청 번호 / 묶음 안 슬롯 전환 응답 대기 */
    uint8 LastQuickSlotRequestId = 0;
    bool bQuickSlotSwitchPending = false;
    
    bool bHasTravelInventory = false;

    /* BeginPlay 전에 SetupStartingItems가 불렸다 */
    bool bStartingItemsRequested = false;
};
