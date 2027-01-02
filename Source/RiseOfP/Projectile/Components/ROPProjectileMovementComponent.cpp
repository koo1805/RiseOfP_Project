// Fill out your copyright notice in the Description page of Project Settings.


#include "Projectile/Components/ROPProjectileMovementComponent.h"
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPLogDefines.h>

#include <GameFramework/Actor.h>
#include <GameFramework/Character.h>
#include <Components/SkeletalMeshComponent.h>
#include <HAL/IConsoleManager.h>

UROPProjectileMovementComponent::UROPProjectileMovementComponent()
{
    // StartMove 전에는 멈춰 있음 (움직이지 않는 투사체도 이 컴포넌트를 가짐)
    bAutoActivate = false;
    PrimaryComponentTick.bStartWithTickEnabled = false;

    Velocity = FVector::ZeroVector;
    ProjectileGravityScale = 0.0f;
    bRotationFollowsVelocity = true;
}

void UROPProjectileMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    // 포물선은 출발 속도만 정하고 그 뒤는 엔진의 중력 계산에 맡김
    if (IsActive() && UpdatedComponent && MoveInfo.IsMoving() && MoveInfo.GravityScale <= 0.0f)
    {
        ElapsedTime += DeltaTime;

        // 속도가 0에서 시작해도 방향을 잃지 않게 앞 방향 사용
        FVector Direction = Velocity.GetSafeNormal();
        if (Direction.IsNearlyZero())
        {
            Direction = UpdatedComponent->GetForwardVector();
        }

        UpdateChase(Direction, DeltaTime);
        Velocity = Direction * CalculateSpeed();
    }

    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

void UROPProjectileMovementComponent::StartMove(const FROPProjectileMoveInfo& InMoveInfo, AActor* InTarget)
{
    if (nullptr == UpdatedComponent || false == InMoveInfo.IsMoving())
    {
        return;
    }

    MoveInfo = InMoveInfo;
    MoveTarget = InTarget;
    ProjectileGravityScale = MoveInfo.GravityScale;
    ElapsedTime = 0.0f;
    bChaseEnded = false;

    FVector Direction = UpdatedComponent->GetForwardVector();
    if (MoveInfo.bHorizontalOnly)
    {
        Direction = Direction.GetSafeNormal2D();
    }

    // 대상 쪽으로 출발 (앞 방향에서 AimYawLimit까지만)
    const FVector ToTarget = GetVectorToTarget();
    bool bBallisticAim = false;

    if (MoveInfo.bAimAtTarget && false == ToTarget.IsNearlyZero())
    {
        const FRotator ForwardRotation = Direction.Rotation();
        const FRotator TargetRotation = ToTarget.Rotation();
        const float DeltaYaw = FMath::FindDeltaAngleDegrees(ForwardRotation.Yaw, TargetRotation.Yaw);
        const float ClampedYaw = FMath::Clamp(DeltaYaw, -MoveInfo.AimYawLimit, MoveInfo.AimYawLimit);

        // 포물선이면 떨어지는 만큼 계산해서 대상에 맞춤
        double Pitch = TargetRotation.Pitch;
        bBallisticAim = CalculateBallisticPitch(ToTarget, Pitch);

        Direction = FRotator(Pitch, ForwardRotation.Yaw + ClampedYaw, 0.0).Vector();
    }

    // 위로 더 올림 (포물선으로 대상을 맞추는 중이면 이미 계산에 들어 있음)
    if (false == bBallisticAim && false == FMath::IsNearlyZero(MoveInfo.LaunchPitch))
    {
        FRotator LaunchRotation = Direction.Rotation();
        LaunchRotation.Pitch = FMath::Clamp(LaunchRotation.Pitch + MoveInfo.LaunchPitch, -89.0, 89.0);
        Direction = LaunchRotation.Vector();
    }

    Velocity = Direction * CalculateSpeed();
    UpdateComponentVelocity();
    Activate(true);
}

bool UROPProjectileMovementComponent::CalculateBallisticPitch(const FVector& ToTarget, double& OutPitch) const
{
    const double Gravity = -GetGravityZ();
    const double Distance = ToTarget.Size2D();
    if (Gravity <= 0.0 || Distance < 1.0)
    {
        return false;
    }

    // 두 각도 중 낮은 쪽 (곧게 날아가는 쪽)
    const double SpeedSq = FMath::Square(static_cast<double>(CalculateSpeed()));
    const double Root = SpeedSq * SpeedSq - Gravity * (Gravity * Distance * Distance + 2.0 * ToTarget.Z * SpeedSq);
    if (Root < 0.0)
    {
        return false;
    }

    OutPitch = FMath::RadiansToDegrees(FMath::Atan2(SpeedSq - FMath::Sqrt(Root), Gravity * Distance));
    return true;
}

void UROPProjectileMovementComponent::StopMove()
{
    StopMovementImmediately();
    Deactivate();
}

void UROPProjectileMovementComponent::StartClientMove(USceneComponent* InterpComponent, float InGravityScale)
{
    ProjectileGravityScale = InGravityScale;

    // 서버 위치를 받을 때 이펙트가 튀지 않고 따라가게
    if (InterpComponent)
    {
        SetInterpolatedComponent(InterpComponent);
        bInterpMovement = true;
        bInterpRotation = true;
    }

    Activate(true);
}

float UROPProjectileMovementComponent::CalculateSpeed() const
{
    // 추적이 끝나면 정해진 속도로 직진
    if (bChaseEnded && MoveInfo.ChaseEndSpeed > 0.0f)
    {
        return MoveInfo.ChaseEndSpeed;
    }

    if (ElapsedTime < MoveInfo.MidSpeedTime)
    {
        return FMath::Lerp(MoveInfo.InitSpeed, MoveInfo.MidSpeed, ElapsedTime / MoveInfo.MidSpeedTime);
    }

    const float FinElapsedTime = ElapsedTime - MoveInfo.MidSpeedTime;
    if (FinElapsedTime < MoveInfo.FinSpeedTime)
    {
        return FMath::Lerp(MoveInfo.MidSpeed, MoveInfo.FinSpeed, FinElapsedTime / MoveInfo.FinSpeedTime);
    }

    return MoveInfo.FinSpeed;
}

void UROPProjectileMovementComponent::UpdateChase(FVector& Direction, float DeltaTime)
{
    if (false == MoveInfo.bChase || bChaseEnded || ElapsedTime < MoveInfo.ChaseStartTime)
    {
        return;
    }

    const AActor* Target = MoveTarget.Get();
    if (nullptr == Target || UROPGameplayFunctionLibrary::IsDownedOrDead(Target))
    {
        EndChase(TEXT("NoTarget"));
        return;
    }

    if (ElapsedTime >= MoveInfo.ChaseStartTime + MoveInfo.ChaseDuration)
    {
        EndChase(TEXT("Time"));
        return;
    }

    const FVector ToTarget = GetVectorToTarget();
    if (ToTarget.Size() <= MoveInfo.ChaseEndDistance)
    {
        EndChase(TEXT("Distance"));
        return;
    }

    // 이미 지나쳤거나 너무 옆에 있음
    const FVector TargetDirection = ToTarget.GetSafeNormal();
    const float AngleToTarget = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Direction, TargetDirection), -1.0, 1.0)));
    if (AngleToTarget > MoveInfo.ChaseAngleLimit)
    {
        EndChase(TEXT("Angle"));
        return;
    }

    Direction = FMath::VInterpNormalRotationTo(Direction, TargetDirection, DeltaTime, MoveInfo.ChaseTurnRate);
}

void UROPProjectileMovementComponent::EndChase(const TCHAR* Reason)
{
    bChaseEnded = true;

    // 디버그 로그 (ROP.Debug.HitTrace 1 이상)
    static const IConsoleVariable* HitTraceDebugCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.HitTrace"));
    if (HitTraceDebugCVar && HitTraceDebugCVar->GetInt() >= 1)
    {
        UE_LOG(LogROPAbility, Log, TEXT("Projectile Chase End : %s (Reason : %s, Time : %.2f, Distance : %.0f)"),
            *GetNameSafe(MoveTarget.Get()), Reason, ElapsedTime, GetVectorToTarget().Size());
    }
}

FVector UROPProjectileMovementComponent::GetVectorToTarget() const
{
    const AActor* Target = MoveTarget.Get();
    if (nullptr == Target || nullptr == UpdatedComponent)
    {
        return FVector::ZeroVector;
    }

    FVector TargetLocation = Target->GetActorLocation();
    if (false == MoveInfo.TargetSocketName.IsNone())
    {
        const ACharacter* TargetCharacter = Cast<ACharacter>(Target);
        const USkeletalMeshComponent* TargetMesh = TargetCharacter ? TargetCharacter->GetMesh() : nullptr;
        if (TargetMesh && TargetMesh->DoesSocketExist(MoveInfo.TargetSocketName))
        {
            TargetLocation = TargetMesh->GetSocketLocation(MoveInfo.TargetSocketName);
        }
    }

    FVector ToTarget = TargetLocation - UpdatedComponent->GetComponentLocation();
    if (MoveInfo.bHorizontalOnly)
    {
        ToTarget.Z = 0.0f;
    }

    return ToTarget;
}
