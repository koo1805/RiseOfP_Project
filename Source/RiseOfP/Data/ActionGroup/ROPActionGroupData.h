// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include <GameplayTagContainer.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include <Animation/Defines/ROPSwingSoundTypes.h>
#include "ROPActionGroupData.generated.h"

class UAnimInstance;
class UAnimMontage;
class USoundBase;

/**
 * 액션 그룹 데이터 (무기 종류, 캐릭터 상태에 따라 바뀌는 애니메이션 묶음)
 *
 *  - LocomotionAnimLayerClass : 이 그룹일 때 캐릭터 메시에 연결할 애님 레이어 (대기 / 이동 등). 없어도 된다.
 *  - ActionMontages            : 동작 이름 → 몽타주. 공격, 가드, 무기 전환처럼 그룹마다 다른 동작을 넣는다.
 *  - ComboData                 : 콤보 연결. ActionMontages의 동작 이름끼리 잇는다.
 *
 * 무기 아이템은 Weapon 속성(FROPItemProperty_Weapon)에서 이 에셋을 가리킨다.
 * 몬스터처럼 아이템을 거치지 않는 캐릭터는 UROPActionGroupComponent의 기본 그룹으로 직접 지정한다.
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPActionGroupData : public UDataAsset
{
    GENERATED_BODY()

public:
    /* 동작 이름에 해당하는 몽타주 반환. 없으면 nullptr */
    UFUNCTION(BlueprintPure, Category = "ActionGroup")
    UAnimMontage* FindActionMontage(const FName& ActionName) const;

    /* 동작 종류·굵기에 맞는 휘두름 소리 반환 (Swing SFX 노티파이가 사용). 없으면 nullptr */
    USoundBase* FindSwingSound(EROPSkillMotionType MotionType, EROPSwingSoundWeight Weight) const;

#if WITH_EDITOR
    /* 콤보가 가리키는 동작 이름이 ActionMontages에 있는지 검사 */
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

public:
    /* 이 그룹일 때 연결할 애님 레이어 클래스. 비워 두면 레이어를 바꾸지 않는다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionGroup")
    TSubclassOf<UAnimInstance> LocomotionAnimLayerClass;

    /* 동작 이름별 몽타주 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionGroup")
    TMap<FName, TObjectPtr<UAnimMontage>> ActionMontages;

    /* 콤보 연결 (동작 이름은 ActionMontages의 키) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionGroup")
    FROPComboData ComboData;

    /* 동작 종류별 휘두름 소리 (원작 SwingSFXTable 의 이 무기 행들). 몽타주의 Swing SFX 노티파이가 지금 그룹의 이 표에서 고른다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionGroup|Sound")
    TMap<EROPSkillMotionType, FROPSwingSoundSet> SwingSounds;
};
