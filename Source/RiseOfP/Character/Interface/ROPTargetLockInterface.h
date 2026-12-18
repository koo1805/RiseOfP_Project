// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UObject/Interface.h>
#include "ROPTargetLockInterface.generated.h"

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UROPTargetLockInterface : public UInterface
{
    GENERATED_BODY()
};

/**
 * 타겟잠금 대상이 될 수 있는 액터가 구현한다. (지금은 몬스터)
 * 타겟잠금 컴포넌트(UROPTargetLockComponent)가 후보를 고르고, 카메라·캐릭터가 바라볼 위치를 얻는 데 쓴다.
 */
class RISEOFP_API IROPTargetLockInterface
{
    GENERATED_BODY()

public:
    /* 지금 잠글 수 있는 상태인지 (살아 있음, 숨김 아님 등) */
    virtual bool CanBeTargetLocked() const { return false; }

    /* 카메라와 캐릭터가 바라볼 위치, 마커를 띄울 위치 (월드) */
    virtual FVector GetTargetLockLocation() const { return FVector::ZeroVector; }

    /**
     * 공격이 노릴 높이의 위치 (월드). 공격 높이 보정이 이 점을 보고 상체를 숙인다.
     * 자세에 따라 흔들리지 않는 값이어야 한다 (잠금 소켓은 척추에 붙어 웅크림·피격 자세마다 흔들린다).
     * 기본 구현은 GetTargetLockLocation().
     */
    virtual FVector GetAttackAimLocation() const { return GetTargetLockLocation(); }

    /**
     * 가림 판정에 쓸 점들 (월드). 하나라도 보이면 보이는 것으로 본다.
     * 기본 구현은 GetTargetLockLocation() 한 점.
     */
    virtual void GetTargetLockCheckPoints(TArray<FVector>& OutPoints) const
    {
        OutPoints.Add(GetTargetLockLocation());
    }

    /**
     * 잠금 마커 표시/숨김. 잠근 플레이어의 머신에서만 불린다 (다른 플레이어 화면에는 보이지 않는다).
     * 대상이 자기 위젯 컴포넌트로 마커를 그린다.
     */
    virtual void SetTargetLockMarkerVisible(bool bVisible) {}
};
