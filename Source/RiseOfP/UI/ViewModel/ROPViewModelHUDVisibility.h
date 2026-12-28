// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include <UI/Defines/ROPUIEnums.h>
#include "ROPViewModelHUDVisibility.generated.h"

/**
 * HUD 숨김 상태 ViewModel
 *
 * 채우는 쪽 : AROPHUD (기절·사망, 화면을 덮는 UI, 처치 알림을 보고 정한다)
 * 보는 쪽   : 메인 HUD 위젯 (UROPWidgetGameHUD). 값이 바뀌면 바뀐 부분의 숨김·표시 애니메이션을 재생한다
 *
 *  - HiddenFlags : 지금 숨길 부분 (EROPHUDHiddenFlags 비트 플래그)
 *      · Regions : HUD 구역. 기절·사망, 메뉴, 처치 알림
 *      · Extra   : 파티원 체력바, 소생 게이지. 처치 알림 동안만
 *                  (기절했을 때는 파티원과 소생 게이지를 봐야 하므로 Regions와 따로 둔다)
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelHUDVisibility : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    void SetHiddenFlags(EROPHUDHiddenFlags NewFlags);

public:
    EROPHUDHiddenFlags GetHiddenFlags() const { return static_cast<EROPHUDHiddenFlags>(HiddenFlags); }
    bool IsHidden(EROPHUDHiddenFlags Flags) const { return EnumHasAnyFlags(GetHiddenFlags(), Flags); }

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, meta = (AllowPrivateAccess = "true", Bitmask, BitmaskEnum = "/Script/RiseOfP.EROPHUDHiddenFlags"))
    uint8 HiddenFlags = 0;
};
