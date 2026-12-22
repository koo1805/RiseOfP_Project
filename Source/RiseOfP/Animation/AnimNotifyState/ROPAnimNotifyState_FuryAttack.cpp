// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_FuryAttack.h"
#include <Components/SkeletalMeshComponent.h>
#include <Kismet/GameplayStatics.h>
#include <Sound/SoundBase.h>
#include <NiagaraComponent.h>
#include <NiagaraFunctionLibrary.h>
#include <NiagaraSystem.h>
#include <Character/Components/ROPMaterialVaryingComponent.h>
#include <Data/Fx/ROPFxSubsystem.h>
#include <Data/MaterialVarying/ROPMaterialVaryingData.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPAnimNotifyState_FuryAttack::UROPAnimNotifyState_FuryAttack()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(220, 40, 40, 255);
#endif

    /* 같은 몽타주가 겹쳐 재생될 때 재생마다 시작 / 끝을 따로 받는다 (엔진 기본은 하나로 합침) */
    NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

void UROPAnimNotifyState_FuryAttack::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    const UWorld* World = MeshComp ? MeshComp->GetWorld() : nullptr;
    if (!bEnabled || !World || World->GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    /* 끊겼거나 다른 재생에 밀려난 재생의 구간은 시작하지 않는다 */
    if (!UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        return;
    }

    /* 연출 에셋은 게임이 시작될 때 UROPFxSubsystem이 불러 둔 것을 받아 쓴다 (여기서 불러오지 않는다).
       게임 월드가 아니면(애니메이션 에디터 미리보기) 서브시스템이 없어 아무것도 나오지 않는다 */
    const UROPFxSubsystem* FxSubsystem = UROPFxSubsystem::Get(MeshComp);
    if (nullptr == FxSubsystem)
    {
        return;
    }

    const int32 MontageInstanceId = UROPGameplayFunctionLibrary::GetNotifyMontageInstanceId(EventReference);

    /* 몸 둘레 불씨 : 메시 원점(발밑)에 붙인다. 구간이 끝나면 생성만 멈추고 남은 불씨는 수명대로 사라진다 */
    if (UNiagaraSystem* Particle = FxSubsystem->GetFuryAttackParticle())
    {
        UNiagaraComponent* ParticleComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(Particle, MeshComp, NAME_None,
            FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
        if (ParticleComponent)
        {
            ParticleComponent->ComponentTags.Add(MakeParticleTag(MontageInstanceId));
        }
    }

    /* 경고음 */
    if (USoundBase* Sound = FxSubsystem->GetFuryAttackSound())
    {
        UGameplayStatics::SpawnSoundAttached(Sound, MeshComp, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
            false, VolumeModifier);
    }

    /* 몸이 붉게 빛남. 애니메이션 에디터 미리보기처럼 우리 캐릭터가 아니면 컴포넌트가 없어 건너뛴다 */
    const UROPMaterialVaryingData* VaryingOn = FxSubsystem->GetFuryAttackMaterialVaryingOn();
    UROPMaterialVaryingComponent* VaryingComponent = UROPGameplayFunctionLibrary::GetMaterialVaryingComponent(MeshComp->GetOwner());
    if (VaryingOn && VaryingComponent)
    {
        VaryingComponent->Play(MontageInstanceId, this, VaryingOn, MeshComp, EROPMaterialVaryingTarget::Character, false, false);
    }
}

void UROPAnimNotifyState_FuryAttack::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    if (!MeshComp)
    {
        return;
    }

    const int32 MontageInstanceId = UROPGameplayFunctionLibrary::GetNotifyMontageInstanceId(EventReference);

    /* 시작하지 않은 재생이면 찾는 컴포넌트가 없어 아무 일도 없다 */
    if (UNiagaraComponent* ParticleComponent = FindParticle(MeshComp, MakeParticleTag(MontageInstanceId)))
    {
        ParticleComponent->Deactivate();
    }

    UROPMaterialVaryingComponent* VaryingComponent = UROPGameplayFunctionLibrary::GetMaterialVaryingComponent(MeshComp->GetOwner());
    if (!VaryingComponent)
    {
        return;
    }

    /* 몽타주가 끊겨 끝났으면 컴포넌트가 원래 값으로 짧게 되돌린다 */
    const bool bInterrupted = !UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference);
    VaryingComponent->Stop(MontageInstanceId, this, bInterrupted);
    if (bInterrupted)
    {
        return;
    }

    /* 정상으로 끝났으면 꺼지는 연출을 이어서 재생한다.
       시작하자마자 구간을 닫아 두면 컴포넌트가 커브를 끝까지 재생한 뒤 스스로 정리한다 (나중에 시작한 항목이 이기므로 켜진 값을 덮는다) */
    const UROPFxSubsystem* FxSubsystem = UROPFxSubsystem::Get(MeshComp);
    const UROPMaterialVaryingData* VaryingOff = FxSubsystem ? FxSubsystem->GetFuryAttackMaterialVaryingOff() : nullptr;
    if (VaryingOff)
    {
        VaryingComponent->Play(MontageInstanceId, VaryingOff, VaryingOff, MeshComp, EROPMaterialVaryingTarget::Character, false, false);
        VaryingComponent->Stop(MontageInstanceId, VaryingOff, false);
    }
}

FString UROPAnimNotifyState_FuryAttack::GetNotifyName_Implementation() const
{
    return bEnabled ? TEXT("Fury Attack") : TEXT("Fury Attack (off)");
}

FName UROPAnimNotifyState_FuryAttack::MakeParticleTag(int32 MontageInstanceId)
{
    return FName(*FString::Printf(TEXT("ROPFuryAttack_%d"), MontageInstanceId));
}

UNiagaraComponent* UROPAnimNotifyState_FuryAttack::FindParticle(const USkeletalMeshComponent* MeshComp, const FName& ParticleTag)
{
    if (!MeshComp)
    {
        return nullptr;
    }

    for (USceneComponent* Child : MeshComp->GetAttachChildren())
    {
        UNiagaraComponent* ParticleComponent = Cast<UNiagaraComponent>(Child);
        if (ParticleComponent && ParticleComponent->ComponentHasTag(ParticleTag))
        {
            return ParticleComponent;
        }
    }

    return nullptr;
}
