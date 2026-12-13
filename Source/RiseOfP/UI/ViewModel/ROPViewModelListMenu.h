// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/ViewModel/ROPViewModelUIScreen.h>
#include <GameplayTagContainer.h>
#include <UI/Defines/ROPUIStructs.h>
#include "ROPViewModelListMenu.generated.h"

/* 메뉴 항목을 골랐을 때 (항목의 ActionTag, UI.Menu.*) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnListMenuEntrySelected, const FGameplayTag& /*ActionTag*/);

/* 닫기를 요청했을 때 (닫기 키). 메뉴는 아직 떠 있다 → 받은 쪽이 닫는다 */
DECLARE_MULTICAST_DELEGATE(FROPOnListMenuCloseRequested);

/* 목록형 메뉴(ListView)에 넣는 항목 데이터 */
UCLASS(BlueprintType)
class RISEOFP_API UROPUIMenuItem : public UObject
{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadOnly, Category = "Menu")
    FROPUIMenuEntry Entry;
};

/**
 * 목록 메뉴 ViewModel (별바라기 메뉴, NPC 선택지 등. HUD의 목록 메뉴 위젯 = 원작 UIW_NPCDialog)
 *
 * 채우는 쪽 : AROPHUD::OpenListMenu / CloseListMenu (메뉴를 띄우려는 쪽은 HUD에 요청한다)
 * 보는 쪽   : 목록 메뉴 위젯(UROPWidgetListMenu)과 화면 페이드 위젯(UROPWidgetScreenFade)
 * 받는 쪽   : 메뉴를 띄운 쪽(예 : UROPGA_UseStargazer)이 OnEntrySelected / OnCloseRequested에 연결한다
 *
 *  - bBackdropActive : 메뉴 배경(화면 암전·어둡게)이 걸려 있는지. 화면 페이드 위젯이 보고 암전 애니메이션을 재생한다
 *  - bIsOpen         : 메뉴가 떠 있는지. 목록 메뉴 위젯이 보고 나타난다
 *  - bInputSuspended : (부모 UROPViewModelUIScreen) 메뉴 위에 다른 화면이 떠 있어 메뉴가 입력을 받지 않는 중인지. 그동안 메뉴 위젯은 숨는다
 *  - MenuName        : 메뉴 주인의 이름 (별바라기·NPC 이름)
 *  - MenuDescription : 설명 문구 (리치 텍스트 스타일을 씌운 것, 예 : <Info_M>별바라기를 사용한다</>)
 *  - Items           : 항목 (위에서부터)
 *
 * 암전과 함께 열 때의 순서 (시간을 재는 곳은 없다. 암전 애니메이션의 길이가 곧 메뉴가 나타나는 시점이다)
 *  1. OpenMenu(…, bWithBackdrop = true) : 내용을 채우고 bBackdropActive만 켠다 (메뉴는 아직 안 뜬다)
 *  2. 화면 페이드 위젯이 암전 애니메이션을 재생하고, 끝나면 NotifyBackdropReady()
 *  3. 그때 bIsOpen이 켜져 메뉴가 나타난다
 * 암전을 보여 줄 위젯이 없으면(HasBackdropView false) 기다리지 않고 바로 연다.
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelListMenu : public UROPViewModelUIScreen
{
    GENERATED_BODY()

#pragma region [Open / Close]
public:
    /**
     * 내용을 채우고 연다.
     *  - bWithBackdrop true  : 메뉴 배경(화면 암전)을 켜고, 암전이 끝났다는 알림(NotifyBackdropReady)이 오면 메뉴를 연다
     *  - bWithBackdrop false : 배경은 건드리지 않고 바로 연다 (암전 없는 메뉴, 하위 화면에서 돌아올 때 등)
     * 띄운 쪽의 연결은 건드리지 않는다 (CloseMenu에서 비운다).
     */
    void OpenMenu(const FText& InName, const FText& InDescription, const TArray<FROPUIMenuEntry>& InEntries, bool bWithBackdrop);

    /* 닫는다 (암전을 기다리는 중이면 취소). 메뉴 배경을 끄고 띄운 쪽의 연결(OnEntrySelected / OnCloseRequested)을 비운다 */
    void CloseMenu();

    /* UROPViewModelUIScreen : HUD가 화면을 닫을 때 부른다 (= CloseMenu) */
    virtual void CloseScreen() override;

    /* 메뉴가 진행 중인지 (암전 중이라 아직 메뉴가 안 떴어도 true) */
    bool IsMenuActive() const { return bIsOpen || bBackdropActive || bWaitingForBackdrop; }

    bool GetBackdropActive() const { return bBackdropActive; }
    bool GetIsOpen() const { return bIsOpen; }
    FText GetMenuName() const { return MenuName; }
    FText GetMenuDescription() const { return MenuDescription; }
    const TArray<TObjectPtr<UROPUIMenuItem>>& GetItems() const { return Items; }
#pragma endregion

#pragma region [View]
public:
    /* 메뉴 위젯이 고른 항목을 알린다 (닫혀 있으면 무시) */
    UFUNCTION(BlueprintCallable, Category = "Menu")
    void SelectEntry(FGameplayTag ActionTag);

    /* 메뉴 위젯이 닫기 요청을 알린다 (닫혀 있으면 무시) */
    UFUNCTION(BlueprintCallable, Category = "Menu")
    void RequestClose();

    /* 화면 페이드 위젯이 암전이 끝났음(화면이 완전히 검다)을 알린다 → 기다리던 메뉴를 연다 */
    UFUNCTION(BlueprintCallable, Category = "Menu")
    void NotifyBackdropReady();

    /* 메뉴를 보여 줄 위젯이 있는지 (없으면 열어도 화면에 아무것도 뜨지 않는다 → HUD가 열지 않는다) */
    void AddView() { ++ViewCount; }
    void RemoveView() { ViewCount = FMath::Max(0, ViewCount - 1); }
    bool HasView() const { return ViewCount > 0; }

    /* 메뉴 배경(암전)을 보여 줄 위젯이 있는지 (없으면 암전 끝 알림을 줄 쪽이 없다 → 기다리지 않고 바로 연다) */
    void AddBackdropView() { ++BackdropViewCount; }
    void RemoveBackdropView() { BackdropViewCount = FMath::Max(0, BackdropViewCount - 1); }
    bool HasBackdropView() const { return BackdropViewCount > 0; }
#pragma endregion

public:
    /* 메뉴를 띄운 쪽이 연결한다 (메뉴가 아직 뜨기 전, 암전 중에 연결해도 된다). CloseMenu에서 비워진다 */
    FROPOnListMenuEntrySelected OnEntrySelected;
    FROPOnListMenuCloseRequested OnCloseRequested;

private:
    void SetBackdropActive(bool bNewValue);
    void SetIsOpen(bool bNewValue);
    void SetMenuName(const FText& NewValue);
    void SetMenuDescription(const FText& NewValue);

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetBackdropActive, meta = (AllowPrivateAccess = "true"))
    bool bBackdropActive = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsOpen, meta = (AllowPrivateAccess = "true"))
    bool bIsOpen = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta = (AllowPrivateAccess = "true"))
    FText MenuName;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, meta = (AllowPrivateAccess = "true"))
    FText MenuDescription;

    UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true"))
    TArray<TObjectPtr<UROPUIMenuItem>> Items;

    /* 내용은 채웠고 암전이 끝나기를 기다리는 중인지 */
    bool bWaitingForBackdrop = false;

    int32 ViewCount = 0;
    int32 BackdropViewCount = 0;
};
