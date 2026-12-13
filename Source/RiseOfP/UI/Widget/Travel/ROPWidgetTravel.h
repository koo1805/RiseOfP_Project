// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include "ROPWidgetTravel.generated.h"

class UListView;
class UImage;
class UROPViewModelTravel;
class UROPUITravelItem;
class UROPWidgetKeyButton;
class UWidgetAnimation;

/**
 * 이동 화면 위젯 베이스 (원작 UIW_Teleport : 별바라기에서 이동할 지역을 고르는 화면)
 *
 * 이동 화면 ViewModel(UROPViewModelTravel)의 View. 메인 HUD 위젯 안에 미리 배치해 두고(평소 Collapsed),
 * ViewModel이 열리면 챕터 탭과 선택된 챕터의 지역 목록을 읽어 보이고, 닫히면 숨긴다.
 *  - ViewModel은 전역 컬렉션(Global Viewmodel Collection)에서 ViewModelName으로 찾는다 (AROPHUD가 위젯보다 먼저 등록)
 *  - 입력 : 고르기 → ViewModel.SelectDestination(챕터 이름 + 지역 이름),  챕터 바꾸기 → ViewModel.SelectChapter / MoveChapter,  닫기 → ViewModel.RequestClose()
 *    위·아래(방향키, W / S) : 지역 이동,  Q / E(좌·우 방향키, A / D) 또는 탭 클릭 : 챕터 바꾸기,
 *    Enter / Space 또는 지역 클릭 : 고르기,  Esc / Backspace : 닫기 요청
 *  - 선택한 지역이 바뀌면 오른쪽 미리보기 그림을 바꾼다
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다)
 *  - List_Location   : ListView, 항목 위젯 = UROPWidgetTravelEntry 자식 (원작 UIW_ListItem_Location)
 *  - List_Tab        : ListView(가로), 항목 위젯 = UROPWidgetTravelChapterTab 자식 (원작 UIW_ListItem_ChapterTab). 없어도 됨
 *  - Btn_Tab_LeftKey / Btn_Tab_RightKey : 챕터 바꾸기 키 안내 버튼 (없어도 됨)
 *  - Image_CurrentBG : Image, 미리보기 그림. 브러시가 머티리얼이면 PreviewTextureParameterName 텍스처 파라미터에 넣고,
 *                      아니면 브러시 텍스처를 바꾼다 (없어도 됨)
 *  - Btn_Select / Btn_Close : 키 안내 버튼(UROPWidgetKeyButton, 원작 UIW_Btn_Key). 마우스로 누르면 고르기 / 닫기 요청 (없어도 됨)
 *    보여 줄 키 그림과 문구는 위젯 BP의 각 버튼 인스턴스에서 정한다
 *
 * 열림 연출 : 위젯 애니메이션 Ani_Open (있으면 열릴 때 처음부터 재생). 닫힐 때는 바로 사라진다.
 * 입력 모드(UI 전용)·커서·HUD 구역 숨김은 AROPHUD가 맡는다. 이 위젯은 열릴 때 키보드 포커스만 스스로 가져온다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetTravel : public UROPUserWidget
{
    GENERATED_BODY()

public:
    UROPWidgetTravel(const FObjectInitializer& ObjectInitializer);

private:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

#pragma region [Member Functions]
public:
    /* 지금 선택된 지역을 고른다 */
    UFUNCTION(BlueprintCallable, Category = "Travel")
    void ConfirmSelection();

    /* 닫기를 요청한다 */
    UFUNCTION(BlueprintCallable, Category = "Travel")
    void RequestClose();

protected:
    /* 화면이 열리거나 닫혔을 때 (BP에서 연출을 더할 때) */
    UFUNCTION(BlueprintImplementableEvent, Category = "Travel")
    void OnScreenOpenChanged(bool bIsOpen);

private:
    /* 전역 컬렉션에서 ViewModel을 찾아 값 변경을 구독하고 지금 값으로 맞춘다 */
    void BindViewModel();
    void UnbindViewModel();

    /* ViewModel 값이 바뀜 */
    void HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    void RefreshOpen();

    /* 위에 떠 있던 화면(확인 팝업)이 닫혀 입력이 풀리면 포커스를 다시 가져온다 */
    void RefreshInputSuspended();
    void RefreshChapters();
    void RefreshSelectedChapter();
    void RefreshItems();

    /* 선택된 지역의 미리보기 그림을 넣는다 (그림이 없으면 미리보기를 숨긴다) */
    void RefreshPreview();

    /* 키 입력을 받도록 이 위젯에 포커스를 준다 (열려 있을 때만) */
    void FocusScreen();

    /* 선택을 Delta만큼 옮긴다 (끝에서 반대쪽으로 넘어간다) */
    void MoveSelection(int32 Delta);

    void HandleItemClicked(UObject* Item);
    void HandleTabClicked(UObject* Item);

    /* 키 안내 버튼을 눌렀을 때 */
    void HandlePrevChapterClicked();
    void HandleNextChapterClicked();
    void HandleItemSelectionChanged(UObject* Item);

    UROPUITravelItem* GetSelectedItem() const;
#pragma endregion

#pragma region [Member Variables]
protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UListView> List_Location;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UListView> List_Tab;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Tab_LeftKey;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Tab_RightKey;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Image_CurrentBG;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Select;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Close;

    /* 전역 컬렉션에서 이동 화면 ViewModel을 찾을 때 쓰는 이름 (AROPHUD::TravelViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "Travel")
    FName ViewModelName = TEXT("Travel");

    /* 미리보기 Image의 브러시가 머티리얼일 때 그림을 넣을 텍스처 파라미터 이름 (원작 UIMI_Dissolve_BG의 E1_Texture) */
    UPROPERTY(EditDefaultsOnly, Category = "Travel")
    FName PreviewTextureParameterName = TEXT("E1_Texture");

    /* 열림 연출. 위젯 BP에 같은 이름의 애니메이션이 있으면 열릴 때 재생한다 */
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Open;

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelTravel> ViewModel;

    FDelegateHandle ItemClickedHandle;
    FDelegateHandle ItemSelectionChangedHandle;
    FDelegateHandle TabClickedHandle;
#pragma endregion
};
