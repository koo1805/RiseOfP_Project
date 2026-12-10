// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPBTTask_PlayOpening.h"
#include <AIController.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <Animation/AnimMontage.h>
#include <BehaviorTree/BehaviorTree.h>
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <BehaviorTree/BlackboardData.h>
#include <AbilitySystem/Abilities/Monster/ROPGA_MonsterOpening.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <AI/Defines/ROPAIEnums.h>

UROPBTTask_PlayOpening::UROPBTTask_PlayOpening(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NodeName = TEXT("Play Opening");

    bNotifyTick = true;

    TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UROPBTTask_PlayOpening, TargetKey), AActor::StaticClass());
    TargetKey.SelectedKeyName = TEXT("TargetActor");

    InitialBehaviorKey.AddEnumFilter(this, GET_MEMBER_NAME_CHECKED(UROPBTTask_PlayOpening, InitialBehaviorKey), StaticEnum<EROPMonsterInitialBehavior>());
    InitialBehaviorKey.SelectedKeyName = TEXT("InitialBehavior");
}

void UROPBTTask_PlayOpening::InitializeFromAsset(UBehaviorTree& Asset)
{
    Super::InitializeFromAsset(Asset);

    if (const UBlackboardData* BBAsset = GetBlackboardAsset())
    {
        TargetKey.ResolveSelectedKey(*BBAsset);
        InitialBehaviorKey.ResolveSelectedKey(*BBAsset);
    }
}

EBTNodeResult::Type UROPBTTask_PlayOpening::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    FROPPlayOpeningMemory* Memory = CastInstanceNodeMemory<FROPPlayOpeningMemory>(NodeMemory);
    *Memory = FROPPlayOpeningMemory();

    const AAIController* AIController = OwnerComp.GetAIOwner();
    APawn* Pawn = AIController ? AIController->GetPawn() : nullptr;
    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
    const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
    if (!Pawn || !ASC || !Blackboard)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] PlayOpening : no pawn / ASC / blackboard"), *GetNameSafe(Pawn));
        MarkOpeningDone(OwnerComp);
        return EBTNodeResult::Failed;
    }

    UAnimMontage* Montage = ResolveMontage(Pawn);
    if (!Montage)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] PlayOpening : no montage (ActionName : %s)"), *GetNameSafe(Pawn), *ActionName.ToString());
        MarkOpeningDone(OwnerComp);
        return EBTNodeResult::Failed;
    }

    const FGameplayAbilitySpecHandle Handle = FindOpeningAbilityHandle(ASC);
    if (!Handle.IsValid())
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] PlayOpening : no opening ability (asset tag %s)"),
            *GetNameSafe(Pawn), *ROPGameplayTags::Ability_Action_MonsterOpening.GetTag().ToString());
        MarkOpeningDone(OwnerComp);
        return EBTNodeResult::Failed;
    }

    /* 몽타주와 이미 있는 대상을 이벤트 데이터로 넘겨 발동 */
    AActor* Target = Cast<AActor>(Blackboard->GetValueAsObject(TargetKey.SelectedKeyName));
    FGameplayEventData EventData = UROPGA_MonsterOpening::MakeOpeningEventData(Montage, Target);
    EventData.Instigator = Pawn;
    if (!ASC->TriggerAbilityFromGameplayEvent(Handle, ASC->AbilityActorInfo.Get(), ROPGameplayTags::Event_Ability_MonsterOpening, &EventData, *ASC))
    {
        MarkOpeningDone(OwnerComp);
        return EBTNodeResult::Failed;
    }

    /* 발동 직후 바로 끝났으면(몽타주 재생 실패 등) 실패 */
    if (!IsAbilityActive(ASC, Handle))
    {
        MarkOpeningDone(OwnerComp);
        return EBTNodeResult::Failed;
    }

    Memory->AbilityHandle = Handle;
    Memory->ASC = ASC;
    return EBTNodeResult::InProgress;
}

void UROPBTTask_PlayOpening::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    const FROPPlayOpeningMemory* Memory = CastInstanceNodeMemory<FROPPlayOpeningMemory>(NodeMemory);

    /* 어빌리티가 끝나면(정상·취소 모두) 등장 끝 */
    if (!IsAbilityActive(Memory->ASC.Get(), Memory->AbilityHandle))
    {
        MarkOpeningDone(OwnerComp);
        FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
    }
}

EBTNodeResult::Type UROPBTTask_PlayOpening::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    FROPPlayOpeningMemory* Memory = CastInstanceNodeMemory<FROPPlayOpeningMemory>(NodeMemory);

    /* 중단되면 등장도 취소한다 */
    if (UAbilitySystemComponent* ASC = Memory->ASC.Get())
    {
        if (Memory->AbilityHandle.IsValid())
        {
            ASC->CancelAbilityHandle(Memory->AbilityHandle);
        }
    }

    MarkOpeningDone(OwnerComp);

    *Memory = FROPPlayOpeningMemory();
    return EBTNodeResult::Aborted;
}

uint16 UROPBTTask_PlayOpening::GetInstanceMemorySize() const
{
    return sizeof(FROPPlayOpeningMemory);
}

void UROPBTTask_PlayOpening::InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const
{
    InitializeNodeMemory<FROPPlayOpeningMemory>(NodeMemory, InitType);
}

void UROPBTTask_PlayOpening::CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryClear::Type CleanupType) const
{
    CleanupNodeMemory<FROPPlayOpeningMemory>(NodeMemory, CleanupType);
}

FString UROPBTTask_PlayOpening::GetStaticDescription() const
{
    FString Desc = FString::Printf(TEXT("%s\nTarget : %s / Initial : %s"),
        *Super::GetStaticDescription(), *TargetKey.SelectedKeyName.ToString(), *InitialBehaviorKey.SelectedKeyName.ToString());

    if (OpeningMontage.IsEmpty())
    {
        Desc += FString::Printf(TEXT("\nAction : %s"), *ActionName.ToString());
    }
    for (const TObjectPtr<UAnimMontage>& Montage : OpeningMontage)
    {
        Desc += FString::Printf(TEXT("\n%s"), *GetNameSafe(Montage));
    }
    return Desc;
}

UAnimMontage* UROPBTTask_PlayOpening::ResolveMontage(const AActor* Avatar) const
{
    /* 후보 중 무작위 (빈 칸은 뺀다) */
    TArray<UAnimMontage*, TInlineAllocator<8>> Valid;
    for (const TObjectPtr<UAnimMontage>& Montage : OpeningMontage)
    {
        if (IsValid(Montage))
        {
            Valid.Add(Montage);
        }
    }

    if (!Valid.IsEmpty())
    {
        return Valid[FMath::RandHelper(Valid.Num())];
    }

    /* 액션 그룹에서 동작 이름으로 */
    const UROPActionGroupComponent* ActionGroupComp = UROPGameplayFunctionLibrary::GetActionGroupComponent(Avatar);
    return (ActionGroupComp && !ActionName.IsNone()) ? ActionGroupComp->GetMontage(ActionName) : nullptr;
}

FGameplayAbilitySpecHandle UROPBTTask_PlayOpening::FindOpeningAbilityHandle(UAbilitySystemComponent* ASC)
{
    for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
    {
        if (Spec.Ability && Spec.Ability->GetAssetTags().HasTagExact(ROPGameplayTags::Ability_Action_MonsterOpening))
        {
            return Spec.Handle;
        }
    }
    return FGameplayAbilitySpecHandle();
}

bool UROPBTTask_PlayOpening::IsAbilityActive(UAbilitySystemComponent* ASC, const FGameplayAbilitySpecHandle& Handle)
{
    const FGameplayAbilitySpec* Spec = (ASC && Handle.IsValid()) ? ASC->FindAbilitySpecFromHandle(Handle) : nullptr;
    return Spec && Spec->IsActive();
}

void UROPBTTask_PlayOpening::MarkOpeningDone(UBehaviorTreeComponent& OwnerComp) const
{
    if (UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent())
    {
        Blackboard->SetValueAsEnum(InitialBehaviorKey.SelectedKeyName, static_cast<uint8>(EROPMonsterInitialBehavior::None));
    }
}
