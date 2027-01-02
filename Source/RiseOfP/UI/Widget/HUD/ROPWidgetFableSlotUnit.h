#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include "ROPWidgetFableSlotUnit.generated.h"

class UImage;
class UWidgetAnimation;

/**
 * 무기 칸 페이블아츠의 칸 하나 (원작 UIW_HUD_FrenzyUnit의 부모)
 *  - 켜짐 : Active, 꺼짐 : Inactive
 *  - 켜질 때 Ani_Effect(푸른 번쩍임), 이 칸을 썼을 때 Ani_Use(흰 막대가 아래로 내려가며 사라짐)
 * 몇 칸을 켤지는 UROPWidgetActiveWeapon이 정한다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetFableSlotUnit : public UROPUserWidget
{
    GENERATED_BODY()

public:
    /* bPlayEffect = 켜질 때의 번쩍임을 재생할지 */
    void SetActive(bool bActive, bool bPlayEffect);

    /* 이 칸을 쓴 연출 */
    void PlayUse();

private:
    void SetPartVisible(UWidget* Part, bool bVisible) const;

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Active;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Inactive;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Use;

    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Effect;

    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Use;
};
