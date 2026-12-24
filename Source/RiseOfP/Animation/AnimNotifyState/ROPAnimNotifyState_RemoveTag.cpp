// Fill out your copyright notice in the Description page of Project Settings.

#include "Animation/AnimNotifyState/ROPAnimNotifyState_RemoveTag.h"
#include "Character/Components/ROPMonsterSkillComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "FunctionLibrary/ROPGameplayFunctionLibrary.h"
#include "GameFramework/Actor.h"

void UROPAnimNotifyState_RemoveTag::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
    const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    AActor* Owner = IsValid(MeshComp) ? MeshComp->GetOwner() : nullptr;
    if (!IsValid(Owner) || !Owner->HasAuthority() || !GameplayTag.IsValid())
    {
        return;
    }

    if (UROPMonsterSkillComponent* SkillComp = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Owner))
    {
        SkillComp->RemoveMonsterStateTag(GameplayTag);
    }
}

FString UROPAnimNotifyState_RemoveTag::GetNotifyName_Implementation() const
{
    return GameplayTag.IsValid()
        ? FString::Printf(TEXT("Remove %s"), *GameplayTag.ToString())
        : Super::GetNotifyName_Implementation();
}
