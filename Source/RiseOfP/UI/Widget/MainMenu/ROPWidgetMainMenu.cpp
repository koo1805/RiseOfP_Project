// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetMainMenu.h"
#include <Components/TextBlock.h>
#include <Components/RichTextBlock.h>
#include <Animation/WidgetAnimation.h>
#include <Engine/World.h>
#include <TimerManager.h>
#include <GameFramework/PlayerController.h>

UROPWidgetMainMenu::UROPWidgetMainMenu(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    /* 키 입력을 직접 받는다 */
    SetIsFocusable(true);
}

void UROPWidgetMainMenu::NativeConstruct()
{
    Super::NativeConstruct();

    /* 화면 아무 곳을 눌러도 이 위젯이 받는다 */
    SetVisibility(ESlateVisibility::Visible);

    if (URichTextBlock* RichText = Cast<URichTextBlock>(KeyBindText))
    {
        RichText->SetText(PressAnyKeyText);
    }
    else if (UTextBlock* PlainText = Cast<UTextBlock>(KeyBindText))
    {
        PlainText->SetText(PressAnyKeyText);
    }

    /* 계정 이름은 로그인한 뒤에 넣는다 */
    SetAccountName(FText::GetEmpty());

    if (Ani_Intro)
    {
        PlayAnimation(Ani_Intro);
    }
    else if (Black)
    {
        Black->SetVisibility(ESlateVisibility::Collapsed);
    }

    ShowPressAnyKey();
}

void UROPWidgetMainMenu::NativeDestruct()
{
    OnPressAnyKey.Clear();

    Super::NativeDestruct();
}

void UROPWidgetMainMenu::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (!bWaitingForKey || !Btn_PressButton || PromptBlinkSpeed <= 0.f || IsIntroPlaying())
    {
        return;
    }

    /* 천천히 옅어졌다 진해지기를 되풀이한다 */
    PromptTime += InDeltaTime;
    const float Wave = 0.5f + 0.5f * FMath::Cos(PromptTime * PromptBlinkSpeed * 2.f * PI);
    Btn_PressButton->SetRenderOpacity(FMath::Lerp(PromptMinOpacity, 1.f, Wave));
}

FReply UROPWidgetMainMenu::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    if (bWaitingForKey && !InKeyEvent.IsRepeat())
    {
        if (!IsIntroPlaying())
        {
            HandlePressAnyKey();
        }
        return FReply::Handled();
    }

    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UROPWidgetMainMenu::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);

    if (bWaitingForKey && !IsIntroPlaying())
    {
        HandlePressAnyKey();
    }

    /* 게임 뷰포트가 포커스를 가져가지 않게 여기서 처리한 것으로 한다 */
    return FReply::Handled();
}

void UROPWidgetMainMenu::SetAccountName(const FText& AccountName)
{
    if (Text_Gamertag)
    {
        Text_Gamertag->SetText(AccountName);
        Text_Gamertag->SetVisibility(AccountName.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    }
}

void UROPWidgetMainMenu::ShowPressAnyKey()
{
    bWaitingForKey = true;
    PromptTime = 0.f;
    SetPromptVisible(true);

    /* 방금 화면에 붙은 위젯은 이번 프레임에 포커스를 못 받는 경우가 있어 다음 틱에 한 번 더 요청한다 */
    FocusTitle();
    if (const UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::FocusTitle);
    }
}

void UROPWidgetMainMenu::HandlePressAnyKey()
{
    if (!bWaitingForKey)
    {
        return;
    }

    bWaitingForKey = false;
    SetPromptVisible(false);

    OnPressAnyKey.Broadcast();
}

void UROPWidgetMainMenu::SetPromptVisible(bool bVisible)
{
    if (Btn_PressButton)
    {
        Btn_PressButton->SetRenderOpacity(1.f);
        Btn_PressButton->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    if (KeyBindText)
    {
        KeyBindText->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}

void UROPWidgetMainMenu::FocusTitle()
{
    if (!bWaitingForKey)
    {
        return;
    }

    if (APlayerController* PlayerController = GetOwningPlayer())
    {
        SetUserFocus(PlayerController);
    }
    SetKeyboardFocus();
}

bool UROPWidgetMainMenu::IsIntroPlaying() const
{
    return Ani_Intro && IsAnimationPlaying(Ani_Intro);
}
