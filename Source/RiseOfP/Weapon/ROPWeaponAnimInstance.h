// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimInstance.h>
#include <GameplayTagContainer.h>
#include "ROPWeaponAnimInstance.generated.h"

/*
 * 무기 메시용 AnimInstance (원작 LWeaponAnimInstance 대응). 움직이는 부품이 있는 무기의 ABP가 부모로 쓴다.
 *
 * 이 클래스는 "지금의 무기 애니 상태 이름" 하나만 정해 준다. 이름의 뜻은 무기마다 다르고,
 * 각 무기 ABP의 상태 머신이 그 이름으로 전이한다 (변형 대검 : Expend = 펼친 형태).
 *
 * 상태 이름을 정하는 순서
 *  1. 몽타주 구간 요청 (Change Weapon Anim State 노티파이) : 가장 나중에 들어온 요청의 이름.
 *     각 머신이 자기 몽타주에 맞춰 넣으므로 지연이 있어도 손동작과 무기가 맞는다.
 *  2. 주인(무기를 든 캐릭터)의 태그 : OwnerTagStates에서 주인이 가진 태그의 이름.
 *     태그는 GE가 부여하고 GAS가 복제한다 (몽타주가 끝난 뒤의 지속 상태, 나중에 접속한 화면).
 *  3. DefaultStateName
 */
UCLASS()
class RISEOFP_API UROPWeaponAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

public:
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;

public:
    /* 구간 동안 상태 이름을 덮어쓴다. 같은 (몽타주 인스턴스 ID, 요청자)로 PopStateOverride를 불러 푼다 */
    void PushStateOverride(int32 MontageInstanceId, const UObject* Source, FName StateName);
    void PopStateOverride(int32 MontageInstanceId, const UObject* Source);

public:
    FName GetWeaponAnimState() const { return WeaponAnimState; }

private:
    /* 주인의 태그로 정한 상태 이름 */
    FName ResolveOwnerTagState() const;

private:
    struct FStateOverride
    {
        int32 MontageInstanceId = INDEX_NONE;
        TWeakObjectPtr<const UObject> Source;
        FName StateName;
    };

    /* 구간 요청 목록 (들어온 순서, 맨 뒤가 적용된다) */
    TArray<FStateOverride> StateOverrides;

protected:
    /* 지금의 무기 애니 상태 이름 (상태 머신의 전이 조건이 읽는다) */
    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    FName WeaponAnimState;

protected:
    /* 주인이 이 태그를 갖고 있으면 쓰는 상태 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon")
    TMap<FGameplayTag, FName> OwnerTagStates;

    /* 구간 요청도 없고 맞는 태그도 없을 때의 상태 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon")
    FName DefaultStateName;
};
