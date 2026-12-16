// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetItemInfo.h"
#include <Components/Image.h>
#include <Components/ListView.h>
#include <Components/PanelWidget.h>
#include <Components/RichTextBlock.h>
#include <Components/SizeBox.h>
#include <Components/TextBlock.h>
#include <Engine/Texture2D.h>
#include <UI/ViewModel/ROPViewModelInventoryItem.h>

namespace ROPItemInfo
{
    static void SetShown(UWidget* Widget, bool bShown)
    {
        if (Widget)
        {
            Widget->SetVisibility(bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
        }
    }

    /* 그림 칸 : 텍스처가 없으면 자리는 남기고 숨긴다 */
    static void SetImage(UImage* Image, const TSoftObjectPtr<UTexture2D>& Texture)
    {
        if (!Image)
        {
            return;
        }
        if (Texture.IsNull())
        {
            Image->SetVisibility(ESlateVisibility::Hidden);
            return;
        }
        Image->SetBrushFromSoftTexture(Texture);
        Image->SetVisibility(ESlateVisibility::HitTestInvisible);
    }

    /* 줄 안의 아이콘 : 텍스처가 없으면 자리도 없앤다 */
    static void SetInlineIcon(UImage* Image, const TSoftObjectPtr<UTexture2D>& Texture)
    {
        if (!Image)
        {
            return;
        }
        if (Texture.IsNull())
        {
            Image->SetVisibility(ESlateVisibility::Collapsed);
            return;
        }
        Image->SetBrushFromSoftTexture(Texture);
        Image->SetVisibility(ESlateVisibility::HitTestInvisible);
    }

    /* 설명 줄 : 비면 숨긴다 */
    static void SetRichText(URichTextBlock* Text, const FText& Value)
    {
        if (Text)
        {
            Text->SetText(Value);
            SetShown(Text, !Value.IsEmpty());
        }
    }

    static void SetSimple(UROPWidgetStatSimple* Widget, const FROPStatSimpleData& Data)
    {
        if (Widget)
        {
            Widget->SetData(Data);
        }
    }
}

void UROPWidgetItemInfo::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    /* 원작에 있지만 대응하는 규칙·데이터가 아직 없는 부분 */
    for (UWidget* Unused : { Text_UnusableNow.Get(), Group_Transition.Get(), Group_HandleDesc.Get(), Group_Stat.Get(),
                             List_Abilities.Get(), Group_Img_Heroic_1.Get(), Group_Img_Heroic_2.Get(), ScrollBox_UpgradeSA.Get() })
    {
        ROPItemInfo::SetShown(Unused, false);
    }
    for (const FName& Name : HiddenWidgetNames)
    {
        ROPItemInfo::SetShown(GetWidgetFromName(Name), false);
    }

    RefreshAll();
}

void UROPWidgetItemInfo::NativeDestruct()
{
    UnbindItem();

    Super::NativeDestruct();
}

void UROPWidgetItemInfo::SetItem(UROPViewModelInventoryItem* InItem, const FText& InCategoryText, const FROPWeaponInfoData* InWeaponData)
{
    /* 원작 SetItem의 갈래 : 무기 데이터가 있으면 무기, 아니면 일반 */
    const EROPItemInfoType NewType = !InItem ? EROPItemInfoType::None
        : (InWeaponData ? EROPItemInfoType::Weapon : EROPItemInfoType::Common);

    if (InItem != Item)
    {
        UnbindItem();

        Item = InItem;
        if (Item)
        {
            using FDescriptor = UROPViewModelInventoryItem::FFieldNotificationClassDescriptor;
            const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
                INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleItemFieldChanged);

            Item->AddFieldValueChangedDelegate(FDescriptor::ItemName, Delegate);
            Item->AddFieldValueChangedDelegate(FDescriptor::ItemDescription, Delegate);
            Item->AddFieldValueChangedDelegate(FDescriptor::ItemLoreText, Delegate);
            Item->AddFieldValueChangedDelegate(FDescriptor::Icon, Delegate);
            Item->AddFieldValueChangedDelegate(FDescriptor::BuffDescription, Delegate);
            Item->AddFieldValueChangedDelegate(FDescriptor::BuffIcon, Delegate);
        }

        PageIndex = 0;
    }
    else if (NewType != InfoType)
    {
        /* 페이지 구성이 바뀌면 첫 페이지부터 */
        PageIndex = 0;
    }

    InfoType = NewType;
    WeaponData = InWeaponData ? *InWeaponData : FROPWeaponInfoData();
    CategoryText = InCategoryText;

    /* 같은 아이템이어도 섹션이 바뀌면 분류 문구가 바뀔 수 있다 */
    if (Text_SecondCategory_2)
    {
        Text_SecondCategory_2->SetText(InCategoryText);
    }

    RefreshAll();
}

void UROPWidgetItemInfo::SetPage(int32 InPageIndex)
{
    PageIndex = FMath::Clamp(InPageIndex, 0, FMath::Max(GetPageCount() - 1, 0));
    RefreshPages();
}

void UROPWidgetItemInfo::NextPage()
{
    const int32 Count = GetPageCount();
    if (Count > 1)
    {
        SetPage((PageIndex + 1) % Count);
    }
}

int32 UROPWidgetItemInfo::GetPageCount() const
{
    return Item ? GetActivePages().Num() : 0;
}

TArray<UWidget*, TInlineAllocator<2>> UROPWidgetItemInfo::GetActivePages() const
{
    TArray<UWidget*, TInlineAllocator<2>> Pages;
    if (InfoType == EROPItemInfoType::Weapon && Page_Stat)
    {
        Pages.Add(Page_Stat);
    }
    if (Page_Desc)
    {
        Pages.Add(Page_Desc);
    }
    return Pages;
}

void UROPWidgetItemInfo::HandleItemFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelInventoryItem::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::ItemName)
    {
        RefreshName();
    }
    else if (FieldId == FDescriptor::ItemDescription || FieldId == FDescriptor::ItemLoreText)
    {
        RefreshDescription();
    }
    else if (FieldId == FDescriptor::Icon)
    {
        RefreshIcon();
    }
    else if (FieldId == FDescriptor::BuffDescription || FieldId == FDescriptor::BuffIcon)
    {
        RefreshCommonInfo();
    }
}

void UROPWidgetItemInfo::UnbindItem()
{
    if (Item)
    {
        Item->RemoveAllFieldValueChangedDelegates(this);
        Item = nullptr;
    }
}

void UROPWidgetItemInfo::RefreshAll()
{
    /* 공통 */
    RefreshName();
    RefreshDescription();
    RefreshIcon();

    /* 종류별. RefreshCommonInfo는 일반 아이템이 아니면 효과 줄을 숨기므로 항상 부른다 */
    RefreshCommonInfo();
    if (InfoType == EROPItemInfoType::Weapon)
    {
        RefreshWeaponInfo();
    }

    RefreshPages();
}

void UROPWidgetItemInfo::RefreshPages()
{
    const TArray<UWidget*, TInlineAllocator<2>> Pages = Item ? GetActivePages() : TArray<UWidget*, TInlineAllocator<2>>();

    /* 지금 페이지 하나만 보인다. 쓰지 않는 페이지(일반 아이템의 Page_Stat)도 숨긴다 */
    for (UWidget* Page : { Page_Stat.Get(), Page_Desc.Get() })
    {
        ROPItemInfo::SetShown(Page, Pages.IsValidIndex(PageIndex) && Pages[PageIndex] == Page);
    }

    /* 페이지 표시 : 두 페이지 이상일 때만. 페이지 수만큼 칸을 보이고 지금 칸만 켠다 */
    ROPItemInfo::SetShown(Page_Indicator, Pages.Num() > 1);

    const UPanelWidget* Group = Page_Indicator ? Cast<UPanelWidget>(Page_Indicator->GetWidgetFromName(IndicatorGroupName)) : nullptr;
    if (!Group)
    {
        return;
    }

    for (int32 Index = 0; Index < Group->GetChildrenCount(); ++Index)
    {
        UUserWidget* Cell = Cast<UUserWidget>(Group->GetChildAt(Index));
        if (!Cell)
        {
            continue;
        }

        Cell->SetVisibility(Index < Pages.Num() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        if (UWidget* OnImage = Cell->GetWidgetFromName(IndicatorOnImageName))
        {
            OnImage->SetVisibility(Index == PageIndex ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
        }
    }
}

#pragma region [Common]
void UROPWidgetItemInfo::RefreshName()
{
    const FText Name = Item ? Item->GetItemName() : FText::GetEmpty();

    for (UTextBlock* Text : { Text_ItemLabel_2.Get(), Text_Part_ItemLabel_1.Get(), Text_Stat_ItemLabel_1.Get() })
    {
        if (Text)
        {
            Text->SetText(Name);
        }
    }

    /* 자루 : 이름이 있을 때만 구분선과 두 번째 제목줄 (무기가 아니면 WeaponData가 비어 있어 숨는다) */
    const bool bHasHandleName = !WeaponData.HandleName.IsEmpty();
    ROPItemInfo::SetShown(Group_Stat_ItemLabel_2, bHasHandleName);
    ROPItemInfo::SetShown(IMG_Stat_LabelCutLine, bHasHandleName);
    if (Text_Stat_ItemLabel_2)
    {
        Text_Stat_ItemLabel_2->SetText(WeaponData.HandleName);
    }
}

void UROPWidgetItemInfo::RefreshDescription()
{
    ROPItemInfo::SetRichText(Text_Tooltip_1, Item ? Item->GetItemDescription() : FText::GetEmpty());
    ROPItemInfo::SetRichText(Text_Tooltip_2, Item ? Item->GetItemLoreText() : FText::GetEmpty());
}

void UROPWidgetItemInfo::RefreshIcon()
{
    const TSoftObjectPtr<UTexture2D> Icon = Item ? Item->GetIcon() : TSoftObjectPtr<UTexture2D>();

    /* 자루 그림이 있으면 날 + 자루 묶음, 없으면 그림 하나 (두 페이지 같은 규칙) */
    const bool bSplitImage = !WeaponData.HandleIcon.IsNull();

    ROPItemInfo::SetShown(Group_Img_1, !bSplitImage);
    ROPItemInfo::SetShown(Group_Img_2, !bSplitImage);
    ROPItemInfo::SetShown(Group_Img_Weapon_1, bSplitImage);
    ROPItemInfo::SetShown(Group_Img_Weapon_2, bSplitImage);

    if (bSplitImage)
    {
        ROPItemInfo::SetImage(Img_Blade_1, Icon);
        ROPItemInfo::SetImage(Img_Blade_2, Icon);
        ROPItemInfo::SetImage(Img_Hand_1, WeaponData.HandleIcon);
        ROPItemInfo::SetImage(Img_Hand_2, WeaponData.HandleIcon);
    }
    else
    {
        ROPItemInfo::SetImage(Img_Item_1, Icon);
        ROPItemInfo::SetImage(Img_Item_2, Icon);
    }
}
#pragma endregion

#pragma region [Common Info]
void UROPWidgetItemInfo::RefreshCommonInfo()
{
    /* 효과 줄 (원작 Group_Skill) : 일반 아이템이고 효과 문구가 있을 때만 */
    const bool bCommon = Item && InfoType == EROPItemInfoType::Common;
    const FText BuffText = bCommon ? Item->GetBuffDescription() : FText::GetEmpty();
    const TSoftObjectPtr<UTexture2D> BuffIcon = bCommon ? Item->GetBuffIcon() : TSoftObjectPtr<UTexture2D>();

    ROPItemInfo::SetShown(Group_Skill, !BuffText.IsEmpty());
    if (Text_SkillTooltip)
    {
        Text_SkillTooltip->SetText(BuffText);
    }
    ROPItemInfo::SetInlineIcon(Icon_Buff, BuffIcon);
}
#pragma endregion

#pragma region [Weapon Info]
void UROPWidgetItemInfo::RefreshWeaponInfo()
{
    /* 오른쪽 위 정보. 분류는 데이터가 없으면 섹션 제목을 값으로 쓴다 */
    FROPStatRowData Category = WeaponData.SecondCategory;
    if (Category.IsEmpty() && !CategoryText.IsEmpty())
    {
        Category.Values = { CategoryText };
    }

    const TPair<UROPWidgetStatRow*, const FROPStatRowData*> InfoRows[] =
    {
        { SecondCategory.Get(), &Category },
        { BladeType.Get(), &WeaponData.BladeType },
        { Durability.Get(), &WeaponData.Durability },
        { Weight.Get(), &WeaponData.Weight },
    };
    for (const TPair<UROPWidgetStatRow*, const FROPStatRowData*>& Pair : InfoRows)
    {
        if (Pair.Key)
        {
            Pair.Key->SetData(*Pair.Value);
            ROPItemInfo::SetShown(Pair.Key, !Pair.Value->IsEmpty());
        }
    }

    /* 공격 유형 */
    ROPItemInfo::SetSimple(Motion_Swing, WeaponData.MotionSwing);
    ROPItemInfo::SetSimple(Motion_Thrust, WeaponData.MotionThrust);
    ROPItemInfo::SetShown(Group_Motion, !WeaponData.MotionSwing.IsEmpty() || !WeaponData.MotionThrust.IsEmpty());

    /* 공격 능력 + 공격력 목록 */
    ROPItemInfo::SetSimple(Item_Motivity, WeaponData.Motivity);
    ROPItemInfo::SetSimple(Item_Technique, WeaponData.Technique);
    ROPItemInfo::SetSimple(Item_Advance, WeaponData.Advance);
    FillStatList(List_Attack, nullptr, WeaponData.AttackRows);

    const bool bHasCorrection = !WeaponData.Motivity.IsEmpty() || !WeaponData.Technique.IsEmpty() || !WeaponData.Advance.IsEmpty();
    ROPItemInfo::SetShown(Group_Attack, bHasCorrection || !WeaponData.AttackRows.IsEmpty());

    /* 가드 능력, 페이블 아츠 */
    FillStatList(List_Guard, Group_Guard, WeaponData.GuardRows);
    FillStatList(List_Frenzy, Group_Frenzy, WeaponData.FableArts);

    if (Text_FrenzyTooltip)
    {
        Text_FrenzyTooltip->SetText(WeaponData.FableTooltip);
        ROPItemInfo::SetShown(Text_FrenzyTooltip, !WeaponData.FableTooltip.IsEmpty());
    }
}

void UROPWidgetItemInfo::FillStatList(UListView* List, UWidget* Group, const TArray<FROPStatRowData>& Rows)
{
    ROPItemInfo::SetShown(Group, !Rows.IsEmpty());

    if (!List)
    {
        return;
    }

    TArray<UROPUIStatRowItem*> Items;
    Items.Reserve(Rows.Num());
    for (const FROPStatRowData& Row : Rows)
    {
        UROPUIStatRowItem* RowItem = NewObject<UROPUIStatRowItem>(this);
        RowItem->Data = Row;
        Items.Add(RowItem);
    }
    List->SetListItems(Items);

    /* ListView는 스스로 내용 높이를 원하지 않으므로 감싼 SizeBox 높이를 맞춘다 */
    if (USizeBox* SizeBox = Cast<USizeBox>(List->GetParent()))
    {
        SizeBox->SetHeightOverride(Rows.Num() * StatRowHeight);
    }
    ROPItemInfo::SetShown(List, !Rows.IsEmpty());
}
#pragma endregion