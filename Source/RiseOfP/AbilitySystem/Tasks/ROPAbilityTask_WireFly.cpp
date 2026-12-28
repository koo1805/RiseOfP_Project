// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAbilityTask_WireFly.h"
#include <AbilitySystemComponent.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <GameFramework/RootMotionSource.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPAbilityTask_WireFly::UROPAbilityTask_WireFly(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    bTickingTask = true;
}

UROPAbilityTask_WireFly* UROPAbilityTask_WireFly::CreateWireFlyTask(UGameplayAbility* OwningAbility, float Yaw, float Distance, float Speed, float Gravity)
{
    UROPAbilityTask_WireFly* Task = NewAbilityTask<UROPAbilityTask_WireFly>(OwningAbility);
    Task->FlyYaw = Yaw;
    Task->FlyDistance = Distance;
    Task->LaunchSpeed = Speed;
    Task->FlyGravity = Gravity;
    return Task;
}

void UROPAbilityTask_WireFly::Activate()
{
    Super::Activate();

    const FGameplayAbilityActorInfo* ActorInfo = Ability ? Ability->GetCurrentActorInfo() : nullptr;
    Movement = ActorInfo ? Cast<UROPCharacterMovementComponent>(ActorInfo->MovementComponent.Get()) : nullptr;
    if (!Movement.IsValid() || FlyDistance <= 0.f || LaunchSpeed <= 0.f || FlyGravity <= 0.f)
    {
        EndTask();
        return;
    }

    /* 처음 속도와 중력으로 그 거리에 떨어지는 두 각도 중 낮은 쪽 : 거리 = 속도^2 * sin(2 * 각도) / 중력 */
    const float SinDoubleAngle = FMath::Min(1.f, FlyDistance * FlyGravity / FMath::Square(LaunchSpeed));
    const float Angle = 0.5f * FMath::Asin(SinDoubleAngle);

    TSharedPtr<FRootMotionSource_JumpForce> JumpForce = MakeShared<FRootMotionSource_JumpForce>();
    JumpForce->InstanceName = TEXT("WireFly");
    JumpForce->AccumulateMode = ERootMotionAccumulateMode::Override;
    JumpForce->Priority = 500;
    JumpForce->Rotation = FRotator(0.f, FlyYaw, 0.f);
    JumpForce->Distance = FlyDistance;
    JumpForce->Height = FMath::Square(LaunchSpeed * FMath::Sin(Angle)) / (2.f * FlyGravity);
    JumpForce->Duration = FlyDistance / (LaunchSpeed * FMath::Cos(Angle));
    JumpForce->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
    JumpForce->FinishVelocityParams.SetVelocity = FVector::ZeroVector;

    /* 바로 다음에 계산하는 이동부터 온전히 적용한다.
       비워 두면 엔진이 서버에서는 지금 처리하려는 이동의 끝을 시작 시각으로 잡아, 이동 하나(약 40 cm) 늦게 출발한다 */
    JumpForce->StartTime = 0.f;
    RootMotionSourceID = Movement->ApplyRootMotionSource(JumpForce);

    /* 다음 이동부터 포물선과 이 표시가 같이 실린다. 서버는 표시가 처음 실린 이동에서 날기 시작한다 */
    if (IsLocallyControlled())
    {
        Movement->SetWireFlyInput(true);
    }

    UE_LOG(LogROPAbility, Verbose, TEXT("Wire Fly start : %s %.1f cm, height %.1f cm, %.3f s"), *GetNameSafe(GetAvatarActor()), FlyDistance, JumpForce->Height, JumpForce->Duration);
}

void UROPAbilityTask_WireFly::TickTask(float DeltaTime)
{
    Super::TickTask(DeltaTime);

    /* 정해진 만큼 이동하면 엔진이 스스로 뺀다 */
    if (Movement.IsValid() && Movement->GetRootMotionSourceByID(RootMotionSourceID).IsValid())
    {
        return;
    }

    if (ShouldBroadcastAbilityTaskDelegates())
    {
        OnFinished.Broadcast();
    }
    EndTask();
}

void UROPAbilityTask_WireFly::OnDestroy(bool bInOwnerFinished)
{
    if (Movement.IsValid())
    {
        Movement->RemoveRootMotionSourceByID(RootMotionSourceID);
        if (IsLocallyControlled())
        {
            Movement->SetWireFlyInput(false);
        }
    }

    Super::OnDestroy(bInOwnerFinished);
}
