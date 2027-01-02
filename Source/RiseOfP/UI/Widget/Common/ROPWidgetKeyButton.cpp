// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetKeyButton.h"
#include <Components/Button.h>
#include <Components/Image.h>
#include <Components/TextBlock.h>
#include <Components/RichTextBlockImageDecorator.h>
#include <Engine/DataTable.h>
#include <Engine/Texture2D.h>

void UROPWidgetKeyButton::NativePreConstruct()
{
    Super::NativePreConstruct();

    /* 디자이너에서도 인스턴스 값이 바로 보이게 여기서 넣는다 */
    RefreshKeyButton();
}

void UROPWidgetKeyButton::NativeConstruct()
{
    Super::NativeConstruct();

    if (Btn)
    {
        Btn->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleButtonClicked);
        Btn->OnHovered.AddUniqueDynamic(this, &ThisClass::HandleButtonHovered);
        Btn->OnUnhovered.AddUniqueDynamic(this, &ThisClass::HandleButtonUnhovered);
    }

    SetHoverVisible(false);
}

void UROPWidgetKeyButton::NativeDestruct()
{
    if (Btn)
    {
        Btn->OnClicked.RemoveDynamic(this, &ThisClass::HandleButtonClicked);
        Btn->OnHovered.RemoveDynamic(this, &ThisClass::HandleButtonHovered);
        Btn->OnUnhovered.RemoveDynamic(this, &ThisClass::HandleButtonUnhovered);
    }

    Super::NativeDestruct();
}

void UROPWidgetKeyButton::SetKeyButton(FName InKeyImageRowName, const FText& InLabelText)
{
    KeyImageRowName = InKeyImageRowName;
    LabelText = InLabelText;

    RefreshKeyButton();
}

void UROPWidgetKeyButton::SetHoldGuide(bool bHold)
{
    for (UWidget* HoldWidget : { HoldGroup.Get(), static_cast<UWidget*>(QuadrangleBG.Get()), static_cast<UWidget*>(Img_Arrow.Get()) })
    {
        if (HoldWidget)
        {
            HoldWidget->SetVisibility(bHold ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        }
    }
}

void UROPWidgetKeyButton::RefreshKeyButton()
{
    /* 아무것도 지정하지 않은 인스턴스는 위젯 BP에 배치한 모습 그대로 둔다 (원작 로직이 채우던 다른 화면의 버튼들) */
    if (KeyImageRowName.IsNone() && LabelText.IsEmpty())
    {
        return;
    }

    if (Icon)
    {
        const FRichImageRow* ImageRow = (KeyImageTable && !KeyImageRowName.IsNone())
            ? KeyImageTable->FindRow<FRichImageRow>(KeyImageRowName, TEXT("ROPWidgetKeyButton"), false)
            : nullptr;

        if (ImageRow)
        {
            /* 표의 브러시 크기는 글 사이에 끼워 넣는 용도(32)라 버튼에서는 작다 → 그림 원래 크기(64, 넓은 키는 128 x 64)로 그린다 */
            FSlateBrush KeyBrush = ImageRow->Brush;
            if (const UTexture2D* KeyTexture = Cast<UTexture2D>(KeyBrush.GetResourceObject()))
            {
                KeyBrush.ImageSize = FVector2D(KeyTexture->GetSizeX(), KeyTexture->GetSizeY());
            }
            Icon->SetBrush(KeyBrush);
        }

        Icon->SetVisibility(ImageRow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    const bool bHasLabel = !LabelText.IsEmpty();
    if (Text_Label)
    {
        Text_Label->SetText(LabelText);
    }

    if (TextGroup)
    {
        TextGroup->SetVisibility(bHasLabel ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}

void UROPWidgetKeyButton::HandleButtonClicked()
{
    OnClicked.Broadcast();
}

void UROPWidgetKeyButton::HandleButtonHovered()
{
    SetHoverVisible(true);
}

void UROPWidgetKeyButton::HandleButtonUnhovered()
{
    SetHoverVisible(false);
}

void UROPWidgetKeyButton::SetHoverVisible(bool bVisible)
{
    if (!SelectedBG)
    {
        return;
    }

    for (const FName& HoverWidgetName : HoverWidgetNames)
    {
        if (UWidget* HoverWidget = SelectedBG->GetWidgetFromName(HoverWidgetName))
        {
            HoverWidget->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
        }
    }
}
