// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <concepts>
#include <GameplayTagContainer.h>
#include <Net/Serialization/FastArraySerializer.h>
#include <StructUtils/InstancedStruct.h>
#include "ROPInventoryContainer.generated.h"

class UROPInventoryManagerComponent;

/* 아이템 상태를 언제까지 유지하는지 */
UENUM()
enum class EROPItemStateLifetime : uint8
{
    /* 저장한다. 맵을 옮기거나 다시 접속해도 유지된다 (예 : 강화 수치) */
    Persistent,

    /* 저장하지 않고, 맵을 옮기면 버린다 (예 : 내구도) */
    Map,
};

/*
 * 아이템 인스턴스별 동적 상태 기반 구조체
 * 일부 아이템만 가지는 값(강화 수치, 내구도 등)은 이 구조체를 상속해 FROPInventoryEntry::States에 넣는다.
 * 복제되므로 값만 넣고, 액터나 에셋 포인터는 넣지 않는다.
 */
USTRUCT()
struct FROPItemState
{
    GENERATED_BODY()

public:
    virtual ~FROPItemState() = default;

    /* 유지 기간. 정하지 않은 상태는 저장해야 하는 값으로 본다 (빠뜨리면 저장할 때 오류 로그로 드러난다) */
    virtual EROPItemStateLifetime GetLifetime() const { return EROPItemStateLifetime::Persistent; }
};

/*
 * 인벤토리 항목 (아이템 인스턴스)
 * 플레이 중 바뀌는 값만 가진다. 정적 정보는 ItemId로 UROPItemSubsystem에서 UROPItemData를 받아 쓴다.
 * 값은 UROPInventoryManagerComponent의 함수로만 바꾼다 (바꾼 뒤 MarkItemDirty가 필요하기 때문).
 */
USTRUCT()
struct FROPInventoryEntry : public FFastArraySerializerItem
{
    GENERATED_BODY()

public:
    /* 항목 고유 ID. 서버가 부여하며(FGuid::NewGuid) 다른 인벤토리로 옮겨도 유지할 수 있다. 
    UI와 요청은 이 ID로 항목을 가리킨다 */
    UPROPERTY()
    FGuid EntryId;

    /* 아이템 ID (UROPItemData의 PrimaryAssetId) */
    UPROPERTY()
    FPrimaryAssetId ItemId;

    /* 보유 수량 */
    UPROPERTY()
    int32 Quantity = 1;
    
    /* 보유 수량을 넘긴 경우 창고에 보관하고 있다고 처리하고 표시할 수량 */
    UPROPERTY()
    int32 StorageQuantity = 0;

    /* 장착된 슬롯. 장착하지 않았으면 빈 태그 */
    UPROPERTY()
    FGameplayTag EquippedSlotTag;

    /* 아이템별 고유 상태 (필요한 아이템만 가진다) */
    UPROPERTY()
    TArray<TInstancedStruct<FROPItemState>> States;

public:
    bool IsValid() const
    {
        return EntryId.IsValid() && ItemId.IsValid();
    }

    bool IsEquipped() const
    {
        return EquippedSlotTag.IsValid();
    }

    /* 고유 상태 반환. 없으면 nullptr */
    template<std::derived_from<FROPItemState> T>
    const T* GetState() const
    {
        for (const TInstancedStruct<FROPItemState>& State : States)
        {
            if (const T* Found = State.GetPtr<T>())
            {
                return Found;
            }
        }

        return nullptr;
    }

    /* 고유 상태 반환 (수정용). 없으면 기본값으로 만든다. 서버에서 인벤토리 컴포넌트만 부른다 */
    template<std::derived_from<FROPItemState> T>
    T& FindOrAddState(bool& bOutAdded)
    {
        bOutAdded = false;
        for (TInstancedStruct<FROPItemState>& State : States)
        {
            if (T* Found = State.GetMutablePtr<T>())
            {
                return *Found;
            }
        }

        bOutAdded = true;
        TInstancedStruct<FROPItemState>& NewState = States.AddDefaulted_GetRef();
        NewState.InitializeAs<T>();
        return NewState.GetMutable<T>();
    }

    /* 맵을 옮길 때 버리는 상태를 지운다 */
    void RemoveMapStates()
    {
        States.RemoveAll([](const TInstancedStruct<FROPItemState>& State)
        {
            const FROPItemState* ItemState = State.GetPtr();
            return !ItemState || EROPItemStateLifetime::Map == ItemState->GetLifetime();
        });
    }

#pragma region[FastArray Callbacks - Client]
public:
    void PreReplicatedRemove(const struct FROPInventoryContainer& InArraySerializer);
    void PostReplicatedAdd(const struct FROPInventoryContainer& InArraySerializer);
    void PostReplicatedChange(const struct FROPInventoryContainer& InArraySerializer);
#pragma endregion
};

/* 인벤토리 항목 목록 (항목 단위로 복제) */
USTRUCT()
struct FROPInventoryContainer : public FFastArraySerializer
{
    GENERATED_BODY()

public:
    UPROPERTY()
    TArray<FROPInventoryEntry> Entries;

    /* 이 목록을 가진 컴포넌트 (복제 콜백을 넘겨줄 대상) */
    UPROPERTY(NotReplicated)
    TObjectPtr<UROPInventoryManagerComponent> OwnerComponent = nullptr;

public:
    bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
    {
        return FFastArraySerializer::FastArrayDeltaSerialize<FROPInventoryEntry, FROPInventoryContainer>(Entries, DeltaParms, *this);
    }
};

template<>
struct TStructOpsTypeTraits<FROPInventoryContainer> : public TStructOpsTypeTraitsBase2<FROPInventoryContainer>
{
    enum
    {
        WithNetDeltaSerializer = true,
    };
};