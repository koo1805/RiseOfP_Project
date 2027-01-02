#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include <AttributeSet.h>
#include <GameplayEffectTypes.h>
#include <MVVMViewModelBase.h>
#include <Data/ActionGroup/ROPActionProperty.h>
#include <Item/Inventory/ROPItemState_Durability.h>
#include "ROPViewModelActiveWeapon.generated.h"

class UROPInventoryManagerComponent;
class UROPViewModelInventory;
class UTexture2D;
class UAbilitySystemComponent;
class UROPActionGroupData;
class UROPInputComponent;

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

/* 무기 칸의 페이블아츠 한쪽 (날 또는 손잡이) */
USTRUCT(BlueprintType)
struct FROPWeaponFableSide
{
    GENERATED_BODY()

    /* 보일 페이블아츠가 있는지 (시작 동작에 Fable Display 속성이 있다) */
    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    bool bValid = false;

    /* 지금 상태에서 시작할 동작. 바뀌면 다른 페이블아츠가 된 것이다 (변형 대검의 형태 변환) */
    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    FName StartAction;

    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    EROPFableArtType Type = EROPFableArtType::Attack;

    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    EROPFableInputStyle InputStyle = EROPFableInputStyle::Press;

    /* 그릴 칸 수 / 그중 켜진 칸 수 */
    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    int32 SlotCount = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    int32 ActiveCount = 0;

    /* 앞에서부터 또렷하게 보일 키 수 (나머지는 흐리게) */
    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    int32 EnabledKeyCount = 0;

    /* 이번 변경에서 이쪽 페이블아츠가 쓴 칸 수 (소모 연출용. 쓴 순간에만 0보다 크다) */
    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    int32 JustConsumed = 0;

    /* 이쪽 페이블아츠로 건 버프가 남아 있는지 */
    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    bool bBuffActive = false;

    bool operator==(const FROPWeaponFableSide& Other) const = default;
};

/* 무기 칸의 페이블아츠 정보. 한 번에 알리려고 묶는다 */
USTRUCT(BlueprintType)
struct FROPActiveWeaponFable
{
    GENERATED_BODY()

    /* 어느 무기의 값인지 */
    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    FGuid EntryId;

    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    FROPWeaponFableSide Blade;

    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    FROPWeaponFableSide Handle;

    /* 지금 가득 찬 칸 수 */
    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    int32 Units = 0;

    /* 페이블아츠를 쓰는 중인지 */
    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    bool bInUse = false;

    /* 키 이름 (키 그림 표의 행 이름). 손잡이는 GuardKey + HandleKey */
    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    FName BladeKey;

    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    FName GuardKey;

    UPROPERTY(BlueprintReadOnly, Category = "Fable")
    FName HandleKey;

    bool operator==(const FROPActiveWeaponFable& Other) const = default;
};

/**
 * HUD 무기 칸 ViewModel (HUD와 같은 수명, 전역 컬렉션 "ActiveWeapon")
 * 채우는 쪽 : 스스로 (AROPHUD는 Initialize 1회만). 인벤토리 ViewModel의 장착 변경과 인벤토리 컴포넌트의 내구도 변경, ASC의 페이블·태그 변경을 받는다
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

#pragma region [Fable]
public:
    const FROPActiveWeaponFable& GetFable() const { return Fable; }

    /* 키 안내에 쓸 입력 컴포넌트 (AROPHUD가 입력 컴포넌트를 잡을 때 넣는다) */
    void SetInputComponent(UROPInputComponent* InInputComponent);

private:
    /* 페이블 값과 태그를 볼 ASC를 바꾼다 (인벤토리와 같은 PlayerState의 것) */
    void RebindAbilitySystem(UAbilitySystemComponent* NewASC);

    /* 활성 무기의 액션 그룹을 다시 찾고, 그 콤보 표의 시작 조건에 쓰인 태그를 구독한다 */
    void RefreshFableActionGroup();
    void BindFableTags();
    void UnbindFableTags();

    void HandleFableChanged(const FOnAttributeChangeData& Data);
    void HandleFableTagChanged(const FGameplayTag Tag, int32 NewCount);
    void HandleInputConfigsChanged();

    /* 다시 계산해 알린다. JustConsumed = 방금 쓴 칸 수 (소모 연출용) */
    void RefreshFable(int32 BladeJustConsumed = 0, int32 HandleJustConsumed = 0);

    /* 한쪽 계산. UsedUnits = 지금 쓰는 중인 페이블아츠가 이어서 쓴 칸 수 */
    FROPWeaponFableSide MakeFableSide(const FGameplayTag& InputTag, int32 Units, int32 UsedUnits, bool bInUse) const;

    /* 지금 태그에서 이 입력으로 시작할 동작. 없으면 NAME_None */
    FName FindFableStartAction(const FGameplayTag& InputTag) const;

    /* 손잡이 입력(가드 + 페이블)으로 들어간 동작인지 */
    bool IsHandleAction(const FName& ActionName) const;

private:
    /* 이어서 쓰는 페이블아츠(연속, 누르고 있기)에 그릴 칸 수 (원작 MaxFableSlotCount) */
    static constexpr int32 ChainSlotCount = 3;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetFable, meta = (AllowPrivateAccess = "true"))
    FROPActiveWeaponFable Fable;

    /* 활성 무기의 액션 그룹 (아이템 데이터가 잡고 있다) */
    TWeakObjectPtr<const UROPActionGroupData> FableActionGroup;

    TWeakObjectPtr<UAbilitySystemComponent> BoundASC;
    TWeakObjectPtr<UROPInputComponent> BoundInput;
    TMap<FGameplayTag, FDelegateHandle> FableTagHandles;
    FDelegateHandle FableChangedHandle;
    FDelegateHandle InputConfigsChangedHandle;

    /* 지금 쓰는 중인 페이블아츠가 이어서 쓴 칸 수 (끝나면 0) */
    int32 BladeUsedUnits = 0;
    int32 HandleUsedUnits = 0;
#pragma endregion
};
