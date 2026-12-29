// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAbilityTask_WireFly.h"
#include <AbilitySystemComponent.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <Character/Components/ROPRootMotionSource_WireFly.h>
#include <Components/CapsuleComponent.h>
#include <GameFramework/Character.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPAbilityTask_WireFly::UROPAbilityTask_WireFly(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    bTickingTask = true;
}

UROPAbilityTask_WireFly* UROPAbilityTask_WireFly::CreateWireFlyTask(UGameplayAbility* OwningAbility, const FROPWireFlyPayload& FlyMove, const ACharacter* Target, float StopDistance)
{
    UROPAbilityTask_WireFly* Task = NewAbilityTask<UROPAbilityTask_WireFly>(OwningAbility);
    Task->Move = FlyMove;
    Task->FlyTarget = Target;
    Task->TargetStopDistance = StopDistance;
    return Task;
}

void UROPAbilityTask_WireFly::Activate()
{
    Super::Activate();

    const FGameplayAbilityActorInfo* ActorInfo = Ability ? Ability->GetCurrentActorInfo() : nullptr;
    Movement = ActorInfo ? Cast<UROPCharacterMovementComponent>(ActorInfo->MovementComponent.Get()) : nullptr;
    if (!Movement.IsValid() || Move.Distance <= 0.f || Move.Duration <= UE_KINDA_SMALL_NUMBER)
    {
        EndTask();
        return;
    }

    TSharedPtr<FROPRootMotionSource_WireFly> FlyForce = MakeShared<FROPRootMotionSource_WireFly>();
    FlyForce->InstanceName = TEXT("WireFly");
    FlyForce->AccumulateMode = ERootMotionAccumulateMode::Override;
    FlyForce->Priority = 500;
    FlyForce->Rotation = FRotator(0.f, Move.Yaw, 0.f);
    FlyForce->Distance = Move.Distance;
    FlyForce->EndHeight = Move.EndHeight;
    FlyForce->Height = Move.ArcHeight;
    FlyForce->Duration = Move.Duration;
    FlyForce->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
    FlyForce->FinishVelocityParams.SetVelocity = FVector::ZeroVector;

    /* 바로 다음에 계산하는 이동부터 온전히 적용한다.
       비워 두면 엔진이 서버에서는 지금 처리하려는 이동의 끝을 시작 시각으로 잡아, 이동 하나(약 40 cm) 늦게 출발한다 */
    FlyForce->StartTime = 0.f;

    const FVector EndOffset = FRotator(0.f, Move.Yaw, 0.f).Vector() * Move.Distance + FVector::UpVector * Move.EndHeight;
    Movement->BeginWireFly(FlyForce, GetAvatarActor()->GetActorLocation() + EndOffset);

    UE_LOG(LogROPAbility, Verbose, TEXT("Wire Fly start : %s %.1f cm, end height %.1f cm, arc %.1f cm, %.3f s"), *GetNameSafe(GetAvatarActor()), Move.Distance, Move.EndHeight, Move.ArcHeight, Move.Duration);
}

void UROPAbilityTask_WireFly::TickTask(float DeltaTime)
{
    Super::TickTask(DeltaTime);

    /* 정해진 만큼 이동하면 엔진이 스스로 뺀다. 서버의 원격 캐릭터는 클라이언트가 멈춘 이동에서 이동 컴포넌트가 뺀다 */
    const TCHAR* StopReason = nullptr;
    if (!Movement.IsValid() || !Movement->IsWireFlying())
    {
        StopReason = TEXT("end");
    }
    else if (IsLocallyControlled())
    {
        StopReason = Movement->IsWireFlyBlocked() ? TEXT("blocked") : (HasReachedTarget(DeltaTime) ? TEXT("target") : nullptr);
    }

    if (!StopReason)
    {
        return;
    }

    UE_LOG(LogROPAbility, Verbose, TEXT("Wire Fly stop : %s (%s)"), *GetNameSafe(GetAvatarActor()), StopReason);

    if (ShouldBroadcastAbilityTaskDelegates())
    {
        OnFinished.Broadcast();
    }
    EndTask();
}

bool UROPAbilityTask_WireFly::HasReachedTarget(float DeltaTime) const
{
    const ACharacter* Avatar = Cast<ACharacter>(GetAvatarActor());
    const ACharacter* Target = FlyTarget.Get();
    if (!Avatar || !Target)
    {
        return false;
    }

    /* 프레임이 잠깐 길어졌을 때 한참 앞에서 멈추지 않게 한다. 도착점은 어차피 넘지 않는다 */
    const float StepTime = FMath::Min(DeltaTime, 1.f / 30.f);

    const FVector ToTarget = Target->GetActorLocation() - Avatar->GetActorLocation();
    const float TouchHeight = Avatar->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    return FMath::Abs(ToTarget.Z) < TouchHeight && ToTarget.Size2D() <= TargetStopDistance + (bStopBeforeTouch ? 1.f : 0.5f) * Move.Distance / Move.Duration * StepTime;
}

void UROPAbilityTask_WireFly::OnDestroy(bool bInOwnerFinished)
{
    /* 서버의 원격 캐릭터는 여기서 멈추지 않는다. 어빌리티가 먼저 끊겨도 클라이언트가 멈춘 이동까지는 같이 날아가야 자리가 맞는다 */
    if (Movement.IsValid() && IsLocallyControlled())
    {
        Movement->EndWireFly();
    }

    Super::OnDestroy(bInOwnerFinished);
}
