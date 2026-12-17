// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTCompositeNode.h"
#include "ROPBTComposite_ForceSequence.generated.h"

/**
 * 
 */
UCLASS()
class RISEOFP_API UROPBTComposite_ForceSequence : public UBTCompositeNode
{
	GENERATED_BODY()
public:
    UROPBTComposite_ForceSequence(const FObjectInitializer& ObjectInitializer);
protected:
    virtual int32 GetNextChildHandler(
        struct FBehaviorTreeSearchData& SearchData,
        int32 PrevChild,
        EBTNodeResult::Type LastResult
    ) const override;

    virtual void NotifyNodeDeactivation(
        FBehaviorTreeSearchData& SearchData, 
        EBTNodeResult::Type& NodeResult) const override;
};
