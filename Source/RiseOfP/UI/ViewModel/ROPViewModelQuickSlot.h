#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include "ROPViewModelQuickSlot.generated.h"

class UROPViewModelInventory;
class UROPViewModelQuickSlotBeltGroup;

/**
 * HUD 퀵슬롯 ViewModel (HUD와 같은 수명, 전역 컬렉션 "QuickSlot")
 * 채우는 쪽 : AROPHUD (Initialize 1회). 인벤토리 ViewModel의 OnEquipmentStateChanged를 받아 두 벨트 묶음을 다시 계산한다
 * 보는 쪽   : UROPWidgetQuickSlot (UIW_HUD_QuickSlot)
 * 보조가방(Pouch)은 아직 없다
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelQuickSlot : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    void Initialize(UROPViewModelInventory* InInventoryViewModel);
    void Deinitialize();

    UROPViewModelQuickSlotBeltGroup* GetUpperBelts() const { return UpperBelt; }
    UROPViewModelQuickSlotBeltGroup* GetLowerBelts() const { return LowerBelt; }

private:
    void RefreshBelts();

private:
    /* 생성 후 바뀌지 않으므로 FieldNotify가 필요 없다 */
    UPROPERTY(BlueprintReadOnly, meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UROPViewModelQuickSlotBeltGroup> UpperBelt;

    UPROPERTY(BlueprintReadOnly, meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UROPViewModelQuickSlotBeltGroup> LowerBelt;

    TWeakObjectPtr<UROPViewModelInventory> InventoryViewModel;
    FDelegateHandle EquipmentStateChangedHandle;
};