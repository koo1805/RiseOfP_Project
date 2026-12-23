// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWeaponAnimInstance.h"
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <GameFramework/Actor.h>

void UROPWeaponAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);

    WeaponAnimState = StateOverrides.IsEmpty() ? ResolveOwnerTagState() : StateOverrides.Last().StateName;
}

void UROPWeaponAnimInstance::PushStateOverride(int32 MontageInstanceId, const UObject* Source, FName StateName)
{
    /* 같은 요청이 남아 있으면 지우고 맨 뒤에 다시 넣는다 */
    PopStateOverride(MontageInstanceId, Source);

    FStateOverride& Override = StateOverrides.AddDefaulted_GetRef();
    Override.MontageInstanceId = MontageInstanceId;
    Override.Source = Source;
    Override.StateName = StateName;
}

void UROPWeaponAnimInstance::PopStateOverride(int32 MontageInstanceId, const UObject* Source)
{
    StateOverrides.RemoveAll([MontageInstanceId, Source](const FStateOverride& Override)
    {
        return Override.MontageInstanceId == MontageInstanceId && Override.Source == Source;
    });
}

FName UROPWeaponAnimInstance::ResolveOwnerTagState() const
{
    /* 무기 액터의 주인 = 무기를 든 캐릭터 */
    const AActor* WeaponActor = GetOwningActor();
    const AActor* WeaponOwner = WeaponActor ? WeaponActor->GetOwner() : nullptr;
    if (WeaponOwner && !OwnerTagStates.IsEmpty())
    {
        if (const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(WeaponOwner))
        {
            for (const TPair<FGameplayTag, FName>& Pair : OwnerTagStates)
            {
                if (ASC->HasMatchingGameplayTag(Pair.Key))
                {
                    return Pair.Value;
                }
            }
        }
    }

    return DefaultStateName;
}
