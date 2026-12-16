// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <UI/Widget/Common/ROPWidgetStatRow.h>
#include <FieldNotificationId.h>
#include "ROPWidgetItemInfo.generated.h"

class UImage;
class UTextBlock;
class URichTextBlock;
class UListView;
class UTexture2D;
class UROPViewModelInventoryItem;

/* 정보 창 갈래 (원작 UIW_ItemInfo의 Refresh*Info). 기어·리전암 등은 해당 아이템이 생길 때 추가한다 */
enum class EROPItemInfoType : uint8
{
    None,       // 아이템 없음
    Common,     // 소모품 등 일반 아이템 : 설명 페이지 하나
    Weapon,     // 무기 : 능력치 → 설명 두 페이지
};

/* 무기 능력치 페이지에 보일 값 (비어 있는 항목·그룹은 숨긴다) */
USTRUCT(BlueprintType)
struct FROPWeaponInfoData
{
    GENERATED_BODY()

    /* 자루 이름·그림. 비우면 자루 제목줄과 자루 그림을 숨기고 아이템 그림 하나만 보인다 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    FText HandleName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    TSoftObjectPtr<UTexture2D> HandleIcon;

    /* 오른쪽 위 정보 (분리 가능 / 날 종류 / 무기 내구도 / 무게). SecondCategory가 비면 분류 문구를 값으로 쓴다 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    FROPStatRowData SecondCategory;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    FROPStatRowData BladeType;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    FROPStatRowData Durability;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    FROPStatRowData Weight;

    /* 공격 유형 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    FROPStatSimpleData MotionSwing;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    FROPStatSimpleData MotionThrust;

    /* 공격 능력 (동력 / 기술 / 진화 등급) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    FROPStatSimpleData Motivity;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    FROPStatSimpleData Technique;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    FROPStatSimpleData Advance;

    /* 물리 공격력, 펄스전지 충전, 페이블 충전 등 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    TArray<FROPStatRowData> AttackRows;

    /* 가드 능력 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    TArray<FROPStatRowData> GuardRows;

    /* 페이블 아츠 (이름 + 소모 칸) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    TArray<FROPStatRowData> FableArts;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    FText FableTooltip;
};

/**
 * 선택 아이템 정보 위젯 베이스 (원작 Inventory/UIW_ItemInfo). 아이템 종류와 상관없이 이 위젯 하나를 쓴다
 *
 * 원작처럼 종류(EROPItemInfoType)별로 채우는 함수를 나눈다
 *  - 공통 : RefreshName / RefreshDescription / RefreshIcon
 *  - 종류별 : RefreshCommonInfo (일반 아이템 효과 줄) / RefreshWeaponInfo (무기 능력치 페이지)
 *
 * 인벤토리 창이 SelectedItem이 바뀔 때 SetItem으로 넘긴다. ItemData 로드로 바뀌는 값(이름·설명·아이콘·효과)은 직접 구독한다.
 * 분류 문구는 아이템 ViewModel에 없으므로 창이 그 아이템이 들어 있는 섹션 제목을 넘긴다.
 *
 * 페이지 : 무기는 능력치(Page_Stat) → 설명(Page_Desc), 그 밖은 설명만.
 *          위젯에 없는 페이지는 세지 않는다. 아이템이 바뀌거나 종류가 바뀌면 첫 페이지로 돌아간다.
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  설명 페이지
 *  - Page_Desc, Text_ItemLabel_2 (제목줄), Text_Part_ItemLabel_1 (그림 아래 이름), Text_SecondCategory_2 (분류)
 *  - Group_Img_2 / Img_Item_2 : 그림 하나. Group_Img_Weapon_2 / Img_Blade_2 / Img_Hand_2 : 날 + 자루 그림
 *  - Text_Tooltip_1 (Description), Text_Tooltip_2 (LoreText) : 비면 숨긴다
 *  - Group_Skill / Icon_Buff / Text_SkillTooltip : 일반 아이템의 효과 줄 (BuffInfo 속성)
 *  - 숨기기만 하는 것 (대응하는 규칙·데이터가 아직 없음) : Text_UnusableNow, Group_Transition, Group_HandleDesc,
 *    Group_Stat, List_Abilities, Group_Img_Heroic_1/2, NextLevelGroup / _1 / _2, ScrollBox_UpgradeSA
 *  능력치 페이지 (무기)
 *  - Page_Stat, Page_Indicator (안의 Group_Page 아래 칸마다 Img_On)
 *  - Text_Stat_ItemLabel_1 (아이템 이름), Group_Stat_ItemLabel_2 / Text_Stat_ItemLabel_2 (자루), IMG_Stat_LabelCutLine
 *  - Group_Img_1 / Img_Item_1 : 그림 하나. Group_Img_Weapon_1 / Img_Blade_1 / Img_Hand_1 : 날 + 자루 그림
 *  - SecondCategory, BladeType, Durability, Weight : UROPWidgetStatRow
 *  - Group_Motion / Motion_Swing / Motion_Thrust, Group_Attack / Item_Motivity / Item_Technique / Item_Advance : UROPWidgetStatSimple
 *  - List_Attack, Group_Guard / List_Guard, Group_Frenzy / List_Frenzy / Text_FrenzyTooltip
 *  목록 높이 : ListView가 SizeBox 안에 있으면 그 높이를 줄 수 × StatRowHeight로 맞춘다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetItemInfo : public UROPUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeDestruct() override;

public:
    /* 보일 아이템. null이면 모든 페이지를 숨긴다. InWeaponData가 있으면 무기 갈래(능력치 페이지 포함) */
    void SetItem(UROPViewModelInventoryItem* InItem, const FText& InCategoryText, const FROPWeaponInfoData* InWeaponData = nullptr);

    UROPViewModelInventoryItem* GetItem() const { return Item; }
    EROPItemInfoType GetInfoType() const { return InfoType; }

    void SetPage(int32 InPageIndex);
    void NextPage();

    /* 지금 아이템에서 넘길 수 있는 페이지 수 (아이템이 없으면 0) */
    int32 GetPageCount() const;

private:
    void HandleItemFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);
    void UnbindItem();

    /* 지금 아이템에서 쓰는 페이지 (위젯에 있는 것만, 보이는 순서대로) */
    TArray<UWidget*, TInlineAllocator<2>> GetActivePages() const;

    void RefreshAll();
    void RefreshPages();

    /* 공통 : 모든 종류 */
    void RefreshName();
    void RefreshDescription();
    void RefreshIcon();

    /* 종류별 (원작 RefreshCommonInfo / RefreshWeaponInfo) */
    void RefreshCommonInfo();
    void RefreshWeaponInfo();

    /* 줄 목록을 채우고 그룹을 보이거나 숨긴다 */
    void FillStatList(UListView* List, UWidget* Group, const TArray<FROPStatRowData>& Rows);

protected:
#pragma region [Desc Page]
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Page_Desc;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_ItemLabel_2;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Part_ItemLabel_1;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_SecondCategory_2;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Img_2;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Item_2;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Img_Weapon_2;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Blade_2;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Hand_2;

    /* 첫 번째 설명 (Description, 원작 Tooltip1) */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<URichTextBlock> Text_Tooltip_1;

    /* 두 번째 설명 (LoreText, 원작 Tooltip2) */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<URichTextBlock> Text_Tooltip_2;

    /* 효과 줄 (일반 아이템, BuffInfo 속성) */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Skill;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Icon_Buff;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<URichTextBlock> Text_SkillTooltip;

    /* 숨기기만 한다 (대응하는 규칙·데이터가 아직 없음) */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Text_UnusableNow;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Transition;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_HandleDesc;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Stat;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> List_Abilities;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Img_Heroic_1;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Img_Heroic_2;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> ScrollBox_UpgradeSA;
#pragma endregion

#pragma region [Stat Page]
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Page_Stat;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UUserWidget> Page_Indicator;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Stat_ItemLabel_1;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Stat_ItemLabel_2;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Stat_ItemLabel_2;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> IMG_Stat_LabelCutLine;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Img_1;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Item_1;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Img_Weapon_1;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Blade_1;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Hand_1;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetStatRow> SecondCategory;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetStatRow> BladeType;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetStatRow> Durability;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetStatRow> Weight;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Motion;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetStatSimple> Motion_Swing;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetStatSimple> Motion_Thrust;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Attack;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetStatSimple> Item_Motivity;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetStatSimple> Item_Technique;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetStatSimple> Item_Advance;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UListView> List_Attack;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Guard;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UListView> List_Guard;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Frenzy;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UListView> List_Frenzy;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_FrenzyTooltip;
#pragma endregion

    /* 목록 한 줄 높이 (SizeBox 높이 계산용) */
    UPROPERTY(EditDefaultsOnly, Category = "ItemInfo", meta = (ClampMin = "1"))
    float StatRowHeight = 46.f;

    /* 페이지 표시 : Page_Indicator 안의 칸 묶음 이름, 칸에서 켜는 그림 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "ItemInfo")
    FName IndicatorGroupName = TEXT("Group_Page");

    UPROPERTY(EditDefaultsOnly, Category = "ItemInfo")
    FName IndicatorOnImageName = TEXT("Img_On");

    /* 강화 미리보기 묶음 (원작 NextLevelGroup*). 쓰지 않으므로 이름으로 찾아 숨긴다 */
    UPROPERTY(EditDefaultsOnly, Category = "ItemInfo")
    TArray<FName> HiddenWidgetNames = { TEXT("NextLevelGroup"), TEXT("NextLevelGroup_1"), TEXT("NextLevelGroup_2") };

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelInventoryItem> Item;

    UPROPERTY(Transient)
    FROPWeaponInfoData WeaponData;

    FText CategoryText;
    EROPItemInfoType InfoType = EROPItemInfoType::None;
    int32 PageIndex = 0;
};