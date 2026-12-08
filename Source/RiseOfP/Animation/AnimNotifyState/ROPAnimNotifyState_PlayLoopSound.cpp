// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPAnimNotifyState_PlayLoopSound.h"
#include <Animation/Defines/ROPNiagaraNotifyTypes.h>
#include <Components/SkeletalMeshComponent.h>
#include <Engine/World.h>
#include <Sound/SoundBase.h>

FString UROPAnimNotifyState_PlayLoopSound::GetNotifyName_Implementation() const
{
    return Sound ? Sound->GetName() + TEXT(" (Loop)") : TEXT("Play Loop Sound (ROP)");
}

void UROPAnimNotifyState_PlayLoopSound::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
    if (!MeshComp || !Sound || !MeshComp->GetWorld() || MeshComp->GetWorld()->GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    if (!ROPNiagaraNotify::PassesWeaponBrokenCondition(MeshComp, EnableWhenWeaponInListBroken, DisableWhenWeaponInListBroken))
    {
        return;
    }

    // SpawnSoundAttached는 바로 재생해 버려서 페이드 인을 걸 수 없다 → 컴포넌트를 직접 만든다
    UObject* Outer = MeshComp->GetOwner() ? static_cast<UObject*>(MeshComp->GetOwner()) : static_cast<UObject*>(MeshComp);
    UAudioComponent* Comp = NewObject<UAudioComponent>(Outer);
    Comp->SetSound(Sound);
    Comp->SetVolumeMultiplier(VolumeMultiplier);
    Comp->SetPitchMultiplier(PitchMultiplier);
    Comp->bAutoActivate = false;
    Comp->bAutoDestroy = true;
    Comp->bStopWhenOwnerDestroyed = true;
    Comp->bIsPreviewSound = !MeshComp->GetWorld()->IsGameWorld();
    Comp->RegisterComponentWithWorld(MeshComp->GetWorld());
    if (bFollow)
    {
        Comp->AttachToComponent(MeshComp, FAttachmentTransformRules::SnapToTargetNotIncludingScale, AttachName);
    }
    else
    {
        Comp->SetWorldLocation(MeshComp->GetSocketLocation(AttachName));
    }
    if (FadeIn.bUseFade && FadeIn.FadeDuration > 0.f)
    {
        Comp->FadeIn(FadeIn.FadeDuration, FadeIn.FadeVolumeLevel, 0.f, FadeIn.FadeCurve);
    }
    else
    {
        Comp->Play();
    }
    Active.FindOrAdd(MeshComp).Add(Comp);
}

void UROPAnimNotifyState_PlayLoopSound::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);
    if (TArray<TWeakObjectPtr<UAudioComponent>>* List = Active.Find(MeshComp))
    {
        // 이 메시에서 가장 먼저 튼 것을 끝낸다
        while (List->Num() > 0)
        {
            TWeakObjectPtr<UAudioComponent> C = (*List)[0];
            List->RemoveAt(0);
            if (C.IsValid())
            {
                if (FadeOut.bUseFade && FadeOut.FadeDuration > 0.f)
                {
                    C->FadeOut(FadeOut.FadeDuration, 0.f, FadeOut.FadeCurve);
                }
                else
                {
                    C->Stop();
                }
                break;
            }
        }
        if (List->Num() == 0)
        {
            Active.Remove(MeshComp);
        }
    }
}
