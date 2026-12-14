// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Decorators/ROPBTDecorator_InTargetRange.h"
#include <BehaviorTree/BlackboardComponent.h>

#include <AI/Defines/ROPAIConsts.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Data/MonsterSkill/ROPMonsterSkillSetData.h>
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <Character/Monster/AIController/ROPAIController.h>

UROPBTDecorator_InTargetRange::UROPBTDecorator_InTargetRange(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("반경 검사");
}

bool UROPBTDecorator_InTargetRange::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    const AROPAIController* AIController = Cast<AROPAIController>(OwnerComp.GetAIOwner());
    const APawn* OwnerPawn = AIController ? AIController->GetPawn() : nullptr;
    UBlackboardComponent* BBComp = OwnerComp.GetBlackboardComponent();
    if (!OwnerPawn || !BBComp)
    {
        return false;
    }

    const float TargetDistance = BBComp->GetValueAsFloat(BBKey::TargetDistanceKey);
    const float TargetAngle = BBComp->GetValueAsFloat(BBKey::TargetAngleKey);

    // 거리 계산 
    // 최소반경에 들어오지 않을 때
    if (TargetDistance < DistanceMin)
    {
        return false;
    }

    // 맥스가 설정되어있는데 맥스보다 클 경우 false
    if (DistanceMax > 0.0f && TargetDistance > DistanceMax)
    {
        return false;
    }

    // 각도 계산
    // 0 ~ 360도로 정규화하기. (360으로 나눈 나머지를 반환)
    const float ModAngleMin = FMath::Fmod(AngleMin, 360.0f);
    const float ModAngleMax = FMath::Fmod(AngleMax, 360.0f);

    if (!FMath::IsNearlyEqual(ModAngleMin, ModAngleMax))
    {
        // Max가 더 클 경우엔 둘 다 성립해야함. 
        // Min 이 더 클 경우( ex) 270 -> 90): 0을 넘어가는 범위이므로 하나만 성립해도 된다.  
        const bool bInAngle = ModAngleMin < ModAngleMax ?
            (TargetAngle >= ModAngleMin && TargetAngle <= ModAngleMax) :
            (TargetAngle >= ModAngleMin || TargetAngle <= ModAngleMax);

        if (!bInAngle)
        {
            return false;
        }
    }

    return true;
}
