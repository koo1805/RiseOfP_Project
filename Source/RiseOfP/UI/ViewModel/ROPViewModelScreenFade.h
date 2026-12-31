// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include "ROPViewModelScreenFade.generated.h"

/**
 * 화면 암전 ViewModel (게임 진행 중 화면 전체를 검게 가리는 연출)
 *
 * 채우는 쪽 : AROPHUD (인게임 GameState의 보스 페이즈 전환 암전 값을 구독해 넣는다)
 * 보는 쪽   : 화면 페이드 위젯 (UROPWidgetScreenFade)
 *
 *  - bBlackout : 켜지면 화면이 검게 어두워져 그대로 있고, 꺼지면 다시 밝아진다
 *
 *  - bMenuDimHidden : 메뉴 배경의 반투명 검은 막을 잠시 걷는다. 메뉴 위에 캐릭터 방을 쓰는 화면이 떠 있는 동안 (막이 방까지 어둡게 덮는다)
 *
 *  - bTravelCover : 맵에 도착했을 때 로딩 화면 뒤를 가리는 검은 화면. 켜지면 바로 검게, 꺼지면 붓 자국 모양으로 걷힌다
 *
 * 메뉴 배경을 켜고 끄는 것은 목록 메뉴 ViewModel(bBackdropActive)이 한다.
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelScreenFade : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    void SetBlackout(bool bNewValue);

    bool GetBlackout() const { return bBlackout; }

    void SetMenuDimHidden(bool bNewValue);

    bool GetMenuDimHidden() const { return bMenuDimHidden; }

    void SetTravelCover(bool bNewValue);

    bool GetTravelCover() const { return bTravelCover; }

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetTravelCover, meta = (AllowPrivateAccess = "true"))
    bool bTravelCover = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetBlackout, meta = (AllowPrivateAccess = "true"))
    bool bBlackout = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetMenuDimHidden, meta = (AllowPrivateAccess = "true"))
    bool bMenuDimHidden = false;
};
