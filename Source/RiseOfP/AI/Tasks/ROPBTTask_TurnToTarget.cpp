// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_TurnToTarget.h"
#include <AIController.h>
#include <Animation/AnimMontage.h>
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <BehaviorTree/Blackboard/BlackboardKeyType_Object.h>
#include <BehaviorTree/Blackboard/BlackboardKeyType_Vector.h>
#include <GameFramework/Character.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <Character/Components/ROPMoveMontageComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPBTTask_TurnToTarget::UROPBTTask_TurnToTarget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NodeName = TEXT("Turn To Target");

    bNotifyTick = true;
    bNotifyTaskFinished = true;

    /* 액터 또는 위치 키, 기본 TargetActor */
    BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UROPBTTask_TurnToTarget, BlackboardKey), AActor::StaticClass());
    BlackboardKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UROPBTTask_TurnToTarget, BlackboardKey));
    BlackboardKey.SelectedKeyName = TEXT("TargetActor");

    AcceptableAngle = 80.f;
    MaxTurnAngle = 120.f;
    RotateCooldown = 0.f;
    bFollowTarget = false;
    WarpTargetName = TEXT("TurnTarget");
    LeftActionName = TEXT("Turn_Left");
    RightActionName = TEXT("Turn_Right");
    PlayRate = 1.f;
    StopBlendOutTime = 0.2f;
}

EBTNodeResult::Type UROPBTTask_TurnToTarget::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    FROPTurnToTargetMemory* Memory = CastInstanceNodeMemory<FROPTurnToTargetMemory>(NodeMemory);
    *Memory = FROPTurnToTargetMemory();

    AAIController* AIController = OwnerComp.GetAIOwner();
    ACharacter* Character = AIController ? Cast<ACharacter>(AIController->GetPawn()) : nullptr;
    if (!Character)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] TurnToTarget : no character"), *GetNameSafe(AIController));
        return EBTNodeResult::Failed;
    }

    UROPMoveMontageComponent* MoveMontageComp = UROPGameplayFunctionLibrary::GetMoveMontageComponent(Character);
    if (!MoveMontageComp)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] TurnToTarget : no ROPMoveMontageComponent"), *GetNameSafe(Character));
        return EBTNodeResult::Failed;
    }

    FVector TargetLocation;
    AActor* TargetActor = nullptr;
    if (!GetTargetLocation(OwnerComp, TargetLocation, TargetActor))
    {
        return EBTNodeResult::Failed;
    }

    /* 몸 정면과 대상 방향의 Yaw 차이 (양수 = 오른쪽) */
    const FVector ToTarget = TargetLocation - Character->GetActorLocation();
    const float TargetYaw = ToTarget.Rotation().Yaw;
    const float DeltaYaw = FMath::FindDeltaAngleDegrees(Character->GetActorRotation().Yaw, TargetYaw);
    if (FMath::Abs(DeltaYaw) <= AcceptableAngle)
    {
        return EBTNodeResult::Succeeded;
    }

    /* 회전 쿨타임 중이면 돌지 않고 성공 (뒤의 이동은 그대로 진행) */
    if (RotateCooldown > 0.f && MoveMontageComp->GetTimeSinceLastTurn() < RotateCooldown)
    {
        return EBTNodeResult::Succeeded;
    }

    /*
     * 워핑 대상: 한 번에 MaxTurnAngle까지만 돈다 -> 시작할 때 방향 ± 제한 각도 쪽의 고정 지점.
     * 제한 안이고 bFollowTarget이면 대상 액터를 따라가는 대상으로 넘긴다.
     */
    const bool bClamped = MaxTurnAngle > 0.f && FMath::Abs(DeltaYaw) > MaxTurnAngle;
    AActor* WarpActor = (bFollowTarget && !bClamped) ? TargetActor : nullptr;
    FVector WarpLocation = TargetLocation;
    if (!WarpActor)
    {
        const float TurnYaw = bClamped ? FMath::Sign(DeltaYaw) * MaxTurnAngle : DeltaYaw;
        const FRotator FacingRot(0.f, Character->GetActorRotation().Yaw + TurnYaw, 0.f);
        WarpLocation = Character->GetActorLocation() + FacingRot.Vector() * 100.f;
    }

    const bool bTurnRight = DeltaYaw > 0.f;
    UAnimMontage* Montage = ResolveMontage(Character, bTurnRight);
    if (!Montage)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] TurnToTarget : can't find turn montage (%s)"), *GetNameSafe(Character),
            *(bTurnRight ? RightActionName : LeftActionName).ToString());
        return EBTNodeResult::Failed;
    }

    /* 끊김(다른 몽타주가 덮어씀) -> 실패. 노드는 여러 AI가 공유하므로 소유 BT를 약참조로 잡고 이 노드가 실행 중일 때만 */
    TWeakObjectPtr<UBehaviorTreeComponent> WeakOwnerComp(&OwnerComp);
    FSimpleDelegate OnInterrupted = FSimpleDelegate::CreateWeakLambda(this, [this, WeakOwnerComp]()
    {
        UBehaviorTreeComponent* Comp = WeakOwnerComp.Get();
        if (Comp && Comp->GetActiveNode() == this)
        {
            FinishLatentTask(*Comp, EBTNodeResult::Failed);
        }
    });

    /* 재생 + 모션 워핑 대상 지정은 컴포넌트가 맡는다 (턴 몽타주의 워핑 노티파이가 그쪽으로 몸을 돌림, 끝나면 대상 제거) */
    if (!MoveMontageComp->PlayTurnMontage(Montage, WarpTargetName, WarpActor, WarpLocation, PlayRate, StopBlendOutTime, OnInterrupted))
    {
        return EBTNodeResult::Failed;
    }
    Memory->Montage = Montage;

    return EBTNodeResult::InProgress;
}

void UROPBTTask_TurnToTarget::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    const FROPTurnToTargetMemory* Memory = CastInstanceNodeMemory<FROPTurnToTargetMemory>(NodeMemory);
    const AAIController* AIController = OwnerComp.GetAIOwner();
    const UROPMoveMontageComponent* MoveMontageComp = UROPGameplayFunctionLibrary::GetMoveMontageComponent(AIController ? AIController->GetPawn() : nullptr);

    /* 턴 몽타주가 끝까지 재생됐으면 성공 (끊김은 콜백이 실패로 끝냄) */
    if (!MoveMontageComp || !MoveMontageComp->IsTurnMontagePlaying(Memory->Montage.Get()))
    {
        FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
    }
}

void UROPBTTask_TurnToTarget::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult)
{
    FROPTurnToTargetMemory* Memory = CastInstanceNodeMemory<FROPTurnToTargetMemory>(NodeMemory);
    AAIController* AIController = OwnerComp.GetAIOwner();
    ACharacter* Character = AIController ? Cast<ACharacter>(AIController->GetPawn()) : nullptr;

    /* 중단된 경우 몽타주를 멈춘다 (이 태스크가 튼 몽타주가 아직 재생 중일 때만, 멈춤도 복제됨, 워핑 대상은 컴포넌트가 지움) */
    if (UROPMoveMontageComponent* MoveMontageComp = UROPGameplayFunctionLibrary::GetMoveMontageComponent(Character))
    {
        if (UAnimMontage* Montage = Memory->Montage.Get())
        {
            MoveMontageComp->StopTurnMontage(Montage);
        }
    }

    *Memory = FROPTurnToTargetMemory();
    Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}

uint16 UROPBTTask_TurnToTarget::GetInstanceMemorySize() const
{
    return sizeof(FROPTurnToTargetMemory);
}

void UROPBTTask_TurnToTarget::InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const
{
    InitializeNodeMemory<FROPTurnToTargetMemory>(NodeMemory, InitType);
}

void UROPBTTask_TurnToTarget::CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryClear::Type CleanupType) const
{
    CleanupNodeMemory<FROPTurnToTargetMemory>(NodeMemory, CleanupType);
}

FString UROPBTTask_TurnToTarget::GetStaticDescription() const
{
    return FString::Printf(TEXT("%s\nTurn if angle > %.0f deg, max %.0f deg per turn\nCooldown %.1f s%s"), *Super::GetStaticDescription(),
        AcceptableAngle, MaxTurnAngle, RotateCooldown, bFollowTarget ? TEXT(", follow target") : TEXT(""));
}

bool UROPBTTask_TurnToTarget::GetTargetLocation(UBehaviorTreeComponent& OwnerComp, FVector& OutLocation, AActor*& OutActor) const
{
    const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
    if (!Blackboard)
    {
        return false;
    }

    /* 키타입이 Actor인 경우 Actor의 현재 위치를 반환한다. */
    if (BlackboardKey.SelectedKeyType == UBlackboardKeyType_Object::StaticClass())
    {
        OutActor = Cast<AActor>(Blackboard->GetValue<UBlackboardKeyType_Object>(BlackboardKey.GetSelectedKeyID()));
        if (!OutActor)
        {
            return false;
        }
        OutLocation = OutActor->GetActorLocation();
        return true;
    }

    /* 키타입이 Vector인 경우 위치를 반환한다. */
    if (BlackboardKey.SelectedKeyType == UBlackboardKeyType_Vector::StaticClass())
    {
        OutLocation = Blackboard->GetValue<UBlackboardKeyType_Vector>(BlackboardKey.GetSelectedKeyID());
        return FAISystem::IsValidLocation(OutLocation);
    }
    return false;
}

UAnimMontage* UROPBTTask_TurnToTarget::ResolveMontage(const ACharacter* Character, bool bTurnRight) const
{
    if (UAnimMontage* Direct = bTurnRight ? TurnRightMontage : TurnLeftMontage)
    {
        return Direct;
    }

    const FName ActionName = bTurnRight ? RightActionName : LeftActionName;
    const UROPActionGroupComponent* ActionGroupComp = UROPGameplayFunctionLibrary::GetActionGroupComponent(Character);
    return (ActionGroupComp && !ActionName.IsNone()) ? ActionGroupComp->GetMontage(ActionName) : nullptr;
}
