// Fill out your copyright notice in the Description page of Project Settings.


#include "AbilitySystem/Abilities/Common/ROPGA_HitReact.h"
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <Character/Components/ROPDefenseWindowComponent.h>
#include <Character/Components/ROPPendingHitComponent.h>
#include <Character/Components/ROPHurtboxComponent.h>
#include <Character/Defines/ROPHitResult.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <AbilitySystem/Attributes/ROPAttributeSetMonster.h>
#include <AbilitySystem/Tasks/ROPAbilityTask_TrackInputWindow.h>
#include <AbilitySystem/ROPGameplayEffectContext.h>
#include <Data/Fx/ROPFxSubsystem.h>
#include <Data/SkillHit/ROPSkillHitRow.h>
#include <Data/HitZone/ROPHitZoneData.h>
#include <Data/SkillHit/ROPSkillHitSubsystem.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Item/Components/ROPInventoryManagerComponent.h>
#include <Item/Data/Property/ROPItemProperty.h>

#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <Abilities/Tasks/AbilityTask_WaitDelay.h>
#include <AbilitySystemBlueprintLibrary.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <GameplayCueManager.h>
#include <Animation/AnimMontage.h>
#include <HAL/IConsoleManager.h>

static TAutoConsoleVariable<int32> CVarROPKnockbackDistance(
    TEXT("ROP.Debug.KnockbackDistance"), 1,
    TEXT("0 = off (montage movement only), 1 = on (reduced monster montage movement + KnockbackDistance)"));

namespace
{
    // 디버그 로그 (ROP.Debug.HitTrace 1 이상)
    bool IsHitReactDebugEnabled()
    {
        static const IConsoleVariable* HitTraceDebugCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.HitTrace"));
        return HitTraceDebugCVar && HitTraceDebugCVar->GetInt() >= 1;
    }

    // 방향 종류 수 (ELOPDirection : Front / Left / Right / Back)
    //constexpr int32 DirectionCount = 4;

    // 피격 모션 -> 동작 이름 앞부분 (원작 몽타주 이름 MT_<앞부분>_<방향>)
    // 전신 몽타주가 없는 모션(Endure = 가벼운 경직 4-5, DisableMotion, Wire*)은 None
    FName GetHitMotionBaseName(EROPHitMotionType HitMotion)
    {
        switch (HitMotion)
        {
        case EROPHitMotionType::Hit:                return TEXT("Hit");
        case EROPHitMotionType::KnockbackWeak:      return TEXT("KnockBack_Weak");
        case EROPHitMotionType::Knockback:          return TEXT("KnockBack");
        case EROPHitMotionType::KnockbackStrong:    return TEXT("KnockBack_Strong");
        case EROPHitMotionType::DownDrag:           return TEXT("Down_Drag");
        case EROPHitMotionType::DownStamp:          return TEXT("Down_Stamp");
        case EROPHitMotionType::DownAway:           return TEXT("Down_Away");
        case EROPHitMotionType::DownUp:             return TEXT("Down_Up");
        case EROPHitMotionType::GuardHit:           return TEXT("GuardHit");
        case EROPHitMotionType::GuardHitStrong:     return TEXT("GuardHit_Strong");
        case EROPHitMotionType::GuardHitHeavy:      return TEXT("GuardHit_Heavy");
        case EROPHitMotionType::GuardBreak:         return TEXT("GuardHit_Break");
        case EROPHitMotionType::Repulse:            return TEXT("NPCHit_Repulse");
        case EROPHitMotionType::ObjectRepulse:      return TEXT("Repulse");
        default:                                    return NAME_None;
        }
    }

    // 4방향 접미사 (공격이 들어온 쪽)
    const TCHAR* GetDirectionSuffix(ELOPDirection HitDirection)
    {
        switch (HitDirection)
        {
        case ELOPDirection::Left:   return TEXT("_L");
        case ELOPDirection::Right:  return TEXT("_R");
        case ELOPDirection::Back:   return TEXT("_B");
        default:                    return TEXT("_F");
        }
    }

    // 피격 모션 -> 모션 종류별 면역 태그 (원작 ImmuneInfo 4묶음) > 몽타주가 없는 모션은 빈 태그
    FGameplayTag GetHitActionImmuneTag(EROPHitMotionType HitMotion)
    {
        switch (HitMotion)
        {
        case EROPHitMotionType::Hit:                return ROPGameplayTags::State_Immune_HitAction_Stand;
        case EROPHitMotionType::KnockbackWeak:
        case EROPHitMotionType::Knockback:
        case EROPHitMotionType::KnockbackStrong:    return ROPGameplayTags::State_Immune_HitAction_KnockBack;
        case EROPHitMotionType::DownAway:
        case EROPHitMotionType::DownUp:             return ROPGameplayTags::State_Immune_HitAction_DownAwayUp;
        case EROPHitMotionType::DownDrag:
        case EROPHitMotionType::DownStamp:          return ROPGameplayTags::State_Immune_HitAction_DownDragStamp;
        default:                                    return FGameplayTag();
        }
    }

    // 다운 계열 모션 (넘어짐 -> 누워 있기 -> 일어나기)
    bool IsDownMotion(EROPHitMotionType HitMotion)
    {
        return EROPHitMotionType::DownDrag == HitMotion || EROPHitMotionType::DownStamp == HitMotion
            || EROPHitMotionType::DownAway == HitMotion || EROPHitMotionType::DownUp == HitMotion;
    }

    // 가드 피격 / 가드 브레이크 모션
    bool IsGuardMotion(EROPHitMotionType HitMotion)
    {
        return EROPHitMotionType::GuardHit == HitMotion || EROPHitMotionType::GuardHitStrong == HitMotion
            || EROPHitMotionType::GuardHitHeavy == HitMotion || EROPHitMotionType::GuardBreak == HitMotion;
    }

    // 넉백 시간이 0인데 거리가 있는 히트의 기본 시간 (초)
    constexpr float DefaultKnockbackDuration = 0.1f;

    // 몬스터가 맞을 때 피격 몽타주 이동에 곱하는 배율 (원작 값)
    constexpr float MonsterMontageMoveScale = 0.3f;

    bool IsMonster(const AActor* Actor)
    {
        const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor);
        return nullptr != ASC && nullptr != ASC->GetSet<UROPAttributeSetMonster>();
    }

    // KnockbackDistance로 밀리는 피격인지 (띄워지며 / 내려찍혀 다운은 밀지 않음)
    bool UsesKnockbackDistance(EROPHitMotionType HitMotion)
    {
        switch (HitMotion)
        {
        case EROPHitMotionType::Hit:
        case EROPHitMotionType::KnockbackWeak:
        case EROPHitMotionType::Knockback:
        case EROPHitMotionType::KnockbackStrong:
        case EROPHitMotionType::DownDrag:
        case EROPHitMotionType::DownAway:
            return true;
        default:
            return false;
        }
    }

    // 피격 때 따로 밀어내는 이동 : 공격 위치 -> 대상 방향 x 거리 (음수면 끌어당김)
    void CalculateKnockback(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow, EROPHitMotionType HitMotion, FVector& OutKnockback, float& OutDuration)
    {
        OutKnockback = FVector::ZeroVector;
        OutDuration = 0.0f;

        const AActor* Target = HitResult.Target.Get();
        if (nullptr == Target || nullptr == SkillHitRow || FMath::IsNearlyZero(SkillHitRow->KnockbackDistance) || false == UsesKnockbackDistance(HitMotion))
        {
            return;
        }

        // 거리 배율 : 때린 무기나 리전암의 값
        float Ratio = 1.0f;
        if (EROPHitSource::LegionArm == HitResult.HitSource)
        {
            if (const FROPItemProperty_LegionArm* LegionArmProperty = UROPGameplayFunctionLibrary::GetEquippedLegionArmProperty(HitResult.Attacker.Get()))
            {
                Ratio = LegionArmProperty->KnockbackDistanceRatio;
            }
        }
        else if (false == HitResult.ProjectileOrigin.IsSet())
        {
            // 무기 배율은 직접 때렸을 때만 : 투사체는 히트 데이터의 거리 그대로
            if (const FROPItemProperty_Weapon* WeaponProperty = UROPGameplayFunctionLibrary::GetEquippedWeaponProperty(HitResult.Attacker.Get()))
            {
                Ratio = WeaponProperty->KnockbackDistanceRatio;
            }
        }

        FVector AttackOrigin;
        const FVector Direction = HitResult.GetAttackOrigin(AttackOrigin)
            ? (Target->GetActorLocation() - AttackOrigin).GetSafeNormal2D()
            : (-HitResult.DirectionToAttack).GetSafeNormal2D();

        OutKnockback = Direction * SkillHitRow->KnockbackDistance * Ratio;
        OutDuration = SkillHitRow->KnockbackDuration > 0.0f ? SkillHitRow->KnockbackDuration : DefaultKnockbackDuration;
    }

    // 퍼펙트 가드의 밀림 배율
    constexpr float PerfectGuardKnockbackRatio = 0.8f;

    // 가드했을 때 밀려나는 이동 : 공격 위치 -> 대상 방향 x GuardKnockbackDistance
    // 무기의 가드 넉백 감소율이 약 2~4%로 작아서 넣지 않음
    void CalculateGuardKnockback(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow, bool bPerfectGuard, FVector& OutKnockback, float& OutDuration)
    {
        OutKnockback = FVector::ZeroVector;
        OutDuration = 0.0f;

        const AActor* Target = HitResult.Target.Get();
        if (nullptr == Target || nullptr == SkillHitRow || FMath::IsNearlyZero(SkillHitRow->GuardKnockbackDistance))
        {
            return;
        }

        FVector AttackOrigin;
        const FVector Direction = HitResult.GetAttackOrigin(AttackOrigin)
            ? (Target->GetActorLocation() - AttackOrigin).GetSafeNormal2D()
            : (-HitResult.DirectionToAttack).GetSafeNormal2D();

        const float Ratio = bPerfectGuard ? PerfectGuardKnockbackRatio : 1.0f;
        const float Duration = SkillHitRow->GuardKnockbackDuration > 0.0f ? SkillHitRow->GuardKnockbackDuration : DefaultKnockbackDuration;

        OutKnockback = Direction * SkillHitRow->GuardKnockbackDistance * Ratio;
        OutDuration = Duration * Ratio;
    }

    // 날아가는 다운(Away/Up) 몽타주 구간 : Intro -> Loop(공중 반복) -> Lying
    const FName DownLoopSectionName(TEXT("Loop"));
    const FName DownLyingSectionName(TEXT("Lying"));

    // 강인도가 깨졌을 때의 전용 경직 동작 이름 (원작 _tough_motion_type이 E_SPECIAL인 몬스터, 원작 오타 그대로)
    const FName SpecialToughActionName(TEXT("ToughSpeicialHit"));

    // 몬스터가 때리면 항상 깨짐 (팀 결정 전 임시)
    constexpr float AlwaysBreakToughDamage = 1000000.f;

    // 가드 피격 시간 (초) : 데이터가 없을 때 기본값 / 최소 / 퍼펙트 가드 배율
    constexpr float DefaultGuardHitDuration = 0.45f;
    constexpr float MinGuardHitDuration = 0.1f;
    constexpr float PerfectGuardHitDurationRatio = 0.7f;

    // 피격 값 묶음에서 시간이 시작하는 자리
    //constexpr int32 HitReactDurationBase = 128;
}

UROPGA_HitReact::UROPGA_HitReact()
{
    // 서버가 발동하고 조작중인 클라이언트도 실행 (본인 화면의 몽타주용)
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;

    // 데미지 확정 때 서버가 보내는 이벤트 발동
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Character_Hit;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;

    AbilityTriggers.Add(TriggerData);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Reaction_Hit));

    // 사망/기절 중에는 피격 리액션 없음
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Dead);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Downed);

    // 피격 중 = 반응 상태 : 이동 컴포넌트가 가드/질주를 끄고 전신 재생, 회피/상호작용/아이템/무기 교체는 막힘
    // 회피는 피격 몽타주의 회피 구간에서만 끊을 수 있음 (ROPGA_Dodge 캔슬 구간 우회 태그)
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Reaction_Hit);

    // 리액션 중 다시 맞으면 끝내고 새 피격으로 다시 시작
    bRetriggerInstancedAbility = true;

    // 정상 종료는 서버가 자기 몽타주에서 스스로 정함 (클라이언트는 서버에 알리지 않음)
    // 서버에서 아직 피격 중일 때 도착한 회피 발동 요청을 ASC가 보관했다가 구간이 열리면 발동
    SetServerDrivenEnd(true);
}

void UROPGA_HitReact::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    EROPHitMotionType HitMotion = EROPHitMotionType::Hit;
    ELOPDirection HitDirection = ELOPDirection::Front;

    ReactDuration = 0.0f;

    ReactKnockbackScale = 1.0f;
    ReactKnockback = FVector::ZeroVector;
    ReactKnockbackDuration = 0.0f;
    ReactStartLocation = GetAvatarActorFromActorInfo() ? GetAvatarActorFromActorInfo()->GetActorLocation() : FVector::ZeroVector;

    /*
    if (nullptr != TriggerEventData)
    {
        UnpackHitReact(TriggerEventData->EventMagnitude, HitMotion, HitDirection, ReactDuration);
    }       //*/

    const FROPGameplayEffectContext* HitContext = TriggerEventData ? FROPGameplayEffectContext::Get(TriggerEventData->ContextHandle) : nullptr;
    if (HitContext && EROPHitMotionType::None != HitContext->HitReactMotion)
    {
        HitMotion = HitContext->HitReactMotion;
        HitDirection = HitContext->HitReactDirection;
        ReactDuration = HitContext->HitReactDuration;
        ReactKnockbackScale = HitContext->HitReactKnockbackScale;
        ReactKnockback = HitContext->HitReactKnockback;
        ReactKnockbackDuration = HitContext->HitReactKnockbackDuration;
    }
    else
    {
        UE_LOG(LogROPAbility, Warning, TEXT("HitReact : no hit react context (%s)"), *GetNameSafe(GetAvatarActorFromActorInfo()));
    }

    // 서버/조작 중인 클라이언트가 이벤트 데이터로 같은 몽타주를 고른다
    FName ActionName;
    UAnimMontage* HitMontage = FindHitReactMontage(GetAvatarActorFromActorInfo(), HitMotion, HitDirection, ActionName);

    if (IsHitReactDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("HitReact : %s <- %s (%s, Motion : %s, Dir : %s, Montage : %s)"),
            *GetNameSafe(GetAvatarActorFromActorInfo()),
            TriggerEventData ? *GetNameSafe(TriggerEventData->Instigator.Get()) : TEXT("None"),
            HasAuthority(&ActivationInfo) ? TEXT("Server") : TEXT("Client"),
            *StaticEnum<EROPHitMotionType>()->GetNameStringByValue(static_cast<int64>(HitMotion)),
            *StaticEnum<ELOPDirection>()->GetNameStringByValue(static_cast<int64>(HitDirection)),
            HitMontage ? *ActionName.ToString() : TEXT("None"));
    }

    // 몽타주가 없으면(등록 안 됨 / 전신 몽타주가 없는 모션) 바로 끝
    if (nullptr == HitMontage)
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
        return;
    }

    ReactMontage = HitMontage;
    ReactActionName = ActionName;
    ReactMotion = HitMotion;

    if (false == WaitForWireFlyStop())
    {
        StartHitReact();
    }
}

bool UROPGA_HitReact::WaitForWireFlyStop()
{
    UROPCharacterMovementComponent* Movement = CurrentActorInfo ? Cast<UROPCharacterMovementComponent>(CurrentActorInfo->MovementComponent.Get()) : nullptr;
    if (nullptr == Movement || false == HasAuthority(&CurrentActivationInfo) || IsLocallyControlled()
        || false == Movement->IsServerWireFlyExpected() || Movement->HasServerReactionInput())
    {
        return false;
    }

    ServerReactionInputHandle = Movement->OnServerReactionInputStarted.AddUObject(this, &ThisClass::OnServerReactionInputStarted);

    if (UAbilityTask_WaitDelay* TimeoutTask = UAbilityTask_WaitDelay::WaitDelay(this, WireFlyHitMaxWaitTime))
    {
        TimeoutTask->OnFinish.AddDynamic(this, &ThisClass::OnWireFlyWaitTimeout);
        TimeoutTask->ReadyForActivation();
    }

    if (IsHitReactDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("HitReact Wait : %s (Server, wire fly)"), *GetNameSafe(GetAvatarActorFromActorInfo()));
    }
    return true;
}

void UROPGA_HitReact::OnServerReactionInputStarted()
{
    if (false == ServerReactionInputHandle.IsValid())
    {
        return;
    }

    UnbindServerReactionInput();

    if (IsHitReactDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("HitReact Begin : %s (Server, after wire fly)"), *GetNameSafe(GetAvatarActorFromActorInfo()));
    }
    StartHitReact();
}

void UROPGA_HitReact::OnWireFlyWaitTimeout()
{
    // 이미 시작했으면 연결이 풀려 있어 아무것도 하지 않음
    OnServerReactionInputStarted();
}

void UROPGA_HitReact::UnbindServerReactionInput()
{
    if (false == ServerReactionInputHandle.IsValid())
    {
        return;
    }

    if (UROPCharacterMovementComponent* Movement = CurrentActorInfo ? Cast<UROPCharacterMovementComponent>(CurrentActorInfo->MovementComponent.Get()) : nullptr)
    {
        Movement->OnServerReactionInputStarted.Remove(ServerReactionInputHandle);
    }
    ServerReactionInputHandle.Reset();
}

void UROPGA_HitReact::StartHitReact()
{
    const FGameplayAbilitySpecHandle Handle = CurrentSpecHandle;
    const FGameplayAbilityActorInfo* ActorInfo = CurrentActorInfo;
    const FGameplayAbilityActivationInfo ActivationInfo = CurrentActivationInfo;
    UAnimMontage* HitMontage = ReactMontage;
    const FName ActionName = ReactActionName;
    const EROPHitMotionType HitMotion = ReactMotion;

    // 가드 피격 : 이동 정지 + 가드 유지
    BeginGuardReact(HitMotion);

    // 전용 경직 : 끝날 때까지 슈퍼아머 + 강인도 면역
    SetSpecialToughTags(SpecialToughActionName == ActionName);

    // 피격 몽타주의 입력 구간 추적 : 재생 직후 같은 프레임에 구간이 열릴 수 있어 재생 전에 만든다
    InputWindowTask = UROPAbilityTask_TrackInputWindow::CreateTrackInputWindowTask(this, HitMontage);
    if (InputWindowTask)
    {
        InputWindowTask->OnInputWindowOpened.AddUObject(this, &ThisClass::OnInputWindowOpened);
        InputWindowTask->ReadyForActivation();
    }

    // 가드 구간 중 가드 키를 새로 누르는 경우
    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
    {
        GuardInputTagHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Guard_InputPress, EGameplayTagEventType::NewOrRemoved)
            .AddUObject(this, &ThisClass::OnGuardInputTagChanged);
    }

    // 다운 모션이면 넘어짐 -> 누워 있기 -> 일어나기 (누워 있기/일어나기 몽타주가 등록돼 있을 때만, 없으면 넘어짐만)
    const bool bDownStages = SetupDownStages(HitMotion, ActionName);

    // 피격 몽타주의 밀려나는 거리 배율 : 첫 이동부터 적용되게 재생 전에 정함
    if (UROPCharacterMovementComponent* Movement = ActorInfo ? Cast<UROPCharacterMovementComponent>(ActorInfo->MovementComponent.Get()) : nullptr)
    {
        Movement->SetHitReactRootMotionScale(HitMontage, ReactKnockbackScale);
        Movement->SetHitReactKnockback(ReactKnockback, ReactKnockbackDuration);
    }

    // 서버(다른 클라이언트로 복제)와 조작 중인 클라이언트(본인 화면)에서 각각 재생
    UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, HitMontage);
    if (nullptr == MontageTask)
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
        return;
    }

    if (bDownStages)
    {
        // 블렌드 아웃이 시작되면 바로 누워 있기로 넘긴다 (선 자세로 돌아갔다가 다시 눕지 않게)
        DownStage = EROPDownStage::Intro;
        SetDownTag(true);
        MontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnDownIntroFinished);
        MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnDownIntroFinished);
        MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnDownIntroInterrupted);
        MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnDownIntroInterrupted);
    }
    else
    {
        //MontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnHitReactMontageEnded);
        MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnHitReactMontageEnded);
        MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnHitReactMontageEnded);
        MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnHitReactMontageEnded);
    }
    MontageTask->ReadyForActivation();

    // 가드 피격 : 히트 데이터의 시간이 지나면 끝냄 (가드 브레이크는 몽타주 끝까지)
    if (ReactDuration > 0.0f && IsGuardMotion(HitMotion) && EROPHitMotionType::GuardBreak != HitMotion)
    {
        if (UAbilityTask_WaitDelay* GuardTimeTask = UAbilityTask_WaitDelay::WaitDelay(this, ReactDuration))
        {
            GuardTimeTask->OnFinish.AddDynamic(this, &ThisClass::OnGuardReactTimeEnded);
            GuardTimeTask->ReadyForActivation();
        }
    }

    // 날아가는 다운(Away/Up) : 공중 반복 구간(Loop)을 한 번만 돌고 누운 자세(Lying)로 (착지로 넘기는 것은 나중에)
    if (bDownStages && (EROPHitMotionType::DownAway == HitMotion || EROPHitMotionType::DownUp == HitMotion))
    {
        if (HasAuthority(&ActivationInfo))
        {
            // 서버 : ASC로 바꿔야 다른 클라이언트에도 복제됨
            if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
            {
                ASC->CurrentMontageSetNextSectionName(DownLoopSectionName, DownLyingSectionName);
            }
        }
        else if (UAnimInstance* AnimInstance = ActorInfo->GetAnimInstance())
        {
            // 조작 중인 클라이언트 : 자기 몽타주만 (서버에 알리지 않음)
            AnimInstance->Montage_SetNextSection(DownLoopSectionName, DownLyingSectionName, HitMontage);
        }
    }
}

void UROPGA_HitReact::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsHitReactDebugEnabled())
    {
        const AActor* Avatar = GetAvatarActorFromActorInfo();
        UE_LOG(LogROPAbility, Log, TEXT("HitReact End : %s (%s, Cancelled : %d, Scale : %.2f, Knockback : %.0f cm, Moved : %.0f cm)"),
            *GetNameSafe(Avatar),
            HasAuthority(&ActivationInfo) ? TEXT("Server") : TEXT("Client"), bWasCancelled ? 1 : 0,
            ReactKnockbackScale, ReactKnockback.Size2D(), Avatar ? FVector::Dist2D(ReactStartLocation, Avatar->GetActorLocation()) : 0.0f);
    }

    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
        {
            ASC->UnregisterGameplayTagEvent(GuardInputTagHandle, ROPGameplayTags::State_Guard_InputPress, EGameplayTagEventType::NewOrRemoved);
        }
        GuardInputTagHandle.Reset();
        InputWindowTask = nullptr;
        UnbindServerReactionInput();
        ReactMontage = nullptr;

        if (UROPCharacterMovementComponent* Movement = ActorInfo ? Cast<UROPCharacterMovementComponent>(ActorInfo->MovementComponent.Get()) : nullptr)
        {
            Movement->ClearHitReactRootMotionScale();
        }

        EndGuardReact();
        SetDownTag(false);
        SetSpecialToughTags(false);
        DownStage = EROPDownStage::None;
        DownLyingMontage = nullptr;
        DownGetupMontage = nullptr;
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

bool UROPGA_HitReact::IsInputWindowOpen(const FGameplayTag& WindowTag) const
{
    return InputWindowTask && InputWindowTask->IsInputWindowOpen(WindowTag);
}

void UROPGA_HitReact::EndByMoveInput()
{
    EndHitReactNormally();
}

EROPHitReactDecision UROPGA_HitReact::ResolveHitReact(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow, EROPHitMotionType& OutHitMotion, ELOPDirection& OutHitDirection)
{
    // 히트 데이터가 없으면 기본 피격 모션
    OutHitMotion = (nullptr != SkillHitRow) ? SkillHitRow->HitMotionType : EROPHitMotionType::Hit;
    OutHitDirection = HitResult.HitDirection;

    const AActor* Target = HitResult.Target.Get();
    UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
    if (nullptr == TargetASC
        || TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Dead)
        || TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed))
    {
        return EROPHitReactDecision::Blocked;
    }

    // 1. 모션 : Endure는 움찔만, 몽타주가 없는 모션(None·DisableMotion·Wire)은 없음
    if (EROPHitMotionType::Endure == OutHitMotion)
    {
        return EROPHitReactDecision::Endure;
    }

    const FGameplayTag ImmuneTag = GetHitActionImmuneTag(OutHitMotion);
    if (false == ImmuneTag.IsValid())
    {
        return EROPHitReactDecision::NoMotion;
    }

    // 1-1. 다운으로 누워 있는 중 : 다운 히트만 다시 넘어뜨리고, 나머지는 움찔만 (강인도도 안 깎음)
    if (TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Reaction_Down) && false == IsDownMotion(OutHitMotion))
    {
        return EROPHitReactDecision::Lying;
    }

    // 2. 슈퍼아머 (히트 데이터가 무시하면 뚫음) / 모션 종류별 면역 (슈퍼아머 무시로는 못 뚫음)
    const bool bIgnoreSuperArmor = (nullptr != SkillHitRow) && SkillHitRow->bIgnoreSuperArmor;
    if (false == bIgnoreSuperArmor && TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_SuperArmor))
    {
        return EROPHitReactDecision::SuperArmor;
    }

    if (TargetASC->HasMatchingGameplayTag(ImmuneTag))
    {
        return EROPHitReactDecision::Immune;
    }

    // 3. 낙하 중 : 몽타주 없이 움찔만 (낙하 Ability의 착지·낙하 피해 흐름 유지, 원작 낭떠러지 낙하 피격 참고)
    if (TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Reaction_Falling))
    {
        return EROPHitReactDecision::Falling;
    }

    // 4. 강인도 : 면역이면 깨지지 않음 / 깎고 남으면 몽타주 없음 / 0 이하면 깨짐(다시 채움) -> 몽타주
    if (TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Immune_Tough))
    {
        return EROPHitReactDecision::ToughImmune;
    }

    if (false == ApplyToughDamage(TargetASC, CalculateToughDamage(HitResult, SkillHitRow)))
    {
        return EROPHitReactDecision::ToughHeld;
    }

    // 5. 몽타주
    FName ActionName;
    if (nullptr != FindHitReactMontage(Target, OutHitMotion, OutHitDirection, ActionName))
    {
        return EROPHitReactDecision::Montage;
    }

    // 정면인데 F 몽타주가 없으면 앞 왼쪽 / 앞 오른쪽
    if (ELOPDirection::Front == OutHitDirection)
    {
        OutHitDirection = (HitResult.HitDirectionLocal.Y < 0.f) ? ELOPDirection::Left : ELOPDirection::Right;
        if (nullptr != FindHitReactMontage(Target, OutHitMotion, OutHitDirection, ActionName))
        {
            return EROPHitReactDecision::Montage;
        }

        OutHitDirection = ELOPDirection::Front;
    }

    return EROPHitReactDecision::NoMontage;
}

float UROPGA_HitReact::CalculateToughDamage(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow)
{
    const float Ratio = (nullptr != SkillHitRow) ? SkillHitRow->ToughDamageRatio : 1.f;
    if (Ratio <= 0.f)
    {
        return 0.f;
    }

    // 공격자 강인도 공격력 : 몬스터는 항상 깨짐 / 플레이어는 들고 있는 무기의 ToughPower (무기가 없으면 1)
    const UAbilitySystemComponent* AttackerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(HitResult.Attacker.Get());
    if (HitResult.bMonsterProjectile || (nullptr != AttackerASC && nullptr != AttackerASC->GetSet<UROPAttributeSetMonster>()))
    {
        return AlwaysBreakToughDamage;
    }

    // 투척 아이템은 들고 있는 무기가 아니라 아이템의 ToughPower
    if (HitResult.ProjectileToughPower.IsSet())
    {
        return Ratio * HitResult.ProjectileToughPower.GetValue();
    }

    // 리전암으로 때렸으면 들고 있는 무기가 아니라 장착한 리전암의 ToughPower
    if (EROPHitSource::LegionArm == HitResult.HitSource)
    {
        const FROPItemProperty_LegionArm* LegionArmProperty = UROPGameplayFunctionLibrary::GetEquippedLegionArmProperty(HitResult.Attacker.Get());
        return Ratio * ((nullptr != LegionArmProperty) ? LegionArmProperty->ToughPower : 1.f);
    }

    const FROPItemProperty_Weapon* WeaponProperty = UROPGameplayFunctionLibrary::GetEquippedWeaponProperty(HitResult.Attacker.Get());
    const float AttackerToughPower = (nullptr != WeaponProperty) ? WeaponProperty->ToughPower : 1.f;
    return Ratio * AttackerToughPower;
}

bool UROPGA_HitReact::ApplyToughDamage(UAbilitySystemComponent* TargetASC, float ToughDamage)
{
    // GetSet은 const라서, 생성된 AttributeSet 목록에서 찾는다
    UROPAttributeSetCommon* CommonSet = nullptr;
    for (UAttributeSet* AttributeSet : TargetASC->GetSpawnedAttributes())
    {
        CommonSet = Cast<UROPAttributeSetCommon>(AttributeSet);
        if (nullptr != CommonSet)
        {
            break;
        }
    }

    if (nullptr == CommonSet)
    {
        // 강인도 속성이 없으면 매번 깨짐
        return true;
    }

    const float ToughBefore = CommonSet->GetTough();
    const bool bBroken = CommonSet->ApplyToughDamage(ToughDamage);

    if (IsHitReactDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Tough : %s %.1f -> %.1f (Damage %.2f%s)"),
            *GetNameSafe(TargetASC->GetAvatarActor()), ToughBefore, CommonSet->GetTough(),
            ToughDamage, bBroken ? TEXT(", Broken") : TEXT(""));
    }

    return bBroken;
}

UAnimMontage* UROPGA_HitReact::FindHitReactMontage(const AActor* Character, EROPHitMotionType HitMotion, ELOPDirection HitDirection, FName& OutActionName)
{
    OutActionName = NAME_None;

    const UROPActionGroupComponent* ActionGroupComponent = UROPGameplayFunctionLibrary::GetActionGroupComponent(Character);
    const FName BaseName = GetHitMotionBaseName(HitMotion);
    if (nullptr == ActionGroupComponent || BaseName.IsNone())
    {
        return nullptr;
    }

    // 가드 피격 : 방향 없음, 해당 몽타주가 없으면 기본 가드 피격
    if (IsGuardMotion(HitMotion))
    {
        for (const FName& ActionName : { BaseName, FName(TEXT("GuardHit")) })
        {
            if (UAnimMontage* Montage = ActionGroupComponent->GetMontage(ActionName))
            {
                OutActionName = ActionName;
                return Montage;
            }
        }

        return nullptr;
    }

    // 액션 그룹에 전용 경직이 있으면 모션/방향과 상관없이 그 몽타주 (튕김은 강인도와 무관해서 제외)
    const bool bRepulseMotion = EROPHitMotionType::Repulse == HitMotion || EROPHitMotionType::ObjectRepulse == HitMotion;
    if (false == bRepulseMotion)
    {
        if (UAnimMontage* Montage = ActionGroupComponent->GetMontage(SpecialToughActionName))
        {
            OutActionName = SpecialToughActionName;
            return Montage;
        }
    }

    // 찾을 앞부분 : 이 모션 -> (넉백 계열) 약한 넉백 -> 기본 피격
    TArray<FName, TInlineAllocator<3>> BaseNames;
    BaseNames.Add(BaseName);

    if (EROPHitMotionType::Knockback == HitMotion || EROPHitMotionType::KnockbackStrong == HitMotion)
    {
        BaseNames.AddUnique(FName(TEXT("KnockBack_Weak")));
    }

    // 벽 튕김 몽타주가 없으면 단단한 부위 튕김 몽타주
    if (EROPHitMotionType::ObjectRepulse == HitMotion)
    {
        BaseNames.AddUnique(FName(TEXT("NPCHit_Repulse")));
    }

    BaseNames.AddUnique(FName(TEXT("Hit")));

    // 접미사 : 4방향 -> 앞/뒤 (다운 계열은 F/B만 있음, 좌우는 앞으로)
    const TCHAR* DirectionSuffix = GetDirectionSuffix(HitDirection);
    const TCHAR* FrontBackSuffix = (ELOPDirection::Back == HitDirection) ? TEXT("_B") : TEXT("_F");

    for (const FName& Base : BaseNames)
    {
        for (const TCHAR* Suffix : { DirectionSuffix, FrontBackSuffix })
        {
            const FName ActionName(*FString::Printf(TEXT("%s%s"), *Base.ToString(), Suffix));
            if (UAnimMontage* Montage = ActionGroupComponent->GetMontage(ActionName))
            {
                OutActionName = ActionName;
                return Montage;
            }
        }
    }

    return nullptr;
}

void UROPGA_HitReact::ExecuteHitCue(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow, bool bPlayAdditive)
{
    UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(HitResult.Target.Get());
    if (nullptr == TargetASC)
    {
        return;
    }

    const bool bPlayFx = (nullptr != SkillHitRow) && (false == SkillHitRow->bIgnoreHitFx);
    bPlayAdditive = bPlayAdditive && (false == TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Immune_EndureAnim));
    if (false == bPlayFx && false == bPlayAdditive)
    {
        return;
    }

    FGameplayCueParameters CueParameters;
    HitResult.SetCueParameters(CueParameters);

    if (bPlayFx)
    {
        CueParameters.GameplayEffectLevel = static_cast<int32>(SkillHitRow->HitFxLevel);

        // 무기 전용 FX·소리 (페이블 아츠 명중 등) : 전용 줄이 있는 타격이면 히트 데이터 행 이름을 컨텍스트에 실어 보냄 -> 각 클라이언트가 전용 표에서 찾는다
        const UROPSkillHitSubsystem* SkillHitSubsystem = UROPSkillHitSubsystem::Get(HitResult.Target.Get());
        const UROPFxSubsystem* FxSubsystem = UROPFxSubsystem::Get(HitResult.Target.Get());
        const FName SkillHitRowName = SkillHitSubsystem ? SkillHitSubsystem->FindSkillHitRowName(SkillHitRow) : NAME_None;
        const bool bHasCustomHit = FxSubsystem && FxSubsystem->HasCustomHit(SkillHitRowName);

        // FX 각도 (원작 _hit_fx_angle) : 0이 아니면 컨텍스트에 실어 보냄 -> 큐가 FX를 그 각도로 기울인다
        const bool bHasFxAngle = false == FMath::IsNearlyZero(SkillHitRow->HitFxAngle);
        if (bHasCustomHit || bHasFxAngle)
        {
            CueParameters.EffectContext = FGameplayEffectContextHandle(UAbilitySystemGlobals::Get().AllocGameplayEffectContext());

            // 전역 클래스가 UROPAbilitySystemGlobals가 아니면 다른 타입이 온다 -> 확인하고 쓴다
            if (FROPGameplayEffectContext* ROPContext = FROPGameplayEffectContext::Get(CueParameters.EffectContext))
            {
                ROPContext->SkillHitRowName = bHasCustomHit ? SkillHitRowName : NAME_None;
                ROPContext->HitFxAngle = SkillHitRow->HitFxAngle;
            }
        }

        if (SkillHitRow->PhysicalDamageType.IsValid())
        {
            CueParameters.AggregatedSourceTags.AddTag(SkillHitRow->PhysicalDamageType);
        }
    }
    else
    {
        CueParameters.AggregatedSourceTags.AddTag(ROPGameplayTags::HitFx_Option_NoFx);
    }

    // 막타 : 이 타격으로 쓰러졌으면 -> 피격 소리 위에 막타 소리를 겹친다 (큐가 표의 Dead 행에서 찾음)
    if (bPlayFx && (TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Dead) || TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed)))
    {
        CueParameters.AggregatedSourceTags.AddTag(ROPGameplayTags::HitFx_Option_Dead);
    }

    // 움찔 : HitDirectionLocal (X 앞, Y 오른쪽) -> BS_Endure 축 (오른쪽 = NormalizedMagnitude, 앞 = RawMagnitude)
    if (bPlayAdditive)
    {
        CueParameters.AggregatedSourceTags.AddTag(ROPGameplayTags::HitFx_Option_Additive);
        CueParameters.NormalizedMagnitude = HitResult.HitDirectionLocal.Y;
        CueParameters.RawMagnitude = HitResult.HitDirectionLocal.X;
    }

    TargetASC->ExecuteGameplayCue(ROPGameplayTags::GameplayCue_Character_HitFx, CueParameters);
}

void UROPGA_HitReact::OnInputWindowOpened(const FGameplayTag& WindowTag)
{
    // 가드 키를 누른 채로 구간이 열리는 경우
    if (WindowTag.MatchesTag(ROPGameplayTags::InputWindow_Apply_Guard))
    {
        TryEndByGuardInput();
    }
}

void UROPGA_HitReact::OnGuardInputTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    if (NewCount > 0)
    {
        TryEndByGuardInput();
    }
}

void UROPGA_HitReact::TryEndByGuardInput()
{
    if (false == IsActive() || false == IsInputWindowOpen(ROPGameplayTags::InputWindow_Apply_Guard))
    {
        return;
    }

    const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (nullptr == ASC || false == ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Guard_InputPress))
    {
        return;
    }

    if (IsHitReactDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("HitReact End by Guard : %s (%s)"),
            *GetNameSafe(GetAvatarActorFromActorInfo()), HasAuthority(&CurrentActivationInfo) ? TEXT("Server") : TEXT("Client"));
    }

    // 가드 피격이었으면(서버) 클라이언트가 다시 가드할 때까지 가드 구간을 이어 줌
    if (bGuardWindowOpened)
    {
        const AActor* Avatar = GetAvatarActorFromActorInfo();
        if (UROPPendingHitComponent* PendingHitComponent = Avatar ? Avatar->FindComponentByClass<UROPPendingHitComponent>() : nullptr)
        {
            PendingHitComponent->HoldGuardAfterReact();
        }
    }

    // 서버/조작 중인 클라이언트가 각자 자기 몽타주의 구간에서 끝냄 (이동 캔슬과 같은 방식)
    EndHitReactNormally();
}

void UROPGA_HitReact::EndHitReactNormally()
{
    // ServerInitiated 어빌리티는 클라이언트도 예측 중(Predicting)이 아니라서 EndAbilityNormally가 서버에 알림
    // 클라이언트는 알리지 않고, 서버가 자기 몽타주 구간/끝에서 스스로 끝내게 함
    const bool bReplicateEnd = HasAuthority(&CurrentActivationInfo);
    EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, bReplicateEnd, false);
}

bool UROPGA_HitReact::SetupDownStages(EROPHitMotionType HitMotion, const FName& IntroActionName)
{
    DownLyingMontage = nullptr;
    DownGetupMontage = nullptr;

    // 다운 몽타주가 없어 기본 피격 등으로 대신 찾은 경우는 3단계 없음
    const FString IntroName = IntroActionName.ToString();
    if (false == IsDownMotion(HitMotion) || false == IntroName.StartsWith(TEXT("Down_")))
    {
        return false;
    }

    const UROPActionGroupComponent* ActionGroupComponent = UROPGameplayFunctionLibrary::GetActionGroupComponent(GetAvatarActorFromActorInfo());
    if (nullptr == ActionGroupComponent)
    {
        return false;
    }

    // 넘어짐 몽타주의 앞/뒤를 따라간다 (다운 계열은 F/B만 있음)
    const TCHAR* Suffix = IntroName.EndsWith(TEXT("_B")) ? TEXT("_B") : TEXT("_F");
    DownLyingMontage = ActionGroupComponent->GetMontage(FName(*FString::Printf(TEXT("Down_Lying%s"), Suffix)));
    DownGetupMontage = ActionGroupComponent->GetMontage(FName(*FString::Printf(TEXT("Down_Getup%s"), Suffix)));

    return nullptr != DownLyingMontage && nullptr != DownGetupMontage;
}

void UROPGA_HitReact::SetDownTag(bool bAdd)
{
    if (bDownTagAdded == bAdd)
    {
        return;
    }

    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
    {
        if (bAdd)
        {
            ASC->AddLooseGameplayTag(ROPGameplayTags::State_Reaction_Down);
        }
        else
        {
            ASC->RemoveLooseGameplayTag(ROPGameplayTags::State_Reaction_Down);
        }
    }

    bDownTagAdded = bAdd;
}

void UROPGA_HitReact::SetSpecialToughTags(bool bAdd)
{
    if (bSpecialToughTagsAdded == bAdd)
    {
        return;
    }

    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
    {
        for (const FGameplayTag& Tag : { ROPGameplayTags::State_SuperArmor.GetTag(), ROPGameplayTags::State_Immune_Tough.GetTag() })
        {
            if (bAdd)
            {
                ASC->AddLooseGameplayTag(Tag);
            }
            else
            {
                ASC->RemoveLooseGameplayTag(Tag);
            }
        }
    }

    bSpecialToughTagsAdded = bAdd;
}

void UROPGA_HitReact::BeginGuardReact(EROPHitMotionType HitMotion)
{
    const bool bGuardMotion = IsGuardMotion(HitMotion);
    const bool bRepulseMotion = EROPHitMotionType::Repulse == HitMotion || EROPHitMotionType::ObjectRepulse == HitMotion;

    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (nullptr == ASC || (false == bGuardMotion && false == bRepulseMotion))
    {
        return;
    }

    // 기본 가드 피격은 루트 모션이 없어서, 막지 않으면 재생 중에 걸어 다닐 수 있음
    if (false == bGuardImmobileAdded)
    {
        ASC->AddLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
        bGuardImmobileAdded = true;
    }

    // 튕김은 이동 정지만 (가드 구간은 열지 않음)
    if (false == bGuardMotion)
    {
        return;
    }

    // 반응 중에는 이동 컴포넌트가 가드를 끔 -> 몽타주 동안 가드 구간을 직접 열어 둠 (원작 GuardCheck, Break에는 없음)
    if (EROPHitMotionType::GuardBreak == HitMotion || bGuardWindowOpened || false == HasAuthority(&CurrentActivationInfo))
    {
        return;
    }

    if (UROPDefenseWindowComponent* DefenseWindow = UROPGameplayFunctionLibrary::GetDefenseWindowComponent(GetAvatarActorFromActorInfo()))
    {
        DefenseWindow->OpenDefenseWindow(ROPGameplayTags::DefenseWindow_Guard);
        bGuardWindowOpened = true;
    }
}

void UROPGA_HitReact::EndGuardReact()
{
    if (bGuardImmobileAdded)
    {
        if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
        {
            ASC->RemoveLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
        }
        bGuardImmobileAdded = false;
    }

    if (bGuardWindowOpened)
    {
        if (UROPDefenseWindowComponent* DefenseWindow = UROPGameplayFunctionLibrary::GetDefenseWindowComponent(GetAvatarActorFromActorInfo()))
        {
            DefenseWindow->CloseDefenseWindow(ROPGameplayTags::DefenseWindow_Guard);
        }
        bGuardWindowOpened = false;
    }
}

void UROPGA_HitReact::OnGuardReactTimeEnded()
{
    if (false == IsActive())
    {
        return;
    }

    /* 가드 키를 누르고 있으면(서버) 클라이언트가 다시 가드할 때까지 가드 구간을 이어 줌
    const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (bGuardWindowOpened && ASC && ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Guard_InputPress))
    {
        const AActor* Avatar = GetAvatarActorFromActorInfo();
        if (UROPPendingHitComponent* PendingHitComponent = Avatar ? Avatar->FindComponentByClass<UROPPendingHitComponent>() : nullptr)
        {
            PendingHitComponent->HoldGuardAfterReact();
        }
    }           //*/

    // 서버의 가드 피격은 왕복 지연만큼 먼저 끝남 -> 키를 뗐어도 플레이어 화면의 가드 피격이 끝날 때까지 가드 구간을 이어 줌
    if (bGuardWindowOpened)
    {
        const AActor* Avatar = GetAvatarActorFromActorInfo();
        if (UROPPendingHitComponent* PendingHitComponent = Avatar ? Avatar->FindComponentByClass<UROPPendingHitComponent>() : nullptr)
        {
            PendingHitComponent->HoldGuardAfterReact();
        }
    }

    EndHitReactNormally();
}

void UROPGA_HitReact::OnHitReactMontageEnded()
{
    //EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    EndHitReactNormally();
}

void UROPGA_HitReact::OnDownIntroFinished()
{
    // 블렌드 아웃과 완료가 둘 다 오므로 한 번만
    if (EROPDownStage::Intro != DownStage)
    {
        return;
    }

    // 다음 몽타주를 재생하면 이전 몽타주가 끊긴다 -> 단계를 먼저 바꿔서 끊김 처리를 무시하게 함
    DownStage = EROPDownStage::Lying;

    if (IsHitReactDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("HitReact Down Lying : %s (%s, %.2fs)"),
            *GetNameSafe(GetAvatarActorFromActorInfo()), HasAuthority(&CurrentActivationInfo) ? TEXT("Server") : TEXT("Client"), DownLyingDuration);
    }

    if (InputWindowTask)
    {
        InputWindowTask->SetTrackedMontage(DownLyingMontage);
    }

    UAbilityTask_PlayMontageAndWait* LyingTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, DownLyingMontage);
    if (nullptr == LyingTask)
    {
        EndHitReactNormally();
        return;
    }

    // 누워 있기는 반복 구간이라 스스로 끝나지 않음 -> 시간으로 일어나기
    LyingTask->OnInterrupted.AddDynamic(this, &ThisClass::OnDownLyingInterrupted);
    LyingTask->OnCancelled.AddDynamic(this, &ThisClass::OnDownLyingInterrupted);
    LyingTask->ReadyForActivation();

    UAbilityTask_WaitDelay* WaitTask = UAbilityTask_WaitDelay::WaitDelay(this, DownLyingDuration);
    if (nullptr == WaitTask)
    {
        StartDownGetup();
        return;
    }

    WaitTask->OnFinish.AddDynamic(this, &ThisClass::StartDownGetup);
    WaitTask->ReadyForActivation();
}

void UROPGA_HitReact::OnDownIntroInterrupted()
{
    if (EROPDownStage::Intro == DownStage)
    {
        EndHitReactNormally();
    }
}

void UROPGA_HitReact::OnDownLyingInterrupted()
{
    if (EROPDownStage::Lying == DownStage)
    {
        EndHitReactNormally();
    }
}

void UROPGA_HitReact::StartDownGetup()
{
    if (EROPDownStage::Lying != DownStage)
    {
        return;
    }

    DownStage = EROPDownStage::Getup;

    // 일어나는 중 : 다시 맞으면 서서 맞는 피격 (0~1초는 몽타주의 무적 구간)
    SetDownTag(false);

    if (IsHitReactDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("HitReact Down Getup : %s (%s)"),
            *GetNameSafe(GetAvatarActorFromActorInfo()), HasAuthority(&CurrentActivationInfo) ? TEXT("Server") : TEXT("Client"));
    }

    // 일어나기 몽타주의 회피·가드·이동 구간을 추적 (재생 전에)
    if (InputWindowTask)
    {
        InputWindowTask->SetTrackedMontage(DownGetupMontage);
    }

    UAbilityTask_PlayMontageAndWait* GetupTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, DownGetupMontage);
    if (nullptr == GetupTask)
    {
        EndHitReactNormally();
        return;
    }

    // 마지막 단계 : 일반 피격과 같은 종료
    GetupTask->OnCompleted.AddDynamic(this, &ThisClass::OnHitReactMontageEnded);
    GetupTask->OnInterrupted.AddDynamic(this, &ThisClass::OnHitReactMontageEnded);
    GetupTask->OnCancelled.AddDynamic(this, &ThisClass::OnHitReactMontageEnded);
    GetupTask->ReadyForActivation();
}

void UROPGA_HitReact::SendHitReactEvent(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow)
{
    AActor* Target = HitResult.Target.Get();
    if (nullptr == Target || false == Target->HasAuthority())
    {
        return;
    }

    EROPHitMotionType HitMotion = EROPHitMotionType::Hit;
    ELOPDirection HitDirection = ELOPDirection::Front;
    const EROPHitReactDecision Decision = ResolveHitReact(HitResult, SkillHitRow, HitMotion, HitDirection);

    // 피격 Cue (FX + 움찔을 큐 하나로)
    // - FX   : 판정과 무관하게 맞을 때마다 (사망·기절시킨 타격, 슈퍼아머 중에도 나옴)
    // - 움찔 : 맞을 때마다 (몽타주 위에도 겹침) -> 사망/기절, 몽타주가 없는 모션(None/DisableMotion/Wire)은 제외
    const bool bPlayAdditive = (EROPHitReactDecision::Blocked != Decision && EROPHitReactDecision::NoMotion != Decision);
    ExecuteHitCue(HitResult, SkillHitRow, bPlayAdditive);

    if (EROPHitReactDecision::Montage != Decision)
    {
        if (IsHitReactDebugEnabled() && EROPHitReactDecision::Blocked != Decision)
        {
            UE_LOG(LogROPAbility, Log, TEXT("HitReact Skip : %s <- %s (%s, Motion : %s, Dir : %s)"),
                *GetNameSafe(Target), *GetNameSafe(HitResult.Attacker.Get()),
                *StaticEnum<EROPHitReactDecision>()->GetNameStringByValue(static_cast<int64>(Decision)),
                *StaticEnum<EROPHitMotionType>()->GetNameStringByValue(static_cast<int64>(HitMotion)),
                *StaticEnum<ELOPDirection>()->GetNameStringByValue(static_cast<int64>(HitDirection)));
        }
        return;
    }

    // 판정에서 바뀐 방향(정면 -> L/R)을 보낸다 : 서버·조작 중인 클라이언트가 같은 몽타주를 고른다
    FGameplayEventData Payload;
    Payload.EventTag = ROPGameplayTags::Event_Character_Hit;
    Payload.Instigator = HitResult.Attacker.Get();
    Payload.Target = Target;
    //Payload.EventMagnitude = PackHitReact(HitMotion, HitDirection);
    Payload.ContextHandle = MakeHitReactContext(HitMotion, HitDirection, 0.0f, SkillHitRow ? SkillHitRow->KnockbackScale : 1.0f);

    // 밀리는 거리 = 몽타주 이동 x KnockbackScale (몬스터는 0.3배) + KnockbackDistance
    FROPGameplayEffectContext* HitContext = FROPGameplayEffectContext::Get(Payload.ContextHandle);
    if (HitContext && CVarROPKnockbackDistance.GetValueOnGameThread() != 0)
    {
        if (IsMonster(Target))
        {
            HitContext->HitReactKnockbackScale *= MonsterMontageMoveScale;
        }
        CalculateKnockback(HitResult, SkillHitRow, HitMotion, HitContext->HitReactKnockback, HitContext->HitReactKnockbackDuration);
    }

    UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Target, Payload.EventTag, Payload);
}

void UROPGA_HitReact::SendGuardReactEvent(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow, bool bGuardBroken, bool bPerfectGuard)
{
    AActor* Target = HitResult.Target.Get();
    if (nullptr == Target || false == Target->HasAuthority())
    {
        return;
    }

    // 줄어든 데미지로 기절/사망했으면 리액션 없음
    const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
    if (nullptr == TargetASC 
        || TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Dead) 
        || TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed))
    {
        return;
    }

    EROPHitMotionType HitMotion = EROPHitMotionType::GuardHit;
    if (bGuardBroken)
    {
        HitMotion = EROPHitMotionType::GuardBreak;
    }
    else if (false == bPerfectGuard && nullptr != SkillHitRow)
    {
        switch (SkillHitRow->GuardAttackType)
        {
        case EROPGuardAttackType::Strong:
            HitMotion = EROPHitMotionType::GuardHitStrong;
            break;
        case EROPGuardAttackType::Heavy:
            HitMotion = EROPHitMotionType::GuardHitHeavy;
            break;
        default:
            break;
        }
    }

    // 몽타주가 등록되지 않았으면 가드 자세 그대로
    FName ActionName;
    if (nullptr == FindHitReactMontage(Target, HitMotion, HitResult.HitDirection, ActionName))
    {
        if (IsHitReactDebugEnabled())
        {
            UE_LOG(LogROPAbility, Log, TEXT("GuardReact Skip : %s (NoMontage, Motion : %s)"),
                *GetNameSafe(Target), *StaticEnum<EROPHitMotionType>()->GetNameStringByValue(static_cast<int64>(HitMotion)));
        }
        return;
    }

    // 가드 피격 시간 : 히트 데이터 값, 퍼펙트 가드면 더 짧게
    float Duration = 0.0f;
    if (false == bGuardBroken)
    {
        Duration = (nullptr != SkillHitRow && SkillHitRow->GuardHitDuration > 0.0f) ? SkillHitRow->GuardHitDuration : DefaultGuardHitDuration;
        Duration = FMath::Max(Duration * (bPerfectGuard ? PerfectGuardHitDurationRatio : 1.0f), MinGuardHitDuration);
    }

    FGameplayEventData PayLoad;
    PayLoad.EventTag = ROPGameplayTags::Event_Character_Hit;
    PayLoad.Instigator = HitResult.Attacker.Get();
    PayLoad.Target = Target;
    //PayLoad.EventMagnitude = PackHitReact(HitMotion, HitResult.HitDirection, Duration);
    PayLoad.ContextHandle = MakeHitReactContext(HitMotion, HitResult.HitDirection, Duration);

    // 가드 밀림 (가드 브레이크는 몽타주에 자기 이동이 있어 제외)
    FROPGameplayEffectContext* HitContext = FROPGameplayEffectContext::Get(PayLoad.ContextHandle);
    if (HitContext && false == bGuardBroken && CVarROPKnockbackDistance.GetValueOnGameThread() != 0)
    {
        CalculateGuardKnockback(HitResult, SkillHitRow, bPerfectGuard, HitContext->HitReactKnockback, HitContext->HitReactKnockbackDuration);
    }

    UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Target, PayLoad.EventTag, PayLoad);
}

bool UROPGA_HitReact::GetWeaponRepulseLevel(const AActor* Attacker, int32& OutRepulseLevel)
{
    const FROPItemProperty_Weapon* Weapon = UROPGameplayFunctionLibrary::GetEquippedWeaponProperty(Attacker);
    if (nullptr == Weapon)
    {
        return false;
    }

    // 내구도가 없는 무기는 항상 정상
    FROPDurabilityInfo Durability;
    if (const UROPInventoryManagerComponent* Inventory = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(Attacker))
    {
        Inventory->GetActiveWeaponDurability(Durability);
    }

    switch (Durability.Stage)
    {
    case EROPDurabilityStage::Warning:  OutRepulseLevel = Weapon->WarningRepulseLevel;  break;
    case EROPDurabilityStage::Broken:   OutRepulseLevel = Weapon->BrokenRepulseLevel;   break;
    default:                            OutRepulseLevel = Weapon->RepulseLevel;         break;
    }

    return true;
}

void UROPGA_HitReact::SendRepulseEvent(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow)
{
    AActor* Attacker = HitResult.Attacker.Get();
    const AActor* Target = HitResult.Target.Get();
    if (nullptr == Attacker || nullptr == Target || false == Attacker->HasAuthority())
    {
        return;
    }

    // 튕기지 않는 공격
    if (nullptr == SkillHitRow || EROPRepulseDirection::None == SkillHitRow->RepulseDirection || SkillHitRow->bIgnoreRepulseHit)
    {
        return;
    }

    // 무기로 직접 때린 공격만 튕김 (리전암, 표식 폭발처럼 내구도가 닳지 않는 타격은 제외)
    if (EROPHitSource::LegionArm == HitResult.HitSource || SkillHitRow->DurabilityCostRatio <= 0.f)
    {
        return;
    }

    // 무기가 없으면(몬스터, 맨손) 튕기지 않음
    int32 WeaponLevel = 0;
    const UROPHurtboxComponent* Hurtbox = Target->FindComponentByClass<UROPHurtboxComponent>();
    if (nullptr == Hurtbox || false == GetWeaponRepulseLevel(Attacker, WeaponLevel))
    {
        return;
    }

    const int32 TargetLevel = Hurtbox->ResolveHitZone(HitResult.HitBone).RepulseLevel;
    if (TargetLevel <= WeaponLevel)
    {
        return;
    }

    // 이미 피격/튕김 중이면 다시 시작하지 않음 (한 번에 여러 대상을 때린 경우)
    const UAbilitySystemComponent* AttackerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Attacker);
    if (nullptr == AttackerASC || AttackerASC->HasMatchingGameplayTag(ROPGameplayTags::State_Reaction_Hit))
    {
        return;
    }

    if (IsHitReactDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Repulse : %s -> %s (Row : %s, Bone : %s, Target : %d, Weapon : %d)"),
            *GetNameSafe(Attacker), *GetNameSafe(Target), *HitResult.SkillHitRowName.ToString(),
            *HitResult.HitBone.ToString(), TargetLevel, WeaponLevel);
    }

    const ELOPDirection Direction = (EROPRepulseDirection::Left == SkillHitRow->RepulseDirection) ? ELOPDirection::Left : ELOPDirection::Right;

    FGameplayEventData Payload;
    Payload.EventTag = ROPGameplayTags::Event_Character_Hit;
    Payload.Instigator = Target;
    Payload.Target = Attacker;
    //Payload.EventMagnitude = PackHitReact(EROPHitMotionType::Repulse, Direction);
    Payload.ContextHandle = MakeHitReactContext(EROPHitMotionType::Repulse, Direction);

    UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Attacker, Payload.EventTag, Payload);
}

void UROPGA_HitReact::SendObjectRepulseEvent(AActor* Attacker, const AActor* HitObject)
{
    if (nullptr == Attacker || false == Attacker->HasAuthority())
    {
        return;
    }

    // 이미 피격/튕김 중이면 다시 시작하지 않음
    const UAbilitySystemComponent* AttackerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Attacker);
    if (nullptr == AttackerASC || AttackerASC->HasMatchingGameplayTag(ROPGameplayTags::State_Reaction_Hit))
    {
        return;
    }

    // 벽 튕김 동작은 Repulse_R 하나 (왼쪽 없음)
    FGameplayEventData Payload;
    Payload.EventTag = ROPGameplayTags::Event_Character_Hit;
    Payload.Instigator = HitObject;
    Payload.Target = Attacker;
    Payload.ContextHandle = MakeHitReactContext(EROPHitMotionType::ObjectRepulse, ELOPDirection::Right);

    UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Attacker, Payload.EventTag, Payload);
}

FGameplayEffectContextHandle UROPGA_HitReact::MakeHitReactContext(EROPHitMotionType HitMotion, ELOPDirection HitDirection, float Duration, float KnockbackScale)
{
    FGameplayEffectContextHandle ContextHandle(UAbilitySystemGlobals::Get().AllocGameplayEffectContext());

    if (FROPGameplayEffectContext* ROPContext = FROPGameplayEffectContext::Get(ContextHandle))
    {
        ROPContext->HitReactMotion = HitMotion;
        ROPContext->HitReactDirection = HitDirection;
        ROPContext->HitReactDuration = Duration;
        ROPContext->HitReactKnockbackScale = KnockbackScale;
    }

    return ContextHandle;
}

/*
float UROPGA_HitReact::PackHitReact(EROPHitMotionType HitMotion, ELOPDirection HitDirection, float Duration)
{
    const int32 Base = static_cast<int32>(HitMotion) * DirectionCount + static_cast<int32>(HitDirection);
    const int32 Milliseconds = FMath::Clamp(FMath::RoundToInt32(Duration * 1000.0f), 0, 10000);
    return static_cast<float>(Base + Milliseconds * HitReactDurationBase);
}

void UROPGA_HitReact::UnpackHitReact(float Magnitude, EROPHitMotionType& OutHitMotion, ELOPDirection& OutHitDirection, float& OutDuration)
{
    const int32 Packed = FMath::Max(0, FMath::RoundToInt32(Magnitude));
    const int32 Base = Packed % HitReactDurationBase;
    OutHitMotion = static_cast<EROPHitMotionType>(Base / DirectionCount);
    OutHitDirection = static_cast<ELOPDirection>(Base % DirectionCount);
    OutDuration = static_cast<float>(Packed / HitReactDurationBase) * 0.001f;
}       //*/