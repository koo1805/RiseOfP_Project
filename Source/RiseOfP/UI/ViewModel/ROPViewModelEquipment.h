#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include <MVVMViewModelBase.h>
#include "ROPViewModelEquipment.generated.h"

class UROPViewModelInventory;
class UROPViewModelInventoryItem;

/* 장비 슬롯 하나와 장착된 아이템 (빈 슬롯이면 null) */
USTRUCT(BlueprintType)
struct FROPEquipmentSlotInfo
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Equipment")
    FGameplayTag SlotTag;

    UPROPERTY(BlueprintReadOnly, Category = "Equipment")
    TObjectPtr<UROPViewModelInventoryItem> Item;

    bool operator==(const FROPEquipmentSlotInfo& Other) const
    {
        return SlotTag == Other.SlotTag && Item == Other.Item;
    }
};


/**
 * 장비 창 ViewModel (HUD와 같은 수명, 전역 컬렉션 "Equipment")
 * 채우는 쪽 : AROPHUD (Initialize 1회). 인벤토리 ViewModel의 OnEquipmentStateChanged를 받아 다시 계산한다
 * 보는 쪽   : UROPWidgetEquipment (UIW_Equipment)
 *
 *  - Slots : 인벤토리 컴포넌트가 실제로 쓰는 슬롯만 있다. 없는 슬롯의 칸은 View가 숨긴다
 *  - 아이템 고르기 : BeginSelectItem → Candidates에서 선택 → RequestEquipCandidate. 장착 후에도 목록은 유지된다
 *  - 선택 상태는 인벤토리 창(UROPViewModelInventory::SelectedItem)과 따로 가진다
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelEquipment : public UMVVMViewModelBase
{
    GENERATED_BODY()

#pragma region [Owner]
public:
    void Initialize(UROPViewModelInventory* InInventoryViewModel);
    void Deinitialize();
#pragma endregion

#pragma region [View]
public:
    /* 슬롯 선택. 쓰지 않는 슬롯이면 선택 해제. 아이템을 고르는 중이면 후보도 새 슬롯에 맞춘다 */
    UFUNCTION(BlueprintCallable, Category = "Equipment")
    void SelectSlot(FGameplayTag SlotTag);
    
    /* 다음에 장비 창을 열 때 시작할 슬롯을 정한다 (그 슬롯이 있는 탭이 열린다) */
    void SetStartSlot(const FGameplayTag& SlotTag) { StartSlotTag = SlotTag; }

    /* 시작할 슬롯. 정해 두지 않았으면 빈 태그 (한 번 읽으면 지운다) */
    FGameplayTag ConsumeStartSlot();

    /* 선택한 슬롯에 넣을 아이템 고르기 시작 / 끝 */
    UFUNCTION(BlueprintCallable, Category = "Equipment")
    void BeginSelectItem();

    UFUNCTION(BlueprintCallable, Category = "Equipment")
    void EndSelectItem();

    /* 후보 선택. 새 아이템 표시를 끈다. 후보에 없으면 무시 */
    UFUNCTION(BlueprintCallable, Category = "Equipment")
    void SelectCandidate(UROPViewModelInventoryItem* Item);

    /* 고른 후보를 선택한 슬롯에 장착 요청. 다른 슬롯에 장착 중이면 서버가 옮긴다.
     * 요청을 보냈으면 true (고른 후보가 없거나 이미 그 슬롯에 있으면 false) */
    UFUNCTION(BlueprintCallable, Category = "Equipment")
    bool RequestEquipCandidate();

    /* 선택한 슬롯 해제 요청 */
    UFUNCTION(BlueprintCallable, Category = "Equipment")
    void RequestUnequipSelectedSlot();
#pragma endregion

#pragma region Getters
public:
    /* 인벤토리가 쓰는 슬롯인지 (아니면 View가 칸을 숨긴다) */
    bool HasSlot(const FGameplayTag& SlotTag) const;

    /* 슬롯에 장착된 아이템. 빈 슬롯이거나 없는 슬롯이면 nullptr */
    UROPViewModelInventoryItem* GetSlotItem(const FGameplayTag& SlotTag) const;
    
    /* 선택한 슬롯을 해제할 수 있는지 : 아이템이 있고, 비워 둘 수 있는 슬롯 */
    bool CanUnequipSelectedSlot() const;
    
    /* 정보 창에 보일 분류 문구 (인벤토리 섹션 제목) */
    FText GetCategoryText(const UROPViewModelInventoryItem* Item) const;
    
    /* 후보를 섹션으로 나눌 때 쓰는 순서 값. 같은 섹션이면 같은 값 */
    int32 GetSectionOrder(const UROPViewModelInventoryItem* Item) const;

    const TArray<FROPEquipmentSlotInfo>& GetSlots() const { return Slots; }
    FGameplayTag GetSelectedSlotTag() const { return SelectedSlotTag; }

    bool GetIsSelectingItem() const { return bIsSelectingItem; }
    const TArray<TObjectPtr<UROPViewModelInventoryItem>>& GetCandidates() const { return Candidates; }
    UROPViewModelInventoryItem* GetSelectedCandidate() const { return SelectedCandidate; }
#pragma endregion

private:
    /* 인벤토리 상태로 슬롯과 후보를 다시 계산한다 */
    void Refresh();
    void RefreshCandidates();

    void SetSlots(TArray<FROPEquipmentSlotInfo>&& NewSlots);
    void SetSelectedSlotTag(FGameplayTag NewValue);
    void SetIsSelectingItem(bool bNewValue);
    void SetCandidates(TArray<TObjectPtr<UROPViewModelInventoryItem>>&& NewItems);
    void SetSelectedCandidate(UROPViewModelInventoryItem* NewItem);

private:
    /* 장착된 아이템이 바뀌어도 알린다 */
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetSlots, meta = (AllowPrivateAccess = "true"))
    TArray<FROPEquipmentSlotInfo> Slots;

    /* 선택한 슬롯. 없으면 빈 태그 */
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetSelectedSlotTag, meta = (AllowPrivateAccess = "true"))
    FGameplayTag SelectedSlotTag;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsSelectingItem, meta = (AllowPrivateAccess = "true"))
    bool bIsSelectingItem = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetCandidates, meta = (AllowPrivateAccess = "true"))
    TArray<TObjectPtr<UROPViewModelInventoryItem>> Candidates;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetSelectedCandidate, meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UROPViewModelInventoryItem> SelectedCandidate;

    TWeakObjectPtr<UROPViewModelInventory> InventoryViewModel;
    FDelegateHandle EquipmentStateChangedHandle;
    
        /* 다음에 창을 열 때 시작할 슬롯 (SetStartSlot) */
    FGameplayTag StartSlotTag;
};