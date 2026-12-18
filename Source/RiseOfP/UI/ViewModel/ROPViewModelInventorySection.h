// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include <MVVMViewModelBase.h>

#include "UI/Defines/ROPUIEnums.h"
#include "ROPViewModelInventorySection.generated.h"

class UROPViewModelInventoryItem;

/**
 * 인벤토리 탭 안의 섹션 하나 (예 : 소모품 탭의 "기본 아이템").
 *
 * 채우는 쪽 : UROPViewModelInventory (섹션을 다시 구성할 때만 SetItems)
 * 보는 쪽   : 섹션 위젯 (소제목 + TileView)
 *
 *  - SectionTag / Title / EntryType : 생성할 때 한 번 정하고 바뀌지 않는다. Fallback 섹션은 SectionTag가 비어 있다
 *  - Items : 구성원이나 순서가 바뀔 때만 알린다. 수량 변화는 각 아이템 ViewModel이 알린다
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelInventorySection : public UMVVMViewModelBase
{
    GENERATED_BODY()

#pragma region [Owner]
public:
    /* 생성 직후 한 번 초기화 */
    void Initialize(const FGameplayTag& InSectionTag, const FText& InTitle, EROPInventoryEntryType InEntryType);

    /* 정렬(SortOrder → ItemId → EntryId)한 뒤, 이전과 다를 때만 알린다 */
    void SetItems(TArray<TObjectPtr<UROPViewModelInventoryItem>>&& NewItems);
#pragma endregion

#pragma region Getters
public:
    const FGameplayTag& GetSectionTag() const { return SectionTag; }
    const FText& GetTitle() const { return Title; }
    EROPInventoryEntryType GetEntryType() const { return EntryType; }
    const TArray<TObjectPtr<UROPViewModelInventoryItem>>& GetItems() const { return Items; }
    bool IsEmpty() const { return Items.IsEmpty(); }
#pragma endregion

public:
    // 섹션 내에 있는 아이템들을 정렬하는 함수 
    /* SortOrder → ItemId → EntryId 순 정렬 (장비 창 후보 목록도 같은 순서를 쓴다) */
    static void SortItems(TArray<TObjectPtr<UROPViewModelInventoryItem>>& InOutItems);

private:
    UPROPERTY(BlueprintReadOnly, meta = (AllowPrivateAccess = "true"))
    FGameplayTag SectionTag;

    UPROPERTY(BlueprintReadOnly, meta = (AllowPrivateAccess = "true"))
    FText Title;

    UPROPERTY(BlueprintReadOnly, meta = (AllowPrivateAccess = "true"))
    EROPInventoryEntryType EntryType = EROPInventoryEntryType::Small;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetItems, meta = (AllowPrivateAccess = "true"))
    TArray<TObjectPtr<UROPViewModelInventoryItem>> Items;
};