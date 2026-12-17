// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAbilityTask_Tick.h"

UROPAbilityTask_Tick::UROPAbilityTask_Tick(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    bTickingTask = true;
}

UROPAbilityTask_Tick* UROPAbilityTask_Tick::CreateTickTask(UGameplayAbility* OwningAbility, float Interval)
{
    UROPAbilityTask_Tick* Task = NewAbilityTask<UROPAbilityTask_Tick>(OwningAbility);
    Task->Interval = Interval;

    return Task;
}

void UROPAbilityTask_Tick::TickTask(float DeltaTime)
{
    Super::TickTask(DeltaTime);

    if (Interval > 0.f)
    {
        ElapsedTime += DeltaTime;
        if (ElapsedTime < Interval)
        {
            return;
        }

        ElapsedTime = 0.f;
    }

    /* 콜백 안에서 이 태스크가 끝날 수 있으므로 호출 뒤에는 아무것도 하지 않는다 */
    if (ShouldBroadcastAbilityTaskDelegates())
    {
        OnTick.Broadcast();
    }
}
