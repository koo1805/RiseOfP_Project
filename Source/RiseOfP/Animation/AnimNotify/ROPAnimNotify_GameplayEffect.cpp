// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotify_GameplayEffect.h"
#include <Components/SkeletalMeshComponent.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <GameplayEffect.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

void UROPAnimNotify_GameplayEffect::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::Notify(MeshComp, Animation, EventReference);

    /* GE는 서버만 걸고 푼다 */
    AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
    if (!Owner || !Owner->HasAuthority() || !EffectClass)
    {
        return;
    }

    /* 끊겼거나 블렌드 아웃 중인 재생의 노티파이는 무시한다 */
    if (!UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        return;
    }

    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner);
    if (!ASC)
    {
        return;
    }

    if (Mode == EROPNotifyGameplayEffectMode::Remove)
    {
        ASC->RemoveActiveGameplayEffectBySourceEffect(EffectClass, nullptr);
        return;
    }

    FGameplayEffectContextHandle EffectContext = ASC->MakeEffectContext();
    EffectContext.AddSourceObject(Owner);

    const FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(EffectClass, EffectLevel, EffectContext);
    if (SpecHandle.IsValid())
    {
        ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
    }
}

FString UROPAnimNotify_GameplayEffect::GetNotifyName_Implementation() const
{
    const TCHAR* ModeText = (Mode == EROPNotifyGameplayEffectMode::Remove) ? TEXT("Remove") : TEXT("Apply");
    return FString::Printf(TEXT("%s %s"), ModeText, EffectClass ? *EffectClass->GetName() : TEXT("GE"));
}
