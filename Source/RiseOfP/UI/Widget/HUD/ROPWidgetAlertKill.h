// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include <Character/Defines/ROPCharacterEnums.h>
#include "ROPWidgetAlertKill.generated.h"

class UImage;
class UROPViewModelAlertKill;
class USoundBase;
class UTexture2D;
class UWidgetAnimation;

/* 처치 알림에 띄울 종족 아이콘 한 벌 */
USTRUCT(BlueprintType)
struct FROPAlertKillIcon
{
    GENERATED_BODY()

    /* 종족 아이콘 (원작 UIT_Alert_Kill_<종족>) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AlertKill")
    TObjectPtr<UTexture2D> Icon;

    /* 아이콘 배경 (원작 UIT_Alert_Kill_<종족>_BG) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AlertKill")
    TObjectPtr<UTexture2D> Background;
};

/**
 * 보스 처치 알림 위젯 베이스 (원작 UIW_Alert_Kill의 부모. 화면 위쪽 가운데)
 *
 * 처치 알림 ViewModel(UROPViewModelAlertKill)의 View. 메인 HUD 위젯 안에 미리 배치해 두고(평소 Collapsed),
 * ViewModel의 bPlaying이 켜지면 한 번 재생하고, 끝나면 숨기며 ViewModel에 끝났다고 알린다.
 *  - ViewModel은 전역 컬렉션(Global Viewmodel Collection)에서 ViewModelName으로 찾는다 (AROPHUD가 위젯보다 먼저 등록)
 *  - 보기만 하는 위젯이다 (입력을 받지 않는다)
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - Img_Icon    : 처치한 보스의 종족 아이콘. 원작처럼 위젯이 종족으로 고른다 (KindIcons. 원작 SetAlertKill : NPC 종족 → 열거형 분기)
 *  - Img_BG      : 아이콘 배경
 *  - Img_Text_FX : 글자 이미지. 브러시 머티리얼(UIMI_Noise_Dissolve)의 E1_Texture에 TitleTexture를 넣는다
 *  - Ani_Start   : 연출 전체 (원작 5.25초)
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetAlertKill : public UROPUserWidget
{
    GENERATED_BODY()

private:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

#pragma region [Member Functions]
private:
    /* 전역 컬렉션에서 ViewModel을 찾아 값 변경을 구독한다 */
    void BindViewModel();
    void UnbindViewModel();

    /* ViewModel의 bPlaying이 바뀜 */
    void HandlePlayingChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    /* 알림을 처음부터 재생한다. 아이콘은 종족으로 고른다 (KindIcons에 없는 종족이면 아이콘 칸을 숨긴다) */
    void Play(EROPMonsterKind MonsterKind);

    /* Ani_Start가 끝남 */
    UFUNCTION()
    void HandleStartFinished();

    /* 숨기고 ViewModel에 끝났다고 알린다 */
    void Finish();
#pragma endregion

#pragma region [Member Variables]
protected:
    UPROPERTY(Transient, meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Icon;

    UPROPERTY(Transient, meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_BG;

    UPROPERTY(Transient, meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Text_FX;

    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Start;

private:
    /* 전역 컬렉션에서 ViewModel을 찾을 때 쓰는 이름 (AROPHUD::AlertKillViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "AlertKill")
    FName ViewModelName = TEXT("AlertKill");

    /* 종족별 아이콘과 배경 */
    UPROPERTY(EditDefaultsOnly, Category = "AlertKill")
    TMap<EROPMonsterKind, FROPAlertKillIcon> KindIcons;

    /* 글자 이미지 (원작 UIT_ImgText_Kill). 비우면 머티리얼에 들어 있는 그림 그대로 */
    UPROPERTY(EditDefaultsOnly, Category = "AlertKill")
    TObjectPtr<UTexture2D> TitleTexture;

    /* 글자 이미지를 넣을 머티리얼 파라미터 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "AlertKill")
    FName TitleTextureParameterName = TEXT("E1_Texture");

    /* 재생을 시작할 때 내는 소리 (원작 UIDT_Sound의 SD_AlertKill = SE_UI_AlertKill_Cue) */
    UPROPERTY(EditDefaultsOnly, Category = "AlertKill")
    TObjectPtr<USoundBase> AlertSound;

    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelAlertKill> ViewModel;

    bool bPlaying = false;
#pragma endregion
};
