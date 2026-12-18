// Fill out your copyright notice in the Description page of Project Settings.


#include "AbilitySystem/GameplayCue/ROPGameplayCueNotify_HitAdditive.h"
#include <Animation/ROPAnimInstance.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

#include <GameFramework/Character.h>
#include <Components/SkeletalMeshComponent.h>
#include <HAL/IConsoleManager.h>

namespace
{
    // 디버그 로그 (ROP.Debug.HitTrace 1 이상)
    bool IsHitAdditiveDebugEnabled()
    {
        static const IConsoleVariable* HitTraceDebugCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.HitTrace"));
        return HitTraceDebugCVar && HitTraceDebugCVar->GetInt() >= 1;
    }
}

UROPGameplayCueNotify_HitAdditive::UROPGameplayCueNotify_HitAdditive()
{
    GameplayCueTag = ROPGameplayTags::GameplayCue_Character_HitAdditive;
}

bool UROPGameplayCueNotify_HitAdditive::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
    const ACharacter* Character = Cast<ACharacter>(MyTarget);
    USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
    UROPAnimInstance* AnimInstance = Mesh ? Cast<UROPAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
    if (nullptr == AnimInstance)
    {
        return false;
    }

    const FVector2D Direction(Parameters.Normal.X, Parameters.Normal.Y);
    const float PlayRate = (Parameters.RawMagnitude > 0.f) ? Parameters.RawMagnitude : 1.f;

    AnimInstance->PlayHitAdditive(Direction, PlayRate);

    if (IsHitAdditiveDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("HitAdditive : %s (Right %.2f, Front %.2f, Rate %.2f)"),
            *GetNameSafe(MyTarget), Direction.X, Direction.Y, PlayRate);
    }

    return true;
}
