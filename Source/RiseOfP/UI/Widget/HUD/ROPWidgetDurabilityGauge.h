#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <UI/ViewModel/ROPViewModelActiveWeapon.h>
#include "ROPWidgetDurabilityGauge.generated.h"

class UCanvasPanel;
class UImage;
class USoundBase;
class UWidgetAnimation;

/**
 * 무기 내구도 게이지 (원작 HUD/UIW_DPad_Durability의 부모)
 * 값은 무기 칸(UROPWidgetActiveWeapon)이 넣어 준다
 *  - Mask : 채움을 자르는 패널. 폭 = GaugeWidth x 비율
 *  - 단계가 바뀔 때만 원작 애니메이션을 재생한다 (경고 = 시작 후 반복 깜빡임, 파손 = 깨짐 후 파손 유지)
 *  - 채워지는 동안 끝부분이 빛난다 (Img_Start, FX_Recover)
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetDurabilityGauge : public UROPUserWidget
{
    GENERATED_BODY()

public:
    void SetDurability(const FROPActiveWeaponDurability& NewDurability);

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual void OnAnimationFinished_Implementation(const UWidgetAnimation* Animation) override;

private:
    void RefreshFill();
    void PlayStageAnimation(bool bSameWeapon);
    void PlayOnly(UWidgetAnimation* Animation, int32 NumLoops = 1);
    void SetRecoverGlow(float Opacity);

protected:
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UCanvasPanel> Mask;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Start;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> FX_Recover;

    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Durability_Normal;

    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Durability_Warning_Start;

    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Durability_Warning;

    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Durability_Break;

    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Durability_Broken;

    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Durability_Full;

    /* 가득 찼을 때의 채움 폭 (원작 244) */
    UPROPERTY(EditDefaultsOnly, Category = "Durability", meta = (ClampMin = "1.0"))
    float GaugeWidth = 244.f;

    /* 채워질 때 켜진 빛이 사라지는 시간 (원작 0.3초) */
    UPROPERTY(EditDefaultsOnly, Category = "Durability", meta = (ClampMin = "0.01"))
    float RecoverGlowTime = 0.3f;

    /* 수리해서 가득 찼을 때 (원작 SD_DurabilityFull) */
    UPROPERTY(EditDefaultsOnly, Category = "Durability")
    TObjectPtr<USoundBase> FullSound;

private:
    FROPActiveWeaponDurability Current;

    /* 채움 빛의 남은 불투명도 */
    float RecoverGlow = 0.f;
};
