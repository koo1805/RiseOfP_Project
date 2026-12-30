// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_Peace.generated.h"

class UAbilityTask_PlayMontageAndWait;
class UAnimMontage;
class UROPEquipmentActorComponent;

/**
 * 비무장 구역(호텔 안)에서 무기를 넣고, 나오면 꺼내는 Ability (원작 Put_Weapon / Draw_Weapon)
 *
 * State.Peace가 붙으면 스스로 발동해 무기를 넣고, 태그가 떨어지면 무기를 꺼낸 뒤 끝난다 (구역에 있는 동안 계속 실행 중).
 * 서버가 발동하고 조작 중인 클라이언트도 실행한다 (ServerInitiated. 본인 화면의 몽타주용).
 * 무기를 넣은 상태(UROPEquipmentActorComponent::SetWeaponSheathed)와 Ability 종료는 서버만 정한다.
 *
 * UpdateStance가 "구역 안인지"와 "무기를 넣었는지"를 비교해 다르면 맞춘다. 태그가 바뀔 때와 몽타주가 끝날 때마다 다시 본다.
 *  - 다른 동작 중(공격, 회피, 피격 등) : 끝날 때까지 기다린다
 *  - 넣거나 꺼내는 도중에 구역을 드나듦 : 몽타주가 끝난 뒤 반대 동작을 한다
 *  - 무기가 바뀌는 시점 전에 끊김 : 다시 한다
 *  - 구역 안에서 막 스폰된 캐릭터 : 몽타주 없이 바로 넣는다
 */
UCLASS()
class RISEOFP_API UROPGA_Peace : public UROPGameplayAbility
{
    GENERATED_BODY()

public:
    UROPGA_Peace();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

#pragma region [Member Functions]
private:
    /* 구역 안인지와 무기를 넣었는지가 다르면 맞춘다. 구역 밖이고 무기도 꺼냈으면 서버가 끝낸다 */
    void UpdateStance();

    /* 넣기 / 꺼내기 몽타주를 재생한다. 들고 있는 무기의 액션 그룹에서 찾고, 없으면 false */
    bool PlayStanceMontage(bool bSheathe);

    /* 재생 중인 몽타주를 더 이상 보지 않는다 (몽타주를 멈추지는 않는다) */
    void ClearStanceMontage();

    /* 무기를 넣고 꺼내기 전에 끝나기를 기다릴 동작 중인지 */
    bool IsBusy() const;

    /* 서버 : 무기를 넣은 상태를 바꾼다 */
    void SetWeaponSheathed(bool bSheathed);

    UROPEquipmentActorComponent* GetEquipmentActorComponent() const;

    void BindTagEvents();
    void UnbindTagEvents();
    void OnWatchedTagChanged(const FGameplayTag Tag, int32 NewCount);

    /* 서버 : 몽타주에서 무기가 손에 들어오거나 사라지는 시점 (Event.Ability.Peace.SwitchWeapon 노티파이) */
    UFUNCTION()
    void OnSwitchWeaponEvent(FGameplayEventData Payload);

    UFUNCTION()
    void OnStanceMontageFinished();

    UFUNCTION()
    void OnStanceMontageInterrupted();
#pragma endregion

#pragma region [Member Variables]
private:
    /* 재생 중인 넣기 / 꺼내기 몽타주 */
    UPROPERTY()
    TObjectPtr<UAbilityTask_PlayMontageAndWait> StanceMontageTask;

    /* 재생 중인 몽타주가 넣기인지 */
    bool bStanceSheathe = false;

    TMap<FGameplayTag, FDelegateHandle> TagEventHandles;

private:
    /* 무기 액션 그룹에서 찾을 동작 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Peace")
    FName SheatheActionName = TEXT("PutWeapon");

    UPROPERTY(EditDefaultsOnly, Category = "Peace")
    FName DrawActionName = TEXT("EquipWeapon");

    /* 캐릭터가 생긴 지 이 시간 안이면 몽타주 없이 바로 넣는다 (구역 안에서 스폰) */
    UPROPERTY(EditDefaultsOnly, Category = "Peace", meta = (ClampMin = "0", Units = "s"))
    float InstantSheatheAge = 1.f;
#pragma endregion
};
