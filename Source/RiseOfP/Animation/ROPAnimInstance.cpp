// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimInstance.h"
#include <Animation/Defines/ROPAnimStructs.h>
#include <GameFramework/Character.h>
#include <GameFramework/CharacterMovementComponent.h>
#include <Components/CapsuleComponent.h>
#include <Components/SkeletalMeshComponent.h>
#include <DrawDebugHelpers.h>
#include <Animation/AnimMontage.h>
#include <Animation/AnimNotifyState/ROPAnimNotifyState_HitCheckBase.h>
#include <Character/Components/ROPTargetLockComponent.h>
#include <Character/Monster/ROPMonsterBase.h>
#include <Character/Interface/ROPTargetLockInterface.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPLogDefines.h>

// 공격 높이 보정 (시험) : 1 = 켬, 0 = 끔 (켜고 끄며 비교용)
static TAutoConsoleVariable<int32> CVarROPAttackHeightEnable(
    TEXT("ROP.AttackHeight.Enable"), 1,
    TEXT("1 = bend upper body toward the attack target height during attack montages (ABPs with bEnableAttackHeightAdjust), 0 = off"));

// 공격 높이 보정 디버그 : 1 = 기준점·조준점 그리기 + 각도 로그
static TAutoConsoleVariable<int32> CVarROPAttackHeightDebug(
    TEXT("ROP.Debug.AttackHeight"), 0,
    TEXT("1 = draw pivot / aim point and log the attack height pitch"));

EROPLocomotionState UROPAnimInstance::ResolveLocomotionState(const FROPAnimInstanceProxy& AnimInstanceProxy, 
                                                            bool IsMoving)
{
    if (EnumHasAnyFlags(AnimInstanceProxy.MovementStateFlag, EROPMovementStateFlags::Guard))
    {
        return EROPLocomotionState::GuardMove;
    }

    if (!IsMoving)
    {
        return EROPLocomotionState::Idle;
    }

    if (EnumHasAnyFlags(AnimInstanceProxy.MovementStateFlag, EROPMovementStateFlags::Sprint))
    {
        return EROPLocomotionState::CombatMove;
    }

    if (EnumHasAnyFlags(AnimInstanceProxy.MovementStateFlag, EROPMovementStateFlags::Focus))
    {
        return EROPLocomotionState::FocusMove;
    }

    return EROPLocomotionState::CombatMove;
}

void UROPAnimInstance::NativeThreadSafeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeThreadSafeUpdateAnimation(DeltaSeconds);

    //Proxy로부터 값을 가져와서 애니메이션 스레드에서 계산 진행
    const FROPAnimInstanceProxy& ROPAnimInstanceProxy = GetProxyOnAnyThread<FROPAnimInstanceProxy>();
    if (ROPAnimInstanceProxy.IsValidOwner)
    {
        bHasAcceleration = ROPAnimInstanceProxy.Acceleration.SizeSquared2D() > 0.f;
        GroundSpeed = ROPAnimInstanceProxy.Velocity.Size2D();

        const FVector LocalVelocity = ROPAnimInstanceProxy.Rotation.UnrotateVector(ROPAnimInstanceProxy.Velocity);
        ForwardSpeed = LocalVelocity.X;
        RightSpeed = LocalVelocity.Y;

        const bool IsMoving = GroundSpeed > 5.f;
        LocomotionState = ResolveLocomotionState(ROPAnimInstanceProxy, IsMoving);
        bIsGuarding = LocomotionState == EROPLocomotionState::GuardMove;
        if (IsMoving)
        {
            MoveDirection = FMath::RadiansToDegrees(FMath::Atan2(RightSpeed, ForwardSpeed));
        }

        /* FullBody 몽타주 재생 조건 : 이동중이 아니거나 루트모션 재생중일 때.
           반응 중(낙하·착지)에도 전신 : 낙하 몽타주는 루트 모션이 없어서, 수평 속도가 남아 있으면 하체만 이동 애니로 돌았다 (2026-12-19) */
        const bool bIsReacting = EnumHasAnyFlags(ROPAnimInstanceProxy.MovementStateFlag, EROPMovementStateFlags::Reaction);

        /* 공중에서도 전신 : 낙하 공격은 낙하 Ability를 끊고 시작해서 반응 상태가 아니다.
           공중에서 재생되는 몽타주의 하체에 걷기 · 달리기를 섞으면 허공을 달리는 모양이 된다 (2026-12-20) */
        bUseFullBody = !IsMoving || ROPAnimInstanceProxy.bIsPlayingRootMotion || bIsReacting || ROPAnimInstanceProxy.bIsFalling;

        /* TODO : LookAt은 이후 플레이어, 몬스터 타겟포커스 기능 구성이후 적용 필요 */
        /*LookAtType = 0;
        LookAtHeadRotation = FRotator::ZeroRotator;
        LookAtUpperBodyRotation = FRotator::ZeroRotator;
        LookAtHeadLocation = FVector(0.f, 0.f, 100.f);*/

        /* TODO : 캐릭터 사망후 필요하면 RagdollFreeze 지정 */
        //bRagdollFreeze = false;

        /* TODO : 피격강직 구현이후 적용 필요 */
        /*HitAdditiveDirection = FVector2D::ZeroVector;
        AdditivePlayRate = 1.f;
        bAdditiveHitFlipFlop = false;
        bHasAdditiveHit = false;*/

        /* TODO : FootIKAlpha, 컷신 구현이..없을거같은데 굳이..? */
        //FootIKAlpha = 1.f;

        /* TODO : 리전암 애니메이션추가시 적용 필요 */
        //SlaveArmAdditiveAnim = nullptr;
        //SlaveArmAdditiveAlpha = 0.f;
    }
    else
    {
        bHasAcceleration = false;
        GroundSpeed = 0.f;
        ForwardSpeed = 0.f;
        RightSpeed = 0.f;
        MoveDirection = 0.f;
        LocomotionState = EROPLocomotionState::Idle;
        bIsGuarding = false;
        bUseFullBody = true;
        LookAtType = 0;
        LookAtHeadRotation = FRotator::ZeroRotator;
        LookAtUpperBodyRotation = FRotator::ZeroRotator;
        LookAtHeadLocation = FVector(0.f, 0.f, 100.f);
        bRagdollFreeze = false;
        HitAdditiveDirection = FVector2D::ZeroVector;
        AdditivePlayRate = 1.f;
        bAdditiveHitFlipFlop = false;
        bHasAdditiveHit = false;
        FootIKAlpha = 1.f;
        SlaveArmAdditiveAnim = nullptr;
        SlaveArmAdditiveAlpha = 0.f;

    }

    // 임시 디버깅
    /*static constexpr float MinSpeed = 1.f;
    if (GroundSpeed > MinSpeed)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("DeltaTime: %.4f | GroundSpeed: %.2f | HasAcceleration: %d | ForwardSpeed: %.4f | RightSpeed: %.4f"),
            DeltaSeconds, GroundSpeed, bHasAcceleration, ForwardSpeed, RightSpeed);


    }*/
}

bool UROPAnimInstance::TraceFoot(FName Bone, const FVector& MeshOrigin, float& OutHeight, FRotator& OutRotation, float& OutPlantWeight) const
{
    OutPlantWeight = 0.f;
    const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
    UWorld* World = GetWorld();
    if (!Mesh || !World || Mesh->GetBoneIndex(Bone) == INDEX_NONE)
    {
        return false;
    }
    const FVector Foot = Mesh->GetSocketLocation(Bone);
    const FVector Start(Foot.X, Foot.Y, MeshOrigin.Z + IKTraceUp);
    const FVector End(Foot.X, Foot.Y, MeshOrigin.Z - IKTraceDown);

    FCollisionQueryParams Params(SCENE_QUERY_STAT(ROPFootIK), true, TryGetPawnOwner());
    FHitResult Hit;
    const bool bHit = IKTraceRadius > 0.f
        ? World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, IKTraceChannel, FCollisionShape::MakeSphere(IKTraceRadius), Params)
        : World->LineTraceSingleByChannel(Hit, Start, End, IKTraceChannel, Params);
    if (bDrawFootIKDebug)
    {
        DrawDebugLine(World, Start, bHit ? Hit.ImpactPoint : End, bHit ? FColor::Green : FColor::Red, false, -1.f, 0, 0.5f);
    }
    if (!bHit)
    {
        return false;
    }
    /* 구 스윕이면 구 아래쪽 끝 = 구 중심 - 반경 (ImpactPoint는 옆면 접점일 수 있음) */
    const float GroundZ = IKTraceRadius > 0.f ? Hit.Location.Z - IKTraceRadius : Hit.ImpactPoint.Z;
    OutHeight = FMath::Clamp(GroundZ - MeshOrigin.Z, -IKMaxFootOffset, IKMaxFootOffset);
    /* 발(지난 프레임, IK 포함)이 바닥에서 얼마나 떠 있나: 발목 높이만큼은 디딘 상태 */
    const float Clearance = Foot.Z - GroundZ - IKAnkleHeight;
    OutPlantWeight = 1.f - FMath::Clamp(Clearance / FMath::Max(IKSwingFadeHeight, 1.f), 0.f, 1.f);
    const FVector N = Hit.ImpactNormal;
    OutRotation = FRotator::ZeroRotator;
    if (FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(N.Z, -1.f, 1.f))) <= IKMaxFootSlope)
    {
        /* 바닥 기울기 → 발 회전(월드): Roll = X축(좌우 기울기), Pitch = Y축(앞뒤 기울기) */
        OutRotation = FRotator(-FMath::RadiansToDegrees(FMath::Atan2(N.X, N.Z)), 0.f, FMath::RadiansToDegrees(FMath::Atan2(N.Y, N.Z)));
    }
    return true;
}

void UROPAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);

    /* 보이는 바닥이 몸이 선 바닥보다 높은 곳(LIKOnly 지면)에서 몸 전체를 올린다 */
    UpdateBodyRaise(DeltaSeconds);

    /* 몬스터 ABP에는 발 IK 노드가 없다 : 몸 전체 높이만 맞춘다 */
    if (Cast<AROPMonsterBase>(TryGetPawnOwner()))
    {
        return;
    }

    /* 발 IK 계산(게임 스레드, 월드 트레이스) */
    const ACharacter* Character = Cast<ACharacter>(TryGetPawnOwner());
    const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
    float TargetL = 0.f, TargetR = 0.f;
    FRotator TargetRotL = FRotator::ZeroRotator, TargetRotR = FRotator::ZeroRotator;
    if (Character && Mesh && !Character->GetCharacterMovement()->IsFalling())
    {
        /* 기준 높이 = 메시 원점(애니메이션의 발바닥 평면). 캡슐 바닥은 이동 컴포넌트가 바닥에서 ~2cm 띄워 두고
           메시는 그만큼 내려 놓았을 수 있어, 캡슐 기준이면 평지에서도 발이 묻혔다. */
        /* 몸 올림은 IK가 끝난 자세에 더해지므로(프록시), 발과 골반은 올라간 바닥을 기준으로 잰다 */
        const FVector MeshOrigin = Mesh->GetComponentLocation() + FVector(0.f, 0.f, BodyRaiseHeight * Mesh->GetComponentScale().Z);
        float WL = 0.f, WR = 0.f;
        if (!TraceFoot(IKFootBoneL, MeshOrigin, TargetL, TargetRotL, WL)) { TargetL = 0.f; }
        if (!TraceFoot(IKFootBoneR, MeshOrigin, TargetR, TargetRotR, WR)) { TargetR = 0.f; }
        /* 들린 발은 애니메이션 그대로(오프셋·회전을 줄임) */
        TargetL *= WL;
        TargetR *= WR;
        TargetRotL = TargetRotL * WL;
        TargetRotR = TargetRotR * WR;
    }

    /* 골반: 낮은 발에 맞춰 내린다(올리는 것은 몸 전체 올림이 맡는다) */
    const float TargetPelvis = FMath::Clamp(FMath::Min3(TargetL, TargetR, 0.f), -IKMaxPelvisOffset, 0.f);
    PelvisHeight = FMath::FInterpTo(PelvisHeight, TargetPelvis, DeltaSeconds, IKInterpSpeed);
    FootHeightL = FMath::FInterpTo(FootHeightL, TargetL, DeltaSeconds, IKInterpSpeed);
    FootHeightR = FMath::FInterpTo(FootHeightR, TargetR, DeltaSeconds, IKInterpSpeed);
    IKFootRotationL = FMath::RInterpTo(IKFootRotationL, TargetRotL, DeltaSeconds, IKRotationInterpSpeed);
    IKFootRotationR = FMath::RInterpTo(IKFootRotationR, TargetRotR, DeltaSeconds, IKRotationInterpSpeed);

    IKPelvisOffset = FVector(0.f, 0.f, PelvisHeight);
    /* 골반을 내린 만큼 발도 같이 내려가 있으므로, 발 목표 = 바닥 높이 - 골반 내림. 발 본 공간으로 변환(원작 IK_LocationOffsetInverseZ) */
    if (Mesh)
    {
        const FVector WorldL(0.f, 0.f, FootHeightL - PelvisHeight);
        const FVector WorldR(0.f, 0.f, FootHeightR - PelvisHeight);
        IKFootOffsetL = Mesh->GetSocketQuaternion(IKFootBoneL).UnrotateVector(WorldL);
        IKFootOffsetR = Mesh->GetSocketQuaternion(IKFootBoneR).UnrotateVector(WorldR);
    }

    UpdateAttackHeightAdjust(DeltaSeconds);
}

void UROPAnimInstance::UpdateBodyRaise(float DeltaSeconds)
{
    const ACharacter* Character = Cast<ACharacter>(TryGetPawnOwner());
    const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
    const UWorld* World = GetWorld();

    float TargetHeight = 0.f;
    if (Character && Mesh && World && false == Character->GetCharacterMovement()->IsFalling())
    {
        // 몸 가운데 한 점만 잰다 : 캡슐 가운데는 막는 물체 위에 올 수 없고 경사에서도 0에 가깝다.
        // 앞뒤 점을 섞으면 바위 끝에서 덜 올라가고, 옆의 막는 물체 높이가 섞일 수 있다
        static constexpr float BodyRaiseTraceUp = 80.f;
        static constexpr float MaxBodyRaise = 70.f;

        const FVector MeshOrigin = Mesh->GetComponentLocation();
        const FVector Start = MeshOrigin + FVector(0.f, 0.f, BodyRaiseTraceUp);
        const FVector End = MeshOrigin - FVector(0.f, 0.f, IKTraceDown);

        FHitResult Hit;
        const FCollisionQueryParams Params(SCENE_QUERY_STAT(ROPBodyRaise), true, Character);
        if (World->LineTraceSingleByChannel(Hit, Start, End, IKTraceChannel, Params))
        {
            // 올리기만 한다. 메시 스케일을 나눠 Root 본(메시 공간) 값으로
            const float MeshScaleZ = FMath::Max(Mesh->GetComponentScale().Z, UE_KINDA_SMALL_NUMBER);
            TargetHeight = FMath::Clamp(Hit.ImpactPoint.Z - MeshOrigin.Z, 0.f, MaxBodyRaise) / MeshScaleZ;
        }
    }

    BodyRaiseHeight = FMath::FInterpTo(BodyRaiseHeight, TargetHeight, DeltaSeconds, IKInterpSpeed);
}

void UROPAnimInstance::UpdateAttackHeightAdjust(float DeltaSeconds)
{
    if (false == bEnableAttackHeightAdjust)
    {
        return;
    }

    const ACharacter* Character = Cast<ACharacter>(TryGetPawnOwner());
    const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
    const int32 DebugLevel = CVarROPAttackHeightDebug.GetValueOnGameThread();

    // 목표 각도 : 공격 몽타주 중 + 대상이 있을 때만, 아니면 0으로 돌아감
    float TargetPitch = 0.f;
    if (Character && Mesh && CVarROPAttackHeightEnable.GetValueOnGameThread() != 0 && IsPlayingAttackMontage())
    {
        // 대상 : 잠금 대상 → 없으면 앞쪽 가까운 잠금 가능 대상 (타겟잠금 컴포넌트가 고름)
        const UROPTargetLockComponent* TargetLockComp = UROPGameplayFunctionLibrary::GetTargetLockComponent(Character);
        AActor* Target = TargetLockComp ? TargetLockComp->FindAttackTarget() : nullptr;
        if (const IROPTargetLockInterface* TargetInterface = Cast<IROPTargetLockInterface>(Target))
        {
            // 조준점 = 대상이 알려 주는 공격 높이 (몬스터는 캡슐 기준이라 자세와 무관)
            const FVector AimPoint = TargetInterface->GetAttackAimLocation();

            // 메시 원점 = 발바닥 평면
            const FVector FeetLocation = Mesh->GetComponentLocation();
            const FVector Pivot = FeetLocation + FVector(0.f, 0.f, AttackHeightPivotHeight);

            const float RawDistance = FVector::Dist2D(Pivot, AimPoint);
            if (RawDistance <= AttackHeightMaxDistance)
            {
                const float Distance = FMath::Max(RawDistance, AttackHeightMinDistance);

                // 대상 조준점을 보는 각도 - 기준 높이(사람형)를 보는 각도 = 더 숙이거나 들어야 할 양
                const float TargetAngle = FMath::RadiansToDegrees(FMath::Atan2(AimPoint.Z - Pivot.Z, Distance));
                const float ReferenceAngle = FMath::RadiansToDegrees(FMath::Atan2(AttackHeightReferenceAimHeight - AttackHeightPivotHeight, Distance));

                TargetPitch = FMath::Clamp(TargetAngle - ReferenceAngle, -AttackHeightMaxDownAngle, AttackHeightMaxUpAngle);

                if (DebugLevel >= 1)
                {
                    // 대상·조준점 높이(발 기준)·거리 확인용
                    UE_LOG(LogROPAnimation, Log, TEXT("AttackHeight Target %s AimHeight %.1f (Feet %.1f) Dist %.1f Raw %.1f"),
                        *GetNameSafe(Target), AimPoint.Z - FeetLocation.Z, FeetLocation.Z, RawDistance, TargetAngle - ReferenceAngle);

                    if (const UWorld* World = GetWorld())
                    {
                        DrawDebugSphere(World, Pivot, 6.f, 8, FColor::Yellow, false, -1.f);
                        DrawDebugSphere(World, AimPoint, 10.f, 8, FColor::Red, false, -1.f);
                        DrawDebugLine(World, Pivot, AimPoint, FColor::Red, false, -1.f, 0, 1.f);
                    }
                }
            }
        }
    }

    AttackHeightPitch = FMath::FInterpTo(AttackHeightPitch, TargetPitch, DeltaSeconds, AttackHeightInterpSpeed);

    if (FMath::Abs(AttackHeightPitch) < 0.1f && FMath::IsNearlyZero(TargetPitch))
    {
        AttackHeightPitch = 0.f;
        LookAtType = 0;
        LookAtUpperBodyRotation = FRotator::ZeroRotator;
        return;
    }

    // 상체 LookAt (Bip001-Spine, 컴포넌트 공간 가산). 메시 앞 = +X이므로 Pitch 음수 = 앞으로 숙임
    LookAtType = 3;
    LookAtUpperBodyRotation = FRotator(AttackHeightPitch, 0.f, 0.f);

    if (DebugLevel >= 1 && Character)
    {
        UE_LOG(LogROPAnimation, Log, TEXT("AttackHeight [%s] %s Pitch %.1f (Target %.1f)"),
            Character->HasAuthority() ? TEXT("S") : TEXT("C"), *GetNameSafe(Character), AttackHeightPitch, TargetPitch);
    }
}

bool UROPAnimInstance::IsPlayingAttackMontage()
{
    const FAnimMontageInstance* MontageInstance = GetActiveMontageInstance();
    if (nullptr == MontageInstance || false == MontageInstance->IsActive() || MontageInstance->IsStopped())
    {
        return false;
    }

    const UAnimMontage* Montage = MontageInstance->Montage;
    if (nullptr == Montage)
    {
        return false;
    }

    if (const bool* Cached = AttackMontageCache.Find(Montage))
    {
        return *Cached;
    }

    bool bHasHitCheck = false;
    for (const FAnimNotifyEvent& NotifyEvent : Montage->Notifies)
    {
        if (NotifyEvent.NotifyStateClass && NotifyEvent.NotifyStateClass->IsA<UROPAnimNotifyState_HitCheckBase>())
        {
            bHasHitCheck = true;
            break;
        }
    }

    AttackMontageCache.Add(Montage, bHasHitCheck);
    return bHasHitCheck;
}

void UROPAnimInstance::PlayHitAdditive(FVector2D Direction, float PlayRate)
{
    HitAdditiveDirection = Direction;
    AdditivePlayRate = PlayRate;
    bHasAdditiveHit = true;
    bAdditiveHitFlipFlop = !bAdditiveHitFlipFlop;
}

FAnimInstanceProxy* UROPAnimInstance::CreateAnimInstanceProxy()
{
    /* 애니메이션 Thread와의 동기화를 위한 AnimInstance Proxy 할당 */
    return new FROPAnimInstanceProxy(this);
}

void UROPAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
    /* 애니메이션 Thread와의 동기화를 위한 AnimInstance Proxy 제거 */
    if (InProxy)
    {
        delete InProxy;
    }
}