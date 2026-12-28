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
 * 메뉴 배경(목록 메뉴 ViewModel의 bBackdropActive)과는 별개다.
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelScreenFade : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    void SetBlackout(bool bNewValue);

    bool GetBlackout() const { return bBlackout; }

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetBlackout, meta = (AllowPrivateAccess = "true"))
    bool bBlackout = false;
};
