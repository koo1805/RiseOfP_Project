// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include <MVVMViewModelBase.h>
#include "ROPViewModelInventory.generated.h"

class UROPInventoryUILayoutData;
class UROPInventoryManagerComponent;
class UROPViewModelInventorySection;
class UROPViewModelInventoryItem;
class UROPItemData;
class UTexture2D;
struct FROPInventoryEntry;

/* 탭 하나의 표시 정보 (레이아웃에서 옮겨 담는다. View는 레이아웃 에셋을 직접 보지 않는다) */
USTRUCT(BlueprintType)
struct FROPInventoryTabInfo
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Inventory")
    FGameplayTag CategoryTag;

    UPROPERTY(BlueprintReadOnly, Category = "Inventory")
    FText Label;

    UPROPERTY(BlueprintReadOnly, Category = "Inventory")
    TSoftObjectPtr<UTexture2D> Icon;
};

/* 탭 하나에 속한 섹션 ViewModel 묶음 (레이아웃 섹션 순서 + 마지막에 Fallback). GC 추적용 */
USTRUCT()
struct FROPInventoryTabSections
{
    GENERATED_BODY()

    UPROPERTY()
    TArray<TObjectPtr<UROPViewModelInventorySection>> Sections;
};

/* 아이템 사용 요청 (HUD가 메뉴를 닫고 어빌리티를 발동한다) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnUseItemRequested, const FGuid& /* EntryId */);

/**
 * 인벤토리 UI 전체 ViewModel (HUD와 같은 수명, 전역 컬렉션 "Inventory")
 *
 * 채우는 쪽 : AROPHUD (SetLayout 1회, PlayerState가 바뀔 때 BindInventory / UnbindInventory)
 * 보는 쪽   : 인벤토리 창 위젯 (바인딩할 때 AddView, 해제할 때 RemoveView)
 *
 *  - 아이템 ViewModel의 주인은 캐시(EntryId → Item)다. 섹션과 SelectedItem은 참조만 한다
 *  - 창이 닫혀 있어도 이벤트를 받아 캐시를 최신으로 유지한다. 섹션은 보이는 탭만 다시 구성한다
 *  - 다시 구성하는 때 : 창이 열릴 때 / 탭을 바꿀 때 / 창이 열려 있고 지금 탭의 아이템이 추가·삭제·로드될 때
 *  - 수량·장착 변화(Changed)는 아이템 ViewModel만 갱신한다 (칸 순서 유지)
 *  - ItemData 로드 전 아이템은 카테고리를 몰라 어느 탭에도 보이지 않는다. 로드되면 들어간다
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelInventory : public UMVVMViewModelBase
{
    GENERATED_BODY()
    
public:
    /* 장착 상태를 다시 볼 때 (추가·삭제·변경을 캐시에 반영한 뒤, 활성 슬롯·선택 묶음 변경, 연결·해제).
     * 퀵슬롯 ViewModel이 받는다 (캐시가 최신인 상태에서 읽게 하기 위함) */
    FSimpleMulticastDelegate OnEquipmentStateChanged;
    
    FROPOnUseItemRequested OnUseItemRequested;

#pragma region [Owner]
public:
    /* 탭과 섹션 ViewModel을 만든다. HUD가 한 번 부른다 */
    void SetLayout(const UROPInventoryUILayoutData* InLayout);

    /* 인벤토리 이벤트를 구독하고 GetEntries 전체로 캐시를 다시 만든다 */
    void BindInventory(UROPInventoryManagerComponent* InInventory);

    /* 구독을 끊고 캐시, 섹션, 선택을 비운다 */
    void UnbindInventory();
#pragma endregion

#pragma region [View]
public:
    /* 창 위젯이 바인딩할 때 / 해제할 때. 0 → 1이 되면 첫 탭, 첫 아이템으로 초기화 */
    void AddView();
    void RemoveView();
    bool HasView() const { return ViewCount > 0; }

    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void SelectTab(int32 TabIndex);

    /* 선택 탭을 Delta만큼 옮긴다 (끝에서 반대쪽으로 넘어간다) */
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void MoveTab(int32 Delta);

    /* 칸 선택. bIsNew 해제. 캐시에 없는 객체면 무시, null이면 선택 해제 */
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void SelectItem(UROPViewModelInventoryItem* Item);

    /* 선택 아이템을 해당 슬롯에 장착 요청 (결과는 Changed로 돌아온다) */
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void RequestEquip(FGameplayTag SlotTag);

    /* 선택 아이템이 장착된 슬롯을 해제 요청 */
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void RequestUnequip();
    
    /* 선택 아이템 사용 요청 (메뉴에서 바로 쓸 수 있는 아이템만) */
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void RequestUse();
#pragma endregion

#pragma region [Derived]
public:
    /* 하단 가방/창고 카운터를 보일지 (선택 아이템이 Stackable일 때만) */
    UFUNCTION(BlueprintPure, FieldNotify)
    bool ShouldShowQuantityCounter() const;

    /* 지금 탭에 보일 항목이 없는지 (NoContents 표시) */
    UFUNCTION(BlueprintPure, FieldNotify)
    bool IsEmpty() const { return Sections.IsEmpty(); }
#pragma endregion

#pragma region Getters
public:
    const TArray<FROPInventoryTabInfo>& GetTabs() const { return Tabs; }
    int32 GetSelectedTabIndex() const { return SelectedTabIndex; }
    const TArray<TObjectPtr<UROPViewModelInventorySection>>& GetSections() const { return Sections; }
    UROPViewModelInventoryItem* GetSelectedItem() const { return SelectedItem; }

    /* 퀵슬롯 ViewModel(8단계)이 같은 아이템 ViewModel을 쓰기 위한 조회. 없으면 nullptr */
    UROPViewModelInventoryItem* FindItem(const FGuid& EntryId) const;
    
    /* 캐시의 모든 아이템 (순서 없음) */
    void GetAllItems(TArray<TObjectPtr<UROPViewModelInventoryItem>>& OutItems) const;
    
    /* 아이템이 들어가는 섹션의 제목 (지금 탭과 상관없이 찾는다). 어느 탭에도 없으면 빈 문구 */
    FText GetSectionTitleOf(const UROPViewModelInventoryItem* Item) const;
    
    /* 아이템이 들어가는 섹션의 순서 값 (탭 → 섹션 순). 같은 섹션이면 같은 값, 어느 탭에도 없으면 맨 뒤 */
    int32 GetSectionOrderOf(const UROPViewModelInventoryItem* Item) const;
    
    UROPInventoryManagerComponent* GetBoundInventory() const { return BoundInventory.Get(); }
#pragma endregion

private:
    /* 인벤토리 이벤트 */
    void HandleEntryAdded(const FROPInventoryEntry& Entry);
    void HandleEntryRemoved(const FROPInventoryEntry& Entry);
    void HandleEntryChanged(const FROPInventoryEntry& Entry);
    void HandleItemDataLoaded(const FPrimaryAssetId& ItemId, const UROPItemData* ItemData, FGuid EntryId);
    void HandleActiveSlotChanged(const FGameplayTag& GroupTag, const FGameplayTag& PreviousSlotTag, const FGameplayTag& NewSlotTag);
    
    /* 아이템 ViewModel을 만들어 캐시에 넣고 ItemData를 요청한다 (이미 로드돼 있으면 이 안에서 콜백) */
    UROPViewModelInventoryItem* CreateItem(const FROPInventoryEntry& Entry, bool bMarkNew);

    /* 지금 탭의 섹션을 다시 구성한다 (정렬 포함). 선택은 건드리지 않는다 */
    void RebuildSections();

    /* 창이 열려 있고 아이템이 지금 탭에 속하면 다시 구성한다 */
    void RebuildIfVisible(const UROPViewModelInventoryItem* Item);

    /* 아이템이 속하는 탭 번호 (데이터 로드 전이면 INDEX_NONE) */
    int32 GetTabIndexOf(const UROPViewModelInventoryItem* Item) const;

    /* 지금 보이는 아이템 (섹션 순서대로 펼친 것) */
    TArray<UROPViewModelInventoryItem*> GetVisibleItems() const;

    /* 보이는 아이템 중 Index번째를 선택 (범위를 넘으면 마지막, 없으면 null) */
    void SelectVisibleItemAt(int32 Index);

    void SetSelectedTabIndex(int32 NewValue);
    void SetSections(TArray<TObjectPtr<UROPViewModelInventorySection>>&& NewSections);
    void SetSelectedItem(UROPViewModelInventoryItem* NewItem);

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetTabs, meta = (AllowPrivateAccess = "true"))
    TArray<FROPInventoryTabInfo> Tabs;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetSelectedTabIndex, meta = (AllowPrivateAccess = "true"))
    int32 SelectedTabIndex = INDEX_NONE;

    /* 지금 탭의 섹션 중 아이템이 있는 것만 */
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetSections, meta = (AllowPrivateAccess = "true"))
    TArray<TObjectPtr<UROPViewModelInventorySection>> Sections;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetSelectedItem, meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UROPViewModelInventoryItem> SelectedItem;

    UPROPERTY()
    TObjectPtr<const UROPInventoryUILayoutData> Layout;

    /* 탭마다 미리 만든 섹션 ViewModel (탭을 오가도 같은 객체를 쓴다) */
    UPROPERTY()
    TArray<FROPInventoryTabSections> TabSections;

    /* 아이템 ViewModel의 주인 */
    UPROPERTY()
    TMap<FGuid, TObjectPtr<UROPViewModelInventoryItem>> ItemCache;

    TWeakObjectPtr<UROPInventoryManagerComponent> BoundInventory;
    FDelegateHandle EntryAddedHandle;
    FDelegateHandle EntryRemovedHandle;
    FDelegateHandle EntryChangedHandle;
    FDelegateHandle ActiveSlotChangedHandle;
    
    int32 ViewCount = 0;
};