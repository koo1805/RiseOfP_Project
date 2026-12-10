// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_QuickSlotUse.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Animation/AnimMontage.h"
#include "Character/Components/ROPActionGroupComponent.h"
#include "Data/ActionGroup/ROPActionGroupData.h"
#include "FunctionLibrary/ROPGameplayFunctionLibrary.h"
#include "GlobalDefines/ROPGameplayTags.h"
#include "GlobalDefines/ROPLogDefines.h"
#include "Item/Components/ROPInventoryManagerComponent.h"
#include "Item/Data/ROPItemData.h"
#include "Item/Subsystem/ROPItemSubsystem.h"

UROPGA_QuickSlotUse::UROPGA_QuickSlotUse()
{
    /* 어빌리티 활성화 입력 트리거 지정 */
    SetActivateInputTrigger(ETriggerEvent::Started);

    /* 어빌리티 식별 태그 */
    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Input_Ability_QuickSlot_Use));

    /* 어빌리티 실행 동안 지정되는 상태 태그 */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Action_Item);

    /* Owner가 특정 상태일 때 어빌리티 실행되지 않도록 막기 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Action);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_UseAbility);

    /* 입력에 대한 반응이므로 LocalPredicted로 지정 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
}

bool UROPGA_QuickSlotUse::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
    const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
    if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
    {
        return false;
    }
    
    UE_LOG(LogROPCharacter, Log, TEXT("퀵슬롯 사용 어빌리티 발동됨"));

    /* 서버와 소유 클라이언트의 선택 묶음은 같은 값이다.
       묶음 전환 RPC와 발동 RPC는 같은 액터(PlayerState)의 Reliable RPC라 보낸 순서대로 처리된다.
       묶음 안 슬롯 전환 응답 대기 중에는 막는다 (활성 슬롯은 서버가 바꾸므로 지금 쓰면 클라이언트와 서버의 항목이 달라진다).
       선택 묶음이 아직 없으면(첫 복제 전) 빈 태그 → GetActiveEntry가 nullptr */
    const UROPInventoryManagerComponent* InventoryManagerComponent = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(ActorInfo->OwnerActor.Get());
    return InventoryManagerComponent
        && !InventoryManagerComponent->IsQuickSlotSwitchPending()
        && InventoryManagerComponent->GetActiveEntry(InventoryManagerComponent->GetSelectedQuickSlotGroup());
}

void UROPGA_QuickSlotUse::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
    const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
    
    if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    /* 발동 시점의 항목을 확정한다 (클라이언트와 서버가 같은 결과를 얻는다) */
    const UROPInventoryManagerComponent* InventoryManagerComponent = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(ActorInfo->OwnerActor.Get());
    const FROPInventoryEntry* Entry = InventoryManagerComponent ? InventoryManagerComponent->GetActiveEntry(InventoryManagerComponent->GetSelectedQuickSlotGroup()) : nullptr;

    /* 보유한 아이템의 아이템 데이터는 서버와 소유 클라이언트 모두에 이미 로드되어 있다 */
    const UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(GetAvatarActorFromActorInfo());
    const UROPItemData* ItemData = (Entry && ItemSubsystem) ? ItemSubsystem->GetItemData(Entry->ItemId) : nullptr;
    const FROPItemProperty_SlotItem* SlotItemProperty = ItemData ? ItemData->GetItemProperty<FROPItemProperty_SlotItem>() : nullptr;
    if (!SlotItemProperty)
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    UsingEntryId = Entry->EntryId;
    UsingMode = SlotItemProperty->UseMode;
    bUseApplied = false;
    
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

void UROPGA_QuickSlotUse::EndAbility(const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
    bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        /* 서버 : Hold 사용 효과를 걷는다. 정상 종료면 1개 소모 */
        if (HasAuthority(&ActivationInfo) && UsingMode == EROPItemUseMode::Hold && bUseApplied)
        {
            if (UROPInventoryManagerComponent* InventoryManagerComponent = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(ActorInfo->OwnerActor.Get()))
            {
                InventoryManagerComponent->EndUseItem(UsingEntryId, bConsumeOnHoldEnd && !bWasCancelled);
            }
        }

        /* InstancedPerActor라 인스턴스가 다음 발동에 다시 쓰인다. 이번 발동의 값을 비운다 */
        UsingEntryId.Invalidate();
        UsingMode = EROPItemUseMode::Instant;
        bUseApplied = false;
        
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

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UROPGA_QuickSlotUse::OnNotifyAbilityInput(const FInputActionValue& InputActionValue, const FGameplayTag& InputTag, ETriggerEvent InputTrigger)
{
    Super::OnNotifyAbilityInput(InputActionValue, InputTag, InputTrigger);

    /* Hold 사용 : 입력을 떼면 종료 (소유 클라이언트에서 종료 → 서버로 복제되어 EndUseItem) */
    if (UsingMode == EROPItemUseMode::Hold && ETriggerEvent::Completed == InputTrigger)
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}

void UROPGA_QuickSlotUse::StartInstantUse(const FROPItemProperty_SlotItem& SlotItemProperty)
{
    /* 효과 시점 노티파이 대기. 서버에서만 처리하므로 서버에서만 기다린다 */
    if (HasAuthority(&CurrentActivationInfo))
    {
        UAbilityTask_WaitGameplayEvent* WaitEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
            this, ROPGameplayTags::Event_Ability_Item_UseItem, nullptr, true, true);
        if (WaitEventTask)
        {
            WaitEventTask->EventReceived.AddDynamic(this, &ThisClass::OnUseItemEvent);
            WaitEventTask->ReadyForActivation();
        }
    }

    if (PlayUseItemMontage(SlotItemProperty, true))
    {
        return;
    }

    /* 몽타주가 없는 아이템 : 바로 사용하고 끝낸다 (검증은 UseItem 안에서) */
    if (HasAuthority(&CurrentActivationInfo))
    {
        if (UROPInventoryManagerComponent* InventoryManagerComponent = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(GetOwningActorFromActorInfo()))
        {
            InventoryManagerComponent->UseItem(UsingEntryId, 1);
        }
    }

    EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UROPGA_QuickSlotUse::StartHoldUse(const FROPItemProperty_SlotItem& SlotItemProperty)
{
    if (HasAuthority(&CurrentActivationInfo))
    {
        UROPInventoryManagerComponent* InventoryManagerComponent = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(GetOwningActorFromActorInfo());
        bUseApplied = InventoryManagerComponent && InventoryManagerComponent->BeginUseItem(UsingEntryId);
        if (!bUseApplied)
        {
            EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
            return;
        }
    }

    /* Hold 몽타주는 입력을 뗄 때까지 루프한다. 끝나도 어빌리티는 입력으로만 끝낸다 (없어도 효과는 유지) */
    PlayUseItemMontage(SlotItemProperty, false);
}

bool UROPGA_QuickSlotUse::PlayUseItemMontage(const FROPItemProperty_SlotItem& SlotItemProperty, bool bEndOnMontageFinished)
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

    UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
        this, NAME_None, UseMontage, UseItemMontagePlayRate);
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

UAnimMontage* UROPGA_QuickSlotUse::FindUseItemMontage(const FROPItemProperty_SlotItem& SlotItemProperty,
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

void UROPGA_QuickSlotUse::OnUseItemEvent(FGameplayEventData Payload)
{
    /* 서버에서만 기다리고, 대기 태스크는 한 번만 받는다 (OnlyTriggerOnce).
       검증은 UseItem 안에서 한다. 사용 중에 묶음 / 슬롯을 바꿨어도 확정한 항목으로 처리된다 */
    if (UROPInventoryManagerComponent* InventoryManagerComponent = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(GetOwningActorFromActorInfo()))
    {
        InventoryManagerComponent->UseItem(UsingEntryId, 1);
    }
}

void UROPGA_QuickSlotUse::OnUseItemMontageFinished()
{
    EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UROPGA_QuickSlotUse::OnUseItemMontageCancelled()
{
    /* 노티파이 전에 끊기면 효과도 소모도 없다 */
    CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
}
