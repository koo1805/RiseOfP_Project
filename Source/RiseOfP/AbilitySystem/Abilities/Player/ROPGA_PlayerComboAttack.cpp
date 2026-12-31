// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_PlayerComboAttack.h"
#include <AbilitySystemComponent.h>
#include <AbilitySystem/Component/ROPAbilitySystemComponent.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <MotionWarpingComponent.h>
#include <GameFramework/CharacterMovementComponent.h>
#include <Character/Player/ROPPlayerCharacter.h>
#include <Character/Components/ROPTargetLockComponent.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <AbilitySystem/Defines/ROPComboNetDebug.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>
#include <Character/Defines/ROPHitResult.h>
#include <Data/SkillHit/ROPSkillHitRow.h>
#include <Item/Data/Property/ROPItemProperty.h>
#include <Item/Components/ROPInventoryManagerComponent.h>
#include <GameplayEffect.h>

/* 페이블 충전 로그 (서버) : ROP.Debug.Fable 1 -> 퍼펙트 가드 충전(UROPPendingHitComponent)도 이 변수를 이름으로 찾아 쓴다 */
static TAutoConsoleVariable<int32> CVarROPDebugFable(
    TEXT("ROP.Debug.Fable"),
    0,
    TEXT("1 : 공격 / 퍼펙트 가드로 페이블을 채울 때 로그를 남긴다 (서버)"));

UROPGA_PlayerComboAttack::UROPGA_PlayerComboAttack()
{
    /* Ability 활성화 입력 트리거 지정 */
    SetActivateInputTrigger(ETriggerEvent::Started);

    /* 약 / 강 입력에 따라 시작 동작이 달라진다. 발동 입력을 서버도 알 수 있게 이벤트 데이터로 발동한다 */
    SetActivateWithInputEvent(true);

    /* 리전암 몽타주의 공격 구간에서도 끊고 시작한다 (리전암도 State.UseAbility.Attack을 붙이므로 통과 태그는 부모의 것으로 된다) */
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Action_Attack_LegionArm);

    /* 비무장 구역에서는 공격할 수 없다. 이 클래스를 상속하는 페이블아츠 / 리전암도 함께 막힌다 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Peace);
}

void UROPGA_PlayerComboAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    ReservedInputTag = FGameplayTag();
    HeldInputTags.Reset();

    /* 발동시킨 입력이 지금 눌려 있으면 기록한다. (발동 입력은 OnNotifyAbilityInput으로 오지 않으므로 여기서 넣는다)
       강공격으로 시작해 곧바로 떼면 차지 구간이 열릴 때 일반 강공격으로 넘어간다.
       선입력으로 발동했으면 그 사이에 이미 뗐을 수 있으므로 ASC에 확인한다 */
    const UROPAbilitySystemComponent* ROPASC = ActorInfo ? Cast<UROPAbilitySystemComponent>(ActorInfo->AbilitySystemComponent.Get()) : nullptr;
    if (IsLocallyControlled() && TriggerEventData && TriggerEventData->EventTag.IsValid() && ROPASC && ROPASC->IsInputHeld(TriggerEventData->EventTag))
    {
        HeldInputTags.AddTag(TriggerEventData->EventTag);
    }

    /* 첫 몽타주의 회전 구간이 쓸 방향 (몽타주는 Super에서 재생된다) */
    UpdateAttackFacingWarpTarget();

    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
}

void UROPGA_PlayerComboAttack::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        /* InstancedPerActor라 다음 발동에 남지 않게 비운다 */
        ReservedInputTag = FGameplayTag();
        HeldInputTags.Reset();
        ClearAttackFacingWarpTarget();
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UROPGA_PlayerComboAttack::OnNotifyAbilityInput(const FInputActionValue& InputActionValue, const FGameplayTag& InputTag, ETriggerEvent InputTrigger)
{
    Super::OnNotifyAbilityInput(InputActionValue, InputTag, InputTrigger);

    if (InputTrigger == GetInputPressedTrigger())
    {
        HeldInputTags.AddTag(InputTag);
        HandleInputPressed(InputTag);
    }
    else if (InputTrigger == GetInputReleasedTrigger())
    {
        HeldInputTags.RemoveTag(InputTag);

        /* 차지 구간 안에서 키를 떼면 일반 강공격으로 넘어간다 */
        TryChargeCancel();
    }
}

void UROPGA_PlayerComboAttack::ClearReservedInput()
{
    Super::ClearReservedInput();

    ReservedInputTag = FGameplayTag();
}

void UROPGA_PlayerComboAttack::HandleInputPressed(const FGameplayTag& InputTag)
{
    /* 공격하면서 비무장 구역에 들어왔으면 지금 동작까지만 하고 더 이어 가지 않는다 */
    const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (ASC && ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Peace))
    {
        return;
    }

    /* 현재 동작에 이 입력으로 넘어가는 연결이 없으면 무시 */
    const FROPComboLink* Link = FindPressLink(InputTag);
    if (!Link)
    {
        return;
    }

    /* 적용 구간이 열려 있으면 바로 넘긴다 */
    if (IsInputWindowOpen(Link->ApplyWindowTag))
    {
        ReservedInputTag = FGameplayTag();
        TryAdvance(*Link);
        return;
    }

    /* 예약 구간이면 기억해 둔다. 적용 구간이 열리면 OnInputWindowOpened에서 넘긴다.
       이미 기억해 둔 입력이 있으면 마지막 입력으로 바꾼다 */
    if (IsInputWindowOpen(ROPGameplayTags::InputWindow_Reserve))
    {
        ReservedInputTag = InputTag;
    }
}

FGameplayTag UROPGA_PlayerComboAttack::GetStartInputTag(const FGameplayEventData* TriggerEventData) const
{
    /* 발동시킨 입력 태그는 이벤트 데이터로 온다 (bActivateWithInputEvent).
       발동 요청과 같은 RPC로 서버에 전달되므로 클라이언트와 서버가 같은 값을 받는다. */
    if (!TriggerEventData || !TriggerEventData->EventTag.IsValid())
    {
        return FGameplayTag();
    }

    /* 클라이언트가 보낸 값이므로, 이 Ability에 실제로 지정된 입력 태그일 때만 받아들인다 */
    const FGameplayAbilitySpec* Spec = GetCurrentAbilitySpec();
    if (!Spec || !Spec->GetDynamicSpecSourceTags().HasTagExact(TriggerEventData->EventTag))
    {
        return FGameplayTag();
    }

    return TriggerEventData->EventTag;
}

void UROPGA_PlayerComboAttack::FillActivationEventData(const FGameplayAbilityActorInfo* ActorInfo, FGameplayEventData& EventData) const
{
    /* 발동 전이라 CDO에서 불린다. 넘겨받은 ActorInfo만 쓴다 */
    const UROPCharacterMovementComponent* MoveComp = ActorInfo ? Cast<UROPCharacterMovementComponent>(ActorInfo->MovementComponent.Get()) : nullptr;
    if (!MoveComp)
    {
        return;
    }

    /* TargetData는 핸들이 소유한다 (핸들이 사라질 때 해제) */
    FROPGameplayAbilityTargetData_ComboStart* StartData = new FROPGameplayAbilityTargetData_ComboStart();
    StartData->bSprinting = MoveComp->WasSprintMovingWithin(SprintAttackGraceTime);

    EventData.TargetData.Add(StartData);
}

bool UROPGA_PlayerComboAttack::ReadSprintingFromEventData(const FGameplayEventData* TriggerEventData)
{
    if (!TriggerEventData)
    {
        return false;
    }

    for (int32 Index = 0; Index < TriggerEventData->TargetData.Num(); ++Index)
    {
        const FGameplayAbilityTargetData* Data = TriggerEventData->TargetData.Get(Index);
        if (Data && Data->GetScriptStruct() == FROPGameplayAbilityTargetData_ComboStart::StaticStruct())
        {
            return static_cast<const FROPGameplayAbilityTargetData_ComboStart*>(Data)->bSprinting;
        }
    }

    return false;
}

FName UROPGA_PlayerComboAttack::ResolveStartAction(const FGameplayEventData* TriggerEventData, const FROPComboData& ComboData, const FGameplayTagContainer& OwnerTags) const
{
    const bool bClientSprinting = ReadSprintingFromEventData(TriggerEventData);
    const bool bSprintAccepted = AcceptSprintStart(bClientSprinting);

    FName StartAction;
    if (bSprintAccepted)
    {
        /* 조건 태그는 시작 동작을 고르는 데만 쓴다 (ASC에는 붙이지 않는다) */
        FGameplayTagContainer StartTags = OwnerTags;
        StartTags.AddTag(ROPGameplayTags::State_Sprint_Recent);
        StartAction = ComboData.FindStartAction(GetStartInputTag(TriggerEventData), StartTags);
    }
    else
    {
        StartAction = Super::ResolveStartAction(TriggerEventData, ComboData, OwnerTags);
    }

    /* 확인용 (ROP.Debug.ComboNet) : 받은 질주 여부, 받아들였는지, 고른 시작 동작. 조작 중인 클라이언트와 서버가 같아야 한다 */
    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("ComboStart input=%s sprinting=%d accepted=%d start=%s"),
        TriggerEventData ? *TriggerEventData->EventTag.ToString() : TEXT("None"), bClientSprinting ? 1 : 0, bSprintAccepted ? 1 : 0, *StartAction.ToString());

    return StartAction;
}

bool UROPGA_PlayerComboAttack::AcceptSprintStart(bool bClientSprinting) const
{
    if (!bClientSprinting)
    {
        return false;
    }

    /* 직접 판정한 머신은 그대로 쓴다 */
    if (IsLocallyControlled())
    {
        return true;
    }

    /* 원격 플레이어의 요청 : 서버 자기 기록으로 확인한다 */
    const FGameplayAbilityActorInfo* ActorInfo = GetCurrentActorInfo();
    const UROPCharacterMovementComponent* MoveComp = ActorInfo ? Cast<UROPCharacterMovementComponent>(ActorInfo->MovementComponent.Get()) : nullptr;
    return MoveComp && MoveComp->WasSprintMovingWithin(ServerSprintAttackTolerance);
}

void UROPGA_PlayerComboAttack::OnComboAdvanced(const FName& NewAction)
{
    Super::OnComboAdvanced(NewAction);

    /* 새 동작에서는 새로 입력을 받는다. (눌려 있는 키 정보는 그대로 둔다) */
    ReservedInputTag = FGameplayTag();

    /* 새 몽타주의 회전 구간이 쓸 방향 (넘어가는 순간의 잠금 대상 / 입력 방향) */
    UpdateAttackFacingWarpTarget();
}

void UROPGA_PlayerComboAttack::OnFallAttackLanded()
{
    Super::OnFallAttackLanded();

    /* 발동할 때 정한 방향은 떨어지기 전 것이다. 착지 순간의 잠금 대상 / 입력 방향으로 다시 정한다 */
    UpdateAttackFacingWarpTarget();
}

void UROPGA_PlayerComboAttack::UpdateAttackFacingWarpTarget()
{
    AActor* Avatar = GetAvatarActorFromActorInfo();
    UMotionWarpingComponent* MotionWarpingComp = UROPGameplayFunctionLibrary::GetMotionWarpingComponent(Avatar);
    if (!Avatar || !MotionWarpingComp || AttackFacingWarpTargetName.IsNone())
    {
        return;
    }

    /* 잠금 중 : 대상을 따라간다 (구간 동안 대상이 움직여도 계속 그쪽으로 돈다) */
    if (const AROPPlayerCharacter* PlayerCharacter = Cast<AROPPlayerCharacter>(Avatar))
    {
        if (const UROPTargetLockComponent* TargetLockComp = PlayerCharacter->GetTargetLockComponent())
        {
            const AActor* Target = TargetLockComp->GetLockedTarget();
            if (IsValid(Target) && Target->GetRootComponent())
            {
                MotionWarpingComp->AddOrUpdateWarpTargetFromComponent(AttackFacingWarpTargetName, Target->GetRootComponent(), NAME_None, true,
                    EWarpTargetLocationOffsetDirection::TargetsForwardVector, FVector::ZeroVector, FRotator::ZeroRotator);
                return;
            }
        }
    }

    /* 잠금이 아님 : 지금 이동 입력 방향 (조작 중인 클라이언트와 서버 모두 이동 컴포넌트의 가속도로 안다) */
    if (const ACharacter* Character = Cast<ACharacter>(Avatar))
    {
        if (const UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
        {
            const FVector Accel = MoveComp->GetCurrentAcceleration().GetSafeNormal2D();
            if (!Accel.IsNearlyZero() && MoveComp->GetCurrentAcceleration().Size2D() > MinInputAcceleration)
            {
                MotionWarpingComp->AddOrUpdateWarpTargetFromLocation(AttackFacingWarpTargetName,
                    Avatar->GetActorLocation() + Accel * InputFacingDistance);
                return;
            }
        }
    }

    /* 입력도 없음 : 이전 동작의 방향이 남지 않게 지운다 (회전 구간은 아무것도 안 함) */
    MotionWarpingComp->RemoveWarpTarget(AttackFacingWarpTargetName);
}

void UROPGA_PlayerComboAttack::ClearAttackFacingWarpTarget()
{
    if (UMotionWarpingComponent* MotionWarpingComp = UROPGameplayFunctionLibrary::GetMotionWarpingComponent(GetAvatarActorFromActorInfo()))
    {
        if (!AttackFacingWarpTargetName.IsNone())
        {
            MotionWarpingComp->RemoveWarpTarget(AttackFacingWarpTargetName);
        }
    }
}

void UROPGA_PlayerComboAttack::OnInputWindowOpened(const FGameplayTag& WindowTag)
{
    Super::OnInputWindowOpened(WindowTag);

    /* 입력 판단은 조작 중인 머신에서만 한다 */
    if (!IsLocallyControlled())
    {
        return;
    }

    /* 차지 구간이 열렸다. 키가 이미 떼어져 있으면(짧게 누름) 일반 강공격으로 넘어간다 */
    if (WindowTag == ROPGameplayTags::InputWindow_Apply_Attack_Charge)
    {
        TryChargeCancel();
        return;
    }

    /* 기억해 둔 입력이 있고, 열린 구간이 그 연결의 적용 구간이면 넘긴다 */
    if (!ReservedInputTag.IsValid())
    {
        return;
    }

    const FROPComboLink* Link = FindPressLink(ReservedInputTag);
    if (!Link || Link->ApplyWindowTag != WindowTag)
    {
        return;
    }

    ReservedInputTag = FGameplayTag();
    TryAdvance(*Link);
}

const FROPComboLink* UROPGA_PlayerComboAttack::FindPressLink(const FGameplayTag& InputTag) const
{
    const TArray<FROPComboLink>* Links = GetCurrentLinks();
    if (!Links)
    {
        return nullptr;
    }

    for (const FROPComboLink& Link : *Links)
    {
        /* 차지 구간과 리전암 떼기 구간의 연결은 "누름"이 아니라 "떼어져 있음"으로, 누르고 있기 구간의 연결은 "눌려 있음"으로 넘어가므로 제외한다.
           적용 구간을 지정하지 않은 연결은 넘어갈 수 없다 (데이터 오류) */
        if (Link.bEnabled &&
            Link.InputTag == InputTag &&
            Link.ApplyWindowTag.IsValid() &&
            Link.ApplyWindowTag != ROPGameplayTags::InputWindow_Apply_Attack_Charge &&
            Link.ApplyWindowTag != ROPGameplayTags::InputWindow_Apply_LegionArmHold &&
            Link.ApplyWindowTag != ROPGameplayTags::InputWindow_Apply_LegionArmRelease &&
            Link.ApplyWindowTag != ROPGameplayTags::InputWindow_Apply_LegionArmRepulse &&
            Link.ApplyWindowTag != ROPGameplayTags::InputWindow_Apply_LegionArmSmash)
        {
            return &Link;
        }
    }

    return nullptr;
}

const FROPComboLink* UROPGA_PlayerComboAttack::FindChargeLink() const
{
    const TArray<FROPComboLink>* Links = GetCurrentLinks();
    if (!Links)
    {
        return nullptr;
    }

    for (const FROPComboLink& Link : *Links)
    {
        if (Link.bEnabled && Link.ApplyWindowTag == ROPGameplayTags::InputWindow_Apply_Attack_Charge)
        {
            return &Link;
        }
    }

    return nullptr;
}

bool UROPGA_PlayerComboAttack::ShouldKeepCharging(const FROPComboLink& ChargeLink) const
{
    return IsInputHeld(ChargeLink.InputTag);
}

void UROPGA_PlayerComboAttack::TryChargeCancel()
{
    if (!IsLocallyControlled())
    {
        return;
    }

    /* 현재 동작에 차지 연결이 없으면 해당 없음 */
    const FROPComboLink* Link = FindChargeLink();
    if (!Link)
    {
        return;
    }

    /* 차지 구간이 아니다 */
    if (!IsInputWindowOpen(Link->ApplyWindowTag))
    {
        return;
    }

    /* 아직 누르고 있다 → 차지 계속 */
    if (ShouldKeepCharging(*Link))
    {
        return;
    }

    /* 떼어져 있다 → 차지를 그만두고 일반 강공격으로 */
    ReservedInputTag = FGameplayTag();
    TryAdvance(*Link);
}

#pragma region[Fable]
void UROPGA_PlayerComboAttack::OnHitDamageApplied(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow)
{
    Super::OnHitDamageApplied(HitResult, SkillHitRow);

    ApplyFableGainOnHit(HitResult, SkillHitRow);
    RecoverGuardRegainOnHit(SkillHitRow);
    ConsumeMeleeHitBuffs();
    ConsumeWeaponDurabilityOnHit(SkillHitRow);
}

void UROPGA_PlayerComboAttack::ConsumeMeleeHitBuffs()
{
    /* 근접 타격을 한 번 맞히면 사라지는 버프 (State.Buff.ConsumeOnMeleeHit 를 부여하는 GE) 를 지운다.
       데미지를 적용한 직후에 불리므로 이번 타격까지는 버프가 반영된다. 서버에서만 불린다 */
    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!ASC || !ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Buff_ConsumeOnMeleeHit))
    {
        return;
    }

    ASC->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(ROPGameplayTags::State_Buff_ConsumeOnMeleeHit));
}

void UROPGA_PlayerComboAttack::ApplyFableGainOnHit(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow)
{
    if (!FableGainEffectClass)
    {
        return;
    }

    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (nullptr == ASC || nullptr == ASC->GetSet<UROPAttributeSetPlayer>())
    {
        return;
    }

    const float GainRatio = SkillHitRow ? SkillHitRow->FableGainRatio : 0.f;
    const float WeaponGain = GetFableGainOnAttack();
    const float Gain = WeaponGain * GainRatio;

    if (CVarROPDebugFable.GetValueOnGameThread() >= 1)
    {
        UE_LOG(LogROPAbility, Log, TEXT("Fable gain (attack) : %s -> %s (Row : %s, Weapon : %.0f x Ratio : %.3f = %.1f)"),
            *GetNameSafe(GetAvatarActorFromActorInfo()), *GetNameSafe(HitResult.Target.Get()), *HitResult.SkillHitRowName.ToString(),
            WeaponGain, GainRatio, Gain);
    }

    if (Gain <= 0.f)
    {
        return;
    }

    const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(FableGainEffectClass, GetAbilityLevel());
    if (!SpecHandle.IsValid())
    {
        return;
    }

    SpecHandle.Data->SetSetByCallerMagnitude(ROPGameplayTags::Data_Fable_Gain, Gain);
    ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

void UROPGA_PlayerComboAttack::RecoverGuardRegainOnHit(const FROPSkillHitRow* SkillHitRow)
{
    const FROPItemProperty_Weapon* Weapon = UROPGameplayFunctionLibrary::GetEquippedWeaponProperty(GetAvatarActorFromActorInfo());
    if (nullptr == Weapon || nullptr == SkillHitRow)
    {
        return;
    }

    UROPAttributeSetPlayer::RecoverHealthFromGuardRegain(GetAbilitySystemComponentFromActorInfo(),
        Weapon->GuardRegainAttackHeal * SkillHitRow->GuardRegainHealRatio, TEXT("Attack"));
}

void UROPGA_PlayerComboAttack::ConsumeWeaponDurabilityOnHit(const FROPSkillHitRow* SkillHitRow)
{
    const FROPItemProperty_Weapon* Weapon = UROPGameplayFunctionLibrary::GetEquippedWeaponProperty(GetAvatarActorFromActorInfo());
    UROPInventoryManagerComponent* Inventory = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(GetOwningActorFromActorInfo());
    if (nullptr == Weapon || nullptr == Inventory || nullptr == SkillHitRow)
    {
        return;
    }

    Inventory->ConsumeActiveWeaponDurability(Weapon->DurabilityCostOnAttack * SkillHitRow->DurabilityCostRatio, TEXT("Attack"));
}

float UROPGA_PlayerComboAttack::GetFableGainOnAttack() const
{
    const FROPItemProperty_Weapon* Weapon = UROPGameplayFunctionLibrary::GetEquippedWeaponProperty(GetAvatarActorFromActorInfo());
    return Weapon ? Weapon->FableGainOnAttack : 0.f;
}
#pragma endregion
