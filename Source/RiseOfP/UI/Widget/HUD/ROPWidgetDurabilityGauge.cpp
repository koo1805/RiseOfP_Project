#include "ROPWidgetDurabilityGauge.h"
#include <Animation/WidgetAnimation.h>
#include <Components/CanvasPanel.h>
#include <Components/CanvasPanelSlot.h>
#include <Components/Image.h>
#include <Sound/SoundBase.h>

void UROPWidgetDurabilityGauge::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    RefreshFill();
}

void UROPWidgetDurabilityGauge::SetDurability(const FROPActiveWeaponDurability& NewDurability)
{
    const FROPActiveWeaponDurability Previous = Current;
    Current = NewDurability;

    RefreshFill();

    if (!Current.bHasDurability)
    {
        return;
    }

    const bool bSameWeapon = Previous.bHasDurability && Previous.EntryId == Current.EntryId;
    const bool bRepaired = bSameWeapon && Current.Ratio > Previous.Ratio;
    if (bRepaired)
    {
        SetRecoverGlow(1.f);
    }

    if (bRepaired && Current.Ratio >= 1.f)
    {
        PlayOnly(Ani_Durability_Full);
        if (FullSound)
        {
            PlaySound(FullSound);
        }
    }
    else if (Previous.Stage != Current.Stage)
    {
        PlayStageAnimation(bSameWeapon);
    }
}

void UROPWidgetDurabilityGauge::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (RecoverGlow > 0.f)
    {
        SetRecoverGlow(FMath::Max(0.f, RecoverGlow - InDeltaTime / RecoverGlowTime));
    }
}

void UROPWidgetDurabilityGauge::OnAnimationFinished_Implementation(const UWidgetAnimation* Animation)
{
    Super::OnAnimationFinished_Implementation(Animation);

    /* 다른 단계로 넘어가며 끊긴 경우에는 잇지 않는다 */
    if (Animation == Ani_Durability_Warning_Start && Current.Stage == EROPDurabilityStage::Warning)
    {
        PlayOnly(Ani_Durability_Warning, 0);
    }
    else if (Animation == Ani_Durability_Break && Current.Stage == EROPDurabilityStage::Broken)
    {
        PlayOnly(Ani_Durability_Broken);
    }
    else if (Animation == Ani_Durability_Broken && Current.Stage == EROPDurabilityStage::Broken)
    {
        /* 파손 연출이 투명하게 만든 채움을 되돌린다 */
        RefreshFill();
    }
}

void UROPWidgetDurabilityGauge::RefreshFill()
{
    if (UCanvasPanelSlot* MaskSlot = Mask ? Cast<UCanvasPanelSlot>(Mask->Slot) : nullptr)
    {
        MaskSlot->SetSize(FVector2D(GaugeWidth * FMath::Clamp(Current.Ratio, 0.f, 1.f), MaskSlot->GetSize().Y));
    }

    /* 원작 파손 연출은 채움을 투명하게 끝난다 (원작은 0에서 수리할 수 없다). 우리는 파손된 채로 채우므로 차오르는 것이 보여야 한다 */
    if (Current.Stage == EROPDurabilityStage::Broken)
    {
        if (UImage* Fill = Cast<UImage>(GetWidgetFromName(TEXT("Img_Durability"))))
        {
            Fill->SetOpacity(1.f);
        }
        if (UWidget* FillEnd = GetWidgetFromName(TEXT("Deco_Line")))
        {
            FillEnd->SetRenderOpacity(1.f);
        }
    }
}

void UROPWidgetDurabilityGauge::PlayStageAnimation(bool bSameWeapon)
{
    switch (Current.Stage)
    {
    case EROPDurabilityStage::Warning:
        PlayOnly(Ani_Durability_Warning_Start);
        break;

    case EROPDurabilityStage::Broken:
        /* 들고 있다가 깨진 순간에만 깨지는 연출. 이미 파손된 무기로 바꾼 것이면 바로 파손 모습 */
        PlayOnly(bSameWeapon ? Ani_Durability_Break : Ani_Durability_Broken);
        break;

    default:
        PlayOnly(Ani_Durability_Normal);
        break;
    }
}

void UROPWidgetDurabilityGauge::PlayOnly(UWidgetAnimation* Animation, int32 NumLoops)
{
    StopAllAnimations();
    if (Animation)
    {
        PlayAnimation(Animation, 0.f, NumLoops);
    }
}

void UROPWidgetDurabilityGauge::SetRecoverGlow(float Opacity)
{
    RecoverGlow = Opacity;

    for (UImage* Part : { Img_Start.Get(), FX_Recover.Get() })
    {
        if (Part)
        {
            Part->SetRenderOpacity(Opacity);
            Part->SetVisibility(Opacity > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        }
    }
}
