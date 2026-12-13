// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include "ROPWidgetScreenFade.generated.h"

class UROPViewModelListMenu;
class UWidgetAnimation;

/**
 * 화면 페이드 위젯 베이스 (원작 UIW_HUD_FadeInOut. 메인 HUD 위젯 안에 화면 전체로 배치돼 있다)
 *
 * 메뉴 배경 : 목록 메뉴 ViewModel(UROPViewModelListMenu)의 bBackdropActive를 보고 화면을 어둡게 한다.
 *  1. 켜지면 Ani_MenuDim 재생 (화면이 검게 어두워짐 → 검은 화면 유지)
 *  2. 그 애니메이션이 끝나면 ViewModel에 암전이 끝났다고 알린다 (NotifyBackdropReady → 메뉴가 나타난다)
 *     → 메뉴가 나타나는 시점 = Ani_MenuDim의 길이. 시간을 따로 재는 곳은 없다
 *  3. 이어서 Ani_MenuDim_Out 재생 (천천히 밝아져 조금 어두운 상태로 남음)
 *  꺼지면 애니메이션을 멈추고 바로 숨긴다 (원작도 메뉴를 닫는 순간 한 번에 밝아진다).
 *  Ani_MenuDim이 없으면 곧바로 2번으로 넘어간다.
 *
 * 위젯 BP에 원래 있던 애니메이션(Ani_Show / Ani_Hide / Ani_Black_On / Ani_Black_Off, 전멸 연출 등에서 BP가 재생)은 건드리지 않는다.
 * ViewModel은 전역 컬렉션(Global Viewmodel Collection)에서 ViewModelName으로 찾는다 (AROPHUD가 위젯보다 먼저 등록).
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetScreenFade : public UROPUserWidget
{
    GENERATED_BODY()

private:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

#pragma region [Member Functions]
private:
    void BindViewModel();
    void UnbindViewModel();

    /* ViewModel의 bBackdropActive가 바뀜 */
    void HandleBackdropChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    /* 메뉴 배경을 켜거나 끈다 */
    void ApplyBackdrop(bool bActive);

    /* 암전(Ani_MenuDim)이 끝남 → ViewModel에 알리고 밝아지는 애니메이션으로 넘어간다 */
    UFUNCTION()
    void HandleDimInFinished();
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 암전 : 어두워짐 → 검은 화면 유지. 끝나는 시점에 메뉴가 나타난다 */
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_MenuDim;

    /* 메뉴가 나타난 뒤 : 천천히 밝아져 조금 어두운 상태로 남는다 */
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_MenuDim_Out;

    /* 전역 컬렉션에서 목록 메뉴 ViewModel을 찾을 때 쓰는 이름 (AROPHUD::ListMenuViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "Fade")
    FName ViewModelName = TEXT("ListMenu");

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelListMenu> ViewModel;

    /* 지금 메뉴 배경을 걸어 둔 상태인지 (이 위젯이 켠 것만 끈다) */
    bool bBackdropApplied = false;

    /* 암전 애니메이션을 재생 중인지 (멈출 때 오는 끝남 알림과 구분한다) */
    bool bDimInPlaying = false;
#pragma endregion
};
