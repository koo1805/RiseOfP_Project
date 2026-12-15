// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_UseSkill.h"
#include <AIController.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <BehaviorTree/BlackboardComponent.h>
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
    
    /* 거리·각도가 맞는 후보가 없으면 실패 -> 트리가 다른 갈래(이동 등)로 간다 */
    UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);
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
        return EBTNodeResult::Failed;
    }

    /* 스킬 카운트 올리기 */
    int SkillCount = Blackboard->GetValueAsInt(BBKey::SkillCountKey);
    Blackboard->SetValueAsInt(BBKey::SkillCountKey, ++SkillCount);

    /* 발동 직후 바로 끝났으면(몽타주 없음 등) 그대로 결과 반환 */
    if (!IsAbilityActive(ASC, Handle))
    {
        return EBTNodeResult::Failed;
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

        const UROPMonsterSkillData* Skill = SpecifiedSkill.Skill;
        Desc += Skill
            ? FString::Printf(TEXT("\n%s  w%.0f  %.0f~%.0f cm  %.0f->%.0f deg  cd %.0f~%.0f s"), *Skill->ActionName.ToString(), SpecifiedSkill.Weight,
                Skill->DistanceMin, Skill->DistanceMax, Skill->AngleStart, Skill->AngleEnd, Skill->CooldownMin, Skill->CooldownMax)
            : FString::Printf(TEXT("\n(None)  w%.0f"), SpecifiedSkill.Weight);
    }

    else
    {
        if (!IsValid(SkillsData.Get()))
        {
            return Desc + TEXT("\n Not Valid SkillsData.");
        }

        // 후보 모음 가져오기
        const TArray<FROPSkillCandidate>& Skills =
            CandidateType == EROPSkillCandidate::Normal
            ? SkillsData->NormalCandidates : SkillsData->SpecialCandidates;

        if (Skills.IsEmpty())
        {
            return FString::Printf(TEXT("No Skills"));
        }

        for (const FROPSkillCandidate& Candidate : Skills)
        {
            const UROPMonsterSkillData* Skill = Candidate.Skill;
            Desc += Skill
                ? FString::Printf(TEXT("\n%s  w%.0f  %.0f~%.0f cm  %.0f->%.0f deg  cd %.0f~%.0f s"), *Skill->ActionName.ToString(), Candidate.Weight,
                    Skill->DistanceMin, Skill->DistanceMax, Skill->AngleStart, Skill->AngleEnd, Skill->CooldownMin, Skill->CooldownMax)
                : FString::Printf(TEXT("\n(None)  w%.0f"), Candidate.Weight);
        }
    }
    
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
    /* 후보 모음 */
    TArray<const FROPSkillCandidate*, TInlineAllocator<8>> ValidCandidate;
    /* 가중치 */
    float TotalWeight = 0.f;

    UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);
    if (!MonsterSkillComponent)
    {
        return nullptr;
    }

    // 지정 스킬일 때
    UROPMonsterSkillData* SelectSkill = nullptr;
    if (SelectionMode == EROPSkillSelectionMode::SpecifiedSkill)
    {
        if (!SpecifiedSkill.Skill || SpecifiedSkill.Skill->ActionName.IsNone())
        {
            return nullptr;
        }

        // 지정 스킬은 쿨타임만 검사. 
        if (!MonsterSkillComponent->IsSkillReady(SpecifiedSkill.Skill))
        {
            return nullptr;
        }

        return &SpecifiedSkill;
    }


    if (!SkillsData)
    {
        return nullptr;
    }

    // 후보 모음 가져오기
    const TArray<FROPSkillCandidate>& Skills =
        CandidateType == EROPSkillCandidate::Normal
        ? SkillsData->NormalCandidates : SkillsData->SpecialCandidates;

    if (Skills.IsEmpty())
    {
        return nullptr;
    }

    /* 후보 모으기 */
    for (const FROPSkillCandidate& Candidate : Skills)
    {
        // 반환 성공 시 후보에 넣기. 
        if (MonsterSkillComponent->CanUseSkill(&Candidate, Target))
        {
            ValidCandidate.Add(&Candidate);
            TotalWeight += Candidate.Weight;
        }
    }
    if (ValidCandidate.IsEmpty())
    {
        return nullptr;
    }

    /* 최종 스킬 결정 */
    FROPSkillCandidate* WinSkill = nullptr;

    float Roll = FMath::FRandRange(0.f, TotalWeight);
    for (const FROPSkillCandidate* Candidate : ValidCandidate)
    {
        Roll -= Candidate->Weight;
        if (Roll <= 0.f)
        {
            return Candidate;
        }
    }
    return ValidCandidate.Last();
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
