#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include <MVVMViewModelBase.h>
#include <Item/Inventory/ROPItemState_Durability.h>
#include "ROPViewModelActiveWeapon.generated.h"

class UROPInventoryManagerComponent;
class UROPViewModelInventory;
class UTexture2D;

/* 지금 들고 있는 무기의 그림 */
USTRUCT(BlueprintType)
struct FROPActiveWeaponIcon
{
    GENERATED_BODY()

    /* 활성 무기 슬롯 (무기가 없어도 채워진다. 슬롯 번호 표시용) */
    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    FGameplayTag SlotTag;

    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    bool bHasWeapon = false;

    /* true = 날 / 손잡이 그림을 나눠 보인다, false = 그림 하나 (Icon) */
    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    bool bSeparateParts = false;

    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    TSoftObjectPtr<UTexture2D> Icon;

    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    TSoftObjectPtr<UTexture2D> BladeIcon;

    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    TSoftObjectPtr<UTexture2D> HandleIcon;

    bool operator==(const FROPActiveWeaponIcon& Other) const
    {
        return SlotTag == Other.SlotTag && bHasWeapon == Other.bHasWeapon && bSeparateParts == Other.bSeparateParts
            && Icon == Other.Icon && BladeIcon == Other.BladeIcon && HandleIcon == Other.HandleIcon;
    }
};

/* 지금 들고 있는 무기의 내구도. 비율과 단계를 한 번에 알리려고 묶는다 */
USTRUCT(BlueprintType)
struct FROPActiveWeaponDurability
{
    GENERATED_BODY()

    /* 어느 무기의 값인지 (무기를 바꾼 것과 값이 변한 것을 구분한다) */
    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    FGuid EntryId;

    /* 내구도가 있는 무기인지 */
    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    bool bHasDurability = false;

    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    float Ratio = 1.f;

    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    EROPDurabilityStage Stage = EROPDurabilityStage::Normal;

    bool operator==(const FROPActiveWeaponDurability& Other) const
    {
        return EntryId == Other.EntryId && bHasDurability == Other.bHasDurability && Ratio == Other.Ratio && Stage == Other.Stage;
    }
};

/**
 * HUD 무기 칸 ViewModel (HUD와 같은 수명, 전역 컬렉션 "ActiveWeapon")
 * 채우는 쪽 : 스스로 (AROPHUD는 Initialize 1회만). 인벤토리 ViewModel의 장착 변경과 인벤토리 컴포넌트의 내구도 변경을 받는다
 * 보는 쪽   : UROPWidgetActiveWeapon (UIW_DPad_Weapon)
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelActiveWeapon : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    void Initialize(UROPViewModelInventory* InInventoryViewModel);
    void Deinitialize();

    const FROPActiveWeaponIcon& GetWeaponIcon() const { return WeaponIcon; }
    const FROPActiveWeaponDurability& GetDurability() const { return Durability; }

private:
    void HandleEquipmentStateChanged();
    void HandleItemDurabilityChanged(const FROPInventoryEntry& Entry);

    /* 인벤토리 ViewModel이 보는 컴포넌트가 바뀌었으면 내구도 구독을 옮긴다 */
    void RebindInventory(UROPInventoryManagerComponent* NewInventory);

    void RefreshIcon();
    void RefreshDurability();

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetWeaponIcon, meta = (AllowPrivateAccess = "true"))
    FROPActiveWeaponIcon WeaponIcon;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetDurability, meta = (AllowPrivateAccess = "true"))
    FROPActiveWeaponDurability Durability;

    TWeakObjectPtr<UROPViewModelInventory> InventoryViewModel;
    TWeakObjectPtr<UROPInventoryManagerComponent> BoundInventory;
    FDelegateHandle EquipmentStateChangedHandle;
    FDelegateHandle DurabilityChangedHandle;
};
