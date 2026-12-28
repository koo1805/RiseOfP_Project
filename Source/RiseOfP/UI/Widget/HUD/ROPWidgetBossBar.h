// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include "ROPWidgetBossBar.generated.h"

class UROPViewModelBossStatus;
class UTextBlock;
class UWidgetAnimation;

/**
 * 보스 체력바 위젯 베이스 (원작 UIW_HUD_BossBar의 부모. 화면 아래 가운데)
 *
 * 보스 상태 ViewModel(UROPViewModelBossStatus)의 View. 메인 HUD 위젯 안에 미리 배치해 두고(평소 Collapsed),
 * ViewModel이 켜지면 보스 이름과 체력 게이지를 보인다.
 *  - ViewModel은 전역 컬렉션(Global Viewmodel Collection)에서 ViewModelName으로 찾는다 (AROPHUD가 위젯보다 먼저 등록)
 *  - 보기만 하는 위젯이다 (입력을 받지 않는다)
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - Gauge          : 게이지 위젯 (UIW_HUD_Gauge_HP). 그 안의 "HP" 이미지 폭으로 체력 비율을 그린다
 *  - Text_MobName   : 보스 이름
 *  - Text_MobDamage : 내가 준 피해 누적 숫자 (ViewModel 값이 0이면 숨긴다)
 *
 * 연출 : 위젯 애니메이션 Ani_Construct (나타날 때. 원작 0.5초 : 불투명도 0 → 1, 아래에서 30 올라옴). 없으면 바로 보인다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetBossBar : public UROPUserWidget
{
    GENERATED_BODY()

private:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

#pragma region [Member Functions]
protected:
    /* 체력바가 보이거나 숨겨졌을 때 (BP에서 연출을 더할 때) */
    UFUNCTION(BlueprintImplementableEvent, Category = "BossBar")
    void OnBossBarVisibleChanged(bool bIsVisible);

private:
    /* 전역 컬렉션에서 ViewModel을 찾아 값 변경을 구독하고 지금 값으로 맞춘다 */
    void BindViewModel();
    void UnbindViewModel();

    /* ViewModel 값이 바뀜 */
    void HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    void RefreshVisible();
    void RefreshName();
    void RefreshGauge();
    void RefreshDamage();
#pragma endregion

#pragma region [Member Variables]
private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelBossStatus> ViewModel;

    /* 지금 체력바를 보이고 있는지 (같은 값으로 연출을 다시 틀지 않게) */
    bool bShown = false;

protected:
    /* 게이지 위젯 (UIW_HUD_Gauge_HP) */
    UPROPERTY(BlueprintReadOnly, Category = "BossBar", meta = (BindWidgetOptional))
    TObjectPtr<UUserWidget> Gauge;

    UPROPERTY(BlueprintReadOnly, Category = "BossBar", meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_MobName;

    UPROPERTY(BlueprintReadOnly, Category = "BossBar", meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_MobDamage;

    /* 전역 컬렉션에서 보스 상태 ViewModel을 찾을 때 쓰는 이름 (AROPHUD::BossStatusViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "BossBar")
    FName ViewModelName = TEXT("BossStatus");

    /* 게이지 전체 폭 (원작 UIW_HUD_BossBar의 Gauge 슬롯 폭 = 960) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BossBar")
    float GaugeWidth = 960.f;

    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Construct;
#pragma endregion
};
