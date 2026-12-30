// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_PlayerFableArt.h"
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <GameplayEffect.h>
#include <HAL/IConsoleManager.h>
#include <AbilitySystem/Tasks/ROPAbilityTask_AdvanceCombo.h>
#include <Character/Defines/ROPHitResult.h>
#include <Character/Defines/ROPHitCheckTypes.h>
#include <Character/Defines/ROPHurtboxQuery.h>
#include <Character/ROPCharacterBase.h>
#include <Character/Components/ROPHurtboxComponent.h>
#include <Character/Interface/ROPTargetLockInterface.h>
#include <Data/HitZone/ROPHitZoneData.h>
#include <Data/SkillHit/ROPSkillHitRow.h>
#include <Data/SkillHit/ROPSkillHitSubsystem.h>
#include <FunctionLibrary/ROPCommonFunctionLibrary.h>
#include <AbilitySystem/Defines/ROPPlayerComboStructs.h>
#include <Animation/AnimNotify/ROPAnimNotify_DetonateMark.h>
#include <Abilities/Tasks/AbilityTask_WaitGameplayEvent.h>
#include <Engine/World.h>
#include <EngineUtils.h>
#include <GenericTeamAgentInterface.h>
#include <DrawDebugHelpers.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include <AbilitySystem/Defines/ROPComboNetDebug.h>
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

    /* 여기서는 어느 입력(날 / 손잡이)인지 모른다 : 둘 중 하나라도 시작할 수 있으면 통과시킨다.
       입력별 검사는 ShouldAbilityRespondToEvent가 한다 (둘 다 일반 공격을 끊기 전에 불린다) */
    FGameplayTagContainer OwnerTags;
    ASC->GetOwnedGameplayTags(OwnerTags);
    const FName PreviousAction = FindRunningComboAction(ActorInfo);

    for (const FGameplayTag& InputTag : { ROPGameplayTags::Input_Ability_FableArt.GetTag(), ROPGameplayTags::Input_Ability_FableHandle.GetTag() })
    {
        const FName StartAction = Table->FindStartActionWithPrevious(InputTag, OwnerTags, PreviousAction);
        if (!StartAction.IsNone() && HasFableUnitsFor(ActorInfo, StartAction))
        {
            return true;
        }
    }

    return false;
}

bool UROPGA_PlayerFableArt::ShouldAbilityRespondToEvent(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayEventData* Payload) const
{
    if (!Super::ShouldAbilityRespondToEvent(ActorInfo, Payload))
    {
        return false;
    }

    const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
    const UROPActionGroupComponent* ActionGroupComponent = UROPGameplayFunctionLibrary::GetActionGroupComponent(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr);
    const UROPActionGroupData* ActionGroup = ActionGroupComponent ? ActionGroupComponent->GetCurrentActionGroup() : nullptr;
    const FROPComboData* Table = ActionGroup ? ActionGroup->FindComboTable(ComboTableTag) : nullptr;
    if (!ASC || !Table || !Payload)
    {
        return false;
    }

    /* 누른 입력(날 / 손잡이)과 직전 동작으로 고를 시작 동작이 있고, 그 동작의 필요 칸이 있어야 한다 */
    FGameplayTagContainer OwnerTags;
    ASC->GetOwnedGameplayTags(OwnerTags);
    const FName StartAction = Table->FindStartActionWithPrevious(Payload->EventTag, OwnerTags, FindRunningComboAction(ActorInfo));

    return !StartAction.IsNone() && HasFableUnitsFor(ActorInfo, StartAction);
}

FName UROPGA_PlayerFableArt::ResolveStartAction(const FGameplayEventData* TriggerEventData, const FROPComboData& ComboData, const FGameplayTagContainer& OwnerTags) const
{
    /* 끊고 들어온 공격의 동작 이름까지 보고 고른다 (변형 대검 : 직전 공격에 따라 변환 동작이 갈린다) */
    const FName StartAction = ComboData.FindStartActionWithPrevious(GetStartInputTag(TriggerEventData), OwnerTags, GetActivationPreviousAction());

    /* 확인용 (ROP.Debug.ComboNet) : 입력, 직전 동작, 고른 시작 동작. 조작 중인 클라이언트와 서버가 같아야 한다 */
    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("FableStart input=%s previous=%s start=%s"),
        TriggerEventData ? *TriggerEventData->EventTag.ToString() : TEXT("None"), *GetActivationPreviousAction().ToString(), *StartAction.ToString());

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

bool UROPGA_PlayerFableArt::ShouldKeepCharging(const FROPComboLink& ChargeLink) const
{
    if (!Super::ShouldKeepCharging(ChargeLink))
    {
        return false;
    }

    const TArray<FROPComboLink>* Links = GetCurrentLinks();
    if (!Links)
    {
        return true;
    }

    /* 다음 단계(몽타주 끝 연결 중 첫 번째)가 있는 동작 : 그 단계로 갈 수 있을 때만 계속 모은다 (칸이 모자라면 지금 발사) */
    for (const FROPComboLink& Link : *Links)
    {
        if (Link.bEnabled && Link.ApplyWindowTag == ROPGameplayTags::InputWindow_Apply_MontageEnd)
        {
            return CanAdvanceToLink(Link);
        }
    }

    /* 다음 단계가 없는 동작(마지막 단계) : 키를 누르는 동안 계속 모은다 */
    return true;
}

bool UROPGA_PlayerFableArt::CanAdvanceToLink(const FROPComboLink& Link) const
{
    return Super::CanAdvanceToLink(Link) && HasFableUnitsFor(CurrentActorInfo, Link.NextAction);
}

void UROPGA_PlayerFableArt::OnHitDamageApplied(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow)
{
    Super::OnHitDamageApplied(HitResult, SkillHitRow);

    ApplyHitMark(HitResult, SkillHitRow);
}

void UROPGA_PlayerFableArt::ApplyHitMark(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow)
{
    /* 폭발의 타격은 표식을 남기지 않는다 */
    if (bDetonatingMarks)
    {
        return;
    }

    /* 이 타격의 히트 행에 지정된 GE. 없으면 표식을 남기지 않는 타격이다 */
    const TSubclassOf<UGameplayEffect> MarkEffectClass = SkillHitRow ? SkillHitRow->OnHitTargetEffect : nullptr;
    if (!MarkEffectClass)
    {
        return;
    }

    AActor* Target = HitResult.Target.Get();
    UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
    UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
    if (!SourceASC || !TargetASC)
    {
        return;
    }

    /* 스펙은 공격자 쪽에서 만든다 (Instigator = 공격자) */
    const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(MarkEffectClass, GetAbilityLevel());
    if (!SpecHandle.IsValid())
    {
        return;
    }

    const FActiveGameplayEffectHandle ActiveHandle = SourceASC->ApplyGameplayEffectSpecToTarget(*SpecHandle.Data.Get(), TargetASC);
    if (ActiveHandle.WasSuccessfullyApplied())
    {
        /* 새로 기록하기 전에 사라진 표식의 기록을 지운다 (기록이 계속 쌓이지 않게) */
        RemoveExpiredMarks();

        /* 다시 맞아 갱신된 표식은 같은 핸들이 돌아온다 */
        MarkEffectHandles.AddUnique(ActiveHandle);
    }

    const IConsoleVariable* DebugFable = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.Fable"));
    if (DebugFable && DebugFable->GetInt() >= 1)
    {
        UE_LOG(LogROPAbility, Log, TEXT("Hit mark : %s -> %s (Row : %s, Effect : %s, Applied : %d, Duration : %.1f)"),
            *GetNameSafe(GetAvatarActorFromActorInfo()), *GetNameSafe(Target), *HitResult.SkillHitRowName.ToString(), *GetNameSafe(MarkEffectClass.Get()),
            ActiveHandle.WasSuccessfullyApplied() ? 1 : 0, SpecHandle.Data->GetDuration());
    }

    /* 방금 남긴 표식으로 지금 동작의 몽타주 끝 연결 조건이 충족됐으면 바로 확정해 클라이언트에 알린다 */
    TryCommitFollowUp(false);
}

const FActiveGameplayEffect* UROPGA_PlayerFableArt::FindActiveMark(const FActiveGameplayEffectHandle& Handle) const
{
    /* 지속 시간이 끝났거나 대상이 사라졌으면 nullptr */
    const UAbilitySystemComponent* TargetASC = Handle.GetOwningAbilitySystemComponent();
    return TargetASC ? TargetASC->GetActiveGameplayEffect(Handle) : nullptr;
}

bool UROPGA_PlayerFableArt::HasLiveMark(const FGameplayTag& MarkTag) const
{
    if (!MarkTag.IsValid())
    {
        return false;
    }

    for (const FActiveGameplayEffectHandle& Handle : MarkEffectHandles)
    {
        const FActiveGameplayEffect* ActiveEffect = FindActiveMark(Handle);
        if (ActiveEffect && ActiveEffect->Spec.Def && ActiveEffect->Spec.Def->GetGrantedTags().HasTag(MarkTag))
        {
            return true;
        }
    }

    return false;
}

void UROPGA_PlayerFableArt::RemoveExpiredMarks()
{
    MarkEffectHandles.RemoveAllSwap([this](const FActiveGameplayEffectHandle& Handle)
    {
        return FindActiveMark(Handle) == nullptr;
    });
}

bool UROPGA_PlayerFableArt::IsServerDecidedLink(const FROPComboLink& Link) const
{
    const FROPMarkComboLinkExtension* MarkExtension = Link.Extension.GetPtr<FROPMarkComboLinkExtension>();
    return MarkExtension && MarkExtension->RequiredMarkTag.IsValid();
}

bool UROPGA_PlayerFableArt::CheckServerLinkCondition(const FROPComboLink& Link) const
{
    const FROPMarkComboLinkExtension* MarkExtension = Link.Extension.GetPtr<FROPMarkComboLinkExtension>();
    if (!MarkExtension || !MarkExtension->RequiredMarkTag.IsValid())
    {
        return true;
    }

    return HasLiveMark(MarkExtension->RequiredMarkTag);
}

void UROPGA_PlayerFableArt::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    /* 발동이 취소됐거나 서버가 아니면 받을 것이 없다 (기폭 판정은 서버만 한다) */
    if (!IsActive() || !HasAuthority(&ActivationInfo))
    {
        return;
    }

    /* 한 번의 발동에서 여러 번 올 수 있으므로 한 번만 받고 끝내지 않는다 */
    if (UAbilityTask_WaitGameplayEvent* DetonateTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ROPGameplayTags::Event_Ability_Mark_Detonate, nullptr, false, true))
    {
        DetonateTask->EventReceived.AddDynamic(this, &ThisClass::OnDetonateMarkEvent);
        DetonateTask->ReadyForActivation();
    }
}

void UROPGA_PlayerFableArt::OnDetonateMarkEvent(FGameplayEventData Payload)
{
    DetonateMarks(Cast<UROPAnimNotify_DetonateMark>(Payload.OptionalObject.Get()));
}

void UROPGA_PlayerFableArt::DetonateMarks(const UROPAnimNotify_DetonateMark* Notify)
{
    if (!Notify || !Notify->MarkTag.IsValid() || !HasAuthority(&CurrentActivationInfo))
    {
        return;
    }

    AActor* Avatar = GetAvatarActorFromActorInfo();
    const UROPSkillHitSubsystem* SkillHitSubsystem = UROPSkillHitSubsystem::Get(Avatar);
    const FROPSkillHitRow* SkillHitRow = SkillHitSubsystem ? SkillHitSubsystem->FindSkillHitRow(Notify->SkillHitRowName) : nullptr;
    if (!SkillHitRow && !Notify->SkillHitRowName.IsNone())
    {
        UE_LOG(LogROPAbility, Warning, TEXT("Detonate mark : skill hit row not found (%s)"), *Notify->SkillHitRowName.ToString());
    }

    /* 터뜨릴 표식을 먼저 모으고 지운다 (타격을 적용하는 도중 대상이 죽거나 기록이 바뀌어도 영향받지 않게) */
    struct FMarkExplosion
    {
        TWeakObjectPtr<AActor> Target;
        FVector Center = FVector::ZeroVector;
    };
    TArray<FMarkExplosion> Explosions;

    for (int32 Index = MarkEffectHandles.Num() - 1; Index >= 0; --Index)
    {
        FActiveGameplayEffectHandle MarkHandle = MarkEffectHandles[Index];
        const FActiveGameplayEffect* ActiveEffect = FindActiveMark(MarkHandle);
        if (!ActiveEffect)
        {
            /* 지속 시간이 끝났거나 대상이 사라졌다 */
            MarkEffectHandles.RemoveAtSwap(Index);
            continue;
        }

        if (!ActiveEffect->Spec.Def || !ActiveEffect->Spec.Def->GetGrantedTags().HasTag(Notify->MarkTag))
        {
            continue;
        }

        UAbilitySystemComponent* TargetASC = MarkHandle.GetOwningAbilitySystemComponent();
        AActor* Target = TargetASC ? TargetASC->GetAvatarActor() : nullptr;
        if (Target)
        {
            /* 중심 = 대상의 조준점 (원작은 표식이 붙은 소켓) */
            const IROPTargetLockInterface* AimTarget = Cast<IROPTargetLockInterface>(Target);

            FMarkExplosion& Explosion = Explosions.AddDefaulted_GetRef();
            Explosion.Target = Target;
            Explosion.Center = AimTarget ? AimTarget->GetAttackAimLocation() : Target->GetActorLocation();
        }

        if (TargetASC)
        {
            TargetASC->RemoveActiveGameplayEffect(MarkHandle);
        }
        MarkEffectHandles.RemoveAtSwap(Index);
    }

    const IConsoleVariable* DebugFable = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.Fable"));
    const bool bDebug = DebugFable && DebugFable->GetInt() >= 1;
    if (bDebug)
    {
        UE_LOG(LogROPAbility, Log, TEXT("Detonate mark : %s Mark : %s Row : %s Radius : %.0f Explosions : %d"),
            *GetNameSafe(Avatar), *Notify->MarkTag.ToString(), *Notify->SkillHitRowName.ToString(), Notify->Radius, Explosions.Num());
    }

    TGuardValue<bool> DetonatingGuard(bDetonatingMarks, true);

    for (const FMarkExplosion& Explosion : Explosions)
    {
        /* 타격을 적용하다 어빌리티가 끝났으면 나머지는 하지 않는다 */
        if (!IsActive())
        {
            break;
        }

#if ENABLE_DRAW_DEBUG
        if (bDebug)
        {
            DrawDebugSphere(GetWorld(), Explosion.Center, Notify->Radius, 16, FColor::Red, false, 1.5f);
        }
#endif

        /* 폭발 연출 : 대상의 ASC에서 실행해야 대상이 보이는 모든 클라이언트에 전달된다 (타격으로 대상이 죽기 전에 먼저 보낸다) */
        if (Notify->ExplosionCueTag.IsValid())
        {
            if (UAbilitySystemComponent* CueASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Explosion.Target.Get()))
            {
                FGameplayCueParameters CueParameters;
                CueParameters.Location = Explosion.Center;
                CueParameters.RawMagnitude = Notify->Radius;
                CueParameters.Instigator = Avatar;
                CueParameters.EffectCauser = Avatar;
                CueASC->ExecuteGameplayCue(Notify->ExplosionCueTag, CueParameters);
            }
        }

        ApplyMarkExplosion(Explosion.Target.Get(), Explosion.Center, Notify->Radius, Notify->SkillHitRowName, SkillHitRow);
    }
}

void UROPGA_PlayerFableArt::ApplyMarkExplosion(AActor* MarkedTarget, const FVector& Center, float Radius, const FName& SkillHitRowName, const FROPSkillHitRow* SkillHitRow)
{
    UWorld* World = GetWorld();
    AActor* Avatar = GetAvatarActorFromActorInfo();
    if (!World || !Avatar)
    {
        return;
    }

    /* 폭발 도형 : 구 하나 (타격 판정과 같은 방식으로 대상의 Hurtbox와 겹치는지 본다) */
    FROPHitCheckWorldShape ExplosionShape;
    ExplosionShape.ShapeType = EROPHitCheckShapeType::Sphere;
    ExplosionShape.Center = Center;
    ExplosionShape.PointA = Center;
    ExplosionShape.PointB = Center;
    ExplosionShape.Radius = Radius;

    const IGenericTeamAgentInterface* AvatarTeam = Cast<IGenericTeamAgentInterface>(Avatar);
    const double Now = World->GetTimeSeconds();

    /* 맞은 대상을 먼저 모은다 (타격을 적용하는 도중 액터 목록이 바뀔 수 있다) */
    TArray<FROPHitResult> HitResults;

    for (TActorIterator<AROPCharacterBase> It(World); It; ++It)
    {
        AActor* Candidate = *It;
        if (!Candidate || Candidate == Avatar)
        {
            continue;
        }

        /* 같은 팀 / ASC 없음 / 이미 죽음 제외 (히트 태스크의 대상 기준과 같다) */
        const IGenericTeamAgentInterface* CandidateTeam = Cast<IGenericTeamAgentInterface>(Candidate);
        if (AvatarTeam && CandidateTeam && AvatarTeam->GetGenericTeamId() == CandidateTeam->GetGenericTeamId())
        {
            continue;
        }

        const UAbilitySystemComponent* CandidateASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Candidate);
        if (!CandidateASC || CandidateASC->HasMatchingGameplayTag(ROPGameplayTags::State_Dead))
        {
            continue;
        }

        UROPHurtboxComponent* Hurtbox = Candidate->FindComponentByClass<UROPHurtboxComponent>();
        const bool bHurtboxUsable = Hurtbox && Hurtbox->IsHurtboxEnabled();

        FROPHurtboxQueryHit QueryHit;
        bool bHit = false;
        if (bHurtboxUsable)
        {
            TArray<FROPHurtboxWorldShape> HurtboxShapes;
            Hurtbox->GetWorldShapes(HurtboxShapes);
            bHit = ROPHitCheck::QueryHurtbox(ExplosionShape, nullptr, HurtboxShapes, QueryHit);
        }

        if (!bHit)
        {
            /* 표식이 붙은 대상 자신은 반경과 상관없이 맞는다 (폭발의 중심이다) */
            if (Candidate != MarkedTarget)
            {
                continue;
            }

            QueryHit = FROPHurtboxQueryHit();
            QueryHit.ImpactPoint = Center;
        }

        FROPHitResult& HitResult = HitResults.AddDefaulted_GetRef();
        HitResult.SetFromQueryHit(QueryHit);
        HitResult.Target = Candidate;
        HitResult.Attacker = Avatar;
        HitResult.AttackCenter = Center;
        HitResult.TargetTransform = Candidate->GetActorTransform();
        HitResult.HitServerTime = Now;
        HitResult.SkillHitRowName = SkillHitRowName;

        /* 부위 */
        if (bHurtboxUsable && !HitResult.HitBone.IsNone())
        {
            int32 HitZoneIndex = INDEX_NONE;
            const FROPHitZone& HitZone = Hurtbox->ResolveHitZone(HitResult.HitBone, &HitZoneIndex);
            HitResult.HitZoneIndex = HitZoneIndex;
            HitResult.HitZoneTag = HitZone.HitZoneTag;
        }

        /* 피격 방향 : 폭발 중심 쪽에서 맞은 것으로 한다. 중심이 자기 자신이면(표식 대상) 공격자 쪽 */
        const FVector TargetLocation = HitResult.TargetTransform.GetLocation();
        FVector DirectionToAttack = Center - TargetLocation;
        HitResult.HitDirectionBasis = EROPHitDirectionBasis::HitPosition;
        if (Candidate == MarkedTarget || DirectionToAttack.IsNearlyZero(KINDA_SMALL_NUMBER))
        {
            HitResult.HitDirectionBasis = EROPHitDirectionBasis::Attacker;
            DirectionToAttack = Avatar->GetActorLocation() - TargetLocation;
        }

        float AngleDifference = 0.f;
        HitResult.HitDirection = UROPCommonFunctionLibrary::GetDirectionFromVector(HitResult.TargetTransform, DirectionToAttack, AngleDifference, HitResult.HitDirectionLocal);
    }

    const IConsoleVariable* DebugFable = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.Fable"));
    const bool bDebug = DebugFable && DebugFable->GetInt() >= 1;

    for (const FROPHitResult& HitResult : HitResults)
    {
        if (!IsActive())
        {
            break;
        }

        if (bDebug)
        {
            UE_LOG(LogROPAbility, Log, TEXT("Mark explosion hit : %s -> %s (Marked : %s, Bone : %s, Row : %s)"),
                *GetNameSafe(Avatar), *GetNameSafe(HitResult.Target.Get()), *GetNameSafe(MarkedTarget), *HitResult.HitBone.ToString(), *SkillHitRowName.ToString());
        }

        /* 평소 타격과 같은 경로 : 피해 계산, 피격 리액션, 사망 처리 */
        ApplyHitDamage(HitResult, SkillHitRow);
    }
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
