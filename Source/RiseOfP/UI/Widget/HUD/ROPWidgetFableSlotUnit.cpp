#include "ROPWidgetFableSlotUnit.h"
#include <Animation/WidgetAnimation.h>
#include <Components/Image.h>

void UROPWidgetFableSlotUnit::SetActive(bool bActive, bool bPlayEffect)
{
    SetPartVisible(Active, bActive);
    SetPartVisible(Inactive, !bActive);

    if (!Ani_Effect)
    {
        return;
    }

    if (!bActive)
    {
        StopAnimation(Ani_Effect);
    }
    else if (bPlayEffect)
    {
        PlayAnimation(Ani_Effect);
    }
}

void UROPWidgetFableSlotUnit::PlayUse()
{
    if (Ani_Use)
    {
        /* 끝나면 불투명도 0이라 보이는 채로 둬도 된다 */
        SetPartVisible(Use, true);
        PlayAnimation(Ani_Use);
    }
}

void UROPWidgetFableSlotUnit::SetPartVisible(UWidget* Part, bool bVisible) const
{
    if (Part)
    {
        Part->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}
