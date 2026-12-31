// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include <GameplayTagContainer.h>
#include "ROPEquipmentActorComponent.generated.h"

class UROPItemData;

/* 장비 종류 하나에 붙어 있는 액터 정보 */
USTRUCT()
struct FROPEquipmentActorEntry
{
    GENERATED_BODY()

public:
    /* 장비 종류 태그 (예: Item.EquipmentSlots.Weapons, Item.EquipmentSlots.LegionArm). 종류마다 액터 하나 */
    UPROPERTY()
    FGameplayTag SlotTag;

    /* 붙어 있는 장비의 아이템 ID */
    UPROPERTY()
    FPrimaryAssetId ItemId;

    /* 붙어 있는 액터. AttachActor 속성이 없는 아이템이면 nullptr (클라이언트는 복제가 도착하기 전까지 nullptr) */
    UPROPERTY()
    TObjectPtr<AActor> Actor = nullptr;

    /*
     * 서버가 지정하는 "아직 보이면 안 됨" 표시. 무기 전환처럼 새 액터가 몽타주보다 먼저 복제되어 도착해도 보이지 않게 한다.
     * 서버에서 숨김 구간(WeaponHide 노티파이)이 끝나면 꺼진다. 조작 중인 캐릭터에는 적용하지 않는다 (자기 몽타주의 노티파이만 따른다).
     */
    UPROPERTY()
    bool bPendingReveal = false;
};

/*
 * 장비 종류의 아이템이 바뀌었을 때 (서버와 모든 클라이언트에서 발생)
 * ItemData는 로드가 끝난 뒤 넘어온다. 장비가 없어진 경우 ItemId는 빈 값, ItemData는 nullptr
 */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FROPOnEquipmentActorChanged, const FGameplayTag& /* SlotTag */, const FPrimaryAssetId& /* ItemId */, const UROPItemData* /* ItemData */);

/* 무기를 넣거나 꺼냈을 때 (서버와 모든 클라이언트에서 발생) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnWeaponSheathedChanged, bool /* bSheathed */);

/**
 * 캐릭터에 붙는 장비 액터(무기, 리전암 등) 관리 컴포넌트 (캐릭터에 붙인다)
 *
 * 장비 액터의 생성 / 부착 / 제거만 담당한다. 아이템 보유와 장비 슬롯은 인벤토리(PlayerState)가 관리한다.
 *  - 장비 종류 태그(SlotTag)마다 액터 하나를 가진다. 보통 슬롯 묶음 태그를 쓴다.
 *    예) 무기 슬롯 1, 2 중 활성 무기 → Item.EquipmentSlots.Weapons / 리전암 → Item.EquipmentSlots.LegionArm
 *  - 서버 : SetEquipmentActor로 아이템의 AttachActor 속성에 따라 액터를 스폰해 캐릭터 메시 소켓에 붙인다.
 *  - 장비 종류별 아이템 ID를 모든 클라이언트에 복제한다.
 *    인벤토리는 소유자에게만 복제되므로, 다른 플레이어는 이 값으로 어떤 장비인지 알게 된다.
 *  - OnEquipmentActorChanged : 각 머신에서 장비에 맞는 처리(ActionGroup 전환 등)를 이어 붙이는 지점.
 *
 * 몬스터처럼 인벤토리가 없는 캐릭터는 SetEquipmentActor를 직접 부르면 된다.
 */
UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class RISEOFP_API UROPEquipmentActorComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UROPEquipmentActorComponent();

#pragma region[Parent Functions Override]
public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
#pragma endregion

#pragma region[Server Functions]
public:
    /* 장비 종류에 아이템 지정. 그 종류의 기존 액터를 제거하고 새 액터를 스폰해 붙인다. ItemId가 비어 있으면 제거 */
    bool SetEquipmentActor(const FGameplayTag& SlotTag, const FPrimaryAssetId& ItemId);

    /* 장비 종류의 액터 제거 */
    void ClearEquipmentActor(const FGameplayTag& SlotTag);

    /* 모든 장비 액터 제거 */
    void ClearAllEquipmentActors();

    /*
     * 장비 종류에 "아직 보이면 안 됨" 표시를 켜거나 끈다 (복제됨).
     * 장비를 바꾸기 직전에 켜 두면, 다른 클라이언트에 새 액터가 숨겨진 상태로 도착한다.
     * 서버에서 그 종류의 숨김 구간이 끝나면 자동으로 꺼진다. 숨김 구간이 불리지 않는 경우를 대비해 직접 끌 수도 있다.
     */
    void SetPendingReveal(const FGameplayTag& SlotTag, bool bPendingReveal);

    /*
     * 무기를 넣거나 꺼낸다 (복제됨). 넣은 동안 양손 무기 액터가 모든 머신에서 숨겨진다.
     * 장비 지정은 그대로 남는다. 넣은 채로 무기가 바뀌면 새 무기도 숨겨진 상태로 붙는다.
     */
    void SetWeaponSheathed(bool bSheathed);
#pragma endregion

#pragma region[Query Functions]
public:
    /* 장비 종류에 붙어 있는 액터. 없으면 nullptr */
    UFUNCTION(BlueprintPure, Category = "EquipmentActor")
    AActor* GetEquipmentActor(const FGameplayTag& SlotTag) const;

    /* 장비 종류에 지정된 아이템 ID. 없으면 빈 값 */
    FPrimaryAssetId GetEquipmentItemId(const FGameplayTag& SlotTag) const;

    /* 무기를 넣고 있는지 */
    UFUNCTION(BlueprintPure, Category = "EquipmentActor")
    bool IsWeaponSheathed() const { return bWeaponSheathed; }

    /* 전체 장비 액터 정보 */
    const TArray<FROPEquipmentActorEntry>& GetEquipmentActorEntries() const { return EquipmentActors; }
#pragma endregion

#pragma region[Local Functions]
public:
    /*
     * 장비 종류의 액터를 이 머신에서만 숨기거나 다시 보이게 한다 (복제하지 않는다).
     * 무기 전환 몽타주의 노티파이처럼 각 머신에서 같은 시점에 불리는 곳에서 쓴다.
     * 숨김 요청은 횟수로 센다 (숨김 2번이면 보이기도 2번 불러야 보인다).
     * 숨긴 동안 액터가 바뀌거나 늦게 복제되어 도착해도 숨김 상태가 그대로 적용된다.
     */
    void SetEquipmentActorHidden(const FGameplayTag& SlotTag, bool bHidden);

    /* 장비 종류의 액터가 이 머신에서 숨김 상태인지 */
    bool IsEquipmentActorHidden(const FGameplayTag& SlotTag) const;

    /* 모든 장비 액터의 숨김 상태를 다시 맞춘다 (소유 캐릭터 액터가 통째로 숨겨지거나 다시 보일 때) */
    void RefreshEquipmentActorsHidden() const;

    /*
     * 조작 중인 클라이언트 전용 : 곧 이 아이템으로 바뀔 것이라고 미리 알려 둔다 (복제하지 않는다).
     * 서버의 교체가 도착할 때까지, 그 종류에 붙어 있는 이전 장비 액터를 숨긴다.
     * 네트워크가 느려 숨김 구간(노티파이)이 먼저 끝나도 이전 무기가 다시 보이지 않게 하기 위함.
     * 예측한 아이템이 실제로 도착하면 자동으로 해제된다. 예측이 틀렸거나 취소되면 ClearPredictedItem으로 해제한다.
     */
    void SetPredictedItem(const FGameplayTag& SlotTag, const FPrimaryAssetId& ItemId);
    void ClearPredictedItem(const FGameplayTag& SlotTag);
#pragma endregion

#pragma region[Member Functions]
private:
    bool HasAuthority() const;

    const FROPEquipmentActorEntry* FindEntry(const FGameplayTag& SlotTag) const;
    FROPEquipmentActorEntry* FindEntryMutable(const FGameplayTag& SlotTag);

    /* 액터를 스폰해 소유 캐릭터의 메시 소켓에 붙인다 (서버) */
    AActor* SpawnAndAttachActor(TSubclassOf<AActor> ActorClass, const FName& AttachSocketName);

    /* 장비 변경 통지. ItemData 로드 후 OnEquipmentActorChanged 발생 */
    void NotifyEquipmentActorChanged(const FGameplayTag& SlotTag);
    void OnEquipmentItemDataLoaded(const FPrimaryAssetId& ItemId, const UROPItemData* ItemData, FGameplayTag SlotTag);

    UFUNCTION()
    void OnRep_EquipmentActors(const TArray<FROPEquipmentActorEntry>& PreviousEquipmentActors);

    UFUNCTION()
    void OnRep_WeaponSheathed();

    /* 무기를 넣거나 꺼낸 상태를 붙어 있는 액터에 적용하고 알린다 */
    void HandleWeaponSheathedChanged();

    /* 이 머신의 숨김 상태(소유 캐릭터 숨김 + 무기를 넣은 상태 + 로컬 숨김 요청 + 서버의 보이기 대기 표시)를 장비 액터에 적용 */
    void ApplyEquipmentActorHidden(const FROPEquipmentActorEntry& Entry) const;

    /* 소유 캐릭터가 이 머신에서 조작 중인지 */
    bool IsOwnerLocallyControlled() const;
#pragma endregion

public:
    /* 장비 종류의 아이템이 바뀌었을 때 */
    FROPOnEquipmentActorChanged OnEquipmentActorChanged;

    /* 무기를 넣거나 꺼냈을 때 */
    FROPOnWeaponSheathedChanged OnWeaponSheathedChanged;

private:
    /* 장비 종류별 액터 정보 (종류가 몇 개 안 되므로 배열로 둔다) */
    UPROPERTY(ReplicatedUsing = OnRep_EquipmentActors)
    TArray<FROPEquipmentActorEntry> EquipmentActors;

    /* 무기를 넣고 있는지 여부 */
    UPROPERTY(ReplicatedUsing = OnRep_WeaponSheathed)
    bool bWeaponSheathed = false;

    /* 장비 종류별 숨김 요청 횟수 (이 머신에서만 쓰는 값) */
    TMap<FGameplayTag, int32> HiddenRequestCounts;

    /* 장비 종류별 예측 아이템 (조작 중인 클라이언트에서만 쓰는 값). 실제 아이템이 이와 다르면 그 액터를 숨긴다 */
    TMap<FGameplayTag, FPrimaryAssetId> PredictedItemIds;
};
