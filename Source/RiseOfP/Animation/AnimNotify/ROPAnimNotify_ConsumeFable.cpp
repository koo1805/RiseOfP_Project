// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotify_ConsumeFable.h"
#include <Components/SkeletalMeshComponent.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <Data/ActionGroup/ROPActionGroupData.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPAnimNotify_ConsumeFable::UROPAnimNotify_ConsumeFable()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(60, 120, 230, 255);
#endif
}

void UROPAnimNotify_ConsumeFable::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::Notify(MeshComp, Animation, EventReference);

    AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
    if (!Owner || !Owner->HasAuthority())
    {
        return;
    }

    /* 끊긴 재생(블렌드 아웃 중)에서는 빼지 않는다 */
    if (!UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        return;
    }

    /* 애니메이션 에디터 미리보기처럼 ASC·페이블이 없는 소유자면 아무것도 하지 않는다 */
    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner);
    if (!ASC || !ASC->HasAttributeSetForAttribute(UROPAttributeSetPlayer::GetFableAttribute()))
    {
        return;
    }

    const int32 Units = ConsumeUnitsOverride > 0 ? ConsumeUnitsOverride : FindConsumeUnits(Owner, Animation);
    if (Units <= 0)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("Consume Fable : no consume units for %s (no action with Fable Cost uses this montage)"), *GetNameSafe(Animation));
        return;
    }

    const float Before = ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetFableAttribute());
    const float After = FMath::Max(0.f, Before - Units * UROPAttributeSetPlayer::FablePointsPerUnit);
    ASC->ApplyModToAttribute(UROPAttributeSetPlayer::GetFableAttribute(), EGameplayModOp::Override, After);

    UE_LOG(LogROPAbility, Log, TEXT("Consume Fable : %s %s -%d units (%.0f -> %.0f)"), *GetNameSafe(Owner), *GetNameSafe(Animation), Units, Before, After);
}

int32 UROPAnimNotify_ConsumeFable::FindConsumeUnits(const AActor* Owner, const UAnimSequenceBase* Animation)
{
    const UROPActionGroupComponent* ActionGroupComponent = UROPGameplayFunctionLibrary::GetActionGroupComponent(Owner);
    const UROPActionGroupData* ActionGroup = ActionGroupComponent ? ActionGroupComponent->GetCurrentActionGroup() : nullptr;
    if (!ActionGroup || !Animation)
    {
        return 0;
    }

    for (const TPair<FName, FROPActionDefinition>& Pair : ActionGroup->Actions)
    {
        if (Pair.Value.Montage.Get() == Animation)
        {
            if (const FROPActionProperty_FableCost* Cost = Pair.Value.GetProperty<FROPActionProperty_FableCost>())
            {
                return Cost->ConsumeUnits;
            }
        }
    }
    return 0;
}

FString UROPAnimNotify_ConsumeFable::GetNotifyName_Implementation() const
{
    return ConsumeUnitsOverride > 0 ? FString::Printf(TEXT("Consume Fable (%d)"), ConsumeUnitsOverride) : TEXT("Consume Fable");
}
