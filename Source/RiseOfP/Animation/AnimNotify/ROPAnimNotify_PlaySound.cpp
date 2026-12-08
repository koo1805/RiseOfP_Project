// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotify_PlaySound.h"
#include <Components/SkeletalMeshComponent.h>
#include <Animation/AnimInstance.h>
#include <Animation/AnimMontage.h>
#include <Animation/ActiveMontageInstanceScope.h>
#include <Engine/World.h>

namespace
{
    /* 메시별 EventName 마지막 재생 시각 (게임 스레드에서만 접근) */
    TMap<TWeakObjectPtr<const USkeletalMeshComponent>, TMap<FName, double>> GLastEventTimes;

    void PruneStaleEntries()
    {
        for (auto It = GLastEventTimes.CreateIterator(); It; ++It)
        {
            if (!It.Key().IsValid())
            {
                It.RemoveCurrent();
            }
        }
    }
}

UROPAnimNotify_PlaySound::UROPAnimNotify_PlaySound()
{
}

void UROPAnimNotify_PlaySound::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    if (bSkipWhenMontageBlendingOut && IsMontageBlendingOut(MeshComp, EventReference))
    {
        return;
    }

    if (!PassLeaveDelay(MeshComp))
    {
        return;
    }

    Super::Notify(MeshComp, Animation, EventReference);
}

bool UROPAnimNotify_PlaySound::IsMontageBlendingOut(const USkeletalMeshComponent* MeshComp, const FAnimNotifyEventReference& EventReference)
{
    const UE::Anim::FAnimNotifyMontageInstanceContext* MontageContext = EventReference.GetContextData<UE::Anim::FAnimNotifyMontageInstanceContext>();
    UAnimInstance* AnimInstance = MeshComp ? MeshComp->GetAnimInstance() : nullptr;
    if (!MontageContext || !AnimInstance)
    {
        return false;
    }

    /* IsStopped = 목표 가중치 0 (Stop이 불려 블렌드 아웃 중) */
    const FAnimMontageInstance* MontageInstance = AnimInstance->GetMontageInstanceForID(MontageContext->MontageInstanceID);
    return MontageInstance && MontageInstance->IsStopped();
}

bool UROPAnimNotify_PlaySound::PassLeaveDelay(const USkeletalMeshComponent* MeshComp) const
{
    if (EventName.IsNone() || LeaveDelay <= 0.f || !MeshComp)
    {
        return true;
    }

    const UWorld* World = MeshComp->GetWorld();
    if (!World)
    {
        return true;
    }

    if (GLastEventTimes.Num() > 64)
    {
        PruneStaleEntries();
    }

    const double Now = World->GetTimeSeconds();
    TMap<FName, double>& Times = GLastEventTimes.FindOrAdd(MeshComp);
    if (const double* Last = Times.Find(EventName); Last && Now >= *Last && Now - *Last < LeaveDelay)
    {
        return false;
    }

    Times.Add(EventName, Now);
    return true;
}
