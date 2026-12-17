// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Abilities/Tasks/AbilityTask.h>
#include "ROPAbilityTask_Tick.generated.h"

DECLARE_MULTICAST_DELEGATE(FROPOnAbilityTaskTick);

/**
 * 살아 있는 동안 주기적으로 OnTick을 부르는 태스크.
 *
 * 어빌리티가 "어떤 구간 동안만 반복 검사"를 해야 할 때 그 구간의 시작에 만들고 끝에 EndTask로 끝낸다.
 * (예 : 몬스터 콤보의 연결 구간이 열려 있는 동안 연결 조건 검사)
 * 타이머와 달리 어빌리티가 끝나면 함께 끝나므로 따로 정리할 필요가 없다.
 *
 * Interval : 호출 간격(초). 0 이하면 매 프레임.
 * OnTick 안에서 이 태스크를 끝내도(EndTask) 된다.
 */
UCLASS()
class RISEOFP_API UROPAbilityTask_Tick : public UAbilityTask
{
    GENERATED_BODY()

public:
    UROPAbilityTask_Tick(const FObjectInitializer& ObjectInitializer);

    static UROPAbilityTask_Tick* CreateTickTask(UGameplayAbility* OwningAbility, float Interval = 0.f);

protected:
    virtual void TickTask(float DeltaTime) override;

public:
    FROPOnAbilityTaskTick OnTick;

private:
    /* 호출 간격(초). 0 이하면 매 프레임 */
    float Interval = 0.f;

    /* 마지막 호출 뒤 지난 시간 */
    float ElapsedTime = 0.f;
};
