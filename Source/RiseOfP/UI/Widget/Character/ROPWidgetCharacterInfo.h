// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <FieldNotificationId.h>
#include <UI/Widget/Common/ROPWidgetWindow.h>
#include "ROPWidgetCharacterInfo.generated.h"

class UListView;
class UTextBlock;
class UROPViewModelCharacterInfo;
class UROPWidgetKeyButton;
struct FROPStatRowData;

/**
 * 레벨과 다음 레벨까지 필요한 에르고 (원작 Common/UIW_ProfileItem_Level). 값은 창이 넣는다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetProfileLevel : public UROPUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;

public:
    /* RequiredErgo가 음수면(더 올릴 수 없음) "-" */
    void SetLevel(int32 Level, int64 RequiredErgo);

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Value_Level;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Title_Ergo;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Value_Ergo;
};

/**
 * 능력치 목록 (원작 Character/UIW_CharacterDetailAbility). 값은 창이 넣는다
 *
 * 리전 암 공격 능력, 속성 방어력, 적재량은 아직 능력치가 없어 위젯 BP에서 숨겨 둔다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetCharacterStats : public UROPUserWidget
{
    GENERATED_BODY()

public:
    UROPWidgetCharacterStats(const FObjectInitializer& ObjectInitializer);

protected:
    virtual void NativeOnInitialized() override;

public:
    void SetBaseStats(const TArray<FROPStatRowData>& Rows) { FillList(List_Base, Rows); }
    void SetNormalStats(const TArray<FROPStatRowData>& Rows) { FillList(List_Normal_1, Rows); }
    void SetAttackStats(const TArray<FROPStatRowData>& Rows) { FillList(List_Attack, Rows); }
    void SetDefenseStats(const TArray<FROPStatRowData>& Rows) { FillList(List_Defence_0, Rows); }

private:
    void FillList(UListView* List, const TArray<FROPStatRowData>& Rows);

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UListView> List_Base;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UListView> List_Normal_1;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UListView> List_Attack;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UListView> List_Defence_0;

    /* 소제목 위젯(UIW_SubTitle) 이름 → 문구 */
    UPROPERTY(EditDefaultsOnly, Category = "CharacterInfo")
    TMap<FName, FText> SubTitleTexts;

    /* 소제목 위젯 안의 글자 위젯 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "CharacterInfo")
    FName SubTitleTextName = TEXT("Text_SubTitle");
};

/**
 * 캐릭터 정보 창 위젯 베이스 (원작 Character/UIW_CharacterInfo). BP_HUD의 WindowClasses에 "CharacterInfo"로 등록한다.
 *
 * 창 ViewModel(기반 창이 처리)과 CharacterInfo ViewModel(전역 컬렉션)을 본다. 보기만 하는 창이라 입력은 닫기뿐이다.
 * 뒤의 캐릭터는 캐릭터 방의 상반신 카메라 (CharacterRoomView = CharacterInfo).
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetCharacterInfo : public UROPWidgetWindow
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

private:
    void BindInfoViewModel();
    void UnbindInfoViewModel();
    void HandleInfoFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    void RefreshLevel();

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetProfileLevel> UIW_ProfileItem_Level;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetCharacterStats> CharacterStat;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Back;

    /* AROPHUD::CharacterInfoViewModelName과 같아야 한다 */
    UPROPERTY(EditDefaultsOnly, Category = "CharacterInfo")
    FName InfoViewModelName = TEXT("CharacterInfo");

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelCharacterInfo> InfoViewModel;
};
