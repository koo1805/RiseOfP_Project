// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_SelfRevive.h"
#include <AbilitySystemBlueprintLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Game/State/InGame/ROPGSInGame.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Data/Coop/ROPCoopRules.h>

UROPGA_SelfRevive::UROPGA_SelfRevive()
{
    /* 서버에서만 실행 (클라이언트 입력은 엔진이 서버 발동 요청으로 넘긴다) */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

    /* 누르는 순간 발동 */
    SetActivateInputTrigger(ETriggerEvent::Triggered);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Reaction_SelfRevive));

    /* 기절해 있고 기절 몽타주가 끝난 뒤에만, 죽었으면 안 된다 (서버에서 검사) */
    ActivationRequiredTags.AddTag(ROPGameplayTags::State_Downed);
    ActivationRequiredTags.AddTag(ROPGameplayTags::State_Downed_Settled);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Dead);

    /* 동료가 일으키는 중이면 셀프 소생하지 않는다 (동료 소생 우선, 게이지도 싼 쪽만 쓴다) */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Downed_BeingRevived);
}

void UROPGA_SelfRevive::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    if (IsActive() && HasAuthority(&ActivationInfo))
    {
        /* 소생되는 쪽 Ability가 처리한다 (기절 Ability를 취소하므로 State.Downed·Settled가 빠지고 전용 입력도 해제된다) */
        AActor* Owner = GetOwningActorFromActorInfo();

        AROPGSInGame* InGameState = UROPGameplayFunctionLibrary::GetROPGameState<AROPGSInGame>(this);
        if (InGameState && InGameState->IsRevivePhase() && InGameState->TryConsumeReviveGauge(InGameState->GetCoopRules()->SelfReviveCost))
        {
            FGameplayEventData EventData;
            EventData.EventTag = ROPGameplayTags::Event_Character_Revive;
            EventData.Instigator = Owner;
            EventData.Target = Owner;
            UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Owner, ROPGameplayTags::Event_Character_Revive, EventData);
        }
        else
        {
            UE_LOG(LogROPAbility, Log, TEXT("Self revive skipped : not revive phase or not enough revive gauge [%s]"), *GetNameSafe(Owner));
        }
    }

    if (IsActive())
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
    }
}

bool UROPGA_SelfRevive::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, OUT FGameplayTagContainer* OptionalRelevantTags) const
{
    if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
    {
        return false;
    }

    const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
    const AROPGSInGame* InGameState = UROPGameplayFunctionLibrary::GetROPGameState<AROPGSInGame>(Avatar);
    return InGameState && InGameState->IsRevivePhase() && InGameState->CanAffordRevive(InGameState->GetCoopRules()->SelfReviveCost);
}
