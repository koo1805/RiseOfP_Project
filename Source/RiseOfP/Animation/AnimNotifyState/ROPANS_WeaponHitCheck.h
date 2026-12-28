// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifyState/ROPAnimNotifyState_HitCheckBase.h"
#include "ROPANS_WeaponHitCheck.generated.h"

// 전방 선언
class UCapsuleComponent;
class AROPWeaponBase;

/*  무기 캡슐 공격 판정 구간
    - 캐릭터가 든 무기 액터(ROPWeaponBase)의 판정 캡슐 모양을 그대로 공격 판정 도형으로 사용
    - 무기는 장비 컴포넌트의 슬롯으로 찾음 : R = Item.EquipmentSlots.Weapons, L = Item.EquipmentSlots.WeaponSub
    - 무기가 없거나 캡슐이 없으면 그 틱은 판정하지 않음
    - 이벤트 전송, 공용 값(Hit 데이터 행, 그룹, 우선순위)은 베이스(ROPAnimNotifyState_HitCheckBase)

    애니메이션 에디터 미리보기에는 무기 액터가 없어서 도형이 그려지지 않음(게임 중 ROP.Debug.HitTrace로 확인)
 */
UCLASS(meta = (DisplayName = "Weapon Hit Check (ROP)"))
class RISEOFP_API UROPANS_WeaponHitCheck : public UROPAnimNotifyState_HitCheckBase
{
	GENERATED_BODY()
	
public:
    UROPANS_WeaponHitCheck();

public:
    // 무기 캡슐들
    virtual bool BuildWorldShapes(const USkeletalMeshComponent* MeshComp, TArray<FROPHitCheckWorldShape>& OutShapes) const override;

    // 무기가 붙은 본
    virtual FName GetShapeBoneName(const USkeletalMeshComponent* MeshComp) const override;

    // 몸과 무기 사이도 판정할지
    virtual bool ShouldFillInnerArea() const override { return bFillInnerArea; }

    // 이전 틱 위치부터 스윕할지 (false = 매 틱 겹침 판정)
    virtual bool UseSweepTest() const override { return bUseSweepTest; }

    // 다단 히트 간격 (0 = 다단 히트 없음) / 최대 횟수 (0 = 제한 없음)
    virtual float GetTickInterval() const override { return TickInterval; }
    virtual int32 GetTickIntervalMaxCount() const override { return TickIntervalMaxCount; }

    // 벽 튕김 검사 여부
    virtual bool IsRepulseEnabled() const override { return bEnableRepulse; }

    // 타임라인 표시 이름
    virtual FString GetNotifyName_Implementation() const override;

private:
    // 지금 들고 있는 무기 (없으면 nullptr)
    const AROPWeaponBase* FindWeapon(const USkeletalMeshComponent* MeshComp) const;

    // 캡슐 컴포넌트 -> 월드 캡슐 도형 (반지름이 0이거나 등록 안 된 캡슐은 false)
    static bool MakeCapsuleShape(const UCapsuleComponent* Capsule, FROPHitCheckWorldShape& OutShape);

public:
    // 어느 손의 무기인지 -> EX01 / 02는 아직 슬롯이 없어 기본값으로 처리
    UPROPERTY(EditAnywhere, Category = "WeaponHitCheck")
    EROPWeaponAttachPoint WeaponAttachPoint = EROPWeaponAttachPoint::Right;

    // 칼날 캡슐 사용 여부 플래그
    UPROPERTY(EditAnywhere, Category = "WeaponHitCheck")
    uint8 bUseBladeCapsule : 1 = true;

    // 손잡이 캡슐 사용 여부
    UPROPERTY(EditAnywhere, Category = "WeaponHitCheck")
    uint8 bUseHandleCapsule : 1 = true;

    // 몸과 무기 사이도 판정할지 -> 바짝 붙은 대상용
    UPROPERTY(EditAnywhere, Category = "WeaponHitCheck")
    uint8 bFillInnerArea : 1 = true;

    // true : 이전 Tick 위치 -> 지금 위치 Sweep | false : 매 Tick 겹침 판정
    UPROPERTY(EditAnywhere, Category = "Check")
    uint8 bUseSweepTest : 1 = false;

    // 다단 히트 간격(초) -> 0이면 구간당 대상 1회 판정
    UPROPERTY(EditAnywhere, Category = "Check", meta = (ClampMin = "0"))
    float TickInterval = 0.0f;

    // 다단히트 최대 횟수 -> 0이면 제한 없음
    UPROPERTY(EditAnywhere, Category = "Check", meta = (ClampMin = "0", EditCondition = "TickInterval > 0"))
    int32 TickIntervalMaxCount = 0;

    // 벽에 닿으면 튕길지
    UPROPERTY(EditAnywhere, Category = "Repulse")
    uint8 bEnableRepulse : 1 = true;
};
