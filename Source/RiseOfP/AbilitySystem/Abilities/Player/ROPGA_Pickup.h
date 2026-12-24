// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPGA_InteractBase.h"
#include "ROPGA_Pickup.generated.h"

/**
 * 줍기 Ability
 *
 * 픽업(AROPItemPickup)이 돌려주는 Event.Interact.Pickup으로 발동한다.
 *  1. 줍는 몽타주 재생 (액션 그룹 동작 PickupActionName)
 *  2. 서버 : 취소가 아닌 종료 시점에 대상을 다시 검사하고 아이템을 준다. 끊기면 픽업이 남는다
 */
UCLASS()
class RISEOFP_API UROPGA_Pickup : public UROPGA_InteractBase
{
    GENERATED_BODY()

public:
    UROPGA_Pickup();

    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
    virtual void OnInteract(AActor* Target, const FGameplayEventData& EventData) override;

private:
    UFUNCTION()
    void OnPickupMontageFinished();

    UFUNCTION()
    void OnPickupMontageInterrupted();

    /* 서버 : 대상을 다시 검사하고 아이템을 준다 */
    void GivePickupItems() const;

private:
    /* 줍는 몽타주의 동작 이름. 없으면 몽타주 없이 바로 줍는다 */
    UPROPERTY(EditDefaultsOnly, Category = "Pickup")
    FName PickupActionName = TEXT("Pickup_Item");
};