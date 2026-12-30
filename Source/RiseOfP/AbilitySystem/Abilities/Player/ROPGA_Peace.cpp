// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_Peace.h"
#include <AbilitySystemComponent.h>
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <Abilities/Tasks/AbilityTask_WaitGameplayEvent.h>
#include <Animation/AnimMontage.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <Data/ActionGroup/ROPActionGroupData.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Item/Data/Property/ROPItemProperty.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPGA_Peace::UROPGA_Peace()
{
    /* 서버가 발동하고 조작 중인 클라이언트도 실행한다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;

    /* 구역에 있는 동안 계속 실행되므로 다른 Ability가 끊지 않게 Ability.Action / Ability.Reaction 아래에 두지 않는다 */
    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Peace));

    /* 가드 키를 누른 채 들어오면 가드를 끊는다 (구역 안에서 새로 누르는 가드는 UROPGA_GuardInput이 막는다) */
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Action_Guard);

    /*
     * 구역에 들어와 State.Peace가 붙으면 발동.
     * 태그가 다시 붙기 전에는 재시도가 없으므로 발동을 막는 태그를 두지 않는다 (다른 동작 중이면 발동한 뒤 기다린다).
     */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::State_Peace;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::OwnedTagAdded;
    AbilityTriggers.Add(TriggerData);
}

void UROPGA_Peace::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    if (!IsActive())
    {
        return;
    }

    BindTagEvents();

    if (HasAuthority(&ActivationInfo))
    {
        UAbilityTask_WaitGameplayEvent* SwitchEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ROPGameplayTags::Event_Ability_Peace_SwitchWeapon, nullptr, false, true);
        SwitchEventTask->EventReceived.AddDynamic(this, &ThisClass::OnSwitchWeaponEvent);
        SwitchEventTask->ReadyForActivation();
    }

    UpdateStance();
}

void UROPGA_Peace::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        UnbindTagEvents();
        ClearStanceMontage();

        /* 꺼내기 전에 취소되었더라도 구역 밖에서 무기가 숨겨진 채 남지 않게 한다 */
        if (HasAuthority(&ActivationInfo) && !HasMatchingGameplayTag(ROPGameplayTags::State_Peace))
        {
            SetWeaponSheathed(false);
        }
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

#pragma region [Member Functions]
void UROPGA_Peace::UpdateStance()
{
    if (!IsActive())
    {
        return;
    }

    /* 넣거나 꺼내는 중이면 끝난 뒤 다시 온다 */
    if (StanceMontageTask)
    {
        return;
    }

    const bool bServer = HasAuthority(&CurrentActivationInfo);
    const bool bInPeace = HasMatchingGameplayTag(ROPGameplayTags::State_Peace);
    const UROPEquipmentActorComponent* EquipmentActorComponent = GetEquipmentActorComponent();
    const bool bSheathed = EquipmentActorComponent && EquipmentActorComponent->IsWeaponSheathed();

    if (bInPeace == bSheathed)
    {
        /* 구역 밖이고 무기도 꺼냈다 : 할 일이 끝났다 */
        if (bServer && !bInPeace)
        {
            EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
        }
        return;
    }

    if (!EquipmentActorComponent)
    {
        return;
    }

    /* 구역 안에서 막 스폰된 캐릭터 : 처음부터 넣고 있던 것처럼 보이게 한다 (클라이언트는 복제되는 상태만 따른다) */
    if (bInPeace && GetAvatarActorFromActorInfo()->GetGameTimeSinceCreation() < InstantSheatheAge)
    {
        SetWeaponSheathed(true);
        return;
    }

    /* 다른 동작 중이면 그 태그가 떨어질 때 다시 온다 */
    if (IsBusy())
    {
        return;
    }

    /* 재생할 몽타주가 없으면(맨손 등) 상태만 바꾼다 */
    if (!PlayStanceMontage(bInPeace))
    {
        SetWeaponSheathed(bInPeace);
        if (bServer && !bInPeace)
        {
            EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
        }
    }
}

bool UROPGA_Peace::PlayStanceMontage(bool bSheathe)
{
    AActor* Avatar = GetAvatarActorFromActorInfo();

    /* 넣고 있는 동안에는 현재 액션 그룹이 비무장 그룹이므로, 들고 있는 무기의 그룹에서 직접 찾는다 */
    const FROPItemProperty_Weapon* WeaponProperty = UROPGameplayFunctionLibrary::GetEquippedWeaponProperty(Avatar);
    UAnimMontage* Montage = WeaponProperty && WeaponProperty->ActionGroup
        ? WeaponProperty->ActionGroup->FindActionMontage(bSheathe ? SheatheActionName : DrawActionName)
        : nullptr;
    if (!Montage)
    {
        return false;
    }

    /* Ability가 끝나도 몽타주는 멈추지 않는다 (클라이언트는 지연만큼 늦게 재생하므로 서버의 종료가 먼저 온다) */
    UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Montage, 1.f, NAME_None, false);

    StanceMontageTask = MontageTask;
    bStanceSheathe = bSheathe;

    /* 무기를 넣거나 꺼내는 동안에는 질주하지 못한다. 키를 누르고 있으면 끝난 뒤 다시 질주한다 (ClearStanceMontage에서 뗀다) */
    GetAbilitySystemComponentFromActorInfo()->AddLooseGameplayTag(ROPGameplayTags::State_Sprint_Block);

    MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnStanceMontageFinished);
    MontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnStanceMontageFinished);
    MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnStanceMontageInterrupted);
    MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnStanceMontageInterrupted);
    MontageTask->ReadyForActivation();

    if (HasAuthority(&CurrentActivationInfo))
    {
        UE_LOG(LogROPAbility, Log, TEXT("Peace : %s weapon, Avatar[%s]"), bSheathe ? TEXT("sheathe") : TEXT("draw"), *GetNameSafe(Avatar));

        /* 다른 클라이언트가 볼 몽타주 정보는 ASC의 소유 액터(PlayerState)로 복제된다. 엔진은 아바타만 바로 보내므로 직접 부른다 */
        if (AActor* OwnerActor = GetOwningActorFromActorInfo())
        {
            OwnerActor->ForceNetUpdate();
        }
    }

    return true;
}

void UROPGA_Peace::ClearStanceMontage()
{
    if (UAbilityTask_PlayMontageAndWait* MontageTask = StanceMontageTask)
    {
        StanceMontageTask = nullptr;

        GetAbilitySystemComponentFromActorInfo()->RemoveLooseGameplayTag(ROPGameplayTags::State_Sprint_Block);

        MontageTask->OnCompleted.RemoveAll(this);
        MontageTask->OnBlendOut.RemoveAll(this);
        MontageTask->OnInterrupted.RemoveAll(this);
        MontageTask->OnCancelled.RemoveAll(this);
        MontageTask->EndTask();
    }
}

bool UROPGA_Peace::IsBusy() const
{
    return HasMatchingGameplayTag(ROPGameplayTags::State_Action)
        || HasMatchingGameplayTag(ROPGameplayTags::State_UseAbility)
        || HasMatchingGameplayTag(ROPGameplayTags::State_Reaction)
        || HasMatchingGameplayTag(ROPGameplayTags::State_Downed)
        || HasMatchingGameplayTag(ROPGameplayTags::State_Dead);
}

void UROPGA_Peace::SetWeaponSheathed(bool bSheathed)
{
    /* 서버가 아니면 컴포넌트가 무시한다 */
    if (UROPEquipmentActorComponent* EquipmentActorComponent = GetEquipmentActorComponent())
    {
        EquipmentActorComponent->SetWeaponSheathed(bSheathed);
    }
}

UROPEquipmentActorComponent* UROPGA_Peace::GetEquipmentActorComponent() const
{
    return UROPGameplayFunctionLibrary::GetEquipmentActorComponent(GetAvatarActorFromActorInfo());
}

void UROPGA_Peace::BindTagEvents()
{
    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!ASC)
    {
        return;
    }

    /* 구역을 드나드는 것과, 기다리던 동작이 끝나는 것 (IsBusy와 같은 태그) */
    const FGameplayTag WatchedTags[] =
    {
        ROPGameplayTags::State_Peace,
        ROPGameplayTags::State_Action,
        ROPGameplayTags::State_UseAbility,
        ROPGameplayTags::State_Reaction,
        ROPGameplayTags::State_Downed,
        ROPGameplayTags::State_Dead,
    };

    for (const FGameplayTag& WatchedTag : WatchedTags)
    {
        TagEventHandles.Add(WatchedTag, ASC->RegisterGameplayTagEvent(WatchedTag, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &ThisClass::OnWatchedTagChanged));
    }
}

void UROPGA_Peace::UnbindTagEvents()
{
    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
    {
        for (const TPair<FGameplayTag, FDelegateHandle>& Pair : TagEventHandles)
        {
            ASC->UnregisterGameplayTagEvent(Pair.Value, Pair.Key, EGameplayTagEventType::NewOrRemoved);
        }
    }

    TagEventHandles.Reset();
}

void UROPGA_Peace::OnWatchedTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    UpdateStance();
}

void UROPGA_Peace::OnSwitchWeaponEvent(FGameplayEventData Payload)
{
    /* 꺼내기 몽타주는 무기 교체에도 쓰인다 : 이 Ability가 재생한 것일 때만 처리한다 */
    if (StanceMontageTask)
    {
        SetWeaponSheathed(bStanceSheathe);
    }
}

void UROPGA_Peace::OnStanceMontageFinished()
{
    ClearStanceMontage();

    /* 몽타주에 시점 노티파이가 없어도 끝까지 재생했으면 바뀐 상태로 만든다 */
    SetWeaponSheathed(bStanceSheathe);

    UpdateStance();
}

void UROPGA_Peace::OnStanceMontageInterrupted()
{
    ClearStanceMontage();
    UpdateStance();
}
#pragma endregion
