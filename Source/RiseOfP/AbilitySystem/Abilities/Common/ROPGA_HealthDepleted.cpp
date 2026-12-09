// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_HealthDepleted.h"
#include <AbilitySystemComponent.h>
#include <AbilitySystemBlueprintLibrary.h>
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <Abilities/Tasks/AbilityTask_WaitDelay.h>
#include <GameFramework/PlayerState.h>
#include <GameFramework/Pawn.h>
#include <GlobalDefines/ROPGameplayTags.h>

UROPGA_HealthDepleted::UROPGA_HealthDepleted()
{
    /* 서버가 발동하고 조작 중인 클라이언트도 실행한다 (본인 화면의 기절 몽타주용) */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;

    /* AttributeSet이 체력 0일 때 보내는 이벤트로 발동 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Character_Health_Depleted;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Reaction_HealthDepleted));

    /* 기절 중 태그 (실행 중에만 붙고 끝나거나 취소되면 자동으로 빠진다. 다른 클라이언트에도 복제) */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Downed);

    /* 쓰러지면 하던 행동(Ability.Action.*)과 타겟잠금을 끊고, 쓰러져 있는 동안 막는다.
       다른 반응(Ability.Reaction.* : 소생, 사망)은 막지 않는다 */
    const FGameplayTagContainer InterruptTags = FGameplayTagContainer::CreateFromArray(TArray<FGameplayTag>{
        ROPGameplayTags::Ability_Action,
        ROPGameplayTags::Ability_Mode_TargetLock,
    });
    CancelAbilitiesWithTag.AppendTags(InterruptTags);
    BlockAbilitiesWithTag.AppendTags(InterruptTags);

    /* 이미 죽었으면 발동하지 않는다 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Dead);
}


void UROPGA_HealthDepleted::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!IsActive() || !ASC)
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    DepletedEventData = TriggerEventData ? *TriggerEventData : FGameplayEventData();

    /* 쓰러진 방향 : 이벤트 데이터는 서버와 조작 중인 클라이언트에 같이 오므로 양쪽이 같은 방향을 고른다 */
    FallDirection = ResolveFallDirection(GetAvatarActorFromActorInfo(), DepletedEventData.Instigator.Get());

    const bool bServer = HasAuthority(&ActivationInfo);

    /* 바로 사망 (몬스터 기본) */
    if (!bWaitForRevive)
    {
        if (bServer)
        {
            SendDeathEvent();

            /* 사망 Ability가 이미 이 Ability를 취소했을 수 있다 */
            if (IsActive())
            {
                EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
            }
        }
        /* 클라이언트는 서버의 종료를 기다린다 */
        return;
    }

    /* ---------- 기절 (플레이어) ---------- */

    /* 쓰러진 방향을 ASC에 남긴다 (서버·조작 중인 클라이언트 각각, 복제 안 함). 소생 Ability가 읽고 뗀다 */
    ASC->RemoveLooseGameplayTag(ROPGameplayTags::State_FallDirection_Front);
    ASC->RemoveLooseGameplayTag(ROPGameplayTags::State_FallDirection_Back);
    ASC->AddLooseGameplayTag(FallDirection);

    /* 기절 몽타주 : 서버(다른 클라이언트로 복제)와 조작 중인 클라이언트(본인 화면)에서 각각 재생한다.
       몽타주는 자동 블렌드 아웃이 꺼져 있어 마지막 자세로 멈춰 있다.
       끝나도 Ability는 계속 기절 상태로 남는다 (소생 Ability가 취소하거나 출혈 사망까지) */
    if (UAnimMontage* DownedMontage = FindActionMontage(MakeDirectionalActionName(DownedActionName, FallDirection)))
    {
        UAbilityTask_PlayMontageAndWait* DownedMontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, DownedMontage);
        if (DownedMontageTask)
        {
            DownedMontageTask->ReadyForActivation();
        }
    }

    if (!bServer)
    {
        return;
    }

    /* 출혈 사망 대기 */
    if (BleedOutTime > 0.f)
    {
        if (UAbilityTask_WaitDelay* BleedOutTask = UAbilityTask_WaitDelay::WaitDelay(this, BleedOutTime))
        {
            BleedOutTask->OnFinish.AddDynamic(this, &ThisClass::OnBleedOut);
            BleedOutTask->ReadyForActivation();
        }
    }
}

FGameplayTag UROPGA_HealthDepleted::ResolveFallDirection(const AActor* Target, const AActor* Instigator)
{
    if (!Target || !Instigator)
    {
        return ROPGameplayTags::State_FallDirection_Front;
    }

    /* 가해자가 PlayerState라면(플레이어 공격) 그 폰의 위치를 쓴다 */
    const AActor* InstigatorActor = Instigator;
    if (const APlayerState* InstigatorPlayerState = Cast<APlayerState>(Instigator))
    {
        if (const APawn* InstigatorPawn = InstigatorPlayerState->GetPawn())
        {
            InstigatorActor = InstigatorPawn;
        }
    }

    const FVector ToInstigator = (InstigatorActor->GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();

    /* 가해자 위치가 대상과 같으면(자기 자신 등) 정면으로 본다 */
    if (ToInstigator.IsNearlyZero())
    {
        return ROPGameplayTags::State_FallDirection_Front;
    }

    return FVector::DotProduct(Target->GetActorForwardVector().GetSafeNormal2D(), ToInstigator) >= 0.f
        ? ROPGameplayTags::State_FallDirection_Front
        : ROPGameplayTags::State_FallDirection_Back;
}

FName UROPGA_HealthDepleted::MakeDirectionalActionName(const FName& BaseName, const FGameplayTag& InFallDirection)
{
    const TCHAR* Suffix = InFallDirection.MatchesTagExact(ROPGameplayTags::State_FallDirection_Back) ? TEXT("_B") : TEXT("_F");
    return FName(*(BaseName.ToString() + Suffix));
}

void UROPGA_HealthDepleted::SendDeathEvent()
{
    FGameplayEventData DeathEventData = DepletedEventData;
    DeathEventData.EventTag = ROPGameplayTags::Event_Character_Death;

    /* 사망 Ability가 몽타주를 고르도록 쓰러진 방향과 기절 여부를 싣는다 */
    DeathEventData.TargetTags.AddTag(FallDirection);
    if (bWaitForRevive)
    {
        DeathEventData.TargetTags.AddTag(ROPGameplayTags::State_Downed);
    }

    UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(GetOwningActorFromActorInfo(), ROPGameplayTags::Event_Character_Death, DeathEventData);
}

void UROPGA_HealthDepleted::OnBleedOut()
{
    if (!IsActive())
    {
        return;
    }

    /* 사망 Ability가 이 Ability를 취소한다. 취소하지 않는 설정이면 여기서 끝낸다 */
    SendDeathEvent();

    if (IsActive())
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}
