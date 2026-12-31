#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include <GameplayTagContainer.h>
#include "ROPWidgetActiveWeapon.generated.h"

class UImage;
class UTexture2D;
class UROPViewModelActiveWeapon;
class UROPWidgetDurabilityGauge;

/**
 * HUD 무기 칸 (원작 HUD/UIW_DPad_Weapon의 부모. 오른쪽 아래)
 *  - 일체형 무기         : BG_Heroic + Img_Heroic (그림 하나)
 *  - 날 / 손잡이 분리형  : BG_Blade + BG_Handle + Group_Normal(Img_Blade, Img_Handle)
 *    어느 쪽인지는 아이템 데이터(FROPItemProperty_WeaponInfo::bSeparatePartIcons)가 정한다
 *  - 무기가 없으면 분리형 빈 칸을 흐리게 보인다
 *  - 내구도 단계에 따라 바탕과 그림의 색을 바꾸고, 값은 DPad_Durability에 넘긴다
 * ViewModel은 전역 컬렉션에서 ViewModelName으로 찾는다 (AROPHUD가 위젯보다 먼저 등록)
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetActiveWeapon : public UROPUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

private:
    void BindViewModel();
    void UnbindViewModel();
    void HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    void RefreshIcon();
    void RefreshDurability();
    void RefreshColors();

    void SetPartVisible(UWidget* Part, bool bVisible) const;
    void SetPartIcon(UImage* Part, const TSoftObjectPtr<UTexture2D>& Icon) const;

protected:
    /* 전역 컬렉션에서 찾을 이름 (AROPHUD::ActiveWeaponViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon")
    FName ViewModelName = TEXT("ActiveWeapon");

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> BG_Heroic;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Heroic;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> BG_Blade;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> BG_Handle;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Normal;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Blade;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Handle;

    /* 슬롯 번호 (Ⅰ / Ⅱ) */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_EquipSlot;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetDurabilityGauge> DPad_Durability;

    /* 무기 슬롯 -> 번호 그림 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (Categories = "Item.EquipmentSlots.Weapons"))
    TMap<FGameplayTag, TObjectPtr<UTexture2D>> SlotNumberIcons;

    /* 무기가 없을 때의 바탕 색 (아래 색은 모두 원작 값) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Color")
    FLinearColor EmptyBackgroundColor = FLinearColor(1.f, 1.f, 1.f, 0.49804f);

    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Color")
    FLinearColor WarningBackgroundColor = FLinearColor(0.67244f, 0.022174f, 0.022174f, 1.f);

    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Color")
    FLinearColor BrokenBackgroundColor = FLinearColor(0.57758f, 0.004777f, 0.004777f, 1.f);

    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Color")
    FLinearColor BrokenIconColor = FLinearColor(0.43229f, 0.012759f, 0.025945f, 1.f);

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelActiveWeapon> ViewModel;
};
