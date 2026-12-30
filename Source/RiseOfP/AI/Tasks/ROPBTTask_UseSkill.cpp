// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_UseSkill.h"
#include <AIController.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <BehaviorTree/Blackboard/BlackboardKeyType_Bool.h>
#include <BehaviorTree/Blackboard/BlackboardKeyType_Object.h>

#include <AbilitySystem/Abilities/Monster/ROPGA_MonsterComboAttack.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include <Data/MonsterSkill/ROPMonsterSkillData.h>
#include <Data/MonsterSkill/ROPMonsterSkillSetData.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <AI/Defines/ROPAIConsts.h>

UROPBTTask_UseSkill::UROPBTTask_UseSkill(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NodeName = TEXT("Use Skill");

    bNotifyTick = true;

    /* 대상 액터 키, 기본 TargetActor */
    BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UROPBTTask_UseSkill, BlackboardKey), AActor::StaticClass());
    BlackboardKey.SelectedKeyName = TEXT("TargetActor");

    AbilityTag = ROPGameplayTags::Monster_Ability_BasicAttack;
    ListTag = ROPGameplayTags::Monster_SkillList_Normal;
}

EBTNodeResult::Type UROPBTTask_UseSkill::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    FROPUseSkillMemory* Memory = CastInstanceNodeMemory<FROPUseSkillMemory>(NodeMemory);
    *Memory = FROPUseSkillMemory();

    const AAIController* AIController = OwnerComp.GetAIOwner();
    APawn* Monster = AIController ? AIController->GetPawn() : nullptr;
    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Monster);
    UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
    if (!Monster || !ASC || !Blackboard)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] UseSkill : no pawn / ASC / blackboard"), *GetNameSafe(Monster));
        return EBTNodeResult::Failed;
    }

    AActor* Target = Cast<AActor>(Blackboard->GetValue<UBlackboardKeyType_Object>(BlackboardKey.GetSelectedKeyID()));
    if (!Target)
    {
        return EBTNodeResult::Failed;
    }
    UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);
    if (!MonsterSkillComponent)
    {
        return EBTNodeResult::Failed;
    }

    /* 거리·각도가 맞는 후보가 없으면 실패 -> 트리가 다른 갈래(이동 등)로 간다 */
    /* 스킬 고르기 */
    const FROPSkillCandidate* Candidate = PickCandidate(OwnerComp);

    if (!Candidate)
    {
        return EBTNodeResult::Failed;
    }

    const FGameplayAbilitySpecHandle Handle = FindAbilityHandle(ASC);
    if (!Handle.IsValid())
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] UseSkill : no ability with dynamic tag %s"), *GetNameSafe(Monster), *AbilityTag.ToString());
        return EBTNodeResult::Failed;
    }

    /* 시작 동작 이름과 대상을 이벤트 데이터로 넘겨 발동 */
    FGameplayEventData EventData = UROPGA_MonsterComboAttack::MakeSkillEventData(Candidate->Skill, Target);
    EventData.Instigator = Monster;
    if (!ASC->TriggerAbilityFromGameplayEvent(Handle, ASC->AbilityActorInfo.Get(), ROPGameplayTags::Event_Ability_MonsterSkill, &EventData, *ASC))
    {
        /* 선선택 스킬 초기화. */
        if (SelectionMode == EROPSkillSelectionMode::ChosenSkill)
        {
            MonsterSkillComponent->ClearChosenSkill();
        }
        return EBTNodeResult::Failed;
    }

    /* 발동 직후 바로 끝났으면(몽타주 없음 등) 그대로 결과 반환 */
    if (!IsAbilityActive(ASC, Handle))
    {
        /* 선선택 스킬 초기화. */
        if (SelectionMode == EROPSkillSelectionMode::ChosenSkill)
        {
            MonsterSkillComponent->ClearChosenSkill();
        }
        return EBTNodeResult::Failed;
    }

    /* 실제로 시작했으니 쓴 스킬의 쿨타임을 걸고 (스킬·그룹·전역 중 CooldownOptions에서 켠 것) 사용 횟수를 올린다 */
    MonsterSkillComponent->StartCooldown(Candidate->Skill, CooldownOptions);
    MonsterSkillComponent->AddSkillUseCount();
    /* 선선택 스킬 초기화. */
    if (SelectionMode == EROPSkillSelectionMode::ChosenSkill)
    {
        MonsterSkillComponent->ClearChosenSkill();
    }

    Memory->AbilityHandle = Handle;
    Memory->ASC = ASC;
    return EBTNodeResult::InProgress;
}

void UROPBTTask_UseSkill::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    const FROPUseSkillMemory* Memory = CastInstanceNodeMemory<FROPUseSkillMemory>(NodeMemory);

    /* 어빌리티(콤보 포함)가 끝나면 성공 */
    if (!IsAbilityActive(Memory->ASC.Get(), Memory->AbilityHandle))
    {
        // 종료 처리를 사용하는 블랙보드에만 콤보 전체의 종료를 알린다.
        if (UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent())
        {
            const FBlackboard::FKey KeyID = BB->GetKeyID(BBKey::SkillFinishedKey);
            if (BB->IsValidKey(KeyID) && BB->GetKeyType(KeyID) == UBlackboardKeyType_Bool::StaticClass())
            {
                BB->SetValueAsBool(BBKey::SkillFinishedKey, true);
            }
        }

        FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
    }
}

EBTNodeResult::Type UROPBTTask_UseSkill::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    FROPUseSkillMemory* Memory = CastInstanceNodeMemory<FROPUseSkillMemory>(NodeMemory);

    /* 중단되면 스킬도 취소한다 */
    if (UAbilitySystemComponent* ASC = Memory->ASC.Get())
    {
        if (Memory->AbilityHandle.IsValid())
        {
            ASC->CancelAbilityHandle(Memory->AbilityHandle);
        }
    }

    *Memory = FROPUseSkillMemory();
    return EBTNodeResult::Aborted;
}

uint16 UROPBTTask_UseSkill::GetInstanceMemorySize() const
{
    return sizeof(FROPUseSkillMemory);
}

void UROPBTTask_UseSkill::InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const
{
    InitializeNodeMemory<FROPUseSkillMemory>(NodeMemory, InitType);
}

void UROPBTTask_UseSkill::CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryClear::Type CleanupType) const
{
    CleanupNodeMemory<FROPUseSkillMemory>(NodeMemory, CleanupType);
}

FString UROPBTTask_UseSkill::GetStaticDescription() const
{
    FString Desc = Super::GetStaticDescription();
    Desc += FString::Printf(TEXT("\nAbility : %s"), *AbilityTag.ToString());

    if (SelectionMode == EROPSkillSelectionMode::SpecifiedSkill)
    {
        if (!SpecifiedSkill.Skill)
        {
            return FString::Printf(TEXT("No Skills"));
        }

        /* 지정 스킬은 쿨타임만 검사한다. 스킬 데이터의 거리·각도는 검사하지 않으므로(갈래의 데코레이터가 맡는다) 참고용으로만 보인다 */
        const UROPMonsterSkillData* Skill = SpecifiedSkill.Skill;
        Desc += FString::Printf(TEXT("\nSkill : %s  cd %.0f~%.0f s"), *Skill->ActionName.ToString(), Skill->CooldownMin, Skill->CooldownMax);
        Desc += FString::Printf(TEXT("\n(skill range %.0f~%.0f cm  %.0f->%.0f deg : not checked)"),
            Skill->DistanceMin, Skill->DistanceMax, Skill->AngleStart, Skill->AngleEnd);
    }

    else if (SelectionMode == EROPSkillSelectionMode::ChosenSkill)
    {
        Desc += TEXT("\n선선택 스킬 사용");
    }
    else
    {
        /* 후보는 실행할 때 몬스터의 스킬 세트에서 찾으므로 여기서는 목록 이름만 보인다 */
        Desc += FString::Printf(TEXT("\nList : %s"), *ListTag.ToString());
    }

    /* 기본값(전부 켜짐)과 다른 쿨타임 옵션만 보인다 */
    if (!CooldownOptions.bCheckCooldown)       { Desc += TEXT("\n- no cooldown check"); }
    if (!CooldownOptions.bApplyCooldown)       { Desc += TEXT("\n- no cooldown apply"); }
    if (!CooldownOptions.bCheckGlobalCooldown) { Desc += TEXT("\n- no global cooldown check"); }
    if (!CooldownOptions.bApplyGlobalCooldown) { Desc += TEXT("\n- no global cooldown apply"); }

    return Desc;
}

const FROPSkillCandidate* UROPBTTask_UseSkill::PickCandidate(UBehaviorTreeComponent& OwnerComp) const
{
    const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
    if (!Blackboard)
    {
        return nullptr;
    }

    AActor* Target = Cast<AActor>(Blackboard->GetValue<UBlackboardKeyType_Object>(BlackboardKey.GetSelectedKeyID()));
    if (!Target)
    {
        return nullptr;
    }

    /* 거리·각도가 맞는 후보가 없으면 실패 -> 트리가 다른 갈래(이동 등)로 간다 */
    AAIController* AIController = OwnerComp.GetAIOwner();
    AActor* Monster = AIController ? AIController->GetPawn() : nullptr;

    UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);
    if (!MonsterSkillComponent)
    {
        return nullptr;
    }

    switch (SelectionMode)
    {
    /* 선선택 스킬*/
    case EROPSkillSelectionMode::ChosenSkill:
    {
        const FROPSkillCandidate* Chosen =
            MonsterSkillComponent->GetChosenSkill();

        if (!Chosen || !MonsterSkillComponent->CanUseSkill(
            Chosen, Target, 0.f, 0.f, CooldownOptions))
        {
            return nullptr;
        }

        return Chosen;
    }
    /* 지정 스킬 */
    case EROPSkillSelectionMode::SpecifiedSkill:
    {
        if (!SpecifiedSkill.Skill ||
            SpecifiedSkill.Skill->ActionName.IsNone())
        {
            return nullptr;
        }

        if (!MonsterSkillComponent->IsSkillReady(
            SpecifiedSkill.Skill, CooldownOptions))
        {
            return nullptr;
        }

        return &SpecifiedSkill;
    }
    /* 가중치 스킬 */
    case EROPSkillSelectionMode::WeightedCandidates:
    {
        return MonsterSkillComponent->PickFromList(
            ListTag, Target, CooldownOptions);
    }

    default:
        return nullptr;
    }
}

FGameplayAbilitySpecHandle UROPBTTask_UseSkill::FindAbilityHandle(UAbilitySystemComponent* ASC) const
{
    if (!AbilityTag.IsValid())
    {
        return FGameplayAbilitySpecHandle();
    }

    for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
    {
        if (Spec.Ability && Spec.GetDynamicSpecSourceTags().HasTagExact(AbilityTag))
        {
            return Spec.Handle;
        }
    }
    return FGameplayAbilitySpecHandle();
}

bool UROPBTTask_UseSkill::IsAbilityActive(UAbilitySystemComponent* ASC, const FGameplayAbilitySpecHandle& Handle)
{
    if (!ASC || !Handle.IsValid())
    {
        return false;
    }

    const FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromHandle(Handle);
    return Spec && Spec->IsActive();
}
