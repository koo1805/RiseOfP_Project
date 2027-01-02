// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_ComboAttackBase.h"
#include <AbilitySystemComponent.h>
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <Abilities/Tasks/AbilityTask_WaitGameplayEvent.h>
#include <GameFramework/Character.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <TimerManager.h>
#include <Engine/World.h>
#include <Animation/AnimNotify/ROPAnimNotify_FireProjectile.h>
#include <Animation/AnimInstance.h>
#include <Animation/AnimMontage.h>
#include <AbilitySystem/Tasks/ROPAbilityTask_AdvanceCombo.h>
#include <AbilitySystem/Tasks/ROPAbilityTask_TrackInputWindow.h>
#include <AbilitySystem/Component/ROPAbilitySystemComponent.h>
#include <AbilitySystem/Abilities/Common/ROPGA_HitReact.h>
#include <AbilitySystem/ROPHitDamage.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <Character/Components/ROPPendingHitComponent.h>
#include <Character/Components/ROPHurtboxComponent.h>
#include <Data/ActionGroup/ROPActionGroupData.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <AbilitySystem/Defines/ROPComboNetDebug.h>
#include <AbilitySystem/Tasks/ROPAbilityTask_HitTrace.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>
#include <AbilitySystemGlobals.h>
#include <GameplayEffect.h>
#include <Data/HitZone/ROPHitZoneData.h>
#include <Data/SkillHit/ROPSkillHitRow.h>
#include <Item/Data/Property/ROPItemProperty.h>
#include <Projectile/ROPProjectileBase.h>

UROPGA_ComboAttackBase::UROPGA_ComboAttackBase()
{
    /* 어빌리티 식별 태그 */
    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_Attack_Combo));

    /* 읽을 콤보 표 (액션 그룹 ComboTables의 열쇠). 페이블아츠 등 다른 콤보 어빌리티는 자식에서 바꾼다 */
    ComboTableTag = ROPGameplayTags::Combo_Attack;

    /* 어빌리티 실행 동안 지정되는 상태 태그.
       이동 컴포넌트가 State.UseAbility를 감시해서 가드 / 질주 상태를 끈다. (UROPCharacterMovementComponent::BindAbilitySystem) */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_UseAbility_Attack);

    /* 행동(무기 교체 등) 중이거나 다른 전신 어빌리티 실행 중에는 발동하지 않는다 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Action);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_UseAbility);
    /* 당하는 중(State.Reaction)에는 발동하지 않는다. 단, 낙하(State.Reaction.Falling)는 여기서 막지 않는다 :
       낙하 중 공격 = 낙하 공격이고, 받을지 여부는 ShouldAbilityRespondToEvent가 정한다 (액션 그룹에 낙하 공격이 있을 때만).
       State.Reaction 아래에 새 태그를 만들면 여기에도 추가할 것 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Reaction_Landing);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Reaction_GettingUp);
    // 피격 리액션 중 공격 불가 (원작 피격 몽타주에 공격 입력 구간 없음, 몬스터 콤보 포함)
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Reaction_Hit);

    /* 회피 중이라도 그 회피 몽타주의 공격 구간이 열려 있으면 발동한다 (회피 -> 공격 캔슬).
       발동하면서 회피 어빌리티를 취소한다. 어느 입력이 어느 구간에서 되는지는 ShouldAbilityRespondToEvent가 확인한다 */
    FGameplayTagContainer CancelWindows;
    CancelWindows.AddTag(ROPGameplayTags::InputWindow_Apply_Attack_Light);
    CancelWindows.AddTag(ROPGameplayTags::InputWindow_Apply_Attack_Heavy);
    /* 착지 동작 중에도 같다 : 강착지 몽타주의 공격 구간(1.5초 이후)이 열려 있으면 착지를 끊고 발동한다 */
    FGameplayTagContainer LandingBypassTags;
    LandingBypassTags.AddTag(ROPGameplayTags::State_UseAbility_Dodge);
    LandingBypassTags.AddTag(ROPGameplayTags::State_Reaction_Landing);
    /* 페이블아츠 몽타주의 공격 구간에서도 끊고 시작한다 (페이블아츠는 State.UseAbility.Attack도 붙인다) */
    LandingBypassTags.AddTag(ROPGameplayTags::State_UseAbility_FableArt);
    LandingBypassTags.AddTag(ROPGameplayTags::State_UseAbility_Attack);
    SetActivationCancelWindow(CancelWindows, LandingBypassTags);
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Action_Dodge);
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Reaction_Land);
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Action_FableArt);
    /* 낙하 공격은 낙하 Ability(낙하 몽타주)를 끊고 시작한다 */
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Reaction_Falling);
        
    /* 회피의 예약 구간에서 미리 누른 공격은 공격 구간이 열릴 때 발동한다 */
    SetReserveInputWhenBlocked(true);

    /* 조작 중인 클라이언트에서 바로 몽타주를 재생하고 서버가 확정한다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

    /* 정상 종료는 서버가 자기 몽타주 끝에서 스스로 한다 (클라이언트와 같은 이동에서 끝난다) */
    SetServerDrivenEnd(true);
}

void UROPGA_ComboAttackBase::PreActivate(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate, const FGameplayEventData* TriggerEventData)
{
    /* 엔진의 PreActivate가 CancelAbilitiesWithTag의 어빌리티(회피)를 취소하면 그 어빌리티가 붙인 태그가 사라진다.
       시작 동작은 끊기 전의 상태(회피 중이었는지, 뒤로 회피 중이었는지)로 고르므로 먼저 기억해 둔다 */
    ActivationOwnerTags.Reset();
    if (const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
    {
        ASC->GetOwnedGameplayTags(ActivationOwnerTags);
    }

    /* 끊기는 콤보 어빌리티가 재생하던 동작도 같은 이유로 먼저 기억해 둔다 */
    ActivationPreviousAction = FindRunningComboAction(ActorInfo);

    Super::PreActivate(Handle, ActorInfo, ActivationInfo, OnGameplayAbilityEndedDelegate, TriggerEventData);
}

FName UROPGA_ComboAttackBase::GetCurrentActionName() const
{
    return (IsActive() && AdvanceComboTask) ? AdvanceComboTask->GetCurrentAction() : FName();
}

FName UROPGA_ComboAttackBase::FindRunningComboAction(const FGameplayAbilityActorInfo* ActorInfo) const
{
    const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
    if (!ASC)
    {
        return NAME_None;
    }

    for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
    {
        if (!Spec.IsActive())
        {
            continue;
        }

        for (const UGameplayAbility* Instance : Spec.GetAbilityInstances())
        {
            const UROPGA_ComboAttackBase* Combo = Cast<UROPGA_ComboAttackBase>(Instance);
            if (!Combo || Combo == this)
            {
                continue;
            }

            const FName ActionName = Combo->GetCurrentActionName();
            if (!ActionName.IsNone())
            {
                return ActionName;
            }
        }
    }

    return NAME_None;
}

FName UROPGA_ComboAttackBase::FindCurrentActionName(const UAbilitySystemComponent* ASC, const FGameplayTag& TableTag)
{
    if (!ASC)
    {
        return NAME_None;
    }

    for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
    {
        if (!Spec.IsActive())
        {
            continue;
        }

        for (const UGameplayAbility* Instance : Spec.GetAbilityInstances())
        {
            const UROPGA_ComboAttackBase* Combo = Cast<UROPGA_ComboAttackBase>(Instance);
            if (Combo && Combo->ComboTableTag == TableTag && !Combo->GetCurrentActionName().IsNone())
            {
                return Combo->GetCurrentActionName();
            }
        }
    }

    return NAME_None;
}

bool UROPGA_ComboAttackBase::ShouldAbilityRespondToEvent(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayEventData* Payload) const
{
    if (!Super::ShouldAbilityRespondToEvent(ActorInfo, Payload))
    {
        return false;
    }

    const UROPAbilitySystemComponent* ASC = ActorInfo ? Cast<UROPAbilitySystemComponent>(ActorInfo->AbilitySystemComponent.Get()) : nullptr;

    /* 낙하 중에 온 공격 요청 : 지금 액션 그룹에 낙하 공격(콤보 표의 FallAttack)이 있을 때만 받는다 (없으면 예전처럼 낙하 중 공격 불가) */
    if (ASC && ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Reaction_Falling))
    {
        return HasFallAttack(ActorInfo);
    }

    if (!ASC || !Payload || !ASC->HasMatchingGameplayTag(ROPGameplayTags::State_UseAbility_Dodge))
    {
        return true;
    }

    /* 회피를 끊고 시작하는 공격 : 누른 입력의 적용 구간이 열려 있어야 한다.
       (발동 조건의 태그 검사는 두 구간 중 하나만 열려 있어도 통과시킨다) */
    if (Payload->EventTag == ROPGameplayTags::Input_Ability_Attack_Light)
    {
        return ASC->IsAbilityInputWindowOpen(ROPGameplayTags::InputWindow_Apply_Attack_Light);
    }

    if (Payload->EventTag == ROPGameplayTags::Input_Ability_Attack_Heavy)
    {
        return ASC->IsAbilityInputWindowOpen(ROPGameplayTags::InputWindow_Apply_Attack_Heavy);
    }

    return true;
}

bool UROPGA_ComboAttackBase::HasFallAttack(const FGameplayAbilityActorInfo* ActorInfo) const
{
    /* 발동 전에는 CDO에서 불린다. 넘겨받은 ActorInfo만 쓴다 (GetComboData는 발동한 인스턴스용) */
    const UROPActionGroupComponent* ActionGroupComponent = UROPGameplayFunctionLibrary::GetActionGroupComponent(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr);
    const FROPComboData* Table = FindComboData(ActorInfo);
    const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
    if (!Table || !ASC)
    {
        return false;
    }

    return FindFallAttack(ActionGroupComponent, *Table, ASC->GetOwnedGameplayTags()) != nullptr;
}

const FROPComboFallAttack* UROPGA_ComboAttackBase::FindFallAttack(const UROPActionGroupComponent* ActionGroupComponent, const FROPComboData& Table, const FGameplayTagContainer& OwnerTags) const
{
    const FROPComboFallAttack* FallAttack = Table.FindFallAttack(OwnerTags);

    /* 데이터가 지정돼 있어도 몽타주가 없으면 시작하지 못한다 */
    return (FallAttack && ActionGroupComponent && ActionGroupComponent->GetMontage(FallAttack->FallAction)) ? FallAttack : nullptr;
}

void UROPGA_ComboAttackBase::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    /* 시작 동작 (플레이어 : 시작 입력과 캐릭터 태그, 클라이언트와 서버가 같은 결과를 얻는다 / 몬스터 : 이벤트로 받은 이름) */
    const FROPComboData* ComboData = GetComboData();

    /* 캐릭터 태그는 발동 직전(회피를 끊기 전)에 기억해 둔 것을 쓴다 (PreActivate) */
    /* 낙하 중에 시작했으면 낙하 공격 (입력 종류와 무관. 원작도 약 / 강 모두 같은 낙하 공격).
       낙하 Ability는 이 발동이 끊었으므로(CancelAbilitiesWithTag) 끊기 전 태그로 판단한다 */
    /* 어느 낙하 공격인지도 끊기 전 태그로 고른다 (변형 대검 : 펼친 형태면 다른 동작). 고른 동작과 착지 섹션은 착지 때까지 기억한다 */
    const FROPComboFallAttack* FallAttack = nullptr;
    if (ComboData && ActivationOwnerTags.HasTag(ROPGameplayTags::State_Reaction_Falling))
    {
        FallAttack = FindFallAttack(UROPGameplayFunctionLibrary::GetActionGroupComponent(GetAvatarActorFromActorInfo()), *ComboData, ActivationOwnerTags);
    }
    bFallAttack = (FallAttack != nullptr);
    FallAttackAction = FallAttack ? FallAttack->FallAction : FName();
    FallAttackLandSection = FallAttack ? FallAttack->LandSection : FName();

    FName StartAction = NAME_None;
    if (bFallAttack)
    {
        StartAction = FallAttackAction;
    }
    else if (ComboData)
    {
        StartAction = ResolveStartAction(TriggerEventData, *ComboData, ActivationOwnerTags);
    }

    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("ComboActivate fallAttack=%d start=%s"), bFallAttack ? 1 : 0, *StartAction.ToString());

    if (StartAction.IsNone())
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    /* 시작 동작의 타격 기록을 비운다 (InstancedPerActor라 이전 발동의 기록이 남아 있을 수 있다) */
    OpenedHitIndices.Reset();

    /* 몽타주 끝 연결의 서버 결정 기록도 비운다 */
    CommittedFollowUpAction = NAME_None;
    bHasReceivedFollowUp = false;
    bFollowUpPredicted = false;

    /* 입력 구간 추적. 재생 직후 같은 프레임에 구간이 열릴 수 있으므로 몽타주보다 먼저 시작한다.
       추적할 몽타주는 PlayComboMontage가 재생 직전에 지정한다 */
    InputWindowTask = UROPAbilityTask_TrackInputWindow::CreateTrackInputWindowTask(this);
    if (!InputWindowTask)
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    InputWindowTask->OnInputWindowClosed.AddUObject(this, &ThisClass::HandleInputWindowClosed);
    InputWindowTask->ReadyForActivation();

    /* 낙하 공격인데 이미 땅이면 착지 섹션부터 재생한다 (서버 : 요청이 착지 이동보다 늦게 도착한 경우) */
    bFallAttackLanded = bFallAttack && !IsAvatarFalling();
    const FName StartSection = bFallAttackLanded ? FallAttackLandSection : ResolveStartSection(TriggerEventData, StartAction);

    if (!PlayComboMontage(StartAction, StartSection))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    /* 낙하 공격 : 낙하 루프 섹션이 반복되는 동안 착지를 기다린다 (이미 땅이면 바로 내려찍기 = 이동 정지) */
    if (bFallAttack && !bFallAttackLanded)
    {
        WaitFallAttackLanding();
    }
    else if (bFallAttack)
    {
        SetFallAttackImmobile(true);
    }

    /* 넘김 태스크. 서버에서는 활성화 시 먼저 도착해 있던 넘김 요청을 바로 처리할 수 있으므로 몽타주 재생 뒤에 만든다 */
    AdvanceComboTask = UROPAbilityTask_AdvanceCombo::CreateAdvanceComboTask(this, StartAction, InputWindowTask);
    if (!AdvanceComboTask)
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    AdvanceComboTask->OnAdvanced.AddUObject(this, &ThisClass::HandleComboAdvanced);
    AdvanceComboTask->OnRejected.AddUObject(this, &ThisClass::HandleComboRejected);
    AdvanceComboTask->OnInputWindowOpened.AddUObject(this, &ThisClass::HandleInputWindowOpened);
    AdvanceComboTask->CanAdvance.BindUObject(this, &ThisClass::HandleCanAdvance);
    AdvanceComboTask->GetComboTable.BindUObject(this, &ThisClass::GetComboData);
    AdvanceComboTask->ReadyForActivation();

    /* 조작 중인 클라이언트 : 서버가 정한 몽타주 끝 연결 통보를 받는다 */
    if (IsPredictingClient())
    {
        OnServerEventReceived.AddUObject(this, &ThisClass::HandleServerEvent);
        FlushPendingServerEvents();
    }
    /* 서버 : 시작 동작의 몽타주 끝 연결 조건이 이미 충족돼 있으면 지금 확정해 알린다 */
    else
    {
        TryCommitFollowUp(false);
    }

    /* 공격 판정 태스크 (서버만) -> 플레이어 콤보는 클라이언트에서도 돌지만 판정은 서버에서만 한다 */
    if (ActorInfo && ActorInfo->IsNetAuthority())
    {
        HitTraceTask = UROPAbilityTask_HitTrace::CreateHitTraceTask(this);
        if (HitTraceTask)
        {
            HitTraceTask->OnHit.AddUObject(this, &ThisClass::HandleHitTrace);
            HitTraceTask->OnWindowOpened.AddUObject(this, &ThisClass::HandleHitWindowOpened);
            HitTraceTask->ReadyForActivation();

            // 투사체 발사 노티파이 대기 (한 몽타주에서 여러 번 올 수 있음)
            if (UAbilityTask_WaitGameplayEvent* FireTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ROPGameplayTags::Event_Ability_Projectile_Fire, nullptr, false, true))
            {
                FireTask->EventReceived.AddDynamic(this, &ThisClass::OnFireProjectileEvent);
                FireTask->ReadyForActivation();
            }
        }
    }
}

bool UROPGA_ComboAttackBase::IsAvatarFalling() const
{
    const UROPCharacterMovementComponent* Movement = UROPGameplayFunctionLibrary::GetCharacterMovementComponent(GetAvatarActorFromActorInfo());
    return Movement && Movement->IsFalling();
}

void UROPGA_ComboAttackBase::WaitFallAttackLanding()
{
    /*
     * 착지 이벤트는 이동 컴포넌트가 조작 중인 머신과 서버에서 각자 보낸다 (UpdateFallTracking).
     * 클라이언트는 자기 착지에, 서버는 서버 자신의 착지에 섹션을 넘긴다 -> 착지는 같은 이동에서 일어나므로 같은 이동에서 넘어간다.
     * (클라이언트가 넘겼다고 서버에 알리는 방식은 쓰지 않는다 : 알림과 이동 패킷의 도착 순서가 보장되지 않는다. 착지 Ability와 같은 원칙)
     */
    if (UAbilityTask_WaitGameplayEvent* LandedTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ROPGameplayTags::Event_Character_Movement_Landed, nullptr, true, true))
    {
        LandedTask->EventReceived.AddDynamic(this, &ThisClass::OnFallAttackLandedEvent);
        LandedTask->ReadyForActivation();
    }

    /* 착지 이벤트가 오지 않는 경우의 안전장치 (낙하 시작으로 치지 않은 낙하 등) : 낙하 모드가 끝났는지 주기적으로 확인한다 */
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(FallAttackLandCheckTimerHandle, this, &ThisClass::CheckFallAttackLanded, FallAttackLandCheckInterval, true);
    }
}

void UROPGA_ComboAttackBase::OnFallAttackLandedEvent(FGameplayEventData Payload)
{
    StartFallAttackLanding();
}

void UROPGA_ComboAttackBase::CheckFallAttackLanded()
{
    if (IsActive() && !IsAvatarFalling())
    {
        StartFallAttackLanding();
    }
}

void UROPGA_ComboAttackBase::StartFallAttackLanding()
{
    if (!IsActive() || !bFallAttack || bFallAttackLanded)
    {
        return;
    }
    bFallAttackLanded = true;

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(FallAttackLandCheckTimerHandle);
    }

    const FGameplayAbilityActorInfo* ActorInfo = GetCurrentActorInfo();
    UAnimInstance* AnimInstance = ActorInfo ? ActorInfo->GetAnimInstance() : nullptr;
    UAnimMontage* Montage = FindActionMontage(FallAttackAction);

    /* 낙하 공격 몽타주가 재생 중일 때만 넘긴다 (다른 몽타주에 끊겼으면 어빌리티가 곧 취소된다) */
    const bool bJump = AnimInstance && Montage && AnimInstance->Montage_IsPlaying(Montage);
    if (bJump)
    {
        /* ASC의 CurrentMontageJumpToSection은 쓰지 않는다 : 클라이언트에서 부르면 서버로 RPC를 보내 서버 몽타주를 도착 시점에 넘긴다.
           여기서는 각 머신이 자기 착지 시점에 직접 넘긴다 (다른 클라이언트 화면은 서버가 복제하는 몽타주 위치로 따라온다) */
        AnimInstance->Montage_JumpToSection(FallAttackLandSection, Montage);
    }

    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("FallAttack LAND section=%s jumped=%d"),
        *FallAttackLandSection.ToString(), bJump ? 1 : 0);

    if (bJump)
    {
        SetFallAttackImmobile(true);
        OnFallAttackLanded();
    }
}

void UROPGA_ComboAttackBase::SetFallAttackImmobile(bool bImmobile)
{
    if (bImmobile == bAddedFallAttackImmobileTag)
    {
        return;
    }

    /* 내려찍기 애니는 루트 모션이 없어서, 막지 않으면 이동 입력으로 미끄러지듯 걸으며 공격한다 (착지 Ability와 같은 처리).
       이동 컴포넌트가 이 태그를 감시한다. 조작 중인 머신과 서버가 각자 붙이고 뗀다 (둘 다 자기 착지 이동에서 붙인다) */
    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
    {
        if (bImmobile)
        {
            ASC->AddLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
        }
        else
        {
            ASC->RemoveLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
        }
    }

    bAddedFallAttackImmobileTag = bImmobile;
}

void UROPGA_ComboAttackBase::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        if (UWorld* World = GetWorld())
        {
            World->GetTimerManager().ClearTimer(FallAttackLandCheckTimerHandle);
        }
        SetFallAttackImmobile(false);
        bFallAttack = false;
        bFallAttackLanded = false;

        ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("EndAbility cancelled=%d"), bWasCancelled ? 1 : 0);

        /* 태스크는 어빌리티 종료와 함께 끝난다. InstancedPerActor라 다음 발동에 이전 태스크를 가리키지 않게 비운다 */
        AdvanceComboTask = nullptr;
        InputWindowTask = nullptr;
        ComboMontageTask = nullptr;
        HitTraceTask = nullptr;
        OpenedHitIndices.Reset();
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

FName UROPGA_ComboAttackBase::ResolveStartAction(const FGameplayEventData* TriggerEventData, const FROPComboData& ComboData, const FGameplayTagContainer& OwnerTags) const
{
    return ComboData.FindStartAction(GetStartInputTag(TriggerEventData), OwnerTags);
}

bool UROPGA_ComboAttackBase::TryAdvance(const FROPComboLink& Link)
{
    return AdvanceComboTask && AdvanceComboTask->RequestAdvance(Link);
}

const TArray<FROPComboLink>* UROPGA_ComboAttackBase::GetCurrentLinks() const
{
    return AdvanceComboTask ? AdvanceComboTask->GetCurrentLinks() : nullptr;
}

const UROPActionSetData* UROPGA_ComboAttackBase::FindActionSet(const FGameplayAbilityActorInfo* ActorInfo) const
{
    const UROPActionGroupComponent* ActionGroupComponent = UROPGameplayFunctionLibrary::GetActionGroupComponent(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr);

    return ActionGroupComponent ? ActionGroupComponent->GetCurrentActionGroup() : nullptr;
}

const FROPComboData* UROPGA_ComboAttackBase::FindComboData(const FGameplayAbilityActorInfo* ActorInfo) const
{
    const UROPActionSetData* ActionSet = FindActionSet(ActorInfo);

    return ActionSet ? ActionSet->FindComboTable(ComboTableTag) : nullptr;
}

const FROPComboData* UROPGA_ComboAttackBase::GetComboData() const
{
    return FindComboData(GetCurrentActorInfo());
}

bool UROPGA_ComboAttackBase::IsInputWindowOpen(const FGameplayTag& WindowTag) const
{
    return InputWindowTask && InputWindowTask->IsInputWindowOpen(WindowTag);
}

void UROPGA_ComboAttackBase::HandleInputWindowOpened(const FGameplayTag& WindowTag)
{
    /* 서버가 정하는 몽타주 끝 연결의 결정 시점 */
    if (WindowTag == ROPGameplayTags::InputWindow_Apply_FollowUpCheck)
    {
        HandleFollowUpCheck();
        return;
    }

    OnInputWindowOpened(WindowTag);
}

void UROPGA_ComboAttackBase::HandleFollowUpCheck()
{
    if (!AdvanceComboTask || !HasServerDecidedFollowUp())
    {
        return;
    }

    /* 지금 알고 있는 결정 : 서버는 이 자리에서 확정하고, 클라이언트는 받은 통보를 본다 (아직이면 None) */
    FName DecidedAction = NAME_None;
    if (!IsPredictingClient())
    {
        TryCommitFollowUp(true);
        DecidedAction = CommittedFollowUpAction;

        /* 넘어갈 수 있는 연결이 하나도 없다. 몽타주를 끝까지 재생하고 끝낸다 */
        if (DecidedAction.IsNone())
        {
            return;
        }
    }
    else if (bHasReceivedFollowUp
        && ReceivedFollowUp.FromAction == AdvanceComboTask->GetCurrentAction()
        && ReceivedFollowUp.AdvanceCount == AdvanceComboTask->GetAdvanceCount())
    {
        DecidedAction = ReceivedFollowUp.NextAction;
    }

    /* 어느 쪽으로 정해졌든 지금 넘어간다 (조건이 충족된 연결도 몽타주 끝을 기다리지 않는다).
       원작 장미검 페이블 3타 : 성공(마무리)도 실패도 이 시점에 갈아탄다. 마무리 몽타주는 3타 애니의 0.5초부터인데
       이 시점의 3타 애니는 0.31초라, 끝까지 재생하면 원작보다 0.19초 늦게 마무리 자세가 나온다 (원작 영상 대조).
       클라이언트가 통보 없이 넘어간 경우는 TryPlayFollowUp이 기록해 두고, 뒤늦게 온 통보가 다르면 바로잡는다 */
    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("FollowUp CHECK decided=%s -> follow up now"), *DecidedAction.ToString());
    TryPlayFollowUp();
}

void UROPGA_ComboAttackBase::HandleInputWindowClosed(const FGameplayTag& WindowTag)
{
    OnInputWindowClosed(WindowTag);
}

void UROPGA_ComboAttackBase::HandleHitTrace(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow)
{
    // 대상에게 방어 유예 컴포넌트가 있으면(플레이어) 보류했다가 확정, 없으면(몬스터) 바로 적용
    AActor* Target = HitResult.Target.Get();
    if (UROPPendingHitComponent* PendingHit = Target ? Target->FindComponentByClass<UROPPendingHitComponent>() : nullptr)
    {
        PendingHit->AddPendingHit(MakeHitDamageSpec(HitResult, SkillHitRow), HitResult, SkillHitRow);
        return;
    }

    ApplyHitDamage(HitResult, SkillHitRow);
}

void UROPGA_ComboAttackBase::ApplyHitDamage(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow)
{
    // 빈 스펙 = HP 데미지 없음 (데미지 0 등) -> 맞음 처리(강인도/피격 리액션)는 그대로 한다
    // 원작에 데미지 0인 밀쳐내기/잡기 시작/놓기/당기기 히트가 있음
    const FGameplayEffectSpecHandle SpecHandle = MakeHitDamageSpec(HitResult, SkillHitRow);

    if (SpecHandle.IsValid())
    {
        ApplyHitDamageSpec(SpecHandle, HitResult.Target.Get());

        // 자식 처리 (플레이어 : 페이블 충전). 데미지가 실제로 들어간 타격만
        OnHitDamageApplied(HitResult, SkillHitRow);
    }

    // 피격 리액션 (데미지 적용 뒤 > 쓰러지는 히트는 기절/사망이 먼저 막음)
    UROPGA_HitReact::SendHitReactEvent(HitResult, SkillHitRow);

    // 튕김 : 단단한 부위를 때렸으면 공격자가 튕김 (이 공격이 끊기므로 맨 마지막에)
    UROPGA_HitReact::SendRepulseEvent(HitResult, SkillHitRow);
}

FGameplayEffectSpecHandle UROPGA_ComboAttackBase::MakeHitDamageSpec(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow) const
{
    if (!HitDamageEffectClass)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("[%s] HitDamageEffectClass is not set"), *GetName());
        return FGameplayEffectSpecHandle();
    }

    UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
    UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(HitResult.Target.Get());
    if (nullptr == SourceASC || nullptr == TargetASC)
    {
        return FGameplayEffectSpecHandle();
    }

    // 근접은 물리 공격력만 사용 (속성은 아직 없음)
    FROPHitAttackPower AttackPower;
    AttackPower.Physical = GetHitAttackPower();

    // 데미지 0 : 스펙을 만들지 않음 (HP 데미지 없음, 맞음 처리는 부르는 쪽에서 계속)
    const float Damage = ROPHitDamage::CalculateHitDamage(AttackPower, HitResult, SkillHitRow);
    if (Damage <= 0.f)
    {
        return FGameplayEffectSpecHandle();
    }

    /* 어빌리티가 만드는 스펙 : Context에 가해자(Owner) | 피해를 낸 것(Avatar) | 이 어빌리티가 들어간다 */
    FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(HitDamageEffectClass, GetAbilityLevel());
    if (false == SpecHandle.IsValid())
    {
        return FGameplayEffectSpecHandle();
    }

    ROPHitDamage::SetDamageToSpec(*SpecHandle.Data.Get(), Damage, SkillHitRow);
    return SpecHandle;
}

float UROPGA_ComboAttackBase::GetHitAttackPower() const
{
    const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    return ASC ? ASC->GetNumericAttribute(UROPAttributeSetCommon::GetAttackPowerAttribute()) : 0.f;
}

void UROPGA_ComboAttackBase::ApplyHitDamageSpec(const FGameplayEffectSpecHandle& SpecHandle, AActor* Target)
{
    if (false == SpecHandle.IsValid())
    {
        return;
    }

    UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
    if (nullptr == TargetASC)
    {
        return;
    }

    TargetASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

bool UROPGA_ComboAttackBase::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, OUT FGameplayTagContainer* OptionalRelevantTags) const
{
    if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
    {
        return false;
    }

    /* 발동 전 확인은 인스턴스가 아니라 CDO에서 불릴 수 있으므로 넘겨받은 ActorInfo의 ASC를 쓴다 */
    return HasStaminaForAction(ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr);
}

bool UROPGA_ComboAttackBase::HasStaminaForAction(const UAbilitySystemComponent* ASC) const
{
    /* 스태미나를 쓰지 않는 콤보 (몬스터) */
    if (!StaminaCostEffectClass)
    {
        return true;
    }

    if (!ASC || !ASC->HasAttributeSetForAttribute(UROPAttributeSetPlayer::GetStaminaAttribute()))
    {
        return true;
    }

    if (ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetStaminaAttribute()) > 0.f)
    {
        return true;
    }

    /* 서버 : 스태미나가 막 0이 된 직후에는 그 사실을 아직 모르는 클라이언트의 요청을 받아 준다 */
    const UROPAbilitySystemComponent* ROPASC = Cast<UROPAbilitySystemComponent>(ASC);
    return ROPASC && ROPASC->IsInStaminaExhaustGrace();
}

float UROPGA_ComboAttackBase::ResolveStaminaCost(int32 HitIndex, const FROPSkillHitRow* SkillHitRow) const
{
    /*
     * 소모량 = (타격의 고정 소모량 + 무기 기준 소모량 x 타격의 소모 배율) x (1 - 공격 스태미나 감소율)
     *   - 타격 쪽 값 : FROPSkillHitRow::ConsumeStaminaPoint / ConsumeStaminaRatio (원작 SkillHitInfo). 대부분의 행은 둘 중 하나만 값이 있다
     *   - 무기 쪽 값 : FROPItemProperty_Weapon::BaseStaminaCost (원작 날 _consume_stamina_point). 무기가 없으면(맨손) 0
     *   - 감소율 : UROPAttributeSetPlayer::AttackStaminaReduction (버프 GE가 올린다)
     * 돌려주는 값은 양수다. 부호는 호출하는 쪽(HandleHitWindowOpened)이 뒤집는다. 서버에서만 불린다 (타격 번호마다 한 번).
     * 스태미나가 소모량보다 적어도 공격은 나가고 스태미나는 0에서 멈춘다 (AttributeSet이 자른다).
     */
    if (!SkillHitRow)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("ResolveStaminaCost : no skill hit row (%s, HitIndex : %d) -> cost 0"), *GetName(), HitIndex);
        return 0.f;
    }

    const FROPItemProperty_Weapon* WeaponProperty = UROPGameplayFunctionLibrary::GetEquippedWeaponProperty(GetAvatarActorFromActorInfo());
    const float BaseStaminaCost = WeaponProperty ? WeaponProperty->BaseStaminaCost : 0.f;
    const float Cost = SkillHitRow->ConsumeStaminaPoint + BaseStaminaCost * SkillHitRow->ConsumeStaminaRatio;

    return UROPAttributeSetPlayer::ApplyAttackStaminaReduction(GetAbilitySystemComponentFromActorInfo(), Cost);
}

bool UROPGA_ComboAttackBase::HandleCanAdvance(const FROPComboLink& Link)
{
    return CanAdvanceToLink(Link);
}

void UROPGA_ComboAttackBase::OnFireProjectileEvent(FGameplayEventData Payload)
{
    const UROPAnimNotify_FireProjectile* Notify = Cast<UROPAnimNotify_FireProjectile>(Payload.OptionalObject.Get());
    const USkeletalMeshComponent* Mesh = Cast<USkeletalMeshComponent>(Payload.OptionalObject2.Get());
    AActor* Avatar = GetAvatarActorFromActorInfo();
    if (nullptr == Notify || nullptr == Mesh || Mesh->GetOwner() != Avatar)
    {
        return;
    }

    FROPProjectileLaunchParams Params;
    Params.Data = Notify->ProjectileData;
    Params.Attacker = Avatar;
    Params.Target = GetProjectileTarget();
    Params.DamageEffectClass = HitDamageEffectClass;
    Params.SpawnTransform = Notify->GetSpawnTransform(Mesh);

    AROPProjectileBase::SpawnProjectile(Params);
}

bool UROPGA_ComboAttackBase::CanAdvanceToLink(const FROPComboLink& Link) const
{
    return HasStaminaForAction(GetAbilitySystemComponentFromActorInfo());
}

void UROPGA_ComboAttackBase::HandleHitWindowOpened(int32 HitIndex, const FROPSkillHitRow* SkillHitRow)
{
    /* 한 타격에 판정 구간이 여러 개일 수 있다 (도형 여러 개, 원작의 나뉜 구간). 같은 타격 번호는 한 번만 처리한다 */
    bool bAlreadyOpened = false;
    OpenedHitIndices.Add(HitIndex, &bAlreadyOpened);
    if (bAlreadyOpened)
    {
        return;
    }

    ConsumeHitStamina(HitIndex, SkillHitRow);
    OnHitWindowOpened(HitIndex, SkillHitRow);
}

void UROPGA_ComboAttackBase::ConsumeHitStamina(int32 HitIndex, const FROPSkillHitRow* SkillHitRow)
{
    if (!StaminaCostEffectClass)
    {
        return;
    }

    const float StaminaCost = ResolveStaminaCost(HitIndex, SkillHitRow);
    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (StaminaCost <= 0.f || !ASC)
    {
        return;
    }

    const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(StaminaCostEffectClass, GetAbilityLevel());
    if (!SpecHandle.IsValid())
    {
        return;
    }

    /* GE는 Stamina에 더하는 방식이므로 소모량을 음수로 넣는다 */
    SpecHandle.Data->SetSetByCallerMagnitude(ROPGameplayTags::Data_Stat_Player_Stamina, -StaminaCost);
    ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

bool UROPGA_ComboAttackBase::PlayComboMontage(const FName& ActionName, const FName& StartSection)
{
    UAnimMontage* Montage = FindActionMontage(ActionName);
    if (!Montage)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("[%s] Combo montage '%s' not found"), *GetName(), *ActionName.ToString());
        return false;
    }

    /* 이전 몽타주의 대기를 먼저 끝낸다. 새 몽타주가 재생되면 이전 몽타주는 "중단됨"으로 보고되는데,
       그 신호로 어빌리티가 끝나지 않게 하기 위함이다. (EndTask는 몽타주 자체를 멈추지 않는다) */
    if (ComboMontageTask)
    {
        /* 이 어빌리티로 오는 연결을 먼저 끊는다. 끝낸 태스크가 뒤늦게 신호를 내더라도 받지 않는다 */
        ComboMontageTask->OnCompleted.RemoveAll(this);
        ComboMontageTask->OnBlendOut.RemoveAll(this);
        ComboMontageTask->OnInterrupted.RemoveAll(this);
        ComboMontageTask->OnCancelled.RemoveAll(this);

        ComboMontageTask->EndTask();
        ComboMontageTask = nullptr;
    }

    /* 이제부터 이 몽타주의 입력 구간만 본다. 이전 동작에서 열려 있던 구간 목록은 여기서 비워진다 */
    if (InputWindowTask)
    {
        InputWindowTask->SetTrackedMontage(Montage);
    }

    /* 어빌리티는 블렌드 아웃이 시작될 때가 아니라 몽타주가 완전히 끝났을 때 끝난다 (OnCompleted).
       블렌드 아웃 구간에도 입력 구간이 살아 있어, 끝자락 입력이 새 공격이 아니라 다음 동작으로 이어진다.
       마지막 인자(bAllowInterruptAfterBlendOut) : 블렌드 아웃 도중 다른 몽타주에 끊겨도 OnInterrupted를 받는다.
       꺼 두면 그 경우 아무 신호도 오지 않아 어빌리티가 끝나지 않고 남는다 */
    ComboMontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Montage, ComboMontagePlayRate, StartSection, true, 1.f, 0.f, true);
    if (!ComboMontageTask)
    {
        return false;
    }

    ComboMontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnComboMontageFinished);
    /* 몽타주 끝 연결은 블렌드 아웃이 시작될 때 넘어간다 (끊긴 게 아니라 끝까지 재생됐을 때만 온다).
       완료(OnCompleted)까지 기다리면 몽타주가 슬롯에서 빠진 뒤라 한두 프레임 평소 자세가 보였다 */
    ComboMontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnComboMontageBlendOut);
    ComboMontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnComboMontageCancelled);
    ComboMontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnComboMontageCancelled);
    ComboMontageTask->ReadyForActivation();

    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("PlayMontage action=%s section=%s"), *ActionName.ToString(), *StartSection.ToString());

    return true;
}

void UROPGA_ComboAttackBase::HandleComboAdvanced(const FName& NextAction)
{
    /* 이전 동작의 회복 정지 구간은 여기서 끝낸다 (이전 몽타주가 뒤늦게 보내는 닫힘은 받지 않으므로).
       새 동작의 구간은 새 몽타주의 노티파이가 다시 연다 */
    RemoveStaminaRegenBlock();

    /* 낙하 공격에서 다음 동작으로 넘어갔다 : 이동 정지를 푼다 (다음 동작은 평소 공격과 같다) */
    SetFallAttackImmobile(false);

    /* 새 동작이다. 이전 동작에서 소모한 타격 기록을 비운다 */
    OpenedHitIndices.Reset();

    /* 몽타주 끝 연결의 서버 결정 기록은 동작마다 새로 쓴다 */
    CommittedFollowUpAction = NAME_None;
    bHasReceivedFollowUp = false;
    bFollowUpPredicted = false;

    /* 연결의 시작 섹션부터 재생한다 (원작 LinkSkillStartSectionOverride, 예: Link1) */
    const FName StartSection = AdvanceComboTask ? AdvanceComboTask->GetCurrentStartSection() : NAME_None;
    if (!PlayComboMontage(NextAction, StartSection))
    {
        CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
        return;
    }

    OnComboAdvanced(NextAction);

    /* 서버 : 새 동작의 몽타주 끝 연결 조건이 이미 충족돼 있으면 지금 확정해 알린다 (클라이언트가 자기 몽타주 끝 전에 받는다) */
    if (IsActive())
    {
        TryCommitFollowUp(false);
    }
}

void UROPGA_ComboAttackBase::HandleComboRejected()
{
    /* 서버가 클라이언트의 넘김을 받아들이지 않았다. 서버에서 취소하면 클라이언트로 복제되어
       클라이언트가 먼저 재생한 다음 몽타주도 함께 멈춘다. (정상 플레이에서는 나오지 않아야 한다) */
    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("ComboRejected -> CancelAbility"));
    CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
}

void UROPGA_ComboAttackBase::OnComboMontageFinished()
{
    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("MontageFinished (completed)"));

    /* 콤보 표에 몽타주 끝 연결(InputWindow.Apply.MontageEnd)이 있으면 끝내지 않고 그 동작으로 넘어간다 */
    if (TryPlayFollowUp())
    {
        return;
    }

    EndAbilityNormally();
}

void UROPGA_ComboAttackBase::OnComboMontageBlendOut()
{
    /* 몽타주 끝 연결이 있으면 지금(몽타주가 아직 슬롯에 있는 프레임) 다음 몽타주를 시작한다.
       없으면 아무것도 하지 않고 완료(OnComboMontageFinished)에서 끝낸다 */
    TryPlayFollowUp();
}

bool UROPGA_ComboAttackBase::TryPlayFollowUp()
{
    if (!AdvanceComboTask)
    {
        return false;
    }

    const TArray<FROPComboLink>* Links = AdvanceComboTask->GetCurrentLinks();
    if (!Links)
    {
        return false;
    }

    const FName FromAction = AdvanceComboTask->GetCurrentAction();
    const int32 FromCount = AdvanceComboTask->GetAdvanceCount();
    const bool bServerDecided = HasServerDecidedFollowUp();
    const bool bPredictingClient = IsPredictingClient();

    const FROPComboLink* FollowUpLink = nullptr;
    bool bPredicted = false;

    if (!bServerDecided)
    {
        /* 평소 : 몽타주 끝 구간인 첫 연결 (켜져 있고 넘어갈 수 있는 것).
           조작 중인 클라이언트와 서버가 각자 자기 몽타주 끝에서 같은 동작으로 넘어간다 (따로 통신하지 않는다) */
        for (const FROPComboLink& Link : *Links)
        {
            if (Link.bEnabled && Link.ApplyWindowTag == ROPGameplayTags::InputWindow_Apply_MontageEnd && CanAdvanceToLink(Link))
            {
                FollowUpLink = &Link;
                break;
            }
        }
    }
    else if (!bPredictingClient)
    {
        /* 서버가 정하는 동작, 서버 : 아직 확정 전이면 지금 확정한다 (통과하는 첫 연결) */
        TryCommitFollowUp(true);
        FollowUpLink = FindFollowUpLinkTo(CommittedFollowUpAction);
    }
    else if (bHasReceivedFollowUp && ReceivedFollowUp.FromAction == FromAction && ReceivedFollowUp.AdvanceCount == FromCount)
    {
        /* 서버가 정하는 동작, 클라이언트 : 통보가 와 있다 */
        FollowUpLink = FindFollowUpLinkTo(ReceivedFollowUp.NextAction);
    }
    else
    {
        /* 서버가 정하는 동작, 클라이언트 : 통보가 아직이다. 서버 조건이 없는 첫 연결로 먼저 넘어간다 (뒤늦게 온 통보가 다르면 바로잡는다) */
        for (const FROPComboLink& Link : *Links)
        {
            if (Link.bEnabled && Link.ApplyWindowTag == ROPGameplayTags::InputWindow_Apply_MontageEnd && !IsServerDecidedLink(Link) && CanAdvanceToLink(Link))
            {
                FollowUpLink = &Link;
                bPredicted = true;
                break;
            }
        }
    }

    if (!FollowUpLink)
    {
        return false;
    }

    const FName NextAction = FollowUpLink->NextAction;
    AdvanceComboTask->FollowUpTo(NextAction, FollowUpLink->StartSection);
    HandleComboAdvanced(NextAction);

    /* HandleComboAdvanced가 기록을 비우므로 그 뒤에 남긴다 */
    if (bPredicted && IsActive())
    {
        bFollowUpPredicted = true;
        PredictedFromAction = FromAction;
        PredictedFromCount = FromCount;
    }

    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("FollowUp -> %s (serverDecided=%d predicted=%d)"), *NextAction.ToString(), bServerDecided ? 1 : 0, bPredicted ? 1 : 0);
    return IsActive();
}

void UROPGA_ComboAttackBase::OpenInputWindow(const FGameplayTag& WindowTag)
{
    if (InputWindowTask)
    {
        InputWindowTask->OpenInputWindow(WindowTag);
    }
}

bool UROPGA_ComboAttackBase::HasServerDecidedFollowUp() const
{
    const TArray<FROPComboLink>* Links = AdvanceComboTask ? AdvanceComboTask->GetCurrentLinks() : nullptr;
    if (!Links)
    {
        return false;
    }

    for (const FROPComboLink& Link : *Links)
    {
        if (Link.bEnabled && Link.ApplyWindowTag == ROPGameplayTags::InputWindow_Apply_MontageEnd && IsServerDecidedLink(Link))
        {
            return true;
        }
    }

    return false;
}

const FROPComboLink* UROPGA_ComboAttackBase::FindFollowUpLinkTo(const FName& NextAction) const
{
    const TArray<FROPComboLink>* Links = AdvanceComboTask ? AdvanceComboTask->GetCurrentLinks() : nullptr;
    if (!Links || NextAction.IsNone())
    {
        return nullptr;
    }

    for (const FROPComboLink& Link : *Links)
    {
        if (Link.bEnabled && Link.ApplyWindowTag == ROPGameplayTags::InputWindow_Apply_MontageEnd && Link.NextAction == NextAction)
        {
            return &Link;
        }
    }

    return nullptr;
}

const FROPComboLink* UROPGA_ComboAttackBase::GetReceivedFollowUpLink() const
{
    return bHasReceivedFollowUp ? FindFollowUpLinkTo(ReceivedFollowUp.NextAction) : nullptr;
}

void UROPGA_ComboAttackBase::TryCommitFollowUp(bool bFinal)
{
    /* 서버만 정한다. 한 번 정한 것은 바꾸지 않는다 (클라이언트에 이미 알렸다) */
    if (!AdvanceComboTask || !HasAuthority(&CurrentActivationInfo) || !CommittedFollowUpAction.IsNone())
    {
        return;
    }

    if (!HasServerDecidedFollowUp())
    {
        return;
    }

    const TArray<FROPComboLink>* Links = AdvanceComboTask->GetCurrentLinks();
    const FROPComboLink* ChosenLink = nullptr;
    for (const FROPComboLink& Link : *Links)
    {
        if (!Link.bEnabled || Link.ApplyWindowTag != ROPGameplayTags::InputWindow_Apply_MontageEnd)
        {
            continue;
        }

        if (IsServerDecidedLink(Link))
        {
            if (CheckServerLinkCondition(Link) && CanAdvanceToLink(Link))
            {
                ChosenLink = &Link;
                break;
            }

            /* 조건이 아직 충족되지 않았다. 몽타주 끝 전이면 나중에 충족될 수 있으므로 정하지 않고 둔다 */
            if (!bFinal)
            {
                return;
            }

            continue;
        }

        if (CanAdvanceToLink(Link))
        {
            ChosenLink = &Link;
            break;
        }
    }

    if (!ChosenLink)
    {
        return;
    }

    CommittedFollowUpAction = ChosenLink->NextAction;

    FROPComboFollowUpPayload FollowUpPayload;
    FollowUpPayload.FromAction = AdvanceComboTask->GetCurrentAction();
    FollowUpPayload.AdvanceCount = AdvanceComboTask->GetAdvanceCount();
    FollowUpPayload.NextAction = CommittedFollowUpAction;

    /* 서버가 직접 조종하는 캐릭터면 보낼 곳이 없다 (false). 자기 몽타주 끝에서 확정한 동작으로 넘어가면 된다 */
    const bool bSent = SendServerEventToClient(ROPGameplayTags::Event_Ability_Combo_FollowUp, FInstancedStruct::Make(FollowUpPayload));

    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("FollowUp COMMIT %s -> %s count=%d final=%d sent=%d"),
        *FollowUpPayload.FromAction.ToString(), *FollowUpPayload.NextAction.ToString(), FollowUpPayload.AdvanceCount, bFinal ? 1 : 0, bSent ? 1 : 0);
}

void UROPGA_ComboAttackBase::HandleServerEvent(const FGameplayTag& EventTag, const FInstancedStruct& Payload)
{
    if (EventTag != ROPGameplayTags::Event_Ability_Combo_FollowUp || !AdvanceComboTask)
    {
        return;
    }

    const FROPComboFollowUpPayload* FollowUpPayload = Payload.GetPtr<FROPComboFollowUpPayload>();
    if (!FollowUpPayload)
    {
        return;
    }

    const FName CurrentAction = AdvanceComboTask->GetCurrentAction();
    const int32 CurrentCount = AdvanceComboTask->GetAdvanceCount();

    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("FollowUp RECV %s -> %s count=%d (current=%s count=%d predicted=%d)"),
        *FollowUpPayload->FromAction.ToString(), *FollowUpPayload->NextAction.ToString(), FollowUpPayload->AdvanceCount,
        *CurrentAction.ToString(), CurrentCount, bFollowUpPredicted ? 1 : 0);

    /* 아직 그 동작에 있다 : 기억해 두고 자기 몽타주 끝에서 쓴다 */
    if (FollowUpPayload->FromAction == CurrentAction && FollowUpPayload->AdvanceCount == CurrentCount)
    {
        ReceivedFollowUp = *FollowUpPayload;
        bHasReceivedFollowUp = true;
        OnFollowUpReceived();
        return;
    }

    /* 통보 없이 먼저 넘어간 뒤에 왔다 : 서버가 정한 동작이 다르면 그 동작으로 바꿔 재생한다.
       그 사이 입력으로 또 넘어갔으면(횟수가 다름) 손대지 않는다 */
    const bool bMatchesPrediction = bFollowUpPredicted
        && FollowUpPayload->FromAction == PredictedFromAction
        && FollowUpPayload->AdvanceCount == PredictedFromCount
        && CurrentCount == PredictedFromCount + 1;
    if (!bMatchesPrediction || FollowUpPayload->NextAction == CurrentAction)
    {
        bFollowUpPredicted = false;
        return;
    }

    /* 먼저 넘어간 동작이 지금까지 재생된 시간. 서버는 같은 시점에 바로 정한 동작을 시작했으므로,
       바꿔 재생할 동작을 이만큼 앞에서부터 시작해야 서버와 같은 위치가 된다 (처음부터 재생하면 그만큼 늦는다) */
    UAnimInstance* AnimInstance = CurrentActorInfo ? CurrentActorInfo->GetAnimInstance() : nullptr;
    const UAnimMontage* PredictedMontage = FindActionMontage(CurrentAction);
    const float PredictedElapsed = (AnimInstance && PredictedMontage && AnimInstance->Montage_IsPlaying(PredictedMontage))
        ? AnimInstance->Montage_GetPosition(PredictedMontage)
        : 0.f;

    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("FollowUp CORRECT %s -> %s (skip %.3f)"),
        *CurrentAction.ToString(), *FollowUpPayload->NextAction.ToString(), PredictedElapsed);

    /* 넘김 횟수는 그대로 두고 동작만 바꾼다 (서버는 한 번만 넘어갔다) */
    const FName CorrectedAction = FollowUpPayload->NextAction;
    AdvanceComboTask->ReplaceCurrentAction(CorrectedAction, NAME_None);
    HandleComboAdvanced(CorrectedAction);

    /* 통보가 한참 늦게 온 경우까지 따라잡지는 않는다 (그만큼의 동작과 노티파이를 건너뛰게 된다) */
    const float MaxCorrectionSkip = 0.3f;
    UAnimMontage* CorrectedMontage = FindActionMontage(CorrectedAction);
    if (IsActive() && AnimInstance && CorrectedMontage && PredictedElapsed > KINDA_SMALL_NUMBER && AnimInstance->Montage_IsPlaying(CorrectedMontage))
    {
        AnimInstance->Montage_SetPosition(CorrectedMontage, FMath::Min(PredictedElapsed, MaxCorrectionSkip));
    }
}

void UROPGA_ComboAttackBase::OnComboMontageCancelled()
{
    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("MontageCancelled (interrupted / cancelled)"));
    CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
}
