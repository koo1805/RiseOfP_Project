// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Services/ROPBTService_UpdateCombatState.h"
#include <AbilitySystem/Subsystem/ROPDamageEventSubsystem.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <GameFramework/PlayerState.h>
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <BehaviorTree/BlackboardComponent.h>

#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Character/ROPCharacterBase.h>
#include <AI/Defines/ROPAIConsts.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Monster/AIController/ROPAIController.h>
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <Character/Monster/ROPMonsterBase.h>

UROPBTService_UpdateCombatState::UROPBTService_UpdateCombatState(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("홈 위치와 몬스터 간 거리 체크");

    bCreateNodeInstance = true;
    bNotifyBecomeRelevant = true;
    bNotifyCeaseRelevant = true;
    bNotifyTick = true;

    Interval = 0.5f;
    RandomDeviation = 0.1f;
}

void UROPBTService_UpdateCombatState::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    Super::OnBecomeRelevant(OwnerComp, NodeMemory);
    const AAIController* AI = OwnerComp.GetAIOwner();
    if (!bReactToPlayerDamage || DamageHandle.IsValid() || !AI || !AI->HasAuthority())
    {
        return;
    }

    if (auto* Events = AI->GetWorld()->GetSubsystem<UROPDamageEventSubsystem>())
    {
        DamageHandle = Events->OnDamageApplied.AddUObject(this,
            &UROPBTService_UpdateCombatState::HandlePlayerDamage, TWeakObjectPtr<UBehaviorTreeComponent>(&OwnerComp));
    }
}

void UROPBTService_UpdateCombatState::OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    if (DamageHandle.IsValid())
    {
        UWorld* World = OwnerComp.GetWorld();
        if (auto* Events = World ? World->GetSubsystem<UROPDamageEventSubsystem>() : nullptr)
        {
            Events->OnDamageApplied.Remove(DamageHandle);
        }
        DamageHandle.Reset();
    }
    Super::OnCeaseRelevant(OwnerComp, NodeMemory);
}

void UROPBTService_UpdateCombatState::HandlePlayerDamage(
    const FROPDamageEvent& Event, TWeakObjectPtr<UBehaviorTreeComponent> Tree)
{
    AAIController* AI = Tree.IsValid() ? Tree->GetAIOwner() : nullptr;
    if (!AI || Event.Target != AI->GetPawn() || Event.Damage <= 0.f)
    {
        return;
    }

    AROPMonsterBase* Monster = Cast<AROPMonsterBase>(Event.Target);
    UBlackboardComponent* BB = Tree->GetBlackboardComponent();
    if (!IsValid(Monster) || Monster->GetHealth() <= 0.f || Monster->IsDownedOrDead() ||
        !BB || !BB->IsVectorValueSet(BBKey::HomeLocationKey))
    {
        return;
    }

    const bool bReturning = BB->GetValueAsBool(BBKey::IsReturningKey);
    const bool bHadTarget = IsValid(BB->GetValueAsObject(BBKey::TargetActorKey));
    if (bHadTarget && !bReturning)
    {
        return;
    }

    const APlayerState* State = Cast<APlayerState>(Event.Instigator);
    APawn* Attacker = IsValid(State) ? State->GetPawn() : Cast<APawn>(Event.Instigator);
    if (!IsValid(Attacker))
    {
        Attacker = Cast<APawn>(Event.Causer);
    }
    if (!IsValid(Attacker) || !Attacker->IsPlayerControlled() ||
        UROPGameplayFunctionLibrary::IsDownedOrDead(Attacker))
    {
        return;
    }

    const FVector Location = Monster->GetActorLocation();
    const FVector Offset = Attacker->GetActorLocation() - Location;
    const double HomeDistance = FVector::Dist2D(Location, BB->GetValueAsVector(BBKey::HomeLocationKey));
    const float Limit = Monster->GetReturnDistance();
    // 기본 복귀 거리 밖에서는 다음 서비스 틱에도 전투 유지가 가능한 경우에만 복귀를 중단한다.
    if (HomeDistance >= Limit && (HomeDistance >= Limit + MaxReturnExtension ||
        KeepCombatRadius <= 0.f || Offset.Size() > KeepCombatRadius || !AI->LineOfSightTo(Attacker)))
    {
        return;
    }

    const float Angle = FRotator::ClampAxis(Offset.Rotation().Yaw - Monster->GetActorRotation().Yaw);
    BB->SetValueAsFloat(BBKey::TargetDistanceKey, static_cast<float>(Offset.Size2D()));
    BB->SetValueAsFloat(BBKey::TargetAngleKey, Angle);
    BB->SetValueAsObject(BBKey::TargetActorKey, Attacker);
    if (bReturning)
    {
        BB->SetValueAsBool(BBKey::IsReturningKey, false);
    }
    if (!bHadTarget)
    {
        if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Monster))
        {
            FGameplayEventData Wake;
            Wake.EventTag = ROPGameplayTags::Event_AI_Opening_Wake;
            Wake.Instigator = Attacker;
            Wake.Target = Attacker;
            ASC->HandleGameplayEvent(Wake.EventTag, &Wake);
        }
        if (auto* Skills = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster))
        {
            Skills->BeginCombat();
        }
    }
    if (UROPMonsterSkillComponent::IsDebugLogEnabled())
    {
        UE_LOG(LogROPCharacter, Log, TEXT("[MonsterReturn] %s hit by %s returning=%d angle=%.0f home=%.0f"),
            *GetNameSafe(Monster), *GetNameSafe(Attacker), bReturning, Angle, HomeDistance);
    }
}

void UROPBTService_UpdateCombatState::TickNode(
    UBehaviorTreeComponent& OwnerComp,
    uint8* NodeMemory,
    float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

    const AROPAIController* AIController =
        Cast<AROPAIController>(OwnerComp.GetAIOwner());

    AROPMonsterBase* Monster = AIController ? Cast<AROPMonsterBase>(AIController->GetPawn()) : nullptr;

    UBlackboardComponent* BBComp = OwnerComp.GetBlackboardComponent();

    if (!Monster || !BBComp || !BBComp->IsVectorValueSet(BBKey::HomeLocationKey))
    {
        return;
    }

    const FVector HomeLocation = BBComp->GetValueAsVector(BBKey::HomeLocationKey);

    const bool bIsReturning = BBComp->GetValueAsBool(BBKey::IsReturningKey);

    // 현재 집과의 거리
    const float HomeDistance = FVector::Dist2D(Monster->GetActorLocation(), HomeLocation);

    // 복귀하기 위한 최소 거리
    const float ReturnDistance = Monster->GetReturnDistance();

    /* 복귀 시작 */
    if (!bIsReturning)
    {
        if (HomeDistance >= ReturnDistance)
        {
            AActor* Target = Cast<AActor>(BBComp->GetValueAsObject(BBKey::TargetActorKey));
            const double Distance = IsValid(Target)
                ? FVector::Dist(Monster->GetActorLocation(), Target->GetActorLocation()) : -1.0;
            if (KeepCombatRadius > 0.f && HomeDistance < ReturnDistance + MaxReturnExtension
                && Distance >= 0.0 && Distance <= KeepCombatRadius
                && !UROPGameplayFunctionLibrary::IsDownedOrDead(Target)
                && AIController->LineOfSightTo(Target))
            {
                return;
            }

            if (UROPMonsterSkillComponent::IsDebugLogEnabled())
            {
                UE_LOG(LogROPCharacter, Log,
                    TEXT("[MonsterReturn] %s start Home=%s Position=%s HomeDistance=%.0f Limit=%.0f Extension=%.0f Target=%s Distance=%.0f"),
                    *GetNameSafe(Monster), *HomeLocation.ToString(), *Monster->GetActorLocation().ToString(),
                    HomeDistance, ReturnDistance, MaxReturnExtension, *GetNameSafe(Target), Distance);
            }
            BBComp->SetValueAsBool(BBKey::IsReturningKey, true);
            return;
        }

        if (BBComp->GetValueAsBool(BBKey::IsOpeningStandoffKey))
        {
            UpdateOpeningStandoff(Monster, BBComp);
        }

        return;
    }

    /* 복귀 완료 */
    if (HomeDistance <= HomeAcceptanceRadius)
    {
        // 타겟 정보 초기화
        BBComp->ClearValue(BBKey::TargetActorKey);

        BBComp->SetValueAsFloat(
            BBKey::TargetDistanceKey,
            TNumericLimits<float>::Max());

        BBComp->SetValueAsFloat(
            BBKey::TargetAngleKey,
            TNumericLimits<float>::Max());

        // 전투 종료 및 쿨타임 초기화
        if (UROPMonsterSkillComponent* SkillComp =
            UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster))
        {
            SkillComp->EndCombat();
        }

        // 복귀 상태 해제
        BBComp->SetValueAsBool(BBKey::IsReturningKey, false);

        return;
    }

    /* 재전투 가능 범위 */
    const float ReEngageDistance = ReturnDistance - ReCombatDistance;

    // 몬스터가 재전투 범위 밖이면 복귀 유지
    if (HomeDistance > ReEngageDistance)
    {
        return;
    }

    AActor* TargetActor = Cast<AActor>(
        BBComp->GetValueAsObject(BBKey::TargetActorKey));

    if (!IsValid(TargetActor))
    {
        return;
    }

    // 타겟이 재전투 범위 밖이면 복귀 유지
    const float TargetHomeDistance =
        FVector::Dist2D(TargetActor->GetActorLocation(), HomeLocation);

    if (TargetHomeDistance > ReEngageDistance)
    {
        return;
    }

    // 타겟과의 거리 검사
    const float TargetDistance =
        BBComp->GetValueAsFloat(BBKey::TargetDistanceKey);

    if (TargetDistance > ReCombatSightDistance)
    {
        return;
    }

    // 전방 180도 검사
    const float TargetAngle =
        BBComp->GetValueAsFloat(BBKey::TargetAngleKey);

    if (TargetAngle > 90.f && TargetAngle < 270.f)
    {
        return;
    }

    // 시야 확보 검사
    if (!AIController->LineOfSightTo(TargetActor))
    {
        return;
    }

    // 재전투 시작
    BBComp->SetValueAsBool(BBKey::IsReturningKey, false);
}

void UROPBTService_UpdateCombatState::UpdateOpeningStandoff(
    AROPMonsterBase* Monster,
    UBlackboardComponent* BBComp) const
{
    UROPMonsterSkillComponent* SkillComp =
        UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);

    if (!SkillComp)
    {
        return;
    }

    AActor* TargetActor = Cast<AActor>(BBComp->GetValueAsObject(BBKey::TargetActorKey));

    bool bTargetClose = false;

    /* 타깃과의 거리/높이를 가져온다. */
    if (IsValid(TargetActor))
    {
        const float TargetDistance = BBComp->GetValueAsFloat(BBKey::TargetDistanceKey);

        const float HeightDiff = FMath::Abs(
            Monster->GetActorLocation().Z - TargetActor->GetActorLocation().Z);

        bTargetClose =
            TargetDistance <= OpeningBreakDistance &&
            HeightDiff <= OpeningBreakHeight;
    }

    /* 타깃과의 거리가 특정 거리 미만이면 오프닝 키를 false로 변경. */
    if (SkillComp->IsSkillGlobalReady() 
        || bTargetClose 
        || (SkillComp->HasTimer(TEXT("CombatStart"))
            && SkillComp->IsTimerElapsed(TEXT("CombatStart")))
        )
    {
        BBComp->SetValueAsBool(
            BBKey::IsOpeningStandoffKey, false);

        SkillComp->ClearGlobalCooldown();
    }
}
