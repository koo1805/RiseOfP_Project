// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include <GameplayTagContainer.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include <Data/ActionGroup/ROPActionProperty.h>
#include <concepts>
#include "ROPActionGroupData.generated.h"

class UAnimInstance;
class UAnimMontage;

/**
 * 동작 하나의 정의 (액션 그룹의 Actions 값)
 * 동작마다 붙는 값은 여기에 모은다. 동작 이름을 여러 표에 따로 쓰지 않게 하기 위함이다.
 * 몽타주 말고 동작마다 다른 값(페이블 비용 등)은 Properties에 속성 구조체로 넣는다 (아이템 속성과 같은 방식).
 */
USTRUCT(BlueprintType)
struct FROPActionDefinition
{
    GENERATED_BODY()

public:
    /* 속성 찾기. 없으면 nullptr */
    template<std::derived_from<FROPActionProperty> T>
    const T* GetProperty() const
    {
        for (const TInstancedStruct<FROPActionProperty>& Property : Properties)
        {
            if (const T* Found = Property.GetPtr<T>())
            {
                return Found;
            }
        }
        return nullptr;
    }

public:
    /* 이 동작에서 재생할 몽타주 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Action")
    TObjectPtr<UAnimMontage> Montage = nullptr;

    /* 동작 속성 (같은 타입은 하나만). 예 : 페이블아츠 동작의 Fable Cost */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Action", meta = (ExcludeBaseStruct))
    TArray<TInstancedStruct<FROPActionProperty>> Properties;
};

/**
 * 액션 그룹 데이터 (무기 종류, 캐릭터 상태에 따라 바뀌는 애니메이션 묶음)
 *
 *  - LocomotionAnimLayerClass : 이 그룹일 때 캐릭터 메시에 연결할 애님 레이어 (대기 / 이동 등). 없어도 된다.
 *  - Actions                  : 동작 이름 → 동작 정의(몽타주, 페이블 비용). 공격, 가드, 무기 전환처럼 그룹마다 다른 동작을 넣는다.
 *  - ComboTables              : 콤보 표 종류(Combo.*) → 콤보 연결. Actions의 동작 이름끼리 잇는다.
 *                               콤보 어빌리티는 자기 ComboTableTag의 표만 읽는다 (Combo.Attack = 일반 공격, Combo.FableArt = 페이블아츠).
 *
 * 무기 아이템은 Weapon 속성(FROPItemProperty_Weapon)에서 이 에셋을 가리킨다.
 * 몬스터처럼 아이템을 거치지 않는 캐릭터는 UROPActionGroupComponent의 기본 그룹으로 직접 지정한다.
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPActionGroupData : public UDataAsset
{
    GENERATED_BODY()

public:
    /* 동작 정의. 없으면 nullptr */
    const FROPActionDefinition* FindAction(const FName& ActionName) const;

    /* 동작 이름에 해당하는 몽타주 반환. 없으면 nullptr */
    UFUNCTION(BlueprintPure, Category = "ActionGroup")
    UAnimMontage* FindActionMontage(const FName& ActionName) const;

    /* 페이블아츠 동작의 칸 비용. 동작이 없거나 비용 속성이 없으면 nullptr (= 비용 없음) */
    const FROPActionProperty_FableCost* FindFableCost(const FName& ActionName) const;

    /* 콤보 표 (TableTag = Combo.*). 없으면 nullptr */
    const FROPComboData* FindComboTable(const FGameplayTag& TableTag) const;

#if WITH_EDITOR
    /* 콤보 표(ComboTables)가 가리키는 동작 이름이 Actions에 있는지, 페이블 비용이 맞는지 검사 */
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;

private:
    /* 콤보 데이터 하나 검사 (Label = 오류 문구 앞에 붙일 이름) */
    EDataValidationResult ValidateComboData(const FROPComboData& Data, const TCHAR* Label, FDataValidationContext& Context) const;
#endif

public:
    /* 이 그룹일 때 연결할 애님 레이어 클래스. 비워 두면 레이어를 바꾸지 않는다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionGroup")
    TSubclassOf<UAnimInstance> LocomotionAnimLayerClass;

    /* 동작 이름별 정의 (몽타주, 속성) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionGroup")
    TMap<FName, FROPActionDefinition> Actions;

    /* 콤보 표 종류 → 콤보 연결 (동작 이름은 Actions의 키)
       Combo.Attack   : 일반 공격 (플레이어 약·강·차지, 몬스터 스킬 연결)
       Combo.FableArt : 페이블아츠 (비용은 Actions 동작 속성의 Fable Cost)
                        시작 : 입력 Input.Ability.FableArt + RequiredTag State.Guard.InputPress = 손잡이, RequiredTag 없음 = 날 (위에서부터 검사하므로 손잡이를 먼저 둔다)
                        연속 : 입력 Input.Ability.FableArt + 적용 구간 InputWindow.Apply.FableArt → 다음 타 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ActionGroup", meta = (Categories = "Combo", ForceInlineRow))
    TMap<FGameplayTag, FROPComboData> ComboTables;
};
