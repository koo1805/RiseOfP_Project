// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_TravelArrival.h"
#include <Engine/World.h>
#include <TimerManager.h>
#include <Player/Controller/ROPPlayerController.h>
#include <GlobalDefines/ROPGameplayTags.h>

#include UE_INLINE_GENERATED_CPP_BY_NAME(ROPGA_TravelArrival)

UROPGA_TravelArrival::UROPGA_TravelArrival()
{
    MotionActionName = TEXT("Travel_Arrive");

    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Character_Travel_Arrive;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);
}

void UROPGA_TravelArrival::OnMotionStarted()
{
    /* 조작 중인 머신 : 도착 대기가 끝났다 (이제부터 이동·행동은 이 Ability가 막는다) */
    AROPPlayerController* PlayerController = CurrentActorInfo ? Cast<AROPPlayerController>(CurrentActorInfo->PlayerController.Get()) : nullptr;
    if (PlayerController && PlayerController->IsLocalController())
    {
        PlayerController->FinishTravelArrival();
    }

    if (IsServer())
    {
        GetWorld()->GetTimerManager().SetTimer(ShowTimerHandle, this, &ThisClass::HandleShowTime, ShowDelay, false);
    }
}

void UROPGA_TravelArrival::OnMotionFinished()
{
    FinishMotion();
}

void UROPGA_TravelArrival::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        if (UWorld* World = GetWorld())
        {
            World->GetTimerManager().ClearTimer(ShowTimerHandle);
        }
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UROPGA_TravelArrival::HandleShowTime()
{
    SetAvatarHidden(false);
}
