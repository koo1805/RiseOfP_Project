// Fill out your copyright notice in the Description page of Project Settings.


#include "Animation/AnimNotifyState/ROPAnimNotifyState_StateTags.h"
#include <Components/SkeletalMeshComponent.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPAnimNotifyState_StateTags::UROPAnimNotifyState_StateTags()
{
    // 같은 몽타주가 겹쳐 재생될 때 재생마다 시작 / 끝을 따로 받음 (DefenseWindow와 같음)
    NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);

#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(220, 160, 60, 255);
#endif
}

void UROPAnimNotifyState_StateTags::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    if (Tags.IsEmpty() || false == UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        return;
    }

    UAbilitySystemComponent* ASC = GetServerAbilitySystemComponent(MeshComp);
    if (nullptr == ASC)
    {
        return;
    }

    ASC->AddLooseGameplayTags(Tags);
    ++AppliedCounts.FindOrAdd(MeshComp);
}

void UROPAnimNotifyState_StateTags::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    // 붙인 만큼만 제거 (끊긴 재생도 여기로 들어옴)
    int32* Count = AppliedCounts.Find(MeshComp);
    if (nullptr == Count || *Count <= 0)
    {
        return;
    }

    if (UAbilitySystemComponent* ASC = GetServerAbilitySystemComponent(MeshComp))
    {
        ASC->RemoveLooseGameplayTags(Tags);
    }

    if (--(*Count) <= 0)
    {
        AppliedCounts.Remove(MeshComp);
    }
}

FString UROPAnimNotifyState_StateTags::GetNotifyName_Implementation() const
{
    // 타임라인에서 어떤 상태인지 보이게 태그를 이름으로 사용
    return Tags.IsEmpty() ? FString(TEXT("StateTags")) : Tags.ToStringSimple();
}

UAbilitySystemComponent* UROPAnimNotifyState_StateTags::GetServerAbilitySystemComponent(const USkeletalMeshComponent* MeshComp)
{
    AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
    if (nullptr == Owner || false == Owner->HasAuthority())
    {
        return nullptr;
    }

    return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner);
}
