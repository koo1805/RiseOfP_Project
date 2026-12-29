// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPGA_InteractBase.h"
#include "ROPGA_UseLegionArmMachine.generated.h"

/**
 * 리전 암 공작 기계 사용 Ability
 *
 * 공작 기계(AROPLegionArmMachine)가 돌려주는 Event.Interact.LegionArmMachine으로 발동한다.
 *  - 조작 중인 머신 : HUD에 메뉴를 띄워 달라고 요청한다 (AROPHUD::OpenListMenu, 내용은 기계의 이름·설명·항목)
 *  - 메뉴를 닫으면 Ability가 끝난다. 끝났다는 것은 Ability 종료로 서버에 전달된다 (원작에 사용 동작이 없어 몽타주가 없다)
 *  - 서버에서 이 Ability가 실행 중이면 그 플레이어가 기계를 사용하는 중이다
 */
UCLASS()
class RISEOFP_API UROPGA_UseLegionArmMachine : public UROPGA_InteractBase
{
    GENERATED_BODY()

public:
    UROPGA_UseLegionArmMachine();

public:
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
    virtual void OnInteract(AActor* Target, const FGameplayEventData& EventData) override;

#pragma region [Menu]
private:
    /* HUD에 메뉴를 띄운다. 띄우지 못하면 false */
    bool OpenMenu();

    /* 이 Ability가 띄운 메뉴를 닫는다. 띄운 적이 없으면 아무것도 하지 않는다 */
    void CloseMenu();

    void HandleMenuCloseRequested();
    void HandleMenuEntrySelected(const FGameplayTag& ActionTag);

    /* 사용을 끝낸다 (조작 중인 머신) */
    void FinishUse();
#pragma endregion

private:
    /* 이 Ability가 HUD에 메뉴를 띄워 둔 상태인지 */
    bool bMenuOpen = false;
};
