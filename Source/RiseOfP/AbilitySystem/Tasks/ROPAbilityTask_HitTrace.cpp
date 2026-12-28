// Fill out your copyright notice in the Description page of Project Settings.


#include "AbilitySystem/Tasks/ROPAbilityTask_HitTrace.h"
#include <AbilitySystem/Abilities/Common/ROPGA_HitReact.h>
#include <AbilitySystem/ROPHitTarget.h>
#include <Animation/AnimNotifyState/ROPAnimNotifyState_HitCheckBase.h>
#include <Animation/AnimNotifyState/ROPAnimNotifyState_Repulse.h>
#include <Character/ROPCharacterBase.h>
#include <Character/Components/ROPHurtboxComponent.h>
#include <Data/HitZone/ROPHitZoneData.h>
#include <Data/SkillHit/ROPSkillHitRow.h>
#include <Data/SkillHit/ROPSkillHitSubsystem.h>
#include <GlobalDefines/ROPCollisionDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <FunctionLibrary/ROPCommonFunctionLibrary.h>

#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <Abilities/GameplayAbility.h>
#include <Animation/AnimMontage.h>
#include <Animation/AnimInstance.h>
#include <Animation/AnimSequence.h>
#include <Animation/Skeleton.h>
#include <Components/SkeletalMeshComponent.h>
#include <Misc/ScopeExit.h>
#include <Engine/World.h>
#include <EngineUtils.h>
#include <GenericTeamAgentInterface.h>
#include <DrawDebugHelpers.h>

//#include <Animation/AnimInstance.h>

// 판정 디버그 : 1 = 공격 도형·맞은 지점·로그, 2 = 후보 대상의 Hurtbox도 그림
static TAutoConsoleVariable<int32> CVarROPHitTraceDebug(
    TEXT("ROP.Debug.HitTrace"), 0,
    TEXT("1 = draw attack shapes and hits and log hits, 2 = also draw candidate hurtboxes"));

// 서브스텝 : 1 = 켬(기본), 0 = 끔 (서버 틱을 낮춰 비교 테스트할 때)
static TAutoConsoleVariable<int32> CVarROPHitTraceSubstep(
    TEXT("ROP.Debug.HitTraceSubstep"), 1,
    TEXT("1 = also test intermediate attack shapes when a shape moves farther than its thickness in one tick, 0 = off"));

namespace
{
    // 공격 도형을 감싸는 구의 반지름 (후보 대상 거리 계산용)
    float GetShapeBoundRadius(const FROPHitCheckWorldShape& Shape)
    {
        switch (Shape.ShapeType)
        {
        case EROPHitCheckShapeType::Sphere:
            return Shape.Radius;

        case EROPHitCheckShapeType::Capsule:
            return FVector::Dist(Shape.PointA, Shape.PointB) * 0.5f + Shape.Radius;

        case EROPHitCheckShapeType::Box:
        default:
            return Shape.BoxHalfExtent.Size();
        }
    }

    // 지난 틱 -> 이번 틱 도형이 가장 많이 움직인 거리 (서브스텝 수 계산용)
    float GetShapeMoveDistance(const FROPHitCheckWorldShape& From, const FROPHitCheckWorldShape& To)
    {
        switch (To.ShapeType)
        {
        case EROPHitCheckShapeType::Sphere:
            return FVector::Dist(From.Center, To.Center);

        case EROPHitCheckShapeType::Capsule:
            return FMath::Max(FVector::Dist(From.PointA, To.PointA), FVector::Dist(From.PointB, To.PointB));

        case EROPHitCheckShapeType::Box:
        default:
            // 중심 이동 + 회전으로 꼭짓점이 움직인 거리 (호 길이 근사)
            return FVector::Dist(From.Center, To.Center) + From.Rotation.AngularDistance(To.Rotation) * To.BoxHalfExtent.Size();
        }
    }

    // 서브스텝 한 칸에 허용하는 이동 거리의 기준 = 도형 두께 (이보다 많이 움직이면 사이에 틈이 생길 수 있음)
    float GetShapeThickness(const FROPHitCheckWorldShape& Shape)
    {
        switch (Shape.ShapeType)
        {
        case EROPHitCheckShapeType::Sphere:
        case EROPHitCheckShapeType::Capsule:
            return Shape.Radius;

        case EROPHitCheckShapeType::Box:
        default:
            return Shape.BoxHalfExtent.GetMin();
        }
    }

    // 두 도형 사이 보간 (위치 직선 보간, 회전 Slerp, 크기는 이번 틱 기준)
    FROPHitCheckWorldShape LerpShape(const FROPHitCheckWorldShape& From, const FROPHitCheckWorldShape& To, float Alpha)
    {
        FROPHitCheckWorldShape Result = To;
        Result.Center = FMath::Lerp(From.Center, To.Center, Alpha);
        Result.Rotation = FQuat::Slerp(From.Rotation, To.Rotation, Alpha);
        Result.PointA = FMath::Lerp(From.PointA, To.PointA, Alpha);
        Result.PointB = FMath::Lerp(From.PointB, To.PointB, Alpha);
        return Result;
    }

    // 틱 사이 칼 위치를 애니메이션에서 계산할 때의 간격(몽타주 시간, 초)과 최대 칸 수
    constexpr float SwingPathStepTime = 0.008f;
    constexpr int32 MaxSwingPathStepCount = 16;

    // 한 번에 훑는 최대 몽타주 시간(초) -> 섹션 이동 등으로 크게 건너뛰면 사이를 판정하지 않음
    constexpr float MaxSwingPathRange = 0.25f;

    // 애니메이션으로 계산한 이전 틱 위치와 실제 이전 틱 도형의 허용 차이(cm) -> 넘으면 직선으로 이음
    constexpr float MaxSwingPathError = 80.0f;

    // 이번 틱에 도형이 지나간 길
    struct FSwingPath
    {
        // 이번 틱 도형에 적용하면 그 시점의 도형이 되는 변환 (0번 = 시작점, 마지막 = 끝점)
        TArray<FTransform> Deltas;

        // 이전 틱(0) -> 이번 틱(1) 진행률
        TArray<float> Alphas;
    };

    FROPHitCheckWorldShape TransformShape(const FROPHitCheckWorldShape& Shape, const FTransform& Delta)
    {
        FROPHitCheckWorldShape Result = Shape;
        Result.Center = Delta.TransformPosition(Shape.Center);
        Result.PointA = Delta.TransformPosition(Shape.PointA);
        Result.PointB = Delta.TransformPosition(Shape.PointB);
        Result.Rotation = Delta.GetRotation() * Shape.Rotation;
        return Result;
    }

    // 공격자 몸의 중심축 -> 무기의 안쪽 끝을 잇는 캡슐 (높이는 무기 높이)
    FROPHitCheckWorldShape MakeInnerShape(const FROPHitCheckWorldShape& WeaponShape, const FVector& BodyLocation)
    {
        const bool bPointAIsInner = FVector::DistSquared2D(WeaponShape.PointA, BodyLocation) <= FVector::DistSquared2D(WeaponShape.PointB, BodyLocation);

        FROPHitCheckWorldShape Result = WeaponShape;
        Result.ShapeType = EROPHitCheckShapeType::Capsule;
        Result.PointB = bPointAIsInner ? WeaponShape.PointA : WeaponShape.PointB;
        Result.PointA = FVector(BodyLocation.X, BodyLocation.Y, Result.PointB.Z);
        Result.Center = (Result.PointA + Result.PointB) * 0.5f;

        const FVector Axis = (Result.PointB - Result.PointA).GetSafeNormal();
        Result.Rotation = Axis.IsNearlyZero() ? FQuat::Identity : FQuat::FindBetweenNormals(FVector::UpVector, Axis);
        return Result;
    }

    // 몽타주 재생 위치(초) (재생이 없으면 음수)
    float GetMontagePosition(const USkeletalMeshComponent* Mesh, int32 MontageInstanceId)
    {
        UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr;
        const FAnimMontageInstance* Instance = (AnimInstance && INDEX_NONE != MontageInstanceId) ? AnimInstance->GetMontageInstanceForID(MontageInstanceId) : nullptr;
        return (nullptr != Instance && nullptr != Instance->Montage) ? Instance->GetPosition() : -1.0f;
    }

    // 몽타주의 그 시점에 본이 있는 위치 (메시 컴포넌트 공간)
    bool SampleBoneTransform(const USkeletalMeshComponent& Mesh, const UAnimMontage& Montage, const FName& BoneName, float Position, FTransform& OutTransform)
    {
        for (const FSlotAnimationTrack& SlotTrack : Montage.SlotAnimTracks)
        {
            const FAnimSegment* Segment = SlotTrack.AnimTrack.GetSegmentAtTime(Position);
            const UAnimSequence* Sequence = Segment ? Cast<UAnimSequence>(Segment->GetAnimReference()) : nullptr;
            const USkeleton* Skeleton = Sequence ? Sequence->GetSkeleton() : nullptr;
            if (nullptr == Skeleton || Sequence->IsValidAdditive())
            {
                continue;
            }

            const FReferenceSkeleton& RefSkeleton = Skeleton->GetReferenceSkeleton();
            int32 BoneIndex = RefSkeleton.FindBoneIndex(BoneName);
            if (INDEX_NONE == BoneIndex)
            {
                continue;
            }

            const FAnimExtractContext Context(static_cast<double>(Segment->ConvertTrackPosToAnimPos(Position)));

            // 본 -> 부모 순서로 곱함
            OutTransform = FTransform::Identity;
            for (int32 ParentIndex = RefSkeleton.GetParentIndex(BoneIndex); INDEX_NONE != ParentIndex; ParentIndex = RefSkeleton.GetParentIndex(BoneIndex))
            {
                FTransform LocalTransform;
                Sequence->GetBoneTransform(LocalTransform, FSkeletonPoseBoneIndex(BoneIndex), Context, false);
                OutTransform = OutTransform * LocalTransform;
                BoneIndex = ParentIndex;
            }

            // 루트는 루트 모션 때문에 애니메이션 값 대신 지금 메시의 값을 사용 (이동은 메시 컴포넌트 위치에 이미 들어 있음)
            OutTransform = OutTransform * Mesh.GetSocketTransform(RefSkeleton.GetBoneName(BoneIndex), RTS_Component);
            return true;
        }

        return false;
    }

    // FromPosition -> ToPosition 사이에 도형이 지나간 길 (기준은 이번 틱 = CurPosition)
    bool BuildSwingPath(const USkeletalMeshComponent& Mesh, const UAnimMontage& Montage, const FName& BoneName,
        float FromPosition, float ToPosition, float CurPosition, const FTransform& PrevComponentTransform, FSwingPath& OutPath)
    {
        const float Range = ToPosition - FromPosition;
        if (BoneName.IsNone() || Range <= UE_KINDA_SMALL_NUMBER)
        {
            return false;
        }

        const FTransform& CurComponentTransform = Mesh.GetComponentTransform();

        FTransform CurBone;
        if (false == SampleBoneTransform(Mesh, Montage, BoneName, CurPosition, CurBone))
        {
            return false;
        }

        // 상체 숙임(AttackHeight) 등 몽타주 위에 더해진 자세 -> 지금 본과 애니메이션 본의 차이를 각 칸에도 적용
        const FTransform ActualBone = Mesh.GetSocketTransform(BoneName, RTS_Component);
        const FTransform PoseOffset = CurBone.Inverse() * ActualBone;
        const FTransform CurBoneInverse = (ActualBone * CurComponentTransform).Inverse();
        const int32 StepCount = FMath::Clamp(FMath::CeilToInt32(Range / SwingPathStepTime), 1, MaxSwingPathStepCount);

        for (int32 Step = 0; Step <= StepCount; ++Step)
        {
            const float Position = FromPosition + Range * Step / StepCount;

            FTransform StepBone;
            if (false == SampleBoneTransform(Mesh, Montage, BoneName, Position, StepBone))
            {
                return false;
            }

            const float Alpha = (Position - FromPosition) / (CurPosition - FromPosition);

            FTransform StepComponentTransform;
            StepComponentTransform.Blend(PrevComponentTransform, CurComponentTransform, Alpha);

            OutPath.Deltas.Add(CurBoneInverse * (StepBone * PoseOffset * StepComponentTransform));
            OutPath.Alphas.Add(Alpha);
        }

        return true;
    }

    // 상대 팀을 맞힐 수 있는 히트인지 : 행이 없으면 맞힘 (지금까지와 같음)
    /* 처형 전용(FatalOnly)/아군(Friend)/자기 자신(Self)은 판정 안 함 -> 같은 그룹의 진짜 공격 기록을 차지하지 않게
    bool CanHitOpponent(const FROPSkillHitRow* SkillHitRow)
    {
        if (nullptr == SkillHitRow)
        {
            return true;
        }

        switch (SkillHitRow->HostileType)
        {
        case EROPHitHostileType::Enemy:
        case EROPHitHostileType::All:
        case EROPHitHostileType::AllAndSelf:
            return true;
        default:
            return false;
        }
    }           //*/

    // 이 몽타주의 가장 최근 재생 번호 (없으면 INDEX_NONE)
    int32 FindLatestMontageInstanceId(const USkeletalMeshComponent* Mesh, const UAnimMontage* Montage)
    {
        const UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr;
        if (nullptr == AnimInstance || nullptr == Montage)
        {
            return INDEX_NONE;
        }

        // 새 재생이 뒤에 추가되므로 뒤에서부터 찾음
        for (int32 Index = AnimInstance->MontageInstances.Num() - 1; Index >= 0; --Index)
        {
            const FAnimMontageInstance* Instance = AnimInstance->MontageInstances[Index];
            if (nullptr != Instance && Instance->Montage == Montage)
            {
                return Instance->GetInstanceID();
            }
        }

        return INDEX_NONE;
    }
}

UROPAbilityTask_HitTrace::UROPAbilityTask_HitTrace(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    bTickingTask = true;
}

UROPAbilityTask_HitTrace* UROPAbilityTask_HitTrace::CreateHitTraceTask(UGameplayAbility* OwingAbikity)
{
    return NewAbilityTask<UROPAbilityTask_HitTrace>(OwingAbikity);
}

void UROPAbilityTask_HitTrace::Activate()
{
    Super::Activate();

    // 판정은 서버 전용 (플레이어 콤보는 클라이언트에서도 돌기 때문에 여기서 한 번 더 막음)
    const FGameplayAbilityActorInfo* ActorInfo = Ability ? Ability->GetCurrentActorInfo() : nullptr;
    if (nullptr == ActorInfo || false == ActorInfo->IsNetAuthority())
    {
        return;
    }

    // 판정 노티파이 이벤트 수신. 태그 컨테이너 델리게이트는 하위 태그도 맞춰 주므로 Event.HitCheck 하나로 Open / Close를 받음
    if (UAbilitySystemComponent* ASC = AbilitySystemComponent.Get())
    {
        HitCheckEventHandle = ASC->AddGameplayEventTagContainerDelegate(
            FGameplayTagContainer(ROPGameplayTags::Event_HitCheck),
            FGameplayEventTagMulticastDelegate::FDelegate::CreateUObject(this, &ThisClass::OnHitCheckEvent));

        // 이번 프레임의 Bone 갱신이 끝난 뒤에 판정 (기다리지 않으면 칼 위치가 한 프레임 늦을 수 있음)
        // 같은 메시를 여러 번 추가해도 한 번만 등록됨
        const ACharacter* Character = Cast<ACharacter>(GetAvatarActor());
        if (USkeletalMeshComponent* MeshComp = Character ? Character->GetMesh() : nullptr)
        {
            ASC->AddTickPrerequisiteComponent(MeshComp);
        }
    }
}

void UROPAbilityTask_HitTrace::TickTask(float DeltaTime)
{
    Super::TickTask(DeltaTime);

    // 닫힘 표시된 구간은 이번 틱 판정이 끝나면 지움 (중간에 return해도 실행됨)
    ON_SCOPE_EXIT
    {
        ActiveWindows.RemoveAllSwap([](const FActiveWindow& Window) { return Window.bClosing; });
    };

    // 닫힘 신호가 안 온 구간 정리 (판정 전에 처리)
    CloseStaleWindows();

    // 벽 튕김 : 튕기면 이 공격이 끊기고 태스크도 끝날 수 있음 -> 바로 나감
    if (TickRepulseCheck())
    {
        return;
    }

    if (ActiveWindows.IsEmpty())
    {
        return;
    }

    UWorld* World = GetWorld();
    AActor* Attacker = GetAvatarActor();
    if (nullptr == World || nullptr == Attacker)
    {
        return;
    }

    const double Now = World->GetTimeSeconds();

    // 디버그 단계 (콘솔 ROP.Debug.HitTrace) : 0 = 끔, 1 = 공격 도형·맞은 지점·로그, 2 = 후보 Hurtbox까지
    const int32 DebugLevel = CVarROPHitTraceDebug.GetValueOnGameThread();

    // 서브스텝 켜짐 여부 (콘솔 ROP.Debug.HitTraceSubstep)
    const bool bSubstepEnabled = CVarROPHitTraceSubstep.GetValueOnGameThread() != 0 && MaxSubstepCount > 1;

    // 1. 후보 대상 : 때릴 수 있는 캐릭터와 그 Hurtbox (틱마다 한 번)
    TArray<TPair<AActor*, UROPHurtboxComponent*>> Candidates;

    const FGenericTeamId AttackerTeam = FGenericTeamId::GetTeamIdentifier(Attacker);

    for (TActorIterator<AROPCharacterBase> It(World); It; ++It)
    {
        AActor* Target = *It;
        if (UROPHurtboxComponent* Hurtbox = ROPHitTarget::GetHittableHurtbox(Attacker, AttackerTeam, Target, bIgnoreDownedTargets))
        {
            Candidates.Emplace(Target, Hurtbox);
        }
    }

    if (Candidates.IsEmpty())
    {
        return;
    }

    // 대상별 Hurtbox 월드 도형 (여러 구간이 같은 대상을 볼 때 한 번만 계산)
    TMap<const AActor*, TArray<FROPHurtboxWorldShape>> TargetShapes;

    // 2. 열린 구간마다 공격 도형 계산 -> 후보 대상 판정
    TArray<FPendingHit> PendingHits;

    // 이번 틱 공격 도형 (구간마다 다시 채움, 무기 판정은 캡슐 여러 개)
    TArray<FROPHitCheckWorldShape> AttackShapes;

    // 도형 하나의 서브스텝 칸들
    TArray<FROPHitCheckWorldShape> StepShapes;

    for (int32 WindowIndex = 0; WindowIndex < ActiveWindows.Num(); ++WindowIndex)
    {
        FActiveWindow& Window = ActiveWindows[WindowIndex];
        const UROPAnimNotifyState_HitCheckBase* Notify = Window.Notify.Get();
        const USkeletalMeshComponent* Mesh = Window.Mesh.Get();

        // 상대 팀을 맞히지 않는 히트 : 도형 계산/판정 안 함
        if (false == Window.bHitsOpponent)
        {
            Window.PrevShapes.Reset();
            continue;
        }

        if (nullptr == Notify || nullptr == Mesh || false == Notify->BuildWorldShapes(Mesh, AttackShapes))
        {
            Window.PrevShapes.Reset();
            continue;
        }

        // 이전 틱 도형이 같은 개수로 있을 때만 Sweep / 서브스텝 (무기가 바뀌면 개수가 달라질 수 있음)
        const bool bHasPrevShapes = Window.PrevShapes.Num() == AttackShapes.Num();

        // 이번 틱에 훑을 몽타주 범위 : 이전 틱(첫 틱이면 노티파이 시작) -> 이번 틱(노티파이 끝을 넘으면 끝)
        const float CurrentPosition = GetMontagePosition(Mesh, Window.MontageInstanceId);
        const float FromPosition = Window.PrevPosition < 0.0f ? Window.StartPosition : (bHasPrevShapes ? Window.PrevPosition : CurrentPosition);
        const float ToPosition = FMath::Min(CurrentPosition, Window.EndPosition);
        const bool bValidRange = CurrentPosition >= 0.0f && Window.EndPosition > Window.StartPosition
            && ToPosition - FromPosition > UE_KINDA_SMALL_NUMBER && CurrentPosition - FromPosition <= MaxSwingPathRange;

        // 닫히는 구간인데 남은 이동분이 없음
        if (Window.bClosing && false == bValidRange)
        {
            continue;
        }

        // 틱 사이의 도형 위치를 애니메이션에서 계산 (칼이 도는 길 그대로) -> 안 되면 지금까지처럼 직선
        const UAnimMontage* NotifyMontage = Notify->GetTypedOuter<UAnimMontage>();
        FSwingPath SwingPath;

        bool bAnimPath = bSubstepEnabled && bValidRange && nullptr != NotifyMontage
            && BuildSwingPath(*Mesh, *NotifyMontage, Notify->GetShapeBoneName(Mesh), FromPosition, ToPosition, CurrentPosition,
                bHasPrevShapes ? Window.PrevComponentTransform : Mesh->GetComponentTransform(), SwingPath);

        // 계산한 시작점이 실제 이전 틱 도형과 너무 다르면 믿지 않음
        float SwingPathError = 0.0f;
        if (bAnimPath && bHasPrevShapes)
        {
            for (int32 ShapeIndex = 0; ShapeIndex < AttackShapes.Num(); ++ShapeIndex)
            {
                SwingPathError = FMath::Max(SwingPathError, GetShapeMoveDistance(TransformShape(AttackShapes[ShapeIndex], SwingPath.Deltas[0]), Window.PrevShapes[ShapeIndex]));
            }

            bAnimPath = SwingPathError <= MaxSwingPathError;
        }

        const bool bSweep = Notify->UseSweepTest() && bHasPrevShapes && false == bAnimPath;
        const bool bSubstep = bSubstepEnabled && bHasPrevShapes && false == bSweep && false == bAnimPath;

        if (DebugLevel >= 1)
        {
            UE_LOG(LogROPAbility, Log, TEXT("HitTrace Tick : %s (Row : %s, Pos : %.3f -> %.3f, Now : %.3f, End : %.3f, Path : %s, Step : %d, Error : %.1f cm, Closing : %d)"),
                *GetNameSafe(Attacker), *Notify->SkillHitRowName.ToString(), FromPosition, ToPosition, CurrentPosition, Window.EndPosition,
                bAnimPath ? TEXT("Anim") : TEXT("Line"), bAnimPath ? SwingPath.Deltas.Num() - 1 : 0, SwingPathError, Window.bClosing ? 1 : 0);
        }

        /* 디버그용 : 이번 틱 몽타주 재생 속도 (AnimPlayRate 노티파이로 판정 순간 빨라지는지 확인)
        float MontagePlayRate = 1.0f;

        if (DebugLevel >= 1)
        {
            if (const UAnimInstance* AnimInstance = Mesh->GetAnimInstance())
            {
                if (const FAnimMontageInstance* MontageInstance = AnimInstance->GetActiveMontageInstance())
                {
                    MontagePlayRate = MontageInstance->GetPlayRate();
                }
            }
        }       //*/

        for (int32 ShapeIndex = 0; ShapeIndex < AttackShapes.Num(); ++ShapeIndex)
        {
            FROPHitCheckWorldShape Shape = AttackShapes[ShapeIndex];
            const FROPHitCheckWorldShape* LastShape = bHasPrevShapes ? &Window.PrevShapes[ShapeIndex] : nullptr;
            const FROPHitCheckWorldShape* PrevShape = bSweep ? &Window.PrevShapes[ShapeIndex] : nullptr;

            // 훑기 시작하는 도형
            FROPHitCheckWorldShape StartShape = LastShape ? *LastShape : Shape;

            StepShapes.Reset();

            if (bAnimPath)
            {
                const FROPHitCheckWorldShape PathStart = TransformShape(AttackShapes[ShapeIndex], SwingPath.Deltas[0]);
                if (nullptr == LastShape)
                {
                    StartShape = PathStart;
                }

                // 계산한 시작점과 실제 이전 틱 도형의 차이 -> 이번 틱으로 갈수록 줄여 두 끝을 맞춤
                const FVector ErrorA = StartShape.PointA - PathStart.PointA;
                const FVector ErrorB = StartShape.PointB - PathStart.PointB;

                for (int32 Step = 1; Step < SwingPath.Deltas.Num(); ++Step)
                {
                    const float ErrorScale = 1.0f - SwingPath.Alphas[Step];

                    FROPHitCheckWorldShape& StepShape = StepShapes.Add_GetRef(TransformShape(AttackShapes[ShapeIndex], SwingPath.Deltas[Step]));
                    StepShape.PointA += ErrorA * ErrorScale;
                    StepShape.PointB += ErrorB * ErrorScale;
                    StepShape.Center += (ErrorA + ErrorB) * 0.5f * ErrorScale;
                }

                Shape = StepShapes.Last();
            }
            else if (Window.bClosing && nullptr != LastShape)
            {
                // 직선으로 잇는 경우 : 노티파이 끝까지만
                Shape = LerpShape(*LastShape, Shape, (ToPosition - FromPosition) / (CurrentPosition - FromPosition));
            }

            // 후보 거리 : 도형 크기 + 이번 틱 이동 거리 + 여유
            const float MoveDistance = GetShapeMoveDistance(StartShape, Shape);
            const float CandidateRange = GetShapeBoundRadius(Shape) + MoveDistance + CandidateDistance;

            // 서브스텝 칸 : 이동거리가 도형 두께보다 크면 나눈 중간 도형 + 마지막 칸 = 이번 틱 도형
            // 칸 사이는 Sweep으로 이음 -> 칸 수는 휘두르는 호를 직선 몇 개로 나눌지 (틈 막기는 Sweep이 담당, Box 제외)
            // (애니메이션으로 계산했으면 위에서 이미 채움)
            if (bSubstep && LastShape->ShapeType == Shape.ShapeType)
            {
                const float StepLength = FMath::Max(GetShapeThickness(Shape) * SubstepLengthScale, 1.0f);
                const int32 NeededCount = FMath::CeilToInt32(MoveDistance / StepLength);
                const int32 StepCount = FMath::Clamp(NeededCount, 1, MaxSubstepCount);

                /* 칸 수가 모자람 -> 칸 사이에 틈이 남을 수 있음 (MaxSubstepCount를 올릴지 판단용) | Box는 Sweep이 없어 칸 사이에 틈이 남을 수 있음
                if (DebugLevel >= 1 && NeededCount > MaxSubstepCount && EROPHitCheckShapeType::Box == Shape.ShapeType)
                {
                    UE_LOG(LogROPAbility, Warning, TEXT("HitTrace Substep Capped : %s (Move : %.1f cm, Needed : %d, Max : %d, DeltaTime : %.3f, PlayRate : %.2f)"),
                        *GetNameSafe(Attacker), MoveDistance, NeededCount, MaxSubstepCount, DeltaTime, MontagePlayRate);
                }       //*/

                for (int32 Step = 1; Step < StepCount; ++Step)
                {
                    StepShapes.Add(LerpShape(*LastShape, Shape, static_cast<float>(Step) / StepCount));
                }
            }

            if (false == bAnimPath)
            {
                StepShapes.Add(Shape);
            }

            for (const TPair<AActor*, UROPHurtboxComponent*>& Candidate : Candidates)
            {
                AActor* Target = Candidate.Key;
                UROPHurtboxComponent* Hurtbox = Candidate.Value;

                if (FVector::DistSquared(Target->GetActorLocation(), Shape.Center) > FMath::Square(CandidateRange))
                {
                    continue;
                }

                if (false == CanHitAgain(Window, Target, Now))
                {
                    continue;
                }

                TArray<FROPHurtboxWorldShape>* Shapes = TargetShapes.Find(Target);
                if (nullptr == Shapes)
                {
                    Shapes = &TargetShapes.Add(Target);
                    Hurtbox->GetWorldShapes(*Shapes);

                    if (DebugLevel >= 2)
                    {
                        Hurtbox->DrawDebugHurtbox(0.0f, FColor::Green);
                    }
                }

                FROPHurtboxQueryHit QueryHit;
                bool bQueryHit = false;

                if (nullptr != PrevShape)
                {
                    bQueryHit = ROPHitCheck::QueryHurtbox(Shape, PrevShape, *Shapes, QueryHit);
                }
                else
                {
                    // 앞 칸부터 판정 -> 처음 닿은 칸에서 멈춤
                    // 서브스텝이면 각 칸을 앞 칸(첫 칸은 지난 틱 도형)에서 Sweep -> 칸 사이 틈 없음 (Box는 Sweep이 없어 겹침)
                    for (int32 Step = 0; Step < StepShapes.Num(); ++Step)
                    {
                        const FROPHitCheckWorldShape* StepFrom = (bSubstep || bAnimPath) ? (0 == Step ? &StartShape : &StepShapes[Step - 1]) : nullptr;

                        if (ROPHitCheck::QueryHurtbox(StepShapes[Step], StepFrom, *Shapes, QueryHit))
                        {
                            QueryHit.SweepTime = (static_cast<float>(Step) + QueryHit.SweepTime) / StepShapes.Num();
                            bQueryHit = true;

                            if (DebugLevel >= 1 && Step + 1 < StepShapes.Num())
                            {
                                //*
                                UE_LOG(LogROPAbility, Log, TEXT("HitTrace Substep : %s -> %s (Bone : %s, Step : %d / %d, Move : %.1f cm)"),
                                    *GetNameSafe(Attacker), *GetNameSafe(Target), *QueryHit.BoneName.ToString(),
                                    Step + 1, StepShapes.Num(), MoveDistance);      //*/

                                /*
                                UE_LOG(LogROPAbility, Log, TEXT("HitTrace Substep : %s -> %s (Bone : %s, Step : %d / %d, Move : %.1f cm, DeltaTime : %.3f, PlayRate : %.2f)"),
                                    *GetNameSafe(Attacker), *GetNameSafe(Target), *QueryHit.BoneName.ToString(),
                                    Step + 1, StepShapes.Num(), MoveDistance, DeltaTime, MontagePlayRate);  //*/
                            }

                            break;
                        }
                    }
                }

                // 무기에 안 닿았으면 몸과 무기 사이 확인 (마지막 도형 = 손잡이 기준으로 한 번만)
                if (false == bQueryHit && Notify->ShouldFillInnerArea() && ShapeIndex == AttackShapes.Num() - 1)
                {
                    const FVector BodyLocation = Attacker->GetActorLocation();
                    FROPHitCheckWorldShape InnerFrom = MakeInnerShape(StartShape, BodyLocation);

                    for (int32 Step = 0; Step < StepShapes.Num(); ++Step)
                    {
                        const FROPHitCheckWorldShape InnerShape = MakeInnerShape(StepShapes[Step], BodyLocation);

                        if (ROPHitCheck::QueryHurtbox(InnerShape, &InnerFrom, *Shapes, QueryHit))
                        {
                            // 같은 틱에 칼날도 닿았으면 칼날 쪽이 뽑히게 가장 늦은 시점으로 둠
                            QueryHit.SweepTime = 1.0f;
                            bQueryHit = true;

                            if (DebugLevel >= 1)
                            {
                                ROPHitCheck::DrawShape(World, InnerShape, FColor::Orange, 1.0f);

                                UE_LOG(LogROPAbility, Log, TEXT("HitTrace Inner : %s -> %s (Bone : %s, Step : %d / %d)"),
                                    *GetNameSafe(Attacker), *GetNameSafe(Target), *QueryHit.BoneName.ToString(), Step + 1, StepShapes.Num());
                            }

                            break;
                        }

                        InnerFrom = InnerShape;
                    }
                }

                if (bQueryHit)
                {
                    // 무적 : 회피 무적 / 일반 무적이면 후보에서 뺌 (기록하지 않음 -> 무적이 끝나면 같은 구간에서 다시 맞을 수 있음)
                    const TCHAR* InvulnerableReason = nullptr;
                    if (ROPHitTarget::IsTargetInvulnerable(Target, Window.SkillHitRow, InvulnerableReason))
                    {
                        if (DebugLevel >= 1)
                        {
                            DrawDebugPoint(World, QueryHit.ImpactPoint, 12.0f, FColor::Purple, false, 1.0f);

                            UE_LOG(LogROPAbility, Log, TEXT("HitTrace Dodged : %s -> %s (Bone : %s, Reason : %s)"),
                                *GetNameSafe(Attacker), *GetNameSafe(Target), *QueryHit.BoneName.ToString(), InvulnerableReason);
                        }

                        continue;
                    }

                    // 벽 차단 : 막히면 후보에서 뺌 (기록하지 않음 -> 벽에서 벗어나면 같은 구간에서 다시 맞을 수 있음)
                    FHitResult BlockHit;
                    if (bCheckOcclusion && ROPHitTarget::IsBlockedByWall(World, Attacker->GetActorLocation(), QueryHit.ImpactPoint, Attacker, Target, BlockHit))
                    {
                        if (DebugLevel >= 1)
                        {
                            DrawDebugLine(World, Attacker->GetActorLocation(), BlockHit.ImpactPoint, FColor::Orange, false, 1.0f);
                            DrawDebugPoint(World, BlockHit.ImpactPoint, 12.0f, FColor::Orange, false, 1.0f);

                            UE_LOG(LogROPAbility, Log, TEXT("HitTrace Blocked : %s -> %s (Bone : %s, Blocker : %s)"),
                                *GetNameSafe(Attacker), *GetNameSafe(Target), *QueryHit.BoneName.ToString(),
                                *GetNameSafe(BlockHit.GetActor()));
                        }

                        continue;
                    }

                    FPendingHit& Pending = PendingHits.AddDefaulted_GetRef();
                    Pending.WindowIndex = WindowIndex;
                    Pending.Target = Target;
                    Pending.Hurtbox = Hurtbox;
                    Pending.QueryHit = QueryHit;
                    Pending.AttackMove = LastShape ? (Shape.Center - LastShape->Center) : FVector::ZeroVector;
                }
            }

            if (DebugLevel >= 1)
            {
                ROPHitCheck::DrawShape(World, Shape, FColor::Red, 0.0f);
            }

            // 서브스텝 중간 도형 (파랑)
            if (DebugLevel >= 2)
            {
                for (int32 Step = 0; Step + 1 < StepShapes.Num(); ++Step)
                {
                    ROPHitCheck::DrawShape(World, StepShapes[Step], FColor(40, 120, 255), 0.0f);
                }
            }
        }

        Window.PrevShapes = AttackShapes;
        Window.PrevPosition = CurrentPosition;
        Window.PrevComponentTransform = Mesh->GetComponentTransform();
    }

    if (PendingHits.IsEmpty())
    {
        return;
    }

    // 3. 같은 (그룹, 대상)끼리 하나만 남김 : priority 작은 숫자 -> 같으면 먼저 닿은 것(SweepTime) -> 그룹 0은 구간마다 따로
    TArray<int32> Selected;

    for (int32 PendingIndex = 0; PendingIndex < PendingHits.Num(); ++PendingIndex)
    {
        const FPendingHit& Candidate = PendingHits[PendingIndex];
        const UROPAnimNotifyState_HitCheckBase* CandidateNotify = ActiveWindows[Candidate.WindowIndex].Notify.Get();

        int32* Existing = Selected.FindByPredicate([this, &PendingHits, &Candidate, CandidateNotify](int32 SelectedIndex)
            {
                const FPendingHit& Other = PendingHits[SelectedIndex];
                if (Other.Target != Candidate.Target)
                {
                    return false;
                }

                const UROPAnimNotifyState_HitCheckBase* OtherNotify = ActiveWindows[Other.WindowIndex].Notify.Get();
                if (CandidateNotify->HitGroup <= 0 || OtherNotify->HitGroup <= 0)
                {
                    return Other.WindowIndex == Candidate.WindowIndex;
                }

                return OtherNotify->HitGroup == CandidateNotify->HitGroup;
            });

        if (nullptr == Existing)
        {
            Selected.Add(PendingIndex);
            continue;
        }

        const FPendingHit& Current = PendingHits[*Existing];
        const UROPAnimNotifyState_HitCheckBase* CurrentNotify = ActiveWindows[Current.WindowIndex].Notify.Get();

        const bool bHigherPriority = CandidateNotify->HitPriority < CurrentNotify->HitPriority;
        const bool bSamePriorityEarlier = CandidateNotify->HitPriority == CurrentNotify->HitPriority
            && Candidate.QueryHit.SweepTime < Current.QueryHit.SweepTime;

        if (bHigherPriority || bSamePriorityEarlier)
        {
            *Existing = PendingIndex;
        }
    }

    // 4. 기록 -> 결과 생성 (알림 도중 어빌리티가 끝나 태스크가 정리될 수 있으므로 알림은 맨 마지막에 모아서)
    TArray<TPair<FROPHitResult, const FROPSkillHitRow*>> Results;

    for (const int32 PendingIndex : Selected)
    {
        const FPendingHit& Pending = PendingHits[PendingIndex];
        const FActiveWindow& Window = ActiveWindows[Pending.WindowIndex];
        AActor* Target = Pending.Target.Get();
        if (nullptr == Target)
        {
            continue;
        }

        // 닫히면서 기록이 지워진 구간은 이번이 마지막 판정 -> 새로 기록하면 다음 구간을 막으므로 남기지 않음
        if (false == Window.bRecordsClosed)
        {
            RecordHit(Window, Target, Now);
        }

        Results.Emplace(MakeHitResult(Window, Pending, Now), Window.SkillHitRow);

        if (DebugLevel >= 1)
        {
            DrawDebugPoint(World, Pending.QueryHit.ImpactPoint, 12.0f, FColor::Yellow, false, 1.0f);

            const FROPHitResult& NewResult = Results.Last().Key;
            const EROPHitDirectionBasis RowBasis = Window.SkillHitRow ? Window.SkillHitRow->HitDirectionBasis : EROPHitDirectionBasis::Attacker;

            UE_LOG(LogROPAbility, Log, TEXT("HitTrace : %s -> %s (Bone : %s, Row : %s, Group : %d, Priority : %d, Dir : %s (%.2f, %.2f), Basis : %s%s)"),
                *GetNameSafe(Attacker), *GetNameSafe(Target), *Pending.QueryHit.BoneName.ToString(),
                *Window.Notify->SkillHitRowName.ToString(), Window.Notify->HitGroup, Window.Notify->HitPriority,
                *StaticEnum<ELOPDirection>()->GetNameStringByValue(static_cast<int64>(NewResult.HitDirection)),
                NewResult.HitDirectionLocal.X, NewResult.HitDirectionLocal.Y,
                *StaticEnum<EROPHitDirectionBasis>()->GetNameStringByValue(static_cast<int64>(NewResult.HitDirectionBasis)),
                RowBasis != NewResult.HitDirectionBasis ? TEXT(" (Fallback)") : TEXT(""));
        }
    }

    for (const TPair<FROPHitResult, const FROPSkillHitRow*>& Result : Results)
    {
        if (IsFinished())
        {
            break;
        }

        OnHit.Broadcast(Result.Key, Result.Value);
    }
}

void UROPAbilityTask_HitTrace::OnDestroy(bool bInOwnerFinished)
{
    if (UAbilitySystemComponent* ASC = AbilitySystemComponent.Get())
    {
        ASC->RemoveGameplayEventTagContainerDelegate(FGameplayTagContainer(ROPGameplayTags::Event_HitCheck), HitCheckEventHandle);
    }

    HitCheckEventHandle.Reset();
    ActiveWindows.Reset();
    HitRecords.Reset();
    RepulseCheck = FRepulseCheck();
    OnHit.Clear();

    Super::OnDestroy(bInOwnerFinished);
}

#pragma region[Window]
void UROPAbilityTask_HitTrace::OnHitCheckEvent(FGameplayTag EventTag, const FGameplayEventData* Payload)
{
    if (nullptr == Payload)
    {
        return;
    }

    if (EventTag == ROPGameplayTags::Event_HitCheck_Repulse)
    {
        StartRepulseCheck(Cast<UROPAnimNotifyState_Repulse>(Payload->OptionalObject.Get()), Payload->EventMagnitude);
        return;
    }

    const UROPAnimNotifyState_HitCheckBase* Notify = Cast<UROPAnimNotifyState_HitCheckBase>(Payload->OptionalObject.Get());
    const USkeletalMeshComponent* Mesh = Cast<USkeletalMeshComponent>(Payload->OptionalObject2.Get());
    if (nullptr == Notify || nullptr == Mesh)
    {
        return;
    }

    if (EventTag == ROPGameplayTags::Event_HitCheck_Open)
    {
        OpenWindow(Notify, Mesh);
    }
    else if (EventTag == ROPGameplayTags::Event_HitCheck_Close)
    {
        CloseWindow(Notify, Mesh);
    }
}

void UROPAbilityTask_HitTrace::OpenWindow(const UROPAnimNotifyState_HitCheckBase* Notify, const USkeletalMeshComponent* Mesh)
{
    // 자기 아바타의 메시만
    if (Mesh->GetOwner() != GetAvatarActor())
    {
        return;
    }

    // 이 어빌리티가 재생 중인 몽타주의 노티파이만 (공용 피격 몽타주 등 다른 몽타주의 판정은 버림)
    const UAnimMontage* NotifyMontage = Notify->GetTypedOuter<UAnimMontage>();
    const UAnimMontage* CurrentMontage = Ability ? Ability->GetCurrentMontage() : nullptr;
    if (nullptr != CurrentMontage && NotifyMontage != CurrentMontage)
    {
        return;
    }

    // 이전 몽타주의 남은 구간을 먼저 닫음 -> 같은 그룹 번호를 쓰는 다음 공격이 이전 히트 기록에 막히지 않게
    CloseStaleWindows();

    // 같은 구간이 이미 열려 있으면 닫고 새로 연다
    const bool bAlreadyOpen = ActiveWindows.ContainsByPredicate([Notify, Mesh](const FActiveWindow& Window)
        {
            return false == Window.bClosing && Window.Notify.Get() == Notify && Window.Mesh.Get() == Mesh;
        });

    if (bAlreadyOpen)
    {
        if (CVarROPHitTraceDebug.GetValueOnGameThread() >= 1)   // 파일에서 쓰는 HitTrace CVar 변수 이름으로
        {
            UE_LOG(LogROPAbility, Log, TEXT("HitTrace Reopen : %s (Row : %s, Montage : %s)"),
                *GetNameSafe(GetAvatarActor()), *Notify->SkillHitRowName.ToString(), *GetNameSafe(NotifyMontage));
        }
        CloseWindow(Notify, Mesh, true);
    }

    FActiveWindow& Window = ActiveWindows.AddDefaulted_GetRef();
    Window.Notify = Notify;
    Window.Mesh = Mesh;
    Window.WindowId = NextWindowId++;
    Window.MontageInstanceId = FindLatestMontageInstanceId(Mesh, NotifyMontage);

    // 노티파이의 시작/끝 위치 -> 첫 틱 이전과 마지막 틱 이후의 이동분까지 판정할 때 사용
    if (nullptr != NotifyMontage)
    {
        for (const FAnimNotifyEvent& NotifyEvent : NotifyMontage->Notifies)
        {
            if (NotifyEvent.NotifyStateClass.Get() == Notify)
            {
                Window.StartPosition = NotifyEvent.GetTriggerTime();
                Window.EndPosition = NotifyEvent.GetEndTriggerTime();
                break;
            }
        }
    }

    // 히트 데이터 행은 구간 시작 때 한 번만 찾음 (히트마다 찾지 않음, 테이블은 서브시스템이 붙잡고 있어 포인터 보관 가능)
    const UROPSkillHitSubsystem* SkillHitSubsystem = UROPSkillHitSubsystem::Get(GetAvatarActor());
    Window.SkillHitRow = SkillHitSubsystem ? SkillHitSubsystem->FindSkillHitRow(Notify->SkillHitRowName) : nullptr;
    if (nullptr == Window.SkillHitRow && false == Notify->SkillHitRowName.IsNone())
    {
        UE_LOG(LogROPAbility, Warning, TEXT("HitTrace : skill hit row not found (%s, Montage : %s)"),
            *Notify->SkillHitRowName.ToString(), *GetNameSafe(NotifyMontage));
    }

    // 상대 팀을 맞히지 않는 히트(자기 판정 등) : 구간은 열되 판정하지 않음 (스태미나용 알림은 그대로)
    Window.bHitsOpponent = ROPHitTarget::CanHitOpponent(Window.SkillHitRow);
    if (false == Window.bHitsOpponent && CVarROPHitTraceDebug.GetValueOnGameThread() >= 1)
    {
        UE_LOG(LogROPAbility, Log, TEXT("HitTrace Window Skip : %s (Row : %s, HostileType : %s)"),
            *GetNameSafe(GetAvatarActor()), *Notify->SkillHitRowName.ToString(),
            *StaticEnum<EROPHitHostileType>()->GetNameStringByValue(static_cast<int64>(Window.SkillHitRow->HostileType)));
    }

    /* Hit감지 구간이 열렸음을 알림(ComboAbility에서 이를 수신받아 스태미너 Cost 실행) */
    if (ShouldBroadcastAbilityTaskDelegates())
    {
        OnWindowOpened.Broadcast(Notify->HitIndex, Window.SkillHitRow);
    }
}

void UROPAbilityTask_HitTrace::CloseWindow(const UROPAnimNotifyState_HitCheckBase* Notify, const USkeletalMeshComponent* Mesh, bool bImmediate)
{
    const int32 WindowIndex = ActiveWindows.IndexOfByPredicate([Notify, Mesh](const FActiveWindow& Window)
        {
            return false == Window.bClosing && Window.Notify.Get() == Notify && Window.Mesh.Get() == Mesh;
        });
    if (INDEX_NONE == WindowIndex)
    {
        return;
    }

    ActiveWindows[WindowIndex].bClosing = true;

    const int32 ClosedWindowId = ActiveWindows[WindowIndex].WindowId;
    const int32 ClosedGroup = Notify->HitGroup;

    // 그룹 0 : 이 구간의 기록 삭제
    // 그룹 1 이상 : 같은 그룹의 구간이 모두 닫혔을 때만 기록 삭제 (닫힘 표시된 구간은 닫힌 것으로 봄)
    const bool bGroupStillOpen = ClosedGroup > 0 && ActiveWindows.ContainsByPredicate([ClosedGroup](const FActiveWindow& Window)
        {
            const UROPAnimNotifyState_HitCheckBase* OpenNotify = Window.Notify.Get();
            return false == Window.bClosing && nullptr != OpenNotify && OpenNotify->HitGroup == ClosedGroup;
        });

    if (false == bGroupStillOpen)
    {
        auto IsClosedRecord = [ClosedGroup, ClosedWindowId](const FHitRecord& Record)
            {
                return ClosedGroup > 0 ? Record.HitGroup == ClosedGroup : (Record.HitGroup <= 0 && Record.WindowId == ClosedWindowId);
            };

        // 마지막 판정이 남은 구간이 이미 때린 대상을 다시 때리지 않게 대상만 옮겨 둠
        TArray<TWeakObjectPtr<AActor>> ClosedTargets;
        for (const FHitRecord& Record : HitRecords)
        {
            if (IsClosedRecord(Record))
            {
                ClosedTargets.Add(Record.Target);
            }
        }

        for (FActiveWindow& Window : ActiveWindows)
        {
            const UROPAnimNotifyState_HitCheckBase* WindowNotify = Window.Notify.Get();
            const bool bSameGroup = ClosedGroup > 0 && nullptr != WindowNotify && WindowNotify->HitGroup == ClosedGroup;

            if (Window.bClosing && false == Window.bRecordsClosed && (Window.WindowId == ClosedWindowId || bSameGroup))
            {
                Window.bRecordsClosed = true;
                Window.ClosedTargets = ClosedTargets;
            }
        }

        HitRecords.RemoveAllSwap(IsClosedRecord);
    }

    if (bImmediate)
    {
        ActiveWindows.RemoveAtSwap(WindowIndex);
    }
}

void UROPAbilityTask_HitTrace::CloseStaleWindows()
{
    // 닫으면서 배열이 바뀌므로 뒤에서부터
    for (int32 Index = ActiveWindows.Num() - 1; Index >= 0; --Index)
    {
        if (false == IsWindowStale(ActiveWindows[Index]))
        {
            continue;
        }

        const UROPAnimNotifyState_HitCheckBase* Notify = ActiveWindows[Index].Notify.Get();
        const USkeletalMeshComponent* Mesh = ActiveWindows[Index].Mesh.Get();
        if (nullptr == Notify || nullptr == Mesh || ActiveWindows[Index].bClosing)
        {
            ActiveWindows.RemoveAtSwap(Index);
            continue;
        }

        if (CVarROPHitTraceDebug.GetValueOnGameThread() >= 1)
        {
            UE_LOG(LogROPAbility, Log, TEXT("HitTrace Close Stale : %s (Row : %s, Montage : %s)"),
                *GetNameSafe(GetAvatarActor()), *Notify->SkillHitRowName.ToString(),
                *GetNameSafe(Notify->GetTypedOuter<UAnimMontage>()));
        }

        // 히트 기록 정리까지 같은함수로 진행
        CloseWindow(Notify, Mesh, true);
    }
}

void UROPAbilityTask_HitTrace::StartRepulseCheck(const UROPAnimNotifyState_Repulse* Notify, float CheckTime)
{
    const UWorld* World = GetWorld();
    if (nullptr == Notify || nullptr == World)
    {
        return;
    }

    FRepulseCheck NewCheck;
    if (false == Notify->GetTracePoints(GetAvatarActor(), NewCheck.PrevStart, NewCheck.PrevEnd))
    {
        if (CVarROPHitTraceDebug.GetValueOnGameThread() >= 1)
        {
            UE_LOG(LogROPAbility, Log, TEXT("ObjectRepulse Skip : %s (No Weapon or Socket)"), *GetNameSafe(GetAvatarActor()));
        }
        return;
    }

    NewCheck.Notify = Notify;
    NewCheck.EndTime = World->GetTimeSeconds() + CheckTime;
    RepulseCheck = NewCheck;
}

bool UROPAbilityTask_HitTrace::TickRepulseCheck()
{
    const UROPAnimNotifyState_Repulse* Notify = RepulseCheck.Notify.Get();
    if (nullptr == Notify)
    {
        return false;
    }

    UWorld* World = GetWorld();
    AActor* Attacker = GetAvatarActor();
    const UAnimMontage* NotifyMontage = Notify->GetTypedOuter<UAnimMontage>();
    const UAnimMontage* CurrentMontage = Ability ? Ability->GetCurrentMontage() : nullptr;

    // 다음 공격으로 넘어갔거나 무기가 없어졌으면 그만
    FVector Start = FVector::ZeroVector;
    FVector End = FVector::ZeroVector;
    if (nullptr == World || nullptr == Attacker
        || (nullptr != CurrentMontage && NotifyMontage != CurrentMontage)
        || false == Notify->GetTracePoints(Attacker, Start, End))
    {
        RepulseCheck = FRepulseCheck();
        return false;
    }

    const bool bDebug = CVarROPHitTraceDebug.GetValueOnGameThread() >= 1;

    // 이동 거리 20cm마다 한 칸 (최대 12칸)
    constexpr double StepLength = 20.0;
    constexpr int32 MaxStepCount = 12;
    const double MoveDistance = FMath::Max(FVector::Dist(RepulseCheck.PrevStart, Start), FVector::Dist(RepulseCheck.PrevEnd, End));
    const int32 StepCount = FMath::Clamp(FMath::CeilToInt32(MoveDistance / StepLength), 1, MaxStepCount);

    for (int32 Step = 1; Step <= StepCount; ++Step)
    {
        const double Alpha = static_cast<double>(Step) / StepCount;
        const FVector StepStart = FMath::Lerp(RepulseCheck.PrevStart, Start, Alpha);
        const FVector StepEnd = FMath::Lerp(RepulseCheck.PrevEnd, End, Alpha);

        FHitResult Hit;
        const bool bHit = Notify->TraceObject(Attacker, StepStart, StepEnd, Hit);

        if (bDebug)
        {
            DrawDebugLine(World, StepStart, StepEnd, bHit ? FColor::Red : FColor::Cyan, false, 2.0f, 0, 1.0f);
        }

        if (false == bHit)
        {
            continue;
        }

        if (bDebug)
        {
            DrawDebugPoint(World, Hit.ImpactPoint, 12.0f, FColor::Red, false, 2.0f);
            UE_LOG(LogROPAbility, Log, TEXT("ObjectRepulse : %s (Anim : %s, Hit : Yes, Object : %s, Component : %s, NormalZ : %.2f, Step : %d / %d)"),
                *GetNameSafe(Attacker), *GetNameSafe(NotifyMontage), *GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent()),
                Hit.ImpactNormal.Z, Step, StepCount);
        }

        // 이벤트를 보내면 이 태스크가 끝날 수 있으므로 먼저 비움
        RepulseCheck = FRepulseCheck();
        UROPGA_HitReact::SendObjectRepulseEvent(Attacker, Hit.GetActor());
        return true;
    }

    RepulseCheck.PrevStart = Start;
    RepulseCheck.PrevEnd = End;

    // (임시) Repulse 노티파이 구간에서만 검사 (원작 노티파이 길이 0.033초). 구간이 한 틱보다 짧아도 위에서 한 번은 검사함
    // 공격 판정 구간이 끝날 때까지 검사하려면 조건에 추가 : && ActiveWindows.IsEmpty()
    if (World->GetTimeSeconds() >= RepulseCheck.EndTime)
    {
        if (bDebug)
        {
            UE_LOG(LogROPAbility, Log, TEXT("ObjectRepulse : %s (Anim : %s, Hit : No)"), *GetNameSafe(Attacker), *GetNameSafe(NotifyMontage));
        }
        RepulseCheck = FRepulseCheck();
    }

    return false;
}

bool UROPAbilityTask_HitTrace::IsWindowStale(const FActiveWindow& Window)
{
    // 노티파이나 메시가 사라짐
    const USkeletalMeshComponent* Mesh = Window.Mesh.Get();
    if (false == Window.Notify.IsValid() || nullptr == Mesh)
    {
        return true;
    }

    // 몽타주가 연 구간이 아니면 Close 신호를 기다림
    if (INDEX_NONE == Window.MontageInstanceId)
    {
        return false;
    }

    // 재생이 끝남
    UAnimInstance* AnimInstance = Mesh->GetAnimInstance();
    const FAnimMontageInstance* Instance = AnimInstance ? AnimInstance->GetMontageInstanceForID(Window.MontageInstanceId) : nullptr;
    if (nullptr == Instance || nullptr == Instance->Montage)
    {
        return true;
    }

    if (Instance->IsActive())
    {
        return false;
    }

    // 블렌드 아웃 중 : 같은 슬롯 그룹의 다른 몽타주에 밀려났을 때만 닫음
    // (IsNotifyMontageInstanceActive와 같은 기준 -> 노티파이가 Close를 보내지 않는 경우와 일치)
    const FName GroupName = Instance->Montage->GetGroupName();
    for (const FAnimMontageInstance* Other : AnimInstance->MontageInstances)
    {
        if (nullptr != Other && Other != Instance && Other->IsActive() && nullptr != Other->Montage && Other->Montage->GetGroupName() == GroupName)
        {
            return true;
        }
    }

    return false;
}
#pragma endregion

/*
#pragma region[Trace]
UROPHurtboxComponent* UROPAbilityTask_HitTrace::GetHittableHurtbox(AActor* Target) const
{
    const AActor* Attacker = GetAvatarActor();
    if (nullptr == Target || Target == Attacker)
    {
        return nullptr;
    }

    // 같은 팀 제외 (플레이어·몬스터 모두 IGenericTeamAgentInterface 구현)
    const IGenericTeamAgentInterface* AttackerTeam = Cast<IGenericTeamAgentInterface>(Attacker);
    const IGenericTeamAgentInterface* TargetTeam = Cast<IGenericTeamAgentInterface>(Target);
    if (nullptr != AttackerTeam && nullptr != TargetTeam && AttackerTeam->GetGenericTeamId() == TargetTeam->GetGenericTeamId())
    {
        return nullptr;
    }

    // ASC가 없으면 제외 (NPC, PlayerState 연결 전)
    const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
    if (nullptr == TargetASC)
    {
        return nullptr;
    }

    // 사망 / 기절 제외
    if (TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Dead))
    {
        return nullptr;
    }

    if (bIgnoreDownedTargets && TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed))
    {
        return nullptr;
    }

    // Hurtbox가 없거나 꺼져 있으면 제외
    UROPHurtboxComponent* Hurtbox = Target->FindComponentByClass<UROPHurtboxComponent>();
    if (nullptr == Hurtbox || false == Hurtbox->IsHurtboxEnabled())
    {
        return nullptr;
    }

    return Hurtbox;
}

bool UROPAbilityTask_HitTrace::IsBlockedByWall(const AActor* Attacker, const AActor* Target, const FVector& HitPoint, FHitResult& OutBlockHit) const
{
    UWorld* World = GetWorld();
    if (nullptr == World || nullptr == Attacker)
    {
        return false;
    }

    // 시작점 : 공격자 캡슐 중심
    const FVector Start = Attacker->GetActorLocation();

    // 공격자, 공격자에 붙은 액터, 목표는 처음부터 제외
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ROPHitTraceOcclusion), false, Attacker);
    TArray<AActor*> AttachedActors;
    Attacker->GetAttachedActors(AttachedActors, true, true);
    Params.AddIgnoredActors(AttachedActors);
    Params.AddIgnoredActor(Target);

    // 게임에서 보이지 않는 콜리전(Blocking Volume, 숨긴 프록시 등)은 막지 않음
    constexpr int32 MaxRetrace = 4;

    for (int32 Attempt = 0; Attempt <= MaxRetrace; ++Attempt)
    {
        if (false == World->LineTraceSingleByChannel(OutBlockHit, Start, HitPoint, ROPCollision::TargetOcclusion, Params))
        {
            return false;
        }

        UPrimitiveComponent* HitComponent = OutBlockHit.GetComponent();
        const AActor* HitActor = OutBlockHit.GetActor();
        const bool bHiddenBlocker =
            (nullptr != HitComponent && (false == HitComponent->IsVisible() || HitComponent->bHiddenInGame)) ||
            (nullptr != HitActor && HitActor->IsHidden());

        if (false == bHiddenBlocker || nullptr == HitComponent)
        {
            return true;
        }

        Params.AddIgnoredComponent(HitComponent);
    }

    return false;
}

bool UROPAbilityTask_HitTrace::IsTargetInvulnerable(const AActor* Target, const FROPSkillHitRow* SkillHitRow, const TCHAR*& OutReason) const
{
    OutReason = nullptr;

    const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
    if (nullptr == TargetASC || false == TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Invulnerable))
    {
        return false;
    }

    // 히트 데이터가 없으면 무시 플래그 없음으로 봄
    const bool bIgnoreDodge = (nullptr != SkillHitRow) && SkillHitRow->ShouldIgnoreDodge();
    const bool bIgnoreInvincible = (nullptr != SkillHitRow) && SkillHitRow->bIgnoreInvincible;

    // 회피 무적 (회피 몽타주의 Defense Window 구간)
    if (false == bIgnoreDodge && TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Invulnerable_Dodge))
    {
        OutReason = TEXT("Dodge");
        return true;
    }

    // 그 외의 무적
    if (false == bIgnoreInvincible)
    {
        for (const FGameplayTag& OwnedTag : TargetASC->GetOwnedGameplayTags())
        {
            if (OwnedTag.MatchesTag(ROPGameplayTags::State_Invulnerable) && false == OwnedTag.MatchesTag(ROPGameplayTags::State_Invulnerable_Dodge))
            {
                OutReason = TEXT("Invincible");
                return true;
            }
        }
    }

    return false;
}
#pragma endregion
//*/

#pragma region[Hit Record]
bool UROPAbilityTask_HitTrace::CanHitAgain(const FActiveWindow& Window, const AActor* Target, double Now) const
{
    const UROPAnimNotifyState_HitCheckBase* Notify = Window.Notify.Get();
    if (nullptr == Notify)
    {
        return false;
    }

    // 닫히면서 기록이 지워진 구간의 마지막 판정 : 아직 안 맞은 대상만
    if (Window.bRecordsClosed)
    {
        return false == Window.ClosedTargets.ContainsByPredicate([Target](const TWeakObjectPtr<AActor>& ClosedTarget)
            {
                return ClosedTarget.Get() == Target;
            });
    }

    const int32 RecordIndex = FindHitRecordIndex(Notify->HitGroup, Window.WindowId, Target);
    if (INDEX_NONE == RecordIndex)
    {
        return true;
    }

    const FHitRecord& Record = HitRecords[RecordIndex];

    // 다단 히트가 아니면 한 번만
    const float TickInterval = Notify->GetTickInterval();
    if (TickInterval <= 0.0f)
    {
        return false;
    }

    // 최대 횟수 (0 = 제한 없음)
    const int32 MaxCount = Notify->GetTickIntervalMaxCount();
    if (MaxCount > 0 && Record.HitCount >= MaxCount)
    {
        return false;
    }

    return Now - Record.LastHitTime >= TickInterval;
}

void UROPAbilityTask_HitTrace::RecordHit(const FActiveWindow& Window, AActor* Target, double Now)
{
    const UROPAnimNotifyState_HitCheckBase* Notify = Window.Notify.Get();
    const int32 HitGroup = Notify ? Notify->HitGroup : 0;

    const int32 RecordIndex = FindHitRecordIndex(HitGroup, Window.WindowId, Target);
    FHitRecord& Record = (INDEX_NONE != RecordIndex) ? HitRecords[RecordIndex] : HitRecords.AddDefaulted_GetRef();
    if (INDEX_NONE == RecordIndex)
    {
        Record.HitGroup = HitGroup;
        Record.WindowId = Window.WindowId;
        Record.Target = Target;
    }

    Record.LastHitTime = Now;
    ++Record.HitCount;
}

int32 UROPAbilityTask_HitTrace::FindHitRecordIndex(int32 HitGroup, int32 WindowId, const AActor* Target) const
{
    for (int32 Index = 0; Index < HitRecords.Num(); ++Index)
    {
        const FHitRecord& Record = HitRecords[Index];

        // 다른 대상
        if (Record.Target.Get() != Target)
        {
            continue;
        }

        // 그룹 0 : 같은 구간의 기록
        if (HitGroup <= 0)
        {
            if (Record.HitGroup <= 0 && Record.WindowId == WindowId)
            {
                return Index;
            }

            continue;
        }

        // 그룹 1 이상 : 같은 그룹의 기록
        if (Record.HitGroup == HitGroup)
        {
            return Index;
        }
    }

    return INDEX_NONE;
}

FROPHitResult UROPAbilityTask_HitTrace::MakeHitResult(const FActiveWindow& Window, const FPendingHit& PendingHit, double Now) const
{
    const UROPAnimNotifyState_HitCheckBase* Notify = Window.Notify.Get();
    AActor* Target = PendingHit.Target.Get();

    FROPHitResult HitResult;

    // 판정 결과 : 맞은 Bone, 위치, 방향, Sweep 진행률
    HitResult.SetFromQueryHit(PendingHit.QueryHit);

    HitResult.Target = Target;
    HitResult.Attacker = GetAvatarActor();
    HitResult.TargetTransform = Target ? Target->GetActorTransform() : FTransform::Identity;
    HitResult.HitServerTime = Now;

    // 노티파이 값
    if (nullptr != Notify)
    {
        HitResult.SkillHitRowName = Notify->SkillHitRowName;
        HitResult.HitIndex = Notify->HitIndex;
        HitResult.HitGroup = Notify->HitGroup;
        HitResult.HitPriority = Notify->HitPriority;
    }
    HitResult.HitWindowId = Window.WindowId;

    // 부위
    ROPHitTarget::SetHitZone(HitResult, PendingHit.Hurtbox.Get());

    // 피격 방향 : 히트 데이터의 기준 (행이 없으면 공격자 위치)
    if (nullptr != Target)
    {
        const FVector TargetLocation = HitResult.TargetTransform.GetLocation();
        const EROPHitDirectionBasis Basis = Window.SkillHitRow ? Window.SkillHitRow->HitDirectionBasis : EROPHitDirectionBasis::Attacker;

        // 맞는 캐릭터 기준으로 공격이 들어온 쪽
        FVector DirectionToAttack = FVector::ZeroVector;

        switch (Basis)
        {
        case EROPHitDirectionBasis::SwingDirection:
            // 도형이 움직인 방향의 반대 = 공격이 들어온 쪽 (왼쪽 -> 오른쪽으로 휘두르면 왼쪽)
            DirectionToAttack = -PendingHit.AttackMove;
            break;

        case EROPHitDirectionBasis::HitPosition:
            // 맞는 캐릭터 중심 -> 맞은 지점
            DirectionToAttack = HitResult.ImpactPoint - TargetLocation;
            break;

        default:
            break;
        }

        const AActor* Attacker = HitResult.Attacker.Get();
        ROPHitTarget::SetHitDirection(HitResult, Basis, DirectionToAttack, Attacker ? Attacker->GetActorLocation() : TargetLocation);
    }

    return HitResult;
}
#pragma endregion