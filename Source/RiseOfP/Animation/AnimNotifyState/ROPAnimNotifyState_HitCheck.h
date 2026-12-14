// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifyState/ROPAnimNotifyState_HitCheckBase.h>
#include <Character/Defines/ROPHitCheckTypes.h>
#include "ROPAnimNotifyState_HitCheck.generated.h"

/*  소켓 도형 공격 판정 구간
    - 캐릭터 메시의 소켓(또는 메시 원점) + 오프셋 위치에 도형 하나 (Box / Capsule / Sphere)
    - 이벤트 전송, 공용 값(히트 데이터 행, HitIndex, 그룹, 우선순위)은 베이스(UROPAnimNotifyState_HitCheckBase)
 */
UCLASS(meta = (DisplayName = "Hit Check (ROP)"))
class RISEOFP_API UROPAnimNotifyState_HitCheck : public UROPAnimNotifyState_HitCheckBase
{
	GENERATED_BODY()
	
public:
    UROPAnimNotifyState_HitCheck();

public:
    // 소켓 도형 하나
    virtual bool BuildWorldShapes(const USkeletalMeshComponent* MeshComp, TArray<FROPHitCheckWorldShape>& OutShapes) const override;

    virtual bool UseSweepTest() const override { return ShapeInfo.bUseSweepTest; }
    virtual float GetTickInterval() const override { return ShapeInfo.TickInterval; }
    virtual int32 GetTickIntervalMaxCount() const override { return ShapeInfo.TickIntervalMaxCount; }

    // BlueprintNativeEvent 함수라서 cpp에서 사용하려면 _Implementation를 붙임
    // 애니메이션 타임라인에 표시할 이름 -> 한 공격에 여러 도형이 겹치므로 도형/소켓/번호로 구분 (에디터 표시용)
    virtual FString GetNotifyName_Implementation() const override;

public:
    // 판정 도형 정보
    // ShapeInfo: 소켓, 도형, 크기, 오프셋, 스윕 여부, 다단 히트
    UPROPERTY(EditAnywhere, Category = "HitCheck", meta = (ShowOnlyInnerProperties))
    FROPHitCheckShapeInfo ShapeInfo;
};
