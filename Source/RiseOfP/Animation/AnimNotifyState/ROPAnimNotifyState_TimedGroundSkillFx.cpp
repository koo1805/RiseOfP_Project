// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPAnimNotifyState_TimedGroundSkillFx.h"
#include <Data/Surface/ROPSurfaceSettings.h>

#include <Components/SkeletalMeshComponent.h>
#include <DrawDebugHelpers.h>
#include <Engine/World.h>
#include <NiagaraComponent.h>
#include <NiagaraFunctionLibrary.h>
#include <NiagaraSystem.h>
#include <PhysicalMaterials/PhysicalMaterial.h>

UROPAnimNotifyState_TimedGroundSkillFx::UROPAnimNotifyState_TimedGroundSkillFx()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(200, 120, 90, 255);
#endif
}

FString UROPAnimNotifyState_TimedGroundSkillFx::GetNotifyName_Implementation() const
{
    FString Names;
    for (const FROPGroundSkillFx& Fx : FXList)
    {
        if (Fx.Niagara)
        {
            Names += (Names.IsEmpty() ? TEXT("") : TEXT(" / ")) + Fx.Niagara->GetName();
        }
    }
    return Names.IsEmpty() ? TEXT("Timed Ground Skill Fx (ROP)") : TEXT("Ground: ") + Names;
}

bool UROPAnimNotifyState_TimedGroundSkillFx::FindGround(const USkeletalMeshComponent* MeshComp, FVector& OutLocation, FQuat& OutRotation, EPhysicalSurface& OutSurface) const
{
    const UWorld* World = MeshComp->GetWorld();
    if (!World)
    {
        return false;
    }
    const FTransform Socket = (SocketName.IsNone() || !MeshComp->DoesSocketExist(SocketName))
        ? MeshComp->GetComponentTransform() : MeshComp->GetSocketTransform(SocketName);
    // 이동 Offset의 기준 회전: 절대 회전이면 캐릭터가 보는 방향(yaw만), 아니면 소켓 회전
    const FQuat MoveBasis = bUseAbsoluteRotation
        ? FRotator(0.f, MeshComp->GetComponentRotation().Yaw, 0.f).Quaternion() : Socket.GetRotation();
    const FVector Move = MoveBasis.RotateVector(Offset.GetTranslation());
    OutRotation = bUseAbsoluteRotation ? Offset.GetRotation() : Socket.GetRotation() * Offset.GetRotation();

    FVector Base = Socket.GetLocation();
    if (!bApplyOffsetAfterFindGround)
    {
        Base += Move;
    }

    if (World->IsPreviewWorld())
    {
        // 애니메이션 에디터 미리보기에는 바닥 콜리전이 없다 → 지정한 표면으로, 컴포넌트 높이를 바닥으로 본다
        if (PreviewSurface == SurfaceType_Default)
        {
            return false;
        }
        OutSurface = PreviewSurface;
        OutLocation = FVector(Base.X, Base.Y, MeshComp->GetComponentLocation().Z);
        if (bApplyOffsetAfterFindGround)
        {
            OutLocation += Move;
        }
        return true;
    }

    const FVector Start = Base + FVector(0.f, 0.f, TraceUp);
    const FVector End = Base - FVector(0.f, 0.f, TraceDown);
    const UROPSurfaceSettings* Settings = GetDefault<UROPSurfaceSettings>();
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ROPGroundSkillFx), true, MeshComp->GetOwner());
    Params.bReturnPhysicalMaterial = true;

    FHitResult Hit;
    bool bHit = World->LineTraceSingleByChannel(Hit, Start, End, Settings->GroundTraceChannel, Params);
    // 유체 판(피 웅덩이)이 바닥과 같거나 위면 유체 표면을 쓴다 (발소리 노티파이와 같은 규칙)
    FHitResult FluidHit;
    if (World->LineTraceSingleByChannel(FluidHit, Start, End, Settings->FluidTraceChannel, Params)
        && (!bHit || FluidHit.Distance <= Hit.Distance + 1.f))
    {
        Hit = FluidHit;
        bHit = true;
    }
#if ENABLE_DRAW_DEBUG
    if (bDrawDebug)
    {
        DrawDebugLine(World, Start, bHit ? Hit.ImpactPoint : End, bHit ? FColor::Green : FColor::Red, false, 2.f);
    }
#endif
    if (!bHit)
    {
        return false;
    }
    OutSurface = UPhysicalMaterial::DetermineSurfaceType(Hit.PhysMaterial.Get());
    OutLocation = Hit.ImpactPoint;
    if (bApplyOffsetAfterFindGround)
    {
        OutLocation += Move;
    }
    return true;
}

void UROPAnimNotifyState_TimedGroundSkillFx::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
    if (!bEnabled || !MeshComp)
    {
        return;
    }
    FVector Location;
    FQuat Rotation;
    EPhysicalSurface Surface = SurfaceType_Default;
    if (!FindGround(MeshComp, Location, Rotation, Surface))
    {
        return;
    }
    auto HasSurfaceEntry = [this](EPhysicalSurface S) -> bool
    {
        return FXList.ContainsByPredicate([S](const FROPGroundSkillFx& Item)
        {
            return Item.PhysicalSurface == S;
        });
    };

    // 원작 FXList의 E_NONE(SurfaceType_Default)은 다른 표면에 해당하지 않을 때 쓰는 기본 항목이다.
    // 또한 E_DEEPSNOW(24)인데 목록에 E_SNOW(7)만 있는 몬스터(식인곰 등)는 E_SNOW로 폴백한다.
    EPhysicalSurface TargetSurface = Surface;
    if (!HasSurfaceEntry(TargetSurface))
    {
        constexpr EPhysicalSurface SnowSurface = SurfaceType7;
        constexpr EPhysicalSurface DeepSnowSurface = SurfaceType24;
        if (TargetSurface == DeepSnowSurface && HasSurfaceEntry(SnowSurface))
        {
            TargetSurface = SnowSurface;
        }
        else
        {
            TargetSurface = SurfaceType_Default;
        }
    }

    for (const FROPGroundSkillFx& Fx : FXList)
    {
        if (Fx.PhysicalSurface != TargetSurface || !Fx.Niagara)
        {
            continue;
        }
        UNiagaraComponent* Comp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(MeshComp->GetWorld(), Fx.Niagara, Location,
            Rotation.Rotator(), FVector::OneVector, true, false);
        if (!Comp)
        {
            continue;
        }
        for (const TPair<FName, float>& It : Fx.ScalarParameters)
        {
            Comp->SetFloatParameter(It.Key, It.Value);
        }
        for (const TPair<FName, FVector2D>& It : Fx.Vector2Parameters)
        {
            Comp->SetVariableVec2(It.Key, It.Value);
        }
        for (const TPair<FName, FVector>& It : Fx.Vector3Parameters)
        {
            Comp->SetVectorParameter(It.Key, It.Value);
        }
        Comp->Activate(true);
        // 단발 지면 FX(원작 LAnimNotify_PlayGroundSkillFx → 임포터가 1/30초 구간으로 변환)는 끝에서 끄지 않는다:
        // 첫 틱 전에 꺼지면 버스트가 안 나온다. 스스로 끝나는 시스템이라 그대로 둔다.
        // (엔진 UNiagaraSystem::IsLooping()은 항상 false라 시스템으로는 구분할 수 없다 → 구간 길이로 구분)
        constexpr float InstantDuration = 1.f / 30.f + 0.002f;
        if (TotalDuration > InstantDuration)
        {
            Active.FindOrAdd(MeshComp).Add(Comp);
        }
    }
}

void UROPAnimNotifyState_TimedGroundSkillFx::NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);
    if (!bRealTimeGround || !MeshComp)
    {
        return;
    }
    TArray<TWeakObjectPtr<UNiagaraComponent>>* List = Active.Find(MeshComp);
    if (!List || List->Num() == 0)
    {
        return;
    }
    FVector Location;
    FQuat Rotation;
    EPhysicalSurface Surface = SurfaceType_Default;
    if (!FindGround(MeshComp, Location, Rotation, Surface))
    {
        return;
    }
    for (const TWeakObjectPtr<UNiagaraComponent>& C : *List)
    {
        if (C.IsValid())
        {
            C->SetWorldLocationAndRotation(Location, Rotation);
        }
    }
}

void UROPAnimNotifyState_TimedGroundSkillFx::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);
    if (TArray<TWeakObjectPtr<UNiagaraComponent>>* List = Active.Find(MeshComp))
    {
        for (const TWeakObjectPtr<UNiagaraComponent>& C : *List)
        {
            if (C.IsValid())
            {
                // 새 입자 생성만 멈춘다(남은 입자는 수명대로 사라짐). 단발 FX는 NotifyBegin에서 목록에 넣지 않았다
                C->Deactivate();
            }
        }
        Active.Remove(MeshComp);
    }
}
