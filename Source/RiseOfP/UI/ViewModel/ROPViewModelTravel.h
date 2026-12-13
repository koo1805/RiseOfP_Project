// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/ViewModel/ROPViewModelUIScreen.h>
#include <Data/Travel/ROPTravelStructs.h>
#include "ROPViewModelTravel.generated.h"

/* 이동할 지역을 골랐을 때 (챕터 이름 + 지역 이름) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnTravelDestinationSelected, const FROPTravelDestinationId& /*DestinationId*/);

/* 닫기를 요청했을 때 (닫기 키). 화면은 아직 떠 있다 → 받은 쪽이 닫는다 */
DECLARE_MULTICAST_DELEGATE(FROPOnTravelCloseRequested);

/* 이동 화면의 챕터 탭(ListView)에 넣는 항목 데이터 */
UCLASS(BlueprintType)
class RISEOFP_API UROPUITravelChapterItem : public UObject
{
    GENERATED_BODY()

public:
    /* 이 탭이 보여 줄 챕터 (지역 목록 포함) */
    UPROPERTY(BlueprintReadOnly, Category = "Travel")
    FROPTravelChapter Chapter;
};

/* 이동 화면의 지역 목록(ListView)에 넣는 항목 데이터 */
UCLASS(BlueprintType)
class RISEOFP_API UROPUITravelItem : public UObject
{
    GENERATED_BODY()

public:
    /* 이 줄을 골랐을 때 전달되는 값 */
    UPROPERTY(BlueprintReadOnly, Category = "Travel")
    FROPTravelDestinationId DestinationId;

    /* 이 줄이 보여 줄 지역 */
    UPROPERTY(BlueprintReadOnly, Category = "Travel")
    FROPTravelDestination Destination;
};

/**
 * 이동 화면 ViewModel (별바라기에서 이동할 지역을 고르는 화면. 원작 UIW_Teleport)
 *
 * 채우는 쪽 : AROPHUD::OpenTravelScreen / CloseTravelScreen (화면을 띄우려는 쪽은 HUD에 요청한다)
 * 보는 쪽   : 이동 화면 위젯(UROPWidgetTravel)
 * 받는 쪽   : 화면을 띄운 쪽(예 : UROPGA_UseStargazer)이 OnDestinationSelected / OnCloseRequested에 연결한다
 *
 *  - bIsOpen              : 화면이 떠 있는지
 *  - Chapters             : 챕터 (탭, 왼쪽부터)
 *  - SelectedChapterIndex : 지금 선택된 챕터 (Chapters의 번호)
 *  - Items                : 선택된 챕터의 지역 (위에서부터). 챕터를 바꾸면 다시 채워진다
 *  - bInputSuspended      : (부모 UROPViewModelUIScreen) 위에 다른 화면(확인 팝업 등)이 떠 있어 입력을 멈춘 상태인지. 화면은 그대로 보인다
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelTravel : public UROPViewModelUIScreen
{
    GENERATED_BODY()

#pragma region [Open / Close]
public:
    /* 챕터 목록을 채우고 첫 챕터를 선택한 채로 연다. 띄운 쪽의 연결은 건드리지 않는다 (CloseScreen에서 비운다) */
    void OpenScreen(const TArray<FROPTravelChapter>& InChapters);

    /* 닫는다. 띄운 쪽의 연결(OnDestinationSelected / OnCloseRequested)을 비운다 (UROPViewModelUIScreen : HUD가 화면을 닫을 때 부른다) */
    virtual void CloseScreen() override;

    bool GetIsOpen() const { return bIsOpen; }
    const TArray<TObjectPtr<UROPUITravelChapterItem>>& GetChapters() const { return Chapters; }
    int32 GetSelectedChapterIndex() const { return SelectedChapterIndex; }
    const TArray<TObjectPtr<UROPUITravelItem>>& GetItems() const { return Items; }
#pragma endregion

#pragma region [View]
public:
    /* 이동 화면 위젯이 챕터(탭)를 바꾼다. 지역 목록(Items)이 그 챕터의 것으로 바뀐다 (닫혀 있거나 없는 번호면 무시) */
    UFUNCTION(BlueprintCallable, Category = "Travel")
    void SelectChapter(int32 ChapterIndex);

    /* 선택된 챕터를 Delta만큼 옮긴다 (끝에서 반대쪽으로 넘어간다) */
    UFUNCTION(BlueprintCallable, Category = "Travel")
    void MoveChapter(int32 Delta);

    /* 이동 화면 위젯이 고른 지역을 알린다 (닫혀 있으면 무시) */
    UFUNCTION(BlueprintCallable, Category = "Travel")
    void SelectDestination(FROPTravelDestinationId DestinationId);

    /* 이동 화면 위젯이 닫기 요청을 알린다 (닫혀 있으면 무시) */
    UFUNCTION(BlueprintCallable, Category = "Travel")
    void RequestClose();

    /* 화면을 보여 줄 위젯이 있는지 (없으면 열어도 아무것도 뜨지 않는다 → HUD가 열지 않는다) */
    void AddView() { ++ViewCount; }
    void RemoveView() { ViewCount = FMath::Max(0, ViewCount - 1); }
    bool HasView() const { return ViewCount > 0; }
#pragma endregion

public:
    /* 화면을 띄운 쪽이 연결한다. CloseScreen에서 비워진다 */
    FROPOnTravelDestinationSelected OnDestinationSelected;
    FROPOnTravelCloseRequested OnCloseRequested;

private:
    void SetIsOpen(bool bNewValue);
    void SetSelectedChapterIndex(int32 NewValue);

    /* 선택된 챕터의 지역으로 Items를 다시 채운다 */
    void RebuildItems();

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsOpen, meta = (AllowPrivateAccess = "true"))
    bool bIsOpen = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
    TArray<TObjectPtr<UROPUITravelChapterItem>> Chapters;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetSelectedChapterIndex, meta = (AllowPrivateAccess = "true"))
    int32 SelectedChapterIndex = 0;

    UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
    TArray<TObjectPtr<UROPUITravelItem>> Items;

    int32 ViewCount = 0;
};
