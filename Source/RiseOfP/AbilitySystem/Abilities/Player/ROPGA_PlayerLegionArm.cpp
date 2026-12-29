// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_PlayerLegionArm.h"
#include <AbilitySystemComponent.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include <Data/ActionGroup/ROPActionSetData.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Defines/ROPHitResult.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Item/Data/Property/ROPItemProperty.h>

UROPGA_PlayerLegionArm::UROPGA_PlayerLegionArm()
{
    /* 어빌리티 식별 태그 (일반 콤보의 Ability.Action.Attack.Combo 대신) */
    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_Attack_LegionArm));

    /* 읽을 콤보 표 (리전암 아이템의 동작 데이터에서 찾는다) */
    ComboTableTag = ROPGameplayTags::Combo_LegionArm;

    /* 일반 공격·회피·착지·페이블아츠 중에도 그 몽타주의 리전암 구간이 열려 있으면 끊고 시작한다 (원작 ApplyInput_SlaveArm) */
    FGameplayTagContainer BypassTags;
    BypassTags.AddTag(ROPGameplayTags::State_UseAbility_Attack);
    BypassTags.AddTag(ROPGameplayTags::State_UseAbility_FableArt);
    BypassTags.AddTag(ROPGameplayTags::State_UseAbility_Dodge);
    BypassTags.AddTag(ROPGameplayTags::State_Reaction_Landing);
    SetActivationCancelWindow(FGameplayTagContainer(ROPGameplayTags::InputWindow_Apply_LegionArm), BypassTags);
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Action_Attack_Combo);
}

bool UROPGA_PlayerLegionArm::ShouldAbilityRespondToEvent(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayEventData* Payload) const
{
    if (!Super::ShouldAbilityRespondToEvent(ActorInfo, Payload))
    {
        return false;
    }

    /* 발동 전에는 CDO에서 불린다. 넘겨받은 ActorInfo만 쓴다 */
    const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
    const FROPComboData* Table = FindComboData(ActorInfo);
    if (!ASC || !Table || !Payload)
    {
        return false;
    }

    const FName StartAction = Table->FindStartAction(Payload->EventTag, ASC->GetOwnedGameplayTags());
    return !StartAction.IsNone() && HasLegionGaugeFor(ActorInfo, StartAction);
}

bool UROPGA_PlayerLegionArm::CanAdvanceToLink(const FROPComboLink& Link) const
{
    return Super::CanAdvanceToLink(Link) && HasLegionGaugeFor(GetCurrentActorInfo(), Link.NextAction);
}

const UROPActionSetData* UROPGA_PlayerLegionArm::FindActionSet(const FGameplayAbilityActorInfo* ActorInfo) const
{
    const FROPItemProperty_LegionArm* LegionArm = UROPGameplayFunctionLibrary::GetEquippedLegionArmProperty(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr);

    return LegionArm ? LegionArm->ActionSet.Get() : nullptr;
}

UAnimMontage* UROPGA_PlayerLegionArm::FindActionMontage(const FName& ActionName) const
{
    const UROPActionSetData* ActionSet = FindActionSet(GetCurrentActorInfo());

    return ActionSet ? ActionSet->FindActionMontage(ActionName) : nullptr;
}

void UROPGA_PlayerLegionArm::OnHitWindowOpened(int32 HitIndex, const FROPSkillHitRow* SkillHitRow)
{
    Super::OnHitWindowOpened(HitIndex, SkillHitRow);

    const UROPActionSetData* ActionSet = FindActionSet(GetCurrentActorInfo());
    const FROPActionDefinition* Action = ActionSet ? ActionSet->FindAction(GetCurrentActionName()) : nullptr;
    const FROPActionProperty_WeaponHit* WeaponHit = Action ? Action->GetProperty<FROPActionProperty_WeaponHit>() : nullptr;
    bWeaponHit = WeaponHit && WeaponHit->HitIndices.Contains(HitIndex);

    if (ConsumesGaugeOnHitWindow())
    {
        ConsumeLegionGauge();
    }
}

void UROPGA_PlayerLegionArm::ConsumeLegionGauge()
{
    const FName ActionName = GetCurrentActionName();
    const FROPActionProperty_LegionGaugeCost* Cost = FindGaugeCost(GetCurrentActorInfo(), ActionName);
    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!Cost || Cost->ConsumeGauge <= 0.f || !ASC || !ASC->HasAttributeSetForAttribute(UROPAttributeSetPlayer::GetLegionGaugeAttribute()))
    {
        return;
    }

    const float Before = ASC->GetNumericAttributeBase(UROPAttributeSetPlayer::GetLegionGaugeAttribute());
    const float After = FMath::Max(0.f, Before - Cost->ConsumeGauge);
    ASC->SetNumericAttributeBase(UROPAttributeSetPlayer::GetLegionGaugeAttribute(), After);

    UE_LOG(LogROPAbility, Verbose, TEXT("Consume Legion Gauge : %s %s (%.0f -> %.0f)"), *GetNameSafe(GetAvatarActorFromActorInfo()), *ActionName.ToString(), Before, After);
}

float UROPGA_PlayerLegionArm::GetHitAttackPower() const
{
    if (bWeaponHit)
    {
        return Super::GetHitAttackPower();
    }

    const FROPItemProperty_LegionArm* LegionArm = UROPGameplayFunctionLibrary::GetEquippedLegionArmProperty(GetAvatarActorFromActorInfo());
    return LegionArm ? LegionArm->AttackPower : 0.f;
}

void UROPGA_PlayerLegionArm::ApplyHitDamage(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow)
{
    /* 피격 리액션이 강인도 공격력을 들고 있는 무기가 아니라 리전암에서 읽게 한다 */
    FROPHitResult ArmHitResult = HitResult;
    if (!bWeaponHit)
    {
        ArmHitResult.HitSource = EROPHitSource::LegionArm;
    }

    Super::ApplyHitDamage(ArmHitResult, SkillHitRow);
}

void UROPGA_PlayerLegionArm::ConsumeMeleeHitBuffs()
{
    if (bWeaponHit)
    {
        Super::ConsumeMeleeHitBuffs();
    }
}

float UROPGA_PlayerLegionArm::GetFableGainOnAttack() const
{
    if (bWeaponHit)
    {
        return Super::GetFableGainOnAttack();
    }

    const FROPItemProperty_LegionArm* LegionArm = UROPGameplayFunctionLibrary::GetEquippedLegionArmProperty(GetAvatarActorFromActorInfo());
    return LegionArm ? LegionArm->FableGainOnAttack : 0.f;
}

const FROPActionProperty_LegionGaugeCost* UROPGA_PlayerLegionArm::FindGaugeCost(const FGameplayAbilityActorInfo* ActorInfo, const FName& ActionName) const
{
    const UROPActionSetData* ActionSet = FindActionSet(ActorInfo);
    const FROPActionDefinition* Action = ActionSet ? ActionSet->FindAction(ActionName) : nullptr;
    return Action ? Action->GetProperty<FROPActionProperty_LegionGaugeCost>() : nullptr;
}

bool UROPGA_PlayerLegionArm::HasLegionGaugeFor(const FGameplayAbilityActorInfo* ActorInfo, const FName& ActionName) const
{
    const FROPActionProperty_LegionGaugeCost* Cost = FindGaugeCost(ActorInfo, ActionName);
    if (!Cost || Cost->RequireGauge <= 0.f)
    {
        return true;
    }

    const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
    return ASC && ASC->HasAttributeSetForAttribute(UROPAttributeSetPlayer::GetLegionGaugeAttribute())
        && ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetLegionGaugeAttribute()) >= Cost->RequireGauge;
}
