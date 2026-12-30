// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MVVMViewModelBase.h"
#include "Item/Data/Property/ROPItemProperty.h"
#include "Item/Defines/ROPItemEnums.h"
#include "ROPViewModelInventoryItem.generated.h"

class UROPItemData;
class UTexture2D;
struct FROPInventoryEntry;
/**
 * 
 */
UCLASS()
class RISEOFP_API UROPViewModelInventoryItem : public UMVVMViewModelBase
{
    GENERATED_BODY()
    
#pragma region [Model]
public:
    /* 생성 직후 한 번. 가리킬 항목(EntryId / ItemId)을 정하고 값을 채운다. 이후 ID는 바뀌지 않는다 */
    void InitializeFromEntry(const FROPInventoryEntry& Entry);

    /* 항목의 동적 값을 반영한다. 바뀐 필드만 알린다. 다른 항목이면 무시 */
    void SetFromEntry(const FROPInventoryEntry& Entry);

    /* 정적 데이터를 반영하고 bIsDataLoaded = true. null(등록되지 않은 ItemId)이면 무시 */
    void SetItemData(const UROPItemData* ItemData);
#pragma endregion

#pragma region [View]
public:
    /* 새 아이템 표시. 항목 추가 시 true, 선택 시 false (클라이언트 로컬 값) */
    void SetIsNew(bool bNewValue);
#pragma endregion

#pragma region [Derived]
public:
    /* 장착 중인지 */
    UFUNCTION(BlueprintPure, FieldNotify)
    bool IsEquipped() const { return EquippedSlotTag.IsValid(); }

    /* 가방 수량이 0인지 (칸을 흐리게 표시) */
    UFUNCTION(BlueprintPure, FieldNotify)
    bool IsDepleted() const { return Quantity <= 0; }
    
    /* 가방이 최대 수량만큼 찼는지 (칸의 Img_Max) */
    UFUNCTION(BlueprintPure, FieldNotify)
    bool IsBagFull() const { return StackType == EROPItemStackType::Stackable && Quantity >= MaxStackCount; }

    /* 수량 숫자를 표시할지 (겹치는 아이템만) */
    UFUNCTION(BlueprintPure, FieldNotify)
    bool ShouldShowQuantity() const { return StackType == EROPItemStackType::Stackable; }

    /* 기본 아이템인지 (Item.Categories.Consumable.Basic 하위) */
    UFUNCTION(BlueprintPure, FieldNotify)
    bool IsBasicItem() const;
    
    /* 선택한 슬롯에 장착할 수 있는 아이템인지 검증 (데이터 로드 전이면 false) */
    bool CanEquipTo(const FGameplayTag& SlotTag) const { return AllowedEquipmentSlots.HasTagExact(SlotTag); }
    
    /* 이 묶음(탭: 대분류)의 슬롯에 장착할 수 있는 아이템인지 (예 : Item.EquipmentSlots.Weapons. 데이터 로드 전이면 false) */
    bool CanEquipToGroup(const FGameplayTag& SlotGroupTag) const { return AllowedEquipmentSlots.HasTag(SlotGroupTag); }

    /* 인벤토리 메뉴에서 바로 쓸 수 있는지 (누르고 있어야 하는 Hold 아이템은 제외) */
    bool CanUseFromMenu() const { return bIsInstantUse && Quantity > 0; }
    
    /* 인벤토리 창과 장비 창의 아이템 목록에 보일지. 다 쓴 일반 소모품은 퀵슬롯에만 남기고 목록에서는 숨긴다
   (기본 아이템과 창고 수량이 남은 아이템은 흐리게 계속 보인다) */
    bool ShouldShowInInventory() const { return Quantity > 0 || StorageQuantity > 0 || IsBasicItem(); }

#pragma endregion
    
#pragma region Getters
public:
    const FGuid& GetEntryId() const { return EntryId; }
    const FPrimaryAssetId& GetItemId() const { return ItemId; }
    int32 GetQuantity() const { return Quantity; }
    int32 GetStorageQuantity() const { return StorageQuantity; }
    FGameplayTag GetEquippedSlotTag() const { return EquippedSlotTag; }
    bool IsWeapon() const { return bIsWeapon; }
    const FROPItemProperty_WeaponInfo* GetWeaponInfo() const { return bIsWeapon ? &WeaponInfo : nullptr; }

    /* 리전암 정보 (LegionArm 속성 복사본). 리전암이 아니면 nullptr */
    const FROPItemProperty_LegionArm* GetLegionArmInfo() const { return bIsLegionArm ? &LegionArmInfo : nullptr; }
    FText GetItemName() const { return ItemName; }
    FText GetItemDescription() const { return ItemDescription; }
    FText GetItemLoreText() const { return ItemLoreText; }
    FText GetBuffDescription() const { return BuffDescription; }
    TSoftObjectPtr<UTexture2D> GetBuffIcon() const { return BuffIcon; }
    TSoftObjectPtr<UTexture2D> GetIcon() const { return Icon; }
    FGameplayTag GetCategoryTag() const { return CategoryTag; }
    int32 GetSortOrder() const { return SortOrder; }
    EROPItemStackType GetStackType() const { return StackType; }
    int32 GetMaxStackCount() const { return MaxStackCount; }
    bool GetbIsDataLoaded() const { return bIsDataLoaded; }
    bool GetIsNew() const { return bIsNew; }
#pragma endregion
    
#pragma region Setters
private:
    void SetQuantity(int32 NewValue);
    void SetStorageQuantity(int32 NewValue);
    void SetEquippedSlotTag(FGameplayTag NewValue);
    void SetIsWeapon(bool bNewValue);
    void SetItemName(const FText& NewValue);
    void SetItemDescription(const FText& NewValue);
    void SetItemLoreText(const FText& NewValue);
    void SetBuffDescription(const FText& NewValue);
    void SetBuffIcon(const TSoftObjectPtr<UTexture2D>& NewValue);
    void SetIcon(const TSoftObjectPtr<UTexture2D>& NewValue);
    void SetCategoryTag(FGameplayTag NewValue);
    void SetSortOrder(int32 NewValue);
    void SetStackType(EROPItemStackType NewValue);
    void SetMaxStackCount(int32 NewValue);
    void SetbIsDataLoaded(bool bNewValue);
#pragma endregion
private:
    // 아이템 엔트리의 ID
    UPROPERTY(BlueprintReadOnly, meta=(AllowPrivateAccess=true))
    FGuid EntryId;
    
    // 아이템 고유 ID
    UPROPERTY(BlueprintReadOnly, meta=(AllowPrivateAccess=true))
    FPrimaryAssetId ItemId;
    
    /* 아이템 엔트리 별 항목 값, FieldNotify -> 값이 변경되면 알리는 인터페이스 구현을 위함 */
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta=(AllowPrivateAccess=true))
    int32 Quantity = 0;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta=(AllowPrivateAccess=true))
    int32 StorageQuantity = 0;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta=(AllowPrivateAccess=true))
    FGameplayTag EquippedSlotTag;
    
    /* 아이템 데이터 별 속성 값 */
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter=IsWeapon, meta=(AllowPrivateAccess=true))
    bool bIsWeapon = false;
    
    /* 무기 표시 정보 (WeaponInfo 속성 복사본). 무기가 아니면 기본값 */
    UPROPERTY(Transient)
    FROPItemProperty_WeaponInfo WeaponInfo;

    /* 리전암 표시 정보 (LegionArm 속성 복사본). 리전암이 아니면 기본값 */
    UPROPERTY(Transient)
    FROPItemProperty_LegionArm LegionArmInfo;

    bool bIsLegionArm = false;
    
    /* 한 번 눌러 쓰는 아이템인지 (SlotItem 속성의 UseMode가 Instant) */
    bool bIsInstantUse = false;
    
    /* 장착 가능한 슬롯 (Equippable 속성 복사본). 장비가 아니면 비어 있다 */
    UPROPERTY(Transient)
    FGameplayTagContainer AllowedEquipmentSlots;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta=(AllowPrivateAccess=true))
    FText ItemName;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta=(AllowPrivateAccess=true))
    FText ItemDescription;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta=(AllowPrivateAccess=true))
    FText ItemLoreText;

    /* 효과 줄 (BuffInfo 속성). 없으면 비어 있다 */
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta=(AllowPrivateAccess=true))
    FText BuffDescription;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta=(AllowPrivateAccess=true))
    TSoftObjectPtr<UTexture2D> BuffIcon;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta=(AllowPrivateAccess=true))
    TSoftObjectPtr<UTexture2D> Icon;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta=(AllowPrivateAccess=true))
    FGameplayTag CategoryTag;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta=(AllowPrivateAccess=true))
    int32 SortOrder = 0;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta=(AllowPrivateAccess=true))
    EROPItemStackType StackType = EROPItemStackType::Instance;
    
    /* 가방 최대 수량 (Stackable만 의미 있음. 카운터 "n / m") */
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta=(AllowPrivateAccess=true))
    int32 MaxStackCount = 1;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta=(AllowPrivateAccess=true))
    bool bIsDataLoaded = false;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsNew, meta=(AllowPrivateAccess=true))
    bool bIsNew = false;
    
};
