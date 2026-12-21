// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_InteractBase.h"
#include <AbilitySystemComponent.h>
#include <Character/Player/ROPPlayerCharacter.h>
#include <Character/Components/ROPInteractorComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <MotionWarpingComponent.h>

UROPGA_InteractBase::UROPGA_InteractBase()
{
    /* 조작 중인 클라이언트에서 바로 시작하고 서버가 확정한다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

    /* 어빌리티 식별 태그 (자식이 하위 태그로 바꾼다) */
    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_Interact));

    /* 실행 중 상태. 이동 컴포넌트가 State.Action으로 걷기 제한·질주/가드 해제 */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Action_Interact);

    /* 상호작용 중에는 공격·무기 교체 등 행동을 막는다 */
    BlockAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Action);

    /* 상호작용할 수 없는 상태 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Action);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_UseAbility);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Reaction);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Downed);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Dead);
}

void UROPGA_InteractBase::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    const bool bServer = HasAuthority(&ActivationInfo);
    AActor* Target = TriggerEventData ? const_cast<AActor*>(TriggerEventData->Target.Get()) : nullptr;
    const FGameplayTag EventTag = TriggerEventData ? TriggerEventData->EventTag : FGameplayTag();

    /* 서버는 지연만큼 위치가 달라졌을 수 있어 거리를 조금 더 허용한다 */
    if (!ValidateTarget(Target, EventTag, bServer ? ServerDistanceTolerance : 0.f))
    {
        UE_LOG(LogROPAbility, Log, TEXT("Interaction rejected : Target[%s] Event[%s]"), *GetNameSafe(Target), *EventTag.ToString());
        /* 서버의 취소는 클라이언트로 복제된다 */
        CancelAbility(Handle, ActorInfo, ActivationInfo, true);
        return;
    }

    if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
    {
        CancelAbility(Handle, ActorInfo, ActivationInfo, true);
        return;
    }

    InteractTarget = Target;
    InteractEventTag = EventTag;

    /* 이동 정지 : 이동 컴포넌트가 이 태그를 감시한다 (조작 중인 머신과 서버가 각자 붙이고 뗀다) */
    if (bStopMovement)
    {
        if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
        {
            ASC->AddLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
            bAddedImmobileTag = true;
        }
    }

    /* 몽타주의 회전 워핑 구간 동안 대상 쪽으로 돈다 */
    SetFacingWarpTarget(Target);

    OnInteract(Target, *TriggerEventData);
}

void UROPGA_InteractBase::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        if (bAddedImmobileTag)
        {
            if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
            {
                ASC->RemoveLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
            }
            bAddedImmobileTag = false;
        }

        ClearFacingWarpTarget();

        InteractTarget.Reset();
        InteractEventTag = FGameplayTag();
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

bool UROPGA_InteractBase::RevalidateTarget() const
{
    return ValidateTarget(InteractTarget.Get(), InteractEventTag, ServerDistanceTolerance);
}

bool UROPGA_InteractBase::ValidateTarget(const AActor* Target, const FGameplayTag& EventTag, float ExtraDistance) const
{
    const AROPPlayerCharacter* PlayerCharacter = Cast<AROPPlayerCharacter>(GetAvatarActorFromActorInfo());
    const UROPInteractorComponent* InteractorComponent = PlayerCharacter ? PlayerCharacter->GetInteractorComponent() : nullptr;
    if (!InteractorComponent || !EventTag.IsValid())
    {
        return false;
    }

    const float MaxDistance = InteractorComponent->GetMaxInteractDistance() + ExtraDistance;
    FGameplayTag CurrentEventTag;
    const bool bValid = UROPInteractorComponent::ValidateInteraction(PlayerCharacter, Target, MaxDistance, CurrentEventTag)
        /* 대상이 지금 돌려주는 이벤트가 발동 이벤트와 같아야 한다 (상태가 바뀌었으면 거부) */
        && CurrentEventTag == EventTag;

    if (!bValid)
    {
        /* 거부 이유 (거리 / 대상이 지금 돌려주는 태그) */
        const IROPInteractableInterface* Interactable = Cast<IROPInteractableInterface>(Target);
        const float Distance = Interactable ? FVector::Dist(PlayerCharacter->GetActorLocation(), Interactable->GetInteractionLocation()) : -1.f;
        const FGameplayTag TargetTag = Interactable ? Interactable->GetInteractionEventTag(PlayerCharacter) : FGameplayTag();
        UE_LOG(LogROPAbility, Log, TEXT("[%s] Interaction validate failed : Target[%s] Distance[%.0f / %.0f] TargetTag[%s] EventTag[%s]"),
            HasAuthority(&CurrentActivationInfo) ? TEXT("SERVER") : TEXT("CLIENT"),
            *GetNameSafe(Target), Distance, MaxDistance, *TargetTag.ToString(), *EventTag.ToString());
    }

    return bValid;
}

void UROPGA_InteractBase::SetFacingWarpTarget(const AActor* Target) const
{
    UMotionWarpingComponent* MotionWarpingComp = UROPGameplayFunctionLibrary::GetMotionWarpingComponent(GetAvatarActorFromActorInfo());
    if (!MotionWarpingComp || !Target || FacingWarpTargetName.IsNone())
    {
        return;
    }

    /* 대상의 상호작용 기준점 (기절한 동료 등 상호작용 중에는 움직이지 않으므로 고정 위치로 넣는다) */
    const IROPInteractableInterface* Interactable = Cast<IROPInteractableInterface>(Target);
    const FVector TargetLocation = Interactable ? Interactable->GetInteractionLocation() : Target->GetActorLocation();
    MotionWarpingComp->AddOrUpdateWarpTargetFromLocation(FacingWarpTargetName, TargetLocation);
}

void UROPGA_InteractBase::ClearFacingWarpTarget() const
{
    if (FacingWarpTargetName.IsNone())
    {
        return;
    }

    if (UMotionWarpingComponent* MotionWarpingComp = UROPGameplayFunctionLibrary::GetMotionWarpingComponent(GetAvatarActorFromActorInfo()))
    {
        MotionWarpingComp->RemoveWarpTarget(FacingWarpTargetName);
    }
}
