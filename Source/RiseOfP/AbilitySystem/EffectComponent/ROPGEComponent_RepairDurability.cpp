#include "ROPGEComponent_RepairDurability.h"
#include <AbilitySystemComponent.h>
#include <GameplayEffect.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Item/Components/ROPInventoryManagerComponent.h>

UROPGEComponent_RepairDurability::UROPGEComponent_RepairDurability()
{
#if WITH_EDITORONLY_DATA
    EditorFriendlyName = TEXT("Repair Durability");
#endif
}

void UROPGEComponent_RepairDurability::OnGameplayEffectExecuted(FActiveGameplayEffectsContainer& ActiveGEContainer,
    FGameplayEffectSpec& GESpec, FPredictionKey& PredictionKey) const
{
    Super::OnGameplayEffectExecuted(ActiveGEContainer, GESpec, PredictionKey);

    /* 플레이어 ASC의 OwnerActor는 PlayerState이다 */
    const AActor* OwnerActor = ActiveGEContainer.Owner ? ActiveGEContainer.Owner->GetOwnerActor() : nullptr;
    if (UROPInventoryManagerComponent* Inventory = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(OwnerActor))
    {
        Inventory->RepairActiveWeaponDurability(RepairAmount, TEXT("Repair"));
    }
}
