
#include "AI/Decorators/ROPBTDecorator_IsSkillReady.h"

#include <AIController.h>
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <GameFramework/Pawn.h>

#include <AI/Defines/ROPAIStructs.h>
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <Data/MonsterSkill/ROPMonsterSkillData.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPBTDecorator_IsSkillReady::UROPBTDecorator_IsSkillReady(
    const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NodeName = TEXT("스킬 사용 가능 여부");
}

bool UROPBTDecorator_IsSkillReady::CalculateRawConditionValue(
    UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    if (!IsValid(SkillData.Get()))
    {
        return false;
    }

    const AAIController* AIController = OwnerComp.GetAIOwner();
    const APawn* Monster = AIController ? AIController->GetPawn() : nullptr;

    if (!Monster)
    {
        return false;
    }

    const UROPMonsterSkillComponent* MonsterSkillComponent =
        UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);

    if (!MonsterSkillComponent)
    {
        return false;
    }

    // 쿨타임 검사 옵션 설정
    FROPSkillUseOptions Options;
    Options.bCheckCooldown = bCheckCooldown;
    Options.bCheckGlobalCooldown = bCheckGlobalCooldown;

    return MonsterSkillComponent->IsSkillReady(SkillData.Get(), Options);
}

FString UROPBTDecorator_IsSkillReady::GetStaticDescription() const
{
    FString Desc = Super::GetStaticDescription();

    Desc += FString::Printf(
        TEXT("\nSkill : %s"),
        *GetNameSafe(SkillData.Get()));

    if (!bCheckCooldown)
    {
        Desc += TEXT("\n- no cooldown check");
    }

    if (!bCheckGlobalCooldown)
    {
        Desc += TEXT("\n- no global cooldown check");
    }

    return Desc;
}