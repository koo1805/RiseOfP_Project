// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPAnimNotify_FootStep.h"
#include <Data/Surface/ROPSurfaceSettings.h>
#include <Data/Surface/ROPSurfaceStructs.h>
#include <Components/SkeletalMeshComponent.h>
#include <GameFramework/Pawn.h>
#include <GameFramework/Character.h>
#include <GameFramework/CharacterMovementComponent.h>
#include <GameFramework/PhysicsVolume.h>
#include <PhysicalMaterials/PhysicalMaterial.h>
#include <Kismet/GameplayStatics.h>
#include <Sound/SoundBase.h>
#include <DrawDebugHelpers.h>

UROPAnimNotify_FootStep::UROPAnimNotify_FootStep()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(120, 200, 255, 255);
#endif
}

FString UROPAnimNotify_FootStep::GetNotifyName_Implementation() const
{
    return FString::Printf(TEXT("FootStep %s"), *BoneName.ToString());
}

void UROPAnimNotify_FootStep::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::Notify(MeshComp, Animation, EventReference);

    if (MeshComp == nullptr)
    {
        return;
    }
    UWorld* World = MeshComp->GetWorld();
    if (World == nullptr)
    {
        return;
    }

    /* 공중(낙하 모드)에서는 발소리를 내지 않는다.
       낙하 몽타주 아래에서 이동 블렌드 스페이스가 계속 돌아 그 발소리 노티파이가 울린다 (2026-12-19, 바닥이 안 맞으면 기본 표면 소리가 났다) */
    if (const ACharacter* Character = Cast<ACharacter>(MeshComp->GetOwner()))
    {
        const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
        if (Movement && Movement->IsFalling())
        {
            return;
        }
    }

    const FVector FootLocation = (BoneName.IsNone() || MeshComp->GetBoneIndex(BoneName) == INDEX_NONE)
        ? MeshComp->GetComponentLocation() : MeshComp->GetSocketLocation(BoneName);
    const FVector Start = FootLocation + FVector(0.f, 0.f, TraceUp);
    const FVector End = FootLocation - FVector(0.f, 0.f, TraceDown);

    AActor* Owner = MeshComp->GetOwner();
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ROPFootStep), true, Owner);
    Params.bReturnPhysicalMaterial = true;

    const UROPSurfaceSettings* Settings = GetDefault<UROPSurfaceSettings>();

    /* 바닥(LIK 채널) */
    FHitResult Hit;
    bool bHit = World->LineTraceSingleByChannel(Hit, Start, End, Settings->GroundTraceChannel, Params);

    /* 유체 판(FluidTrace 채널, 얇은 평면이라 complex 트레이스). 바닥보다 위(또는 같은 높이)에서 맞으면 유체 표면을 쓴다 */
    FCollisionQueryParams FluidParams(SCENE_QUERY_STAT(ROPFootStepFluid), true, Owner);
    FluidParams.bReturnPhysicalMaterial = true;
    FHitResult FluidHit;
    if (World->LineTraceSingleByChannel(FluidHit, Start, End, Settings->FluidTraceChannel, FluidParams)
        && (!bHit || FluidHit.Distance <= Hit.Distance + 1.f))
    {
        Hit = FluidHit;
        bHit = true;
    }

    const EPhysicalSurface Surface = bHit ? UPhysicalMaterial::DetermineSurfaceType(Hit.PhysMaterial.Get()) : SurfaceType_Default;

    /* 물 볼륨 안이면 WaterVolume 조건 */
    EROPSurfaceFXCondition Condition = EROPSurfaceFXCondition::Default;
    float Speed = 0.f;
    if (const APawn* Pawn = Cast<APawn>(Owner))
    {
        const APhysicsVolume* Volume = Pawn->GetPhysicsVolume();
        if (Volume && Volume->bWaterVolume)
        {
            Condition = EROPSurfaceFXCondition::WaterVolume;
        }
        Speed = Pawn->GetVelocity().Size2D();
    }

    const FROPPhysicalSurfaceSoundRow* Row = UROPSurfaceSettings::FindSoundRow(EventName, Surface, Condition, CharacterSoundType);

#if WITH_EDITORONLY_DATA
    if (bDrawDebug)
    {
        DrawDebugLine(World, Start, bHit ? Hit.ImpactPoint : End, bHit ? FColor::Green : FColor::Red, false, 2.f);
        const FString Text = FString::Printf(TEXT("%s %s"), *UEnum::GetDisplayValueAsText(Surface).ToString(),
            Row ? *Row->Sound.GetAssetName() : TEXT("(no row)"));
        DrawDebugString(World, bHit ? Hit.ImpactPoint : End, Text, nullptr, FColor::White, 2.f);
    }
#endif

    if (Row == nullptr)
    {
        return;
    }
    USoundBase* Sound = Row->Sound.LoadSynchronous();
    if (Sound == nullptr)
    {
        return;
    }

    float Volume = VolumeModifier;
    if (Row->bUseCurve)
    {
        if (const UCurveFloat* External = Row->VolumeCurve.ExternalCurve)
        {
            Volume *= External->GetFloatValue(Speed);
        }
        else if (Row->VolumeCurve.GetRichCurveConst()->GetNumKeys() > 0)
        {
            Volume *= Row->VolumeCurve.GetRichCurveConst()->Eval(Speed);
        }
    }

    UGameplayStatics::PlaySoundAtLocation(World, Sound, bHit ? Hit.ImpactPoint : FootLocation, Volume);
}
