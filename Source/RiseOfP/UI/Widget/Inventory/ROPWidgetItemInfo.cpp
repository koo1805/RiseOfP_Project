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

// Helper Functions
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
            SetShown(Widget, !Data.IsEmpty());
        }
    }
    
    /* 소수 자릿수를 고정한 숫자 (예 : 무게 7.5, 펄스전지 충전 1.20) */
    static FText FormatDecimal(float Value, int32 Digits)
    {
        FNumberFormattingOptions Options;
        Options.SetUseGrouping(false).SetMinimumFractionalDigits(Digits).SetMaximumFractionalDigits(Digits);
        return FText::AsNumber(Value, &Options);
    }
    
    static FROPStatRowData MakeRow(const FText& Label, TArray<FText> Values)
    {
        FROPStatRowData Row;
        Row.Label = Label;
        Row.Values = MoveTemp(Values);
        return Row;
    }

    static FROPStatSimpleData MakeSimple(const FText& Label, const FText& Value)
    {
        FROPStatSimpleData Data;
        Data.Label = Label;
        Data.Value = Value;
        return Data;
    }

    /* 강화 보너스가 있을 때 공격력 값 (예 : 241 + 195) */
    static const FText AttackWithBonusFormat = NSLOCTEXT("ROPItemInfo", "AttackWithBonus", "{0} + {1}");
}

void UROPWidgetItemInfo::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    /* 원작에 있지만 대응하는 규칙·데이터가 아직 없는 부분, 분리 무기 그림과 자루 제목줄 (일체형만 사용) */
    for (UWidget* Unused : { Text_UnusableNow.Get(), Group_Transition.Get(), Group_HandleDesc.Get(), Group_Stat.Get(),
                             ScrollBox_UpgradeSA.Get(),
                             Group_Img_Weapon_1.Get(), Group_Img_Weapon_2.Get(), Group_Stat_ItemLabel_2.Get(),
                             IMG_Stat_LabelCutLine.Get() })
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

void UROPWidgetItemInfo::SetItem(UROPViewModelInventoryItem* InItem, const FText& InCategoryText)
{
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
            /* 무기 값은 SetItemData 마지막 알림(bIsDataLoaded)에서 한 번에 다시 만든다 */
            Item->AddFieldValueChangedDelegate(FDescriptor::bIsDataLoaded, Delegate);
        }

        PageIndex = 0;
    }

    CategoryText = InCategoryText;

    /* 같은 아이템이어도 섹션이 바뀌면 분류 문구가 바뀔 수 있다 */
    if (Text_SecondCategory_2)
    {
        Text_SecondCategory_2->SetText(InCategoryText);
    }

    UpdateInfoType();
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
    
    if (FieldId == FDescriptor::bIsDataLoaded)
    {
        /* 갈래·무기 값이 바뀔 수 있으므로 전부 다시 그린다 */
        UpdateInfoType();
        RefreshAll();
    }
    else if (FieldId == FDescriptor::ItemName)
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

void UROPWidgetItemInfo::UpdateInfoType()
{
    /* 원작 SetItem의 갈래 : 무기 정보가 있으면 무기, 아니면 일반 */
    const FROPItemProperty_WeaponInfo* WeaponInfo = Item ? Item->GetWeaponInfo() : nullptr;
    EROPItemInfoType NewType = EROPItemInfoType::None;
    if (Item)
    {
        NewType = WeaponInfo ? EROPItemInfoType::Weapon
            : (Item->GetLegionArmInfo() ? EROPItemInfoType::LegionArm : EROPItemInfoType::Common);
    }

    /* 페이지 구성이 바뀌면 첫 페이지부터 */
    if (NewType != InfoType)
    {
        PageIndex = 0;
    }

    InfoType = NewType;
    WeaponData = WeaponInfo ? BuildWeaponData(*WeaponInfo) : FROPWeaponInfoData();
}

FROPWeaponInfoData UROPWidgetItemInfo::BuildWeaponData(const FROPItemProperty_WeaponInfo& Info) const
{
    using namespace ROPItemInfo;

    FROPWeaponInfoData Data;
    const FROPWeaponInfoLabels& Labels = WeaponLabels;

    /* 오른쪽 위 정보. 0 / 빈 문구는 줄을 만들지 않는다 (RefreshWeaponInfo에서 숨김) */
    if (!Info.BladeType.IsEmpty())
    {
        Data.BladeType = MakeRow(Labels.BladeType, { Info.BladeType });
    }
    if (Info.Durability > 0)
    {
        /* 지금 / 최대. 내구도 소모가 아직 없어 둘 다 최대값 */
        const FText Max = FText::AsNumber(Info.Durability);
        Data.Durability = MakeRow(Labels.Durability, { Max, Max });
    }
    if (Info.Weight > 0.f)
    {
        Data.Weight = MakeRow(Labels.Weight, { FormatDecimal(Info.Weight, 1) });
    }

    /* 공격 유형 : 값 대신 등급 그림 */
    Data.MotionSwing = MakeMotion(Labels.Swing, Info.SwingGrade);
    Data.MotionThrust = MakeMotion(Labels.Thrust, Info.ThrustGrade);

    /* 공격 능력 등급 */
    if (!Info.MotivityGrade.IsEmpty())
    {
        Data.Motivity = MakeSimple(Labels.Motivity, Info.MotivityGrade);
    }
    if (!Info.TechniqueGrade.IsEmpty())
    {
        Data.Technique = MakeSimple(Labels.Technique, Info.TechniqueGrade);
    }
    if (!Info.AdvanceGrade.IsEmpty())
    {
        Data.Advance = MakeSimple(Labels.Advance, Info.AdvanceGrade);
    }

    /* 공격력 목록 */
    if (Info.PhysicalAttack > 0)
    {
        const FText Attack = Info.ReinforceAttackBonus > 0
            ? FText::Format(AttackWithBonusFormat, FText::AsNumber(Info.PhysicalAttack), FText::AsNumber(Info.ReinforceAttackBonus))
            : FText::AsNumber(Info.PhysicalAttack);
        Data.AttackRows.Add(MakeRow(Labels.PhysicalAttack, { Attack }));
    }
    if (Info.PulseCellCharge > 0.f)
    {
        Data.AttackRows.Add(MakeRow(Labels.PulseCellCharge, { FormatDecimal(Info.PulseCellCharge, 2) }));
    }
    if (Info.FableCharge > 0.f)
    {
        Data.AttackRows.Add(MakeRow(Labels.FableCharge, { FText::AsNumber(FMath::RoundToInt(Info.FableCharge)) }));
    }

    /* 가드 능력. GuardRegain은 게임 로직 참조용이라 표시하지 않는다 */
    if (Info.PhysicalReduction > 0.f)
    {
        Data.GuardRows.Add(MakeRow(Labels.PhysicalReduction, { FormatDecimal(Info.PhysicalReduction, 2) }));
    }

    /* 페이블 아츠 : 이름 + 아이콘 + 소모 칸 */
    for (const FROPWeaponFableArt& Art : Info.FableArts)
    {
        if (Art.Name.IsEmpty())
        {
            continue;
        }
        FROPStatRowData Row;
        Row.Label = Art.Name;
        Row.Icon = Art.Icon;
        Row.FableCost = Art.Cost;
        Data.FableArts.Add(MoveTemp(Row));
    }
    Data.FableTooltip = Info.FableTooltip;

    return Data;
}

FROPStatSimpleData UROPWidgetItemInfo::MakeMotion(const FText& Label, EROPWeaponMotionGrade Grade) const
{
    FROPStatSimpleData Data;
    if (Grade == EROPWeaponMotionGrade::None)
    {
        return Data;
    }

    Data.Label = Label;
    if (const TSoftObjectPtr<UTexture2D>* Icon = MotionGradeIcons.Find(Grade))
    {
        Data.MotionIcon = *Icon;
    }
    return Data;
}

void UROPWidgetItemInfo::RefreshAll()
{
    /* 공통 */
    RefreshName();
    RefreshDescription();
    RefreshIcon();

    /* 종류별. RefreshCommonInfo는 일반 아이템이 아니면 효과 줄을 숨기므로 항상 부른다 */
    RefreshCommonInfo();
    RefreshLegionArmInfo();
    if (InfoType == EROPItemInfoType::Weapon)
    {
        RefreshWeaponInfo();
        RefreshSubTitles();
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
}

void UROPWidgetItemInfo::RefreshDescription()
{
    ROPItemInfo::SetRichText(Text_Tooltip_1, Item ? Item->GetItemDescription() : FText::GetEmpty());
    ROPItemInfo::SetRichText(Text_Tooltip_2, Item ? Item->GetItemLoreText() : FText::GetEmpty());
}

void UROPWidgetItemInfo::RefreshIcon()
{
    /* 무기는 큰 그림(Heroic 묶음), 그 밖은 일반 그림. 그림은 둘 다 BasicInfo.Icon 하나 */
    const TSoftObjectPtr<UTexture2D> Icon = Item ? Item->GetIcon() : TSoftObjectPtr<UTexture2D>();
    const bool bLargeImage = InfoType == EROPItemInfoType::Weapon;

    ROPItemInfo::SetShown(Group_Img_1, !bLargeImage);
    ROPItemInfo::SetShown(Group_Img_2, !bLargeImage);
    ROPItemInfo::SetShown(Group_Img_Heroic_1, bLargeImage);
    ROPItemInfo::SetShown(Group_Img_Heroic_2, bLargeImage);

    ROPItemInfo::SetImage(bLargeImage ? Img_Heroic_1 : Img_Item_1, Icon);
    ROPItemInfo::SetImage(bLargeImage ? Img_Heroic_2 : Img_Item_2, Icon);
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
    /* 오른쪽 위 첫 줄 : 섹션 제목 */
    FROPStatRowData Category;
    if (!CategoryText.IsEmpty())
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

void UROPWidgetItemInfo::RefreshSubTitles()
{
    const TPair<UUserWidget*, const FText*> SubTitles[] =
    {
        { SubTitle_Motion.Get(),       &WeaponLabels.MotionTitle },
        { SubTitle_Attack.Get(),       &WeaponLabels.AttackTitle },
        { SubTitle_GuardAbility.Get(), &WeaponLabels.GuardTitle },
        { SubTitle_Frenzy.Get(),       &WeaponLabels.FrenzyTitle },
    };

    for (const TPair<UUserWidget*, const FText*>& Pair : SubTitles)
    {
        if (Pair.Key)
        {
            if (UTextBlock* Text = Cast<UTextBlock>(Pair.Key->GetWidgetFromName(SubTitleTextName)))
            {
                Text->SetText(*Pair.Value);
            }
        }
    }
}

void UROPWidgetItemInfo::RefreshLegionArmInfo()
{
    /* 그림 아래 이름은 제목과 같으므로 리전암에서는 숨긴다 (원작과 같다) */
    ROPItemInfo::SetShown(Text_Part_ItemLabel_1 ? Text_Part_ItemLabel_1->GetParent() : nullptr, InfoType != EROPItemInfoType::LegionArm);

    /* 공격력 줄 : 리전암이 아니면 줄이 없어 숨는다 */
    TArray<FROPStatRowData> Rows;
    if (const FROPItemProperty_LegionArm* LegionArm = Item ? Item->GetLegionArmInfo() : nullptr)
    {
        FROPStatRowData& AttackRow = Rows.AddDefaulted_GetRef();
        AttackRow.Label = WeaponLabels.PhysicalAttack;
        AttackRow.Values.Add(FText::AsNumber(FMath::RoundToInt(LegionArm->AttackPower)));
    }
    FillStatList(List_Abilities, nullptr, Rows);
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