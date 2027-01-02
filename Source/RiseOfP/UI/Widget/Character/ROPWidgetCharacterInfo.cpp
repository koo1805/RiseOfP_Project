// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetCharacterInfo.h"
#include <Components/ListView.h>
#include <Components/TextBlock.h>
#include <Engine/GameInstance.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelCharacterInfo.h>
#include <UI/Widget/Common/ROPWidgetKeyButton.h>
#include <UI/Widget/Common/ROPWidgetStatRow.h>

#pragma region [UROPWidgetProfileLevel]
void UROPWidgetProfileLevel::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    if (Text_Title_Ergo)
    {
        Text_Title_Ergo->SetText(NSLOCTEXT("ROPCharacterInfo", "RequiredErgo", "필요 에르고"));
    }
}

void UROPWidgetProfileLevel::SetLevel(int32 Level, int64 RequiredErgo)
{
    if (Text_Value_Level)
    {
        Text_Value_Level->SetText(FText::AsNumber(Level));
    }
    if (Text_Value_Ergo)
    {
        Text_Value_Ergo->SetText(RequiredErgo >= 0 ? FText::AsNumber(RequiredErgo) : INVTEXT("-"));
    }
}
#pragma endregion

#pragma region [UROPWidgetCharacterStats]
UROPWidgetCharacterStats::UROPWidgetCharacterStats(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    SubTitleTexts.Add(TEXT("SubTitle_Base"), NSLOCTEXT("ROPCharacterInfo", "BaseAbility", "기본 능력"));
    SubTitleTexts.Add(TEXT("SubTitle_Normal"), NSLOCTEXT("ROPCharacterInfo", "NormalAbility", "일반 능력"));
    SubTitleTexts.Add(TEXT("SubTitle_Weapon"), NSLOCTEXT("ROPCharacterInfo", "AttackAbility", "공격 능력"));
    SubTitleTexts.Add(TEXT("SubTitle_Defence"), NSLOCTEXT("ROPCharacterInfo", "DefenseAbility", "방어력"));
}

void UROPWidgetCharacterStats::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    for (const TPair<FName, FText>& Pair : SubTitleTexts)
    {
        const UUserWidget* SubTitle = Cast<UUserWidget>(GetWidgetFromName(Pair.Key));
        if (UTextBlock* Text = SubTitle ? Cast<UTextBlock>(SubTitle->GetWidgetFromName(SubTitleTextName)) : nullptr)
        {
            Text->SetText(Pair.Value);
        }
    }
}

void UROPWidgetCharacterStats::FillList(UListView* List, const TArray<FROPStatRowData>& Rows)
{
    if (!List)
    {
        return;
    }

    TArray<UROPUIStatRowItem*> Items;
    for (const FROPStatRowData& Row : Rows)
    {
        UROPUIStatRowItem* Item = NewObject<UROPUIStatRowItem>(this);
        Item->Data = Row;
        Items.Add(Item);
    }
    List->SetListItems(Items);
}
#pragma endregion

#pragma region [UROPWidgetCharacterInfo]
void UROPWidgetCharacterInfo::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    if (Btn_Back)
    {
        Btn_Back->SetKeyButton(TEXT("Esc"), NSLOCTEXT("ROPCharacterInfo", "Close", "닫기"));
        Btn_Back->OnClicked.AddUObject(this, &ThisClass::RequestClose);
    }
}

void UROPWidgetCharacterInfo::NativeConstruct()
{
    Super::NativeConstruct();

    BindInfoViewModel();
}

void UROPWidgetCharacterInfo::NativeDestruct()
{
    UnbindInfoViewModel();

    Super::NativeDestruct();
}

void UROPWidgetCharacterInfo::BindInfoViewModel()
{
    UnbindInfoViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelCharacterInfo::StaticClass();
        Context.ContextName = InfoViewModelName;
        InfoViewModel = Cast<UROPViewModelCharacterInfo>(Collection->FindViewModelInstance(Context));
    }

    if (!InfoViewModel)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Character info viewmodel [%s] not found. Widget[%s] shows nothing."), *InfoViewModelName.ToString(), *GetName());
        return;
    }

    using FDescriptor = UROPViewModelCharacterInfo::FFieldNotificationClassDescriptor;
    const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleInfoFieldChanged);
    InfoViewModel->AddFieldValueChangedDelegate(FDescriptor::Level, Delegate);
    InfoViewModel->AddFieldValueChangedDelegate(FDescriptor::RequiredErgo, Delegate);
    InfoViewModel->AddFieldValueChangedDelegate(FDescriptor::BaseStats, Delegate);
    InfoViewModel->AddFieldValueChangedDelegate(FDescriptor::NormalStats, Delegate);
    InfoViewModel->AddFieldValueChangedDelegate(FDescriptor::AttackStats, Delegate);
    InfoViewModel->AddFieldValueChangedDelegate(FDescriptor::DefenseStats, Delegate);

    /* 줄 목록은 여기서 모두 알려 온다. 레벨은 지난번에 본 값과 같으면 알림이 없으므로 직접 맞춘다 */
    InfoViewModel->BeginView();
    RefreshLevel();
}

void UROPWidgetCharacterInfo::UnbindInfoViewModel()
{
    if (InfoViewModel)
    {
        InfoViewModel->RemoveAllFieldValueChangedDelegates(this);
        InfoViewModel->EndView();
        InfoViewModel = nullptr;
    }
}

void UROPWidgetCharacterInfo::HandleInfoFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelCharacterInfo::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::Level || FieldId == FDescriptor::RequiredErgo)
    {
        RefreshLevel();
    }
    else if (!CharacterStat)
    {
        return;
    }
    else if (FieldId == FDescriptor::BaseStats)
    {
        CharacterStat->SetBaseStats(InfoViewModel->GetBaseStats());
    }
    else if (FieldId == FDescriptor::NormalStats)
    {
        CharacterStat->SetNormalStats(InfoViewModel->GetNormalStats());
    }
    else if (FieldId == FDescriptor::AttackStats)
    {
        CharacterStat->SetAttackStats(InfoViewModel->GetAttackStats());
    }
    else if (FieldId == FDescriptor::DefenseStats)
    {
        CharacterStat->SetDefenseStats(InfoViewModel->GetDefenseStats());
    }
}

void UROPWidgetCharacterInfo::RefreshLevel()
{
    if (UIW_ProfileItem_Level)
    {
        UIW_ProfileItem_Level->SetLevel(InfoViewModel->GetLevel(), InfoViewModel->GetRequiredErgo());
    }
}
#pragma endregion
