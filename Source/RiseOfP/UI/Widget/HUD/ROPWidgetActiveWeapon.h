#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include <GameplayTagContainer.h>
#include <UI/ViewModel/ROPViewModelActiveWeapon.h>
#include "ROPWidgetActiveWeapon.generated.h"

class UImage;
class UTexture2D;
class UWidgetAnimation;
class UROPWidgetFableSlotUnit;
class UROPWidgetKeyButton;
class UROPWidgetDurabilityGauge;

/**
 * HUD 무기 칸 (원작 HUD/UIW_DPad_Weapon의 부모. 오른쪽 아래)
 *  - 일체형 무기         : BG_Heroic + Img_Heroic (그림 하나)
 *  - 날 / 손잡이 분리형  : BG_Blade + BG_Handle + Group_Normal(Img_Blade, Img_Handle)
 *    어느 쪽인지는 아이템 데이터(FROPItemProperty_WeaponInfo::bSeparatePartIcons)가 정한다
 *  - 무기가 없으면 분리형 빈 칸을 흐리게 보인다
 *  - 내구도 단계에 따라 바탕과 그림의 색을 바꾸고, 값은 DPad_Durability에 넘긴다
 *  - Fable 묶음 : 날 / 손잡이 페이블아츠의 종류 아이콘, 필요한 칸, 키 안내 (값은 ViewModel의 Fable)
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

#pragma region [Fable]
private:
    /* 날 / 손잡이 한쪽의 위젯 묶음 (이름으로 찾는다 : 원작 위젯 BP에서 변수가 아닌 것이 섞여 있다) */
    struct FFableSideWidgets
    {
        TArray<TWeakObjectPtr<UROPWidgetFableSlotUnit>> Units;
        /* 이어서 누르는 키와, 그 키 앞의 화살표 (첫 키는 화살표 없음) */
        TArray<TWeakObjectPtr<UROPWidgetKeyButton>> Keys;
        TArray<TWeakObjectPtr<UWidget>> Arrows;
        TWeakObjectPtr<UImage> TypeIcon;
        TWeakObjectPtr<UWidget> BuffEffect;
        TWeakObjectPtr<UWidget> KeyGroup;
    };

    void CollectFableWidgets();

    /* 값이 바뀐 만큼만 연출을 재생한다 (처음 그릴 때는 연출 없음) */
    void RefreshFable();
    void RefreshFableSide(const FFableSideWidgets& Widgets, const FROPWeaponFableSide& Side, FName KeyName, bool bChanged) const;

protected:
    /* 페이블아츠 묶음 (종류 아이콘, 칸, 키 안내) */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Fable;

    /* 손잡이 키 앞의 가드 키와 + */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Fable_Guard;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Plus_1;

    /* 쓸 수 있게 된 순간의 번쩍임 */
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_FableActive_Blade;

    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_FableActive_Handle;

    /* 페이블아츠 종류 -> 아이콘 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Fable")
    TMap<EROPFableArtType, TObjectPtr<UTexture2D>> FableTypeIcons;

    /* 쓸 수 없는 키의 불투명도 (원작 값) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Fable", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float DisabledKeyOpacity = 0.5f;

private:
    FFableSideWidgets BladeWidgets;
    FFableSideWidgets HandleWidgets;

    /* 마지막으로 그린 값 */
    TOptional<FROPActiveWeaponFable> ShownFable;
#pragma endregion
};
