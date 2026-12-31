// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_TravelDeparture.h"
#include <Camera/ROPCameraModifier_PostProcess.h>
#include <Camera/ROPPlayerCameraManager.h>
#include <Engine/World.h>
#include <TimerManager.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GameFramework/Pawn.h>
#include <GlobalDefines/ROPGameplayTags.h>

#include UE_INLINE_GENERATED_CPP_BY_NAME(ROPGA_TravelDeparture)

UROPGA_TravelDeparture::UROPGA_TravelDeparture()
{
    MotionActionName = TEXT("Travel_Depart");

    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Character_Travel_Depart;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    /* 쓰러져 있으면 앉는 동작을 하지 않는다 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Downed);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Dead);
}

void UROPGA_TravelDeparture::OnMotionStarted()
{
    FTimerManager& TimerManager = GetWorld()->GetTimerManager();

    const APawn* AvatarPawn = Cast<APawn>(GetAvatarActorFromActorInfo());
    if (ScreenEffectClass && AvatarPawn && AvatarPawn->IsLocallyControlled())
    {
        TimerManager.SetTimer(ScreenEffectTimerHandle, this, &ThisClass::HandleScreenEffectTime, ScreenEffectDelay, false);
    }

    if (!IsServer())
    {
        return;
    }

    TimerManager.SetTimer(HideTimerHandle, this, &ThisClass::HandleHideTime, HideDelay, false);
    TimerManager.SetTimer(MaxDurationTimerHandle, FTimerDelegate::CreateUObject(this, &ThisClass::FinishMotion), MaxDuration, false);
}

void UROPGA_TravelDeparture::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        if (UWorld* World = GetWorld())
        {
            World->GetTimerManager().ClearTimer(HideTimerHandle);
            World->GetTimerManager().ClearTimer(MaxDurationTimerHandle);
            World->GetTimerManager().ClearTimer(ScreenEffectTimerHandle);
        }

        /* 맵이 바뀌지 않고 끝났으면 화면을 되돌린다 */
        if (UROPCameraModifier_PostProcess* Effect = ScreenEffect.Get())
        {
            Effect->DisableModifier();
            ScreenEffect.Reset();
        }

        /* 이 몽타주는 끝 자세에서 멈춰 있다 (흩어진 몸이 이동 직전에 다시 보이지 않게). 맵이 바뀌지 않고 끝났으면 직접 멈춘다 */
        MontageStop();
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UROPGA_TravelDeparture::HandleHideTime()
{
    SetAvatarHidden(true);
}

void UROPGA_TravelDeparture::HandleScreenEffectTime()
{
    if (AROPPlayerCameraManager* CameraManager = UROPGameplayFunctionLibrary::GetROPPlayerCameraManager(GetAvatarActorFromActorInfo()))
    {
        ScreenEffect = Cast<UROPCameraModifier_PostProcess>(CameraManager->AddNewCameraModifier(ScreenEffectClass));
    }
}
