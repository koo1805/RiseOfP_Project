// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_ItemUse.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Animation/AnimMontage.h"
#include "Character/Components/ROPActionGroupComponent.h"
#include <Character/Components/ROPTargetLockComponent.h>
#include <Components/SkeletalMeshComponent.h>
#include "Data/ActionGroup/ROPActionGroupData.h"
#include <Data/Projectile/ROPProjectileData.h>
#include "FunctionLibrary/ROPGameplayFunctionLibrary.h"
#include <GameFramework/Character.h>
#include "GlobalDefines/ROPGameplayTags.h"
#include "GlobalDefines/ROPLogDefines.h"
#include "Item/Components/ROPInventoryManagerComponent.h"
#include "Item/Data/ROPItemData.h"
#include "Item/Subsystem/ROPItemSubsystem.h"
#include <Projectile/ROPProjectileBase.h>

UROPGA_ItemUse::UROPGA_ItemUse()
{
    /* 어빌리티 활성화 입력 트리거 지정 */
    SetActivateInputTrigger(ETriggerEvent::Started);
    
    /* 사용할 항목을 발동 요청에 실어 서버도 같은 항목을 쓴다 */
    SetActivateWithInputEvent(true);

    /* 어빌리티 식별 태그.
       Ability.Action.Item : 기절(HealthDepleted) / 소생 / 상호작용이 Ability.Action으로 끊고 막는다.
       (Input 태그만 있으면 쓰러지는 순간 사용한 아이템 몽타주가 기절 몽타주를 덮어써 기절 상태에서 굳었다) */
    FGameplayTagContainer AbilityAssetTags;
    AbilityAssetTags.AddTag(ROPGameplayTags::Input_Ability_QuickSlot_Use);
    AbilityAssetTags.AddTag(ROPGameplayTags::Ability_Action_Item);
    SetAssetTags(AbilityAssetTags);

    /* 어빌리티 실행 동안 지정되는 상태 태그 */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Action_Item);

    /* Owner가 특정 상태일 때 어빌리티 실행되지 않도록 막기 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Action);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_UseAbility);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Reaction);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Downed);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Dead);

    /* 입력에 대한 반응이므로 LocalPredicted로 지정 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
}

bool UROPGA_ItemUse::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
    const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
    if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
    {
        return false;
    }

    /* 묶음 안 슬롯 전환 응답 대기 중에는 막는다 (활성 슬롯은 서버가 바꾸므로 지금 쓰면 바뀌기 전 항목을 쓰게 된다).
     * 어떤 항목인지는 여기서 알 수 없다. 항목 검사는 ShouldAbilityRespondToEvent가 한다 */
    const UROPInventoryManagerComponent* InventoryManagerComponent =
        UROPGameplayFunctionLibrary::GetInventoryManagerComponent(ActorInfo->OwnerActor.Get());
    return InventoryManagerComponent && !InventoryManagerComponent->IsQuickSlotSwitchPending();
}

void UROPGA_ItemUse::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
    const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
    
    if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    /* 발동 시점의 항목을 확정한다 (클라이언트와 서버가 같은 요청을 받는다) */
    const FGuid RequestedEntryId = ReadRequestedEntryId(TriggerEventData);
    const FROPItemProperty_SlotItem* SlotItemProperty = FindUsableSlotItem(ActorInfo, RequestedEntryId);
    if (!SlotItemProperty)
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    UsingEntryId = RequestedEntryId;
    UsingMode = SlotItemProperty->UseMode;
    bUseApplied = false;
    
    /* 아이템 전용 상태 태그. ActivationOwnedTags와 같은 방식(CountToOwner)으로 복제한다 */
    if (SlotItemProperty->UseStateTag.IsValid())
    {
        if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
        {
            AddedUseStateTag = SlotItemProperty->UseStateTag;
            ASC->AddLooseGameplayTag(AddedUseStateTag, 1, EGameplayTagReplicationState::CountToOwner);
        }
    }
    
    if (SlotItemProperty->bStopMovementWhileUsing)
    {
        if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
        {
            ASC->AddLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
            bAddedImmobileTag = true;
        }
    }

    if (UsingMode == EROPItemUseMode::Hold)
    {
        StartHoldUse(*SlotItemProperty);
    }
    else
    {
        StartInstantUse(*SlotItemProperty);
    }
}

void UROPGA_ItemUse::EndAbility(const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
    bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        /* Hold 몽타주는 어빌리티가 끝나도 멈추지 않으므로, End 재생 중이 아니면(취소 / 루프 중 종료) 직접 멈춘다.
           그대로 두면 Loop2가 끝없이 반복된다.
           서버는 손을 뗀 입력을 받지 않지만 섹션 전환 RPC가 먼저 도착하므로 현재 섹션으로 판단할 수 있다.
           MontageStop은 어빌리티가 재생 중인 몽타주에만 동작하므로 Super::EndAbility보다 먼저 부른다 */
        if (UsingMode == EROPItemUseMode::Hold && CurrentUseMontage)
        {
            const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
            if (!ASC || ASC->GetCurrentMontageSectionName() != HoldEndSectionName)
            {
                MontageStop();
            }
        }

        /* 서버 : Hold 효과 제거. 손을 떼서 끝났으면 정상 종료(소모 설정에 따름), 취소면 소모 없음 */
        if (HasAuthority(&ActivationInfo) && UsingMode == EROPItemUseMode::Hold)
        {
            EndHoldEffect(bConsumeOnHoldEnd && !bWasCancelled);
        }

        /* InstancedPerActor라 인스턴스가 다음 발동에 다시 쓰인다. 이번 발동의 값을 비운다 */
        UsingEntryId.Invalidate();
        UsingMode = EROPItemUseMode::Instant;
        bUseApplied = false;
        CurrentUseMontage = nullptr;
        bUseEventReceived = false;
        
        // 이동 불가 상태라면 해제
        if (bAddedImmobileTag)
        {
            if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
            {
                ASC->RemoveLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
            }
            bAddedImmobileTag = false;
        }
    }
    
    // 아이템 전용 상태 태그 제거
    if (AddedUseStateTag.IsValid())
    {
        if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
        {
            ASC->RemoveLooseGameplayTag(AddedUseStateTag, 1, EGameplayTagReplicationState::CountToOwner);
        }
        AddedUseStateTag = FGameplayTag();
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UROPGA_ItemUse::OnNotifyAbilityInput(const FInputActionValue& InputActionValue, const FGameplayTag& InputTag, ETriggerEvent InputTrigger)
{
    Super::OnNotifyAbilityInput(InputActionValue, InputTag, InputTrigger);

    if (UsingMode != EROPItemUseMode::Hold || ETriggerEvent::Completed != InputTrigger)
    {
        return;
    }

    /* 효과가 시작된 뒤라면 End(내려놓기)를 재생하고, 시작 전이라면 몽타주째 바로 끝낸다.
        End로 넘기지 않으면 EndAbility에서 현재 섹션이 End가 아니므로 몽타주가 멈춘다 */
    if (bUseEventReceived && CurrentUseMontage && CurrentUseMontage->IsValidSectionName(HoldEndSectionName))
    {
        MontageJumpToSection(HoldEndSectionName);
    }

    EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UROPGA_ItemUse::FillActivationEventData(const FGameplayAbilityActorInfo* ActorInfo,
    FGameplayEventData& EventData) const
{
    const UROPInventoryManagerComponent* InventoryManagerComponent = ActorInfo
        ? UROPGameplayFunctionLibrary::GetInventoryManagerComponent(ActorInfo->OwnerActor.Get()) : nullptr;
    const FROPInventoryEntry* ActiveEntry = InventoryManagerComponent
        ? InventoryManagerComponent->GetActiveEntry(InventoryManagerComponent->GetSelectedQuickSlotGroup()) : nullptr;
    if (!ActiveEntry)
    {
        /* 빈 슬롯 : 싣지 않으면 ShouldAbilityRespondToEvent가 거절한다 */
        return;
    }

    /* TargetData는 핸들이 소유한다 (핸들이 사라질 때 해제) */
    FROPGameplayAbilityTargetData_ItemUse* ItemUseData = new FROPGameplayAbilityTargetData_ItemUse();
    ItemUseData->EntryId = ActiveEntry->EntryId;
    EventData.TargetData.Add(ItemUseData);
}

FGuid UROPGA_ItemUse::ReadRequestedEntryId(const FGameplayEventData* EventData)
{
    /* 타입이 다른 TargetData는 받지 않는다 */
    const FGameplayAbilityTargetData* TargetData = EventData ? EventData->TargetData.Get(0) : nullptr;
    if (!TargetData || TargetData->GetScriptStruct() != FROPGameplayAbilityTargetData_ItemUse::StaticStruct())
    {
        return FGuid();
    }

    return static_cast<const FROPGameplayAbilityTargetData_ItemUse*>(TargetData)->EntryId;
}

const FROPItemProperty_SlotItem* UROPGA_ItemUse::FindUsableSlotItem(const FGameplayAbilityActorInfo* ActorInfo,
    const FGuid& EntryId)
{
    if (!ActorInfo || !EntryId.IsValid())
    {
        return nullptr;
    }

    /* 클라이언트가 보낸 ID이므로 실제로 가진 항목인지부터 본다. 수량 0으로 남은 항목은 쓸 수 없다 */
    const UROPInventoryManagerComponent* InventoryManagerComponent =
        UROPGameplayFunctionLibrary::GetInventoryManagerComponent(ActorInfo->OwnerActor.Get());
    const FROPInventoryEntry* Entry = InventoryManagerComponent ? InventoryManagerComponent->FindEntry(EntryId) : nullptr;
    if (!Entry || Entry->Quantity <= 0)
    {
        return nullptr;
    }

    /* 보유한 아이템의 아이템 데이터는 서버와 소유 클라이언트 모두에 이미 로드되어 있다 */
    const UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(ActorInfo->AvatarActor.Get());
    const UROPItemData* ItemData = ItemSubsystem ? ItemSubsystem->GetItemData(Entry->ItemId) : nullptr;
    const FROPItemProperty_SlotItem* SlotItemProperty = ItemData ? ItemData->GetItemProperty<FROPItemProperty_SlotItem>() : nullptr;
    if (!SlotItemProperty)
    {
        return nullptr;
    }

    /* Hold는 키를 떼야 끝나므로 단축키(장착한 아이템)로만 쓴다 */
    if (SlotItemProperty->UseMode == EROPItemUseMode::Hold && !Entry->IsEquipped())
    {
        return nullptr;
    }

    /* 이 아이템을 쓸 수 없는 상태 (예 : 비무장 구역의 그라인더) */
    const UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
    if (ASC && ASC->HasAnyMatchingGameplayTags(SlotItemProperty->UseBlockedTags))
    {
        return nullptr;
    }

    return SlotItemProperty;
}

bool UROPGA_ItemUse::ShouldAbilityRespondToEvent(const FGameplayAbilityActorInfo* ActorInfo,
                                                      const FGameplayEventData* Payload) const
{
    return Super::ShouldAbilityRespondToEvent(ActorInfo, Payload)
        && FindUsableSlotItem(ActorInfo, ReadRequestedEntryId(Payload)) != nullptr;

}

void UROPGA_ItemUse::StartInstantUse(const FROPItemProperty_SlotItem& SlotItemProperty)
{
    WaitUseItemEvent();


    if (PlayUseItemMontage(SlotItemProperty, true))
    {
        return;
    }

    /* 몽타주가 없는 아이템 : 바로 사용하고 끝낸다 (검증은 UseItem 안에서) */
    if (HasAuthority(&CurrentActivationInfo))
    {
        /*
        if (UROPInventoryManagerComponent* InventoryManagerComponent = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(GetOwningActorFromActorInfo()))
        {
            InventoryManagerComponent->UseItem(UsingEntryId, 1);
        }       //*/

        UseItemOnServer();
    }

    EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UROPGA_ItemUse::StartHoldUse(const FROPItemProperty_SlotItem& SlotItemProperty)
{
    WaitUseItemEvent();


    /* 몽타주가 없으면 기다릴 노티파이가 없으므로 바로 시작 */
    if (!PlayUseItemMontage(SlotItemProperty, true) && HasAuthority(&CurrentActivationInfo))
    {
        BeginHoldEffect();
    }
}

void UROPGA_ItemUse::BeginHoldEffect()
{
    // 이미 아이템 사용 중이라면 건너뜀
    if (bUseApplied)
    {
        return;
    }
    
    UROPInventoryManagerComponent* Inv = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(GetOwningActorFromActorInfo());
    bUseApplied = Inv && Inv->BeginUseItem(UsingEntryId);
    if (!bUseApplied)
    {
        CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
    }
}

bool UROPGA_ItemUse::PlayUseItemMontage(const FROPItemProperty_SlotItem& SlotItemProperty, bool bEndOnMontageFinished)
{
    /* 아이템이 지정한 이름 우선. 비어 있으면 사용 방식별 기본 이름 */
    const FName DefaultName = (UsingMode == EROPItemUseMode::Hold) ? HoldUseItemMontageName : UseItemMontageName;
    const FName ActionName = SlotItemProperty.UseActionName.IsNone() ? DefaultName : SlotItemProperty.UseActionName;
    UAnimMontage* UseMontage = FindUseItemMontage(SlotItemProperty, ActionName);
    if (!UseMontage)
    {
        /* 몽타주 없는 아이템일 수도 있으므로 경고하지 않는다 (데이터 누락 확인용) */
        UE_LOG(LogROPAbility, Verbose, TEXT("[%s] UseItem montage '%s' not found (item ActionGroup : %s)"),
            *GetName(), *ActionName.ToString(), *GetNameSafe(SlotItemProperty.ActionGroup));
        return false;
    }
    
    CurrentUseMontage = UseMontage;

    /* Hold : 손을 떼면 End로 넘긴 뒤 어빌리티를 바로 종료하므로, 어빌리티가 끝나도 몽타주는 멈추지 않는다.
       (End가 아닌 상태로 끝나면 EndAbility에서 직접 멈춘다) */
    const bool bStopWhenAbilityEnds = (UsingMode != EROPItemUseMode::Hold);

    UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
        this, NAME_None, UseMontage, UseItemMontagePlayRate, NAME_None, bStopWhenAbilityEnds);
    if (!MontageTask)
    {
        return false;
    }

    if (bEndOnMontageFinished)
    {
        MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnUseItemMontageFinished);
        MontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnUseItemMontageFinished);
    }
    MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnUseItemMontageCancelled);
    MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnUseItemMontageCancelled);
    MontageTask->ReadyForActivation();

    return true;
}

UAnimMontage* UROPGA_ItemUse::FindUseItemMontage(const FROPItemProperty_SlotItem& SlotItemProperty,
    const FName& ActionName)
{
    /* 1순위 : 현재 무기 ActionGroup (자세별 / 무기 전용 연출) */
    const UROPActionGroupComponent* ActionGroupComponent = UROPGameplayFunctionLibrary::GetActionGroupComponent(GetAvatarActorFromActorInfo());
    const UROPActionGroupData* CurrentActionGroup = ActionGroupComponent ? ActionGroupComponent->GetCurrentActionGroup() : nullptr;
    if (CurrentActionGroup)
    {
        if (UAnimMontage* Montage = CurrentActionGroup->FindActionMontage(ActionName))
        {
            return Montage;
        }
    }

    /* 2순위 : 아이템 ActionGroup (공용 연출) */
    if (SlotItemProperty.ActionGroup)
    {
        if (UAnimMontage* Montage = SlotItemProperty.ActionGroup->FindActionMontage(ActionName))
        {
            return Montage;
        }
    }

    /* 3순위 : 현재 그룹 → CommonMontages (현재 그룹은 이미 봤으므로 사실상 CommonMontages) */
    return FindActionMontage(ActionName);
}

void UROPGA_ItemUse::WaitUseItemEvent()
{
    UAbilityTask_WaitGameplayEvent* WaitEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
            this, ROPGameplayTags::Event_Ability_Item_UseItem, nullptr, true, true);
    if (WaitEventTask)
    {
        WaitEventTask->EventReceived.AddDynamic(this, &ThisClass::OnUseItemEvent);
        WaitEventTask->ReadyForActivation();
    }
}

void UROPGA_ItemUse::EndHoldEffect(bool bConsume)
{
    // 이미 사용 종료된 경우 넘김
    if (!bUseApplied)
    {
        return;
    }
    bUseApplied = false;

    if (UROPInventoryManagerComponent* InventoryManagerComponent = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(GetOwningActorFromActorInfo()))
    {
        InventoryManagerComponent->EndUseItem(UsingEntryId, bConsume);
    }
}

void UROPGA_ItemUse::OnUseItemEvent(FGameplayEventData Payload)
{
    bUseEventReceived = true;

    /* 효과 적용 / 소모는 서버에서만 */
    if (!HasAuthority(&CurrentActivationInfo))
    {
        return;
    }
    
    /* 서버에서만 기다리고, 대기 태스크는 한 번만 받는다 (OnlyTriggerOnce).
       검증은 UseItem 안에서 한다. 사용 중에 묶음 / 슬롯을 바꿨어도 확정한 항목으로 처리된다 */
    if (UsingMode == EROPItemUseMode::Hold)
    {
        BeginHoldEffect();
        return;
    }
    /*
    if (UROPInventoryManagerComponent* Inv = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(GetOwningActorFromActorInfo()))
    {
        Inv->UseItem(UsingEntryId, 1);
    }       //*/
    UseItemOnServer();
}

void UROPGA_ItemUse::UseItemOnServer()
{
    UROPInventoryManagerComponent* InventoryManagerComponent = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(GetOwningActorFromActorInfo());
    if (!InventoryManagerComponent)
    {
        return;
    }

    /* 마지막 1개를 쓰면 항목이 사라지므로 투척 정보는 쓰기 전에 복사해 둔다 */
    TOptional<FROPItemProperty_Throwable> Throwable;
    const FROPInventoryEntry* Entry = InventoryManagerComponent->FindEntry(UsingEntryId);
    const UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(GetAvatarActorFromActorInfo());
    const UROPItemData* ItemData = (Entry && ItemSubsystem) ? ItemSubsystem->GetItemData(Entry->ItemId) : nullptr;
    if (const FROPItemProperty_Throwable* Property = ItemData ? ItemData->GetItemProperty<FROPItemProperty_Throwable>() : nullptr)
    {
        Throwable = *Property;
    }

    if (InventoryManagerComponent->UseItem(UsingEntryId, 1) && Throwable.IsSet())
    {
        ThrowProjectile(Throwable.GetValue());
    }
}

void UROPGA_ItemUse::ThrowProjectile(const FROPItemProperty_Throwable& Throwable)
{
    const UROPProjectileData* ProjectileData = Throwable.ProjectileData;
    ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
    if (!ProjectileData || !Character)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("[%s] Throw failed (ProjectileData : %s)"), *GetName(), *GetNameSafe(ProjectileData));
        return;
    }

    /* 잠금 대상 우선, 없으면 앞쪽 가까운 적. 둘 다 없으면 정면으로 던진다 */
    AActor* Target = nullptr;
    if (const UROPTargetLockComponent* TargetLock = UROPGameplayFunctionLibrary::GetTargetLockComponent(Character))
    {
        Target = TargetLock->GetLockedTarget();
        if (!IsValid(Target))
        {
            Target = TargetLock->FindNearestTargetInFront(ProjectileData->MoveInfo.MaxDistance, ThrowAimHalfAngle);
        }
    }

    FROPHitAttackPower AttackPower;
    AttackPower.Physical = Throwable.PhysicalAttack * ThrowPowerRatio;
    AttackPower.Element = Throwable.ElementAttack * ThrowPowerRatio;

    FROPProjectileLaunchParams Params;
    Params.Data = ProjectileData;
    Params.Attacker = Character;
    Params.Target = Target;
    Params.bFindNearestTarget = false;
    Params.DamageEffectClass = ThrowDamageEffectClass;
    Params.AttackPower = AttackPower;
    Params.ToughPower = Throwable.ToughPower;
    Params.SpawnTransform = FTransform(FRotator(0.0, Character->GetActorRotation().Yaw, 0.0), Character->GetMesh()->GetSocketLocation(ProjectileData->SpawnSocketName));

    AROPProjectileBase::SpawnProjectile(Params);
}

void UROPGA_ItemUse::OnUseItemMontageFinished()
{
    EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UROPGA_ItemUse::OnUseItemMontageCancelled()
{
    /* 노티파이 전에 끊기면 효과도 소모도 없다 */
    CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
}
