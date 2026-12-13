// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include "ROPWidgetDepartureInfo.generated.h"

class UROPViewModelDepartureInfo;
class UImage;
class UTextBlock;
class UProgressBar;
class UWidgetAnimation;

/**
 * 출발 안내 패널 위젯 베이스 (호텔 로비에서 출발 준비 중 화면 오른쪽 아래, 무기 슬롯 위)
 *
 * 원작에는 없는 패널이다 (원작은 싱글). 원작 부품(배경·글꼴·구분선)으로 조립한 위젯 BP가 이 클래스를 부모로 쓴다.
 * 출발 안내 ViewModel(UROPViewModelDepartureInfo)의 View. 메인 HUD 위젯 안에 미리 배치해 두고(평소 Collapsed),
 * ViewModel이 켜지면 지역 이름·그림·모인 인원을 보이고, 전원이 모여 카운트다운이 시작되면 남은 시간 줄을 보인다.
 *  - ViewModel은 전역 컬렉션(Global Viewmodel Collection)에서 ViewModelName으로 찾는다 (AROPHUD가 위젯보다 먼저 등록)
 *  - 보기만 하는 패널이다 (입력을 받지 않는다)
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - Img_Preview      : 지역 미리보기 그림
 *  - Text_Destination : 지역 이름
 *  - Text_Headcount   : 모인 인원 ("2 / 3", 형식 = HeadcountFormat)
 *  - Group_Countdown  : 카운트다운 줄 묶음 (카운트다운 중에만 보인다)
 *  - Text_Countdown   : 남은 시간 ("00 : 04")
 *  - Bar_Countdown    : 남은 시간 막대
 *
 * 연출 : 위젯 애니메이션 Ani_Show (나타날 때) / Ani_Hide (사라질 때). 없으면 바로 보이고 바로 숨는다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetDepartureInfo : public UROPUserWidget
{
    GENERATED_BODY()

private:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

#pragma region [Member Functions]
protected:
    /* 패널이 켜지거나 꺼졌을 때 (BP에서 연출을 더할 때) */
    UFUNCTION(BlueprintImplementableEvent, Category = "Departure")
    void OnDepartureInfoActiveChanged(bool bIsActive);

    /* 카운트다운이 시작되거나 멈췄을 때 (BP에서 연출을 더할 때) */
    UFUNCTION(BlueprintImplementableEvent, Category = "Departure")
    void OnDepartureCountingChanged(bool bIsCounting);

private:
    /* 전역 컬렉션에서 ViewModel을 찾아 값 변경을 구독하고 지금 값으로 맞춘다 */
    void BindViewModel();
    void UnbindViewModel();

    /* ViewModel 값이 바뀜 */
    void HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    void RefreshActive();
    void RefreshDestination();
    void RefreshHeadcount();
    void RefreshCounting();
    void RefreshCountdown();

    /* 사라지는 연출이 끝남 → 숨긴다 */
    UFUNCTION()
    void HandleHideAnimationFinished();
#pragma endregion

#pragma region [Member Variables]
private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelDepartureInfo> ViewModel;

    /* 지금 패널을 보이고 있는지 (같은 값으로 연출을 다시 틀지 않게) */
    bool bShown = false;

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Preview;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Destination;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Headcount;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Countdown;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Countdown;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UProgressBar> Bar_Countdown;

    /* 전역 컬렉션에서 출발 안내 ViewModel을 찾을 때 쓰는 이름 (AROPHUD::DepartureInfoViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "Departure")
    FName ViewModelName = TEXT("DepartureInfo");

    /* 모인 인원 표시 형식 ({Gathered} = 고리 안 인원, {Total} = 접속 인원) */
    UPROPERTY(EditDefaultsOnly, Category = "Departure")
    FText HeadcountFormat = FText::FromString(TEXT("{Gathered} / {Total}"));

    /* 전원이 모였을 때 모인 인원 글자색 / 아직 다 모이지 않았을 때 글자색 */
    UPROPERTY(EditDefaultsOnly, Category = "Departure")
    FLinearColor HeadcountReadyColor = FLinearColor(0.35f, 0.9f, 1.f, 1.f);

    UPROPERTY(EditDefaultsOnly, Category = "Departure")
    FLinearColor HeadcountWaitingColor = FLinearColor(1.f, 1.f, 1.f, 1.f);

    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Show;

    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Hide;
#pragma endregion
};
