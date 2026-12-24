// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "GameplayTagContainer.h"
#include "ROPAnimNotifyState_RemoveTag.generated.h"

/** 구간이 끝나거나 중단될 때 몬스터 스킬 컴포넌트가 부여한 상태를 소비한다. */
UCLASS(meta = (DisplayName = "Remove Monster State Tag (ROP)"))
class RISEOFP_API UROPAnimNotifyState_RemoveTag : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
        const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

private:
    UPROPERTY(EditAnywhere, Category = "GameplayTag", meta = (Categories = "State"))
    FGameplayTag GameplayTag;
};
