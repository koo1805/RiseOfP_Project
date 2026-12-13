// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetTravel.h"
#include <Components/ListView.h>
#include <Components/Image.h>
#include <Engine/GameInstance.h>
#include <Engine/Texture2D.h>
#include <Engine/World.h>
#include <Animation/WidgetAnimation.h>
#include <Materials/MaterialInstanceDynamic.h>
#include <Materials/MaterialInterface.h>
#include <TimerManager.h>
#include <GameFramework/PlayerController.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelTravel.h>
#include <UI/Widget/Common/ROPWidgetKeyButton.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPWidgetTravel::UROPWidgetTravel(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    /* 키 입력을 직접 받는다 */
    SetIsFocusable(true);
}

void UROPWidgetTravel::NativeConstruct()
{
    Super::NativeConstruct();

    if (List_Location)
    {
        List_Location->SetSelectionMode(ESelectionMode::Single);
        ItemClickedHandle = List_Location->OnItemClicked().AddUObject(this, &ThisClass::HandleItemClicked);
        ItemSelectionChangedHandle = List_Location->OnItemSelectionChanged().AddUObject(this, &ThisClass::HandleItemSelectionChanged);
    }

    if (List_Tab)
    {
        List_Tab->SetSelectionMode(ESelectionMode::Single);
        TabClickedHandle = List_Tab->OnItemClicked().AddUObject(this, &ThisClass::HandleTabClicked);
    }

    /* 키 안내 버튼을 마우스로 눌러도 같은 동작을 한다 */
    if (Btn_Tab_LeftKey)
    {
        Btn_Tab_LeftKey->OnClicked.AddUObject(this, &ThisClass::HandlePrevChapterClicked);
    }
    if (Btn_Tab_RightKey)
    {
        Btn_Tab_RightKey->OnClicked.AddUObject(this, &ThisClass::HandleNextChapterClicked);
    }
    if (Btn_Select)
    {
        Btn_Select->OnClicked.AddUObject(this, &ThisClass::ConfirmSelection);
    }
    if (Btn_Close)
    {
        Btn_Close->OnClicked.AddUObject(this, &ThisClass::RequestClose);
    }

    BindViewModel();
}

void UROPWidgetTravel::NativeDestruct()
{
    UnbindViewModel();

    if (List_Location)
    {
        List_Location->OnItemClicked().Remove(ItemClickedHandle);
        List_Location->OnItemSelectionChanged().Remove(ItemSelectionChangedHandle);
    }

    ItemClickedHandle.Reset();
    ItemSelectionChangedHandle.Reset();

    if (List_Tab)
    {
        List_Tab->OnItemClicked().Remove(TabClickedHandle);
    }
    TabClickedHandle.Reset();

    if (Btn_Tab_LeftKey)
    {
        Btn_Tab_LeftKey->OnClicked.RemoveAll(this);
    }

    if (Btn_Tab_RightKey)
    {
        Btn_Tab_RightKey->OnClicked.RemoveAll(this);
    }

    if (Btn_Select)
    {
        Btn_Select->OnClicked.RemoveAll(this);
    }

    if (Btn_Close)
    {
        Btn_Close->OnClicked.RemoveAll(this);
    }

    Super::NativeDestruct();
}

FReply UROPWidgetTravel::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();

    if (Key == EKeys::Up || Key == EKeys::W)
    {
        MoveSelection(-1);
        return FReply::Handled();
    }

    if (Key == EKeys::Down || Key == EKeys::S)
    {
        MoveSelection(1);
        return FReply::Handled();
    }

    /* 누르고 있어서 반복된 입력으로는 챕터를 바꾸거나 고르거나 닫지 않는다 (앞 메뉴에서 누른 키가 이어지는 경우) */
    if (!InKeyEvent.IsRepeat())
    {
        if (Key == EKeys::Q || Key == EKeys::Left || Key == EKeys::A)
        {
            HandlePrevChapterClicked();
            return FReply::Handled();
        }

        if (Key == EKeys::E || Key == EKeys::Right || Key == EKeys::D)
        {
            HandleNextChapterClicked();
            return FReply::Handled();
        }

        if (Key == EKeys::Enter || Key == EKeys::SpaceBar)
        {
            ConfirmSelection();
            return FReply::Handled();
        }

        if (Key == EKeys::Escape || Key == EKeys::BackSpace)
        {
            RequestClose();
            return FReply::Handled();
        }
    }

    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UROPWidgetTravel::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);

    /* 빈 곳을 눌러도 여기서 처리한 것으로 한다 (처리하지 않으면 게임 뷰포트가 포커스를 가져가 키 입력을 못 받는다) */
    return FReply::Handled();
}

void UROPWidgetTravel::ConfirmSelection()
{
    const UROPUITravelItem* Item = GetSelectedItem();
    if (ViewModel && Item)
    {
        /* 받는 쪽에서 화면을 닫으며 항목이 바뀔 수 있으므로 복사해 넘긴다 */
        const FROPTravelDestinationId DestinationId = Item->DestinationId;
        ViewModel->SelectDestination(DestinationId);
    }
}

void UROPWidgetTravel::RequestClose()
{
    if (ViewModel)
    {
        ViewModel->RequestClose();
    }
}

void UROPWidgetTravel::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelTravel::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelTravel>(Collection->FindViewModelInstance(Context));
    }

    if (!ViewModel)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Travel viewmodel [%s] not found. Widget[%s] stays hidden."), *ViewModelName.ToString(), *GetName());
        SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    ViewModel->AddView();

    using FDescriptor = UROPViewModelTravel::FFieldNotificationClassDescriptor;
    const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleViewModelFieldChanged);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::bIsOpen, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::bInputSuspended, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::Chapters, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::SelectedChapterIndex, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::Items, Delegate);

    /* 지금 값으로 맞춘다 (평소에는 닫혀 있으므로 숨긴다) */
    RefreshChapters();
    RefreshItems();
    RefreshOpen();
}

void UROPWidgetTravel::UnbindViewModel()
{
    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel->RemoveView();
        ViewModel = nullptr;
    }
}

void UROPWidgetTravel::HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelTravel::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::bIsOpen)
    {
        RefreshOpen();
    }
    else if (FieldId == FDescriptor::bInputSuspended)
    {
        RefreshInputSuspended();
    }
    else if (FieldId == FDescriptor::Chapters)
    {
        RefreshChapters();
    }
    else if (FieldId == FDescriptor::SelectedChapterIndex)
    {
        RefreshSelectedChapter();
    }
    else
    {
        RefreshItems();
    }
}

void UROPWidgetTravel::RefreshOpen()
{
    const bool bIsOpen = ViewModel && ViewModel->GetIsOpen();

    SetVisibility(bIsOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

    if (bIsOpen)
    {
        /* 다시 열릴 때 지난번 선택이 남지 않게 첫 챕터·첫 지역으로 되돌린다 */
        RefreshChapters();
        RefreshItems();

        if (Ani_Open)
        {
            PlayAnimation(Ani_Open, 0.f, 1, EUMGSequencePlayMode::Forward, 1.f);
        }

        /* 방금 Collapsed에서 풀린 위젯은 이번 프레임에 포커스를 못 받는 경우가 있어 다음 틱에 한 번 더 요청한다 */
        FocusScreen();
        if (const UWorld* World = GetWorld())
        {
            World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::FocusScreen);
        }
    }
    else if (Ani_Open)
    {
        StopAnimation(Ani_Open);
    }

    OnScreenOpenChanged(bIsOpen);
}

void UROPWidgetTravel::RefreshInputSuspended()
{
    if (!ViewModel || !ViewModel->GetIsOpen() || ViewModel->GetInputSuspended())
    {
        return;
    }

    /* 팝업이 방금 닫힌 프레임에는 포커스를 못 받는 경우가 있어 다음 틱에 한 번 더 요청한다 */
    FocusScreen();
    if (const UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::FocusScreen);
    }
}

void UROPWidgetTravel::RefreshChapters()
{
    if (!ViewModel)
    {
        return;
    }

    const TArray<TObjectPtr<UROPUITravelChapterItem>>& Chapters = ViewModel->GetChapters();

    if (List_Tab)
    {
        List_Tab->SetListItems(Chapters);
    }

    RefreshSelectedChapter();
}

void UROPWidgetTravel::RefreshSelectedChapter()
{
    if (!ViewModel || !List_Tab)
    {
        return;
    }

    const TArray<TObjectPtr<UROPUITravelChapterItem>>& Chapters = ViewModel->GetChapters();
    const int32 SelectedIndex = ViewModel->GetSelectedChapterIndex();
    if (Chapters.IsValidIndex(SelectedIndex))
    {
        List_Tab->SetSelectedItem(Chapters[SelectedIndex]);
        List_Tab->RequestScrollItemIntoView(Chapters[SelectedIndex]);
    }
    else
    {
        List_Tab->ClearSelection();
    }
}

void UROPWidgetTravel::RefreshItems()
{
    if (!ViewModel || !List_Location)
    {
        return;
    }

    const TArray<TObjectPtr<UROPUITravelItem>>& Items = ViewModel->GetItems();
    List_Location->SetListItems(Items);

    /* 목록이 바뀌면 항상 첫 지역을 선택한다 */
    List_Location->ClearSelection();
    if (Items.Num() > 0)
    {
        List_Location->SetSelectedItem(Items[0]);
        List_Location->ScrollToTop();
    }

    RefreshPreview();
}

void UROPWidgetTravel::RefreshPreview()
{
    if (!Image_CurrentBG)
    {
        return;
    }

    const UROPUITravelItem* Item = GetSelectedItem();
    UTexture2D* PreviewTexture = Item ? Item->Destination.PreviewImage.LoadSynchronous() : nullptr;
    if (!PreviewTexture)
    {
        Image_CurrentBG->SetVisibility(ESlateVisibility::Hidden);
        return;
    }

    /* 원작처럼 브러시가 머티리얼이면 텍스처 파라미터에 넣고, 아니면 브러시 그림을 바꾼다 */
    const bool bMaterialBrush = Image_CurrentBG->GetBrush().GetResourceObject() && Image_CurrentBG->GetBrush().GetResourceObject()->IsA<UMaterialInterface>();
    if (bMaterialBrush)
    {
        if (UMaterialInstanceDynamic* PreviewMaterial = Image_CurrentBG->GetDynamicMaterial())
        {
            PreviewMaterial->SetTextureParameterValue(PreviewTextureParameterName, PreviewTexture);
        }
    }
    else
    {
        Image_CurrentBG->SetBrushFromTexture(PreviewTexture, false);
    }

    Image_CurrentBG->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UROPWidgetTravel::FocusScreen()
{
    if (!ViewModel || !ViewModel->GetIsOpen() || ViewModel->GetInputSuspended())
    {
        return;
    }

    if (APlayerController* PlayerController = GetOwningPlayer())
    {
        SetUserFocus(PlayerController);
    }
    SetKeyboardFocus();
}

void UROPWidgetTravel::MoveSelection(int32 Delta)
{
    if (!ViewModel || !List_Location)
    {
        return;
    }

    const TArray<TObjectPtr<UROPUITravelItem>>& Items = ViewModel->GetItems();
    if (Items.Num() == 0)
    {
        return;
    }

    const int32 SelectedIndex = Items.IndexOfByKey(GetSelectedItem());
    const int32 NewIndex = SelectedIndex == INDEX_NONE
        ? 0
        : (SelectedIndex + Delta + Items.Num()) % Items.Num();

    List_Location->SetSelectedItem(Items[NewIndex]);
    List_Location->RequestScrollItemIntoView(Items[NewIndex]);
}

void UROPWidgetTravel::HandleItemClicked(UObject* Item)
{
    if (List_Location && Item)
    {
        List_Location->SetSelectedItem(Item);
        ConfirmSelection();
    }
}

void UROPWidgetTravel::HandleTabClicked(UObject* Item)
{
    if (!ViewModel)
    {
        return;
    }

    const int32 ChapterIndex = ViewModel->GetChapters().IndexOfByKey(Item);
    if (ChapterIndex != INDEX_NONE)
    {
        ViewModel->SelectChapter(ChapterIndex);
    }

    /* 같은 탭을 다시 눌렀을 때도 표시가 ViewModel과 어긋나지 않게 맞추고, 키 입력은 계속 이 화면이 받는다 */
    RefreshSelectedChapter();
    FocusScreen();
}

void UROPWidgetTravel::HandlePrevChapterClicked()
{
    if (ViewModel)
    {
        ViewModel->MoveChapter(-1);
    }
}

void UROPWidgetTravel::HandleNextChapterClicked()
{
    if (ViewModel)
    {
        ViewModel->MoveChapter(1);
    }
}

void UROPWidgetTravel::HandleItemSelectionChanged(UObject* Item)
{
    RefreshPreview();
}

UROPUITravelItem* UROPWidgetTravel::GetSelectedItem() const
{
    return List_Location ? List_Location->GetSelectedItem<UROPUITravelItem>() : nullptr;
}
