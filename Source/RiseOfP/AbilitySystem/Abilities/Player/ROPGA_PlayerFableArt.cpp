// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_PlayerFableArt.h"
#include <AbilitySystemComponent.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <Data/ActionGroup/ROPActionGroupData.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPGA_PlayerFableArt::UROPGA_PlayerFableArt()
{
    /* 어빌리티 식별 태그 (일반 콤보의 Ability.Action.Attack.Combo 대신) */
    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_FableArt));

    /* 읽을 콤보 표 */
    ComboTableTag = ROPGameplayTags::Combo_FableArt;

    /* 실행 중 태그 : 공격과 같은 처리(가드·질주 끄기, 공격 중 위치 채택)를 받도록 State.UseAbility.Attack도 그대로 둔다 */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_UseAbility_FableArt);

    /* 일반 공격·회피·착지 중에도 그 몽타주의 페이블아츠 구간이 열려 있으면 끊고 시작한다 (원작 ApplyInput_Frenzy) */
    FGameplayTagContainer CancelWindows;
    CancelWindows.AddTag(ROPGameplayTags::InputWindow_Apply_FableArt);

    FGameplayTagContainer BypassTags;
    BypassTags.AddTag(ROPGameplayTags::State_UseAbility_Attack);
    BypassTags.AddTag(ROPGameplayTags::State_UseAbility_Dodge);
    BypassTags.AddTag(ROPGameplayTags::State_Reaction_Landing);
    SetActivationCancelWindow(CancelWindows, BypassTags);
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Action_Attack_Combo);
}

bool UROPGA_PlayerFableArt::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, OUT FGameplayTagContainer* OptionalRelevantTags) const
{
    if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
    {
        return false;
    }

    const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
    const UROPActionGroupComponent* ActionGroupComponent = UROPGameplayFunctionLibrary::GetActionGroupComponent(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr);
    const UROPActionGroupData* ActionGroup = ActionGroupComponent ? ActionGroupComponent->GetCurrentActionGroup() : nullptr;
    const FROPComboData* Table = ActionGroup ? ActionGroup->FindComboTable(ComboTableTag) : nullptr;
    if (!ASC || !Table)
    {
        return false;
    }

    /* 지금 상태로 고를 시작 동작 (가드 키를 누르고 있으면 손잡이, 아니면 날). 없으면 시작할 수 없다 */
    FGameplayTagContainer OwnerTags;
    ASC->GetOwnedGameplayTags(OwnerTags);
    const FName StartAction = Table->FindStartAction(ROPGameplayTags::Input_Ability_FableArt, OwnerTags);

    return !StartAction.IsNone() && HasFableUnitsFor(ActorInfo, StartAction);
}

FName UROPGA_PlayerFableArt::ResolveStartAction(const FGameplayEventData* TriggerEventData, const FROPComboData& ComboData, const FGameplayTagContainer& OwnerTags) const
{
    const FName StartAction = Super::ResolveStartAction(TriggerEventData, ComboData, OwnerTags);
    if (StartAction.IsNone())
    {
        return NAME_None;
    }

    if (!HasFableUnitsFor(CurrentActorInfo, StartAction))
    {
        UE_LOG(LogROPAbility, Verbose, TEXT("FableArt start refused : not enough fable units for %s"), *StartAction.ToString());
        return NAME_None;
    }

    return StartAction;
}

bool UROPGA_PlayerFableArt::CanAdvanceToLink(const FROPComboLink& Link) const
{
    return Super::CanAdvanceToLink(Link) && HasFableUnitsFor(CurrentActorInfo, Link.NextAction);
}

bool UROPGA_PlayerFableArt::HasFableUnitsFor(const FGameplayAbilityActorInfo* ActorInfo, const FName& ActionName) const
{
    const UROPActionGroupComponent* ActionGroupComponent = UROPGameplayFunctionLibrary::GetActionGroupComponent(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr);
    const UROPActionGroupData* ActionGroup = ActionGroupComponent ? ActionGroupComponent->GetCurrentActionGroup() : nullptr;
    const FROPActionProperty_FableCost* Cost = ActionGroup ? ActionGroup->FindFableCost(ActionName) : nullptr;
    if (!Cost || Cost->RequireUnits <= 0)
    {
        return true;
    }

    const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
    if (!ASC || !ASC->HasAttributeSetForAttribute(UROPAttributeSetPlayer::GetFableAttribute()))
    {
        return false;
    }

    const float Fable = ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetFableAttribute());
    return Fable >= Cost->RequireUnits * UROPAttributeSetPlayer::FablePointsPerUnit;
}
