// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_Death.h"
#include <AbilitySystemComponent.h>
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <AIController.h>
#include <BrainComponent.h>
#include <GameFramework/Character.h>
#include <GameFramework/CharacterMovementComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPGA_Death::UROPGA_Death()
{
    /* 서버가 발동하고 조작 중인 클라이언트도 실행한다 (본인 화면의 사망 몽타주용) */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;

    /* 체력 0 처리 Ability가 보내는 사망 이벤트로 발동 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Character_Death;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Reaction_Death));

    /* 사망 태그. 이 Ability는 끝나지 않으므로 계속 남는다 (다른 클라이언트에도 복제) */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Dead);

    /* 하던 행동·모드·다른 반응(기절, 소생 중)을 끊고, 죽은 동안 전부 막는다.
       (취소·차단은 이 Ability 자신에게는 적용되지 않는다) */
    const FGameplayTagContainer InterruptTags = FGameplayTagContainer::CreateFromArray(TArray<FGameplayTag>{
        ROPGameplayTags::Ability_Action,
        ROPGameplayTags::Ability_Mode,
        ROPGameplayTags::Ability_Reaction,
    });
    CancelAbilitiesWithTag.AppendTags(InterruptTags);
    BlockAbilitiesWithTag.AppendTags(InterruptTags);

    /* 이미 죽었으면 다시 발동하지 않는다 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Dead);
}

void UROPGA_Death::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!IsActive() || !ASC)
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    const bool bServer = HasAuthority(&ActivationInfo);

    StopAvatarMovement();

    /* 몽타주 선택 : 체력 0 처리 Ability가 이벤트 TargetTags에 실은 기절 여부와 쓰러진 방향.
       방향이 없으면(다른 곳에서 보낸 사망 이벤트) 가해자 위치로 정한다 */
    const FGameplayTagContainer EventTargetTags = TriggerEventData ? TriggerEventData->TargetTags : FGameplayTagContainer();
    const bool bWasDowned = EventTargetTags.HasTagExact(ROPGameplayTags::State_Downed);

    FGameplayTag FallDirection;
    if (EventTargetTags.HasTagExact(ROPGameplayTags::State_FallDirection_Back))
    {
        FallDirection = ROPGameplayTags::State_FallDirection_Back;
    }
    else if (EventTargetTags.HasTagExact(ROPGameplayTags::State_FallDirection_Front))
    {
        FallDirection = ROPGameplayTags::State_FallDirection_Front;
    }
    else
    {
        FallDirection = UROPGameplayFunctionLibrary::ResolveFallDirection(GetAvatarActorFromActorInfo(), TriggerEventData ? TriggerEventData->Instigator.Get() : nullptr);
    }

    const FName MontageActionName = UROPGameplayFunctionLibrary::MakeDirectionalActionName(bWasDowned ? DownedDeathActionName : DeathActionName, FallDirection);

    /* 사망 몽타주 : 서버(다른 클라이언트로 복제)와 조작 중인 클라이언트(본인 화면)에서 각각 재생.
       몽타주는 자동 블렌드 아웃을 꺼서 마지막 자세로 멈춰 있게 만들 것.
       Ability는 끝나지 않으므로 몽타주가 끝나도 아무것도 하지 않는다 */
    if (UAnimMontage* DeathMontage = FindActionMontage(MontageActionName))
    {
        UAbilityTask_PlayMontageAndWait* DeathMontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, DeathMontage);
        if (DeathMontageTask)
        {
            DeathMontageTask->ReadyForActivation();
        }
    }

    if (bServer)
    {
        StopAILogic();

        if (DestroyDelay > 0.f)
        {
            if (AActor* Avatar = GetAvatarActorFromActorInfo())
            {
                Avatar->SetLifeSpan(DestroyDelay);
            }
        }
    }
}

void UROPGA_Death::StopAvatarMovement() const
{
    const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
    UCharacterMovementComponent* MovementComponent = Character ? Character->GetCharacterMovement() : nullptr;
    if (!MovementComponent)
    {
        return;
    }

    /* 남은 속도만 없앤다. 이후 이동·회전은 이동 컴포넌트가 State.Dead를 보고 막는다 (Incapacitated) */
    MovementComponent->StopMovementImmediately();
}

void UROPGA_Death::StopAILogic() const
{
    const APawn* Pawn = Cast<APawn>(GetAvatarActorFromActorInfo());
    AAIController* AIController = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
    if (!AIController)
    {
        return;
    }

    AIController->StopMovement();

    if (UBrainComponent* BrainComponent = AIController->GetBrainComponent())
    {
        BrainComponent->StopLogic(TEXT("Dead"));
    }
}
