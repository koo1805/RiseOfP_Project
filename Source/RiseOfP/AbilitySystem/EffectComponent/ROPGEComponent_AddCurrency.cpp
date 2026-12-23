#include "ROPGEComponent_AddCurrency.h"
#include <AbilitySystemComponent.h>
#include <GameplayEffect.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Player/Currency/ROPCurrencyManagerComponent.h>
#include <Player/State/ROPPlayerState.h>

UROPGEComponent_AddCurrency::UROPGEComponent_AddCurrency()
{
#if WITH_EDITORONLY_DATA
    EditorFriendlyName = TEXT("Add Currency");
#endif
}

void UROPGEComponent_AddCurrency::OnGameplayEffectExecuted(FActiveGameplayEffectsContainer& ActiveGEContainer,
    FGameplayEffectSpec& GESpec, FPredictionKey& PredictionKey) const
{
    Super::OnGameplayEffectExecuted(ActiveGEContainer, GESpec, PredictionKey);

    /* 플레이어 ASC의 OwnerActor는 PlayerState이다 */
    const AROPPlayerState* PlayerState = ActiveGEContainer.Owner
        ? Cast<AROPPlayerState>(ActiveGEContainer.Owner->GetOwnerActor()) : nullptr;
    UROPCurrencyManagerComponent* CurrencyManagerComponent =
        PlayerState ? PlayerState->GetCurrencyManagerComponent() : nullptr;
    if (!CurrencyManagerComponent)
    {
        return;
    }

    const int32 Amount = FMath::RoundToInt32(
        GESpec.GetSetByCallerMagnitude(ROPGameplayTags::Data_Currency_Amount, true, 0.f));
    if (Amount <= 0)
    {
        UE_LOG(LogROPAbilitySystem, Warning, TEXT("[%s] Data.Currency.Amount is not set"), *GetNameSafe(GetOwner()));
        return;
    }

    CurrencyManagerComponent->AddCurrency(CurrencyTag, Amount);
}