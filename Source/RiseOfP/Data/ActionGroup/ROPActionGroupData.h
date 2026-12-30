// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Data/ActionGroup/ROPActionSetData.h>
#include "ROPActionGroupData.generated.h"

class UAnimInstance;

/**
 * 액션 그룹 데이터 (무기 종류, 캐릭터 상태에 따라 바뀌는 애니메이션 묶음) = 동작 데이터(UROPActionSetData) + 자세
 *
 *  - LocomotionAnimLayerClass : 이 그룹일 때 캐릭터 메시에 연결할 애님 레이어 (대기 / 이동 등). 없어도 된다.
 *  - Actions, ComboTables     : 부모 클래스 참고
 *
 * 무기 아이템은 Weapon 속성(FROPItemProperty_Weapon)에서 이 에셋을 가리킨다.
 * 몬스터처럼 아이템을 거치지 않는 캐릭터는 UROPActionGroupComponent의 기본 그룹으로 직접 지정한다.
 */
UCLASS(BlueprintType)
class RISEOFP_API  UROPActionGroupData : public UROPActionSetData
{
    GENERATED_BODY()

public:
    /* 이 그룹일 때 연결할 애님 레이어 클래스. 비워 두면 레이어를 바꾸지 않는다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionGroup")
    TSubclassOf<UAnimInstance> LocomotionAnimLayerClass;
};
