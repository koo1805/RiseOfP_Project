#include "ROPViewModelActiveWeapon.h"
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <AbilitySystem/Abilities/Common/ROPGA_ComboAttackBase.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>
#include <Data/ActionGroup/ROPActionGroupData.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <Item/Components/ROPInventoryManagerComponent.h>
#include <Item/Data/ROPItemData.h>
#include <Item/Data/Property/ROPItemProperty.h>
#include <Item/Subsystem/ROPItemSubsystem.h>
#include <Engine/LocalPlayer.h>
#include <EnhancedInputSubsystems.h>
#include <Player/Input/ROPInputComponent.h>
#include <UI/ViewModel/ROPViewModelInventory.h>
#include <UI/ViewModel/ROPViewModelInventoryItem.h>

void UROPViewModelActiveWeapon::Initialize(UROPViewModelInventory* InInventoryViewModel)
{
    Deinitialize();

    InventoryViewModel = InInventoryViewModel;
    if (InInventoryViewModel)
    {
        EquipmentStateChangedHandle = InInventoryViewModel->OnEquipmentStateChanged.AddUObject(this, &ThisClass::HandleEquipmentStateChanged);
    }

    HandleEquipmentStateChanged();
}

void UROPViewModelActiveWeapon::Deinitialize()
{
    if (UROPViewModelInventory* Inventory = InventoryViewModel.Get())
    {
        Inventory->OnEquipmentStateChanged.Remove(EquipmentStateChangedHandle);
    }
    InventoryViewModel.Reset();
    EquipmentStateChangedHandle.Reset();

    SetInputComponent(nullptr);
    HandleEquipmentStateChanged();
}

void UROPViewModelActiveWeapon::HandleEquipmentStateChanged()
{
    const UROPViewModelInventory* Inventory = InventoryViewModel.Get();
    RebindInventory(Inventory ? Inventory->GetBoundInventory() : nullptr);

    RefreshFableActionGroup();

    RefreshIcon();
    RefreshDurability();
    RefreshFable();
}

void UROPViewModelActiveWeapon::HandleItemDurabilityChanged(const FROPInventoryEntry& Entry)
{
    RefreshDurability();
}

void UROPViewModelActiveWeapon::RebindInventory(UROPInventoryManagerComponent* NewInventory)
{
    UROPInventoryManagerComponent* OldInventory = BoundInventory.Get();
    if (OldInventory == NewInventory)
    {
        return;
    }

    if (OldInventory)
    {
        OldInventory->OnItemDurabilityChanged.Remove(DurabilityChangedHandle);
    }
    DurabilityChangedHandle.Reset();

    BoundInventory = NewInventory;
    RebindAbilitySystem(NewInventory ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(NewInventory->GetOwner()) : nullptr);
    if (NewInventory)
    {
        DurabilityChangedHandle = NewInventory->OnItemDurabilityChanged.AddUObject(this, &ThisClass::HandleItemDurabilityChanged);
    }
}

void UROPViewModelActiveWeapon::RefreshIcon()
{
    FROPActiveWeaponIcon NewIcon;

    const UROPInventoryManagerComponent* Inventory = BoundInventory.Get();
    if (Inventory && InventoryViewModel.IsValid())
    {
        NewIcon.SlotTag = Inventory->GetActiveSlot(ROPGameplayTags::Item_EquipmentSlots_Weapons);

        /* 포인터는 이 안에서만 쓰고 EntryId로 캐시를 찾는다 */
        const FROPInventoryEntry* Entry = Inventory->GetActiveEntry(ROPGameplayTags::Item_EquipmentSlots_Weapons);
        NewIcon.bHasWeapon = Entry != nullptr;

        /* 아이템 데이터 로드 전이면 그림이 비어 있다. 로드되면 장착 상태 알림이 다시 온다 */
        if (const UROPViewModelInventoryItem* Item = Entry ? InventoryViewModel->FindItem(Entry->EntryId) : nullptr)
        {
            NewIcon.Icon = Item->GetIcon();
            if (const FROPItemProperty_WeaponInfo* WeaponInfo = Item->GetWeaponInfo())
            {
                NewIcon.bSeparateParts = WeaponInfo->bSeparatePartIcons;
                NewIcon.BladeIcon = WeaponInfo->BladeIcon;
                NewIcon.HandleIcon = WeaponInfo->HandleIcon;
            }
        }
    }

    UE_MVVM_SET_PROPERTY_VALUE(WeaponIcon, NewIcon);
}

void UROPViewModelActiveWeapon::RefreshDurability()
{
    FROPActiveWeaponDurability NewDurability;

    const UROPInventoryManagerComponent* Inventory = BoundInventory.Get();
    if (const FROPInventoryEntry* Entry = Inventory ? Inventory->GetActiveEntry(ROPGameplayTags::Item_EquipmentSlots_Weapons) : nullptr)
    {
        NewDurability.EntryId = Entry->EntryId;

        FROPDurabilityInfo Info;
        if (Inventory->GetDurability(*Entry, Info))
        {
            NewDurability.bHasDurability = true;
            NewDurability.Ratio = Info.GetRatio();
            NewDurability.Stage = Info.Stage;
        }
    }

    UE_MVVM_SET_PROPERTY_VALUE(Durability, NewDurability);
}

#pragma region [Fable]
void UROPViewModelActiveWeapon::SetInputComponent(UROPInputComponent* InInputComponent)
{
    if (UROPInputComponent* OldInput = BoundInput.Get())
    {
        OldInput->OnBoundInputConfigsChanged.Remove(InputConfigsChangedHandle);
    }
    InputConfigsChangedHandle.Reset();

    BoundInput = InInputComponent;
    if (InInputComponent)
    {
        InputConfigsChangedHandle = InInputComponent->OnBoundInputConfigsChanged.AddUObject(this, &ThisClass::HandleInputConfigsChanged);
    }

    RefreshFable();
}

void UROPViewModelActiveWeapon::RebindAbilitySystem(UAbilitySystemComponent* NewASC)
{
    UAbilitySystemComponent* OldASC = BoundASC.Get();
    if (OldASC == NewASC)
    {
        return;
    }

    UnbindFableTags();
    if (OldASC)
    {
        OldASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetPlayer::GetFableAttribute()).Remove(FableChangedHandle);
    }
    FableChangedHandle.Reset();
    BladeUsedUnits = 0;
    HandleUsedUnits = 0;

    BoundASC = NewASC;
    if (NewASC)
    {
        FableChangedHandle = NewASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetPlayer::GetFableAttribute())
            .AddUObject(this, &ThisClass::HandleFableChanged);
        BindFableTags();
    }
}

void UROPViewModelActiveWeapon::RefreshFableActionGroup()
{
    const UROPActionGroupData* NewGroup = nullptr;

    /* 캐릭터의 현재 액션 그룹이 아니라 아이템에서 읽는다 : 무기를 넣고 있는 곳(호텔)에서도 무기 칸은 그대로 보인다 */
    const UROPInventoryManagerComponent* Inventory = BoundInventory.Get();
    const FROPInventoryEntry* Entry = Inventory ? Inventory->GetActiveEntry(ROPGameplayTags::Item_EquipmentSlots_Weapons) : nullptr;
    const UROPItemSubsystem* ItemSubsystem = Entry ? UROPItemSubsystem::Get(Inventory) : nullptr;

    /* 로드 전이면 비어 있다. 로드되면 장착 상태 알림이 다시 온다 */
    if (const UROPItemData* ItemData = ItemSubsystem ? ItemSubsystem->GetItemData(Entry->ItemId) : nullptr)
    {
        const FROPItemProperty_Weapon* Weapon = ItemData->GetItemProperty<FROPItemProperty_Weapon>();
        NewGroup = Weapon ? Weapon->ActionGroup.Get() : nullptr;
    }

    if (FableActionGroup.Get() != NewGroup)
    {
        UnbindFableTags();
        FableActionGroup = NewGroup;
        BindFableTags();
    }
}

void UROPViewModelActiveWeapon::BindFableTags()
{
    UAbilitySystemComponent* ASC = BoundASC.Get();
    if (!ASC)
    {
        return;
    }

    FGameplayTagContainer Tags;
    Tags.AddTag(ROPGameplayTags::State_UseAbility_FableArt);
    Tags.AddTag(ROPGameplayTags::State_Buff_Fable_StaminaUp);
    Tags.AddTag(ROPGameplayTags::State_Buff_Fable_Resolve);

    /* 시작 동작을 가르는 태그 (변형 대검 : State.Weapon.Transform) */
    const UROPActionGroupData* Group = FableActionGroup.Get();
    if (const FROPComboData* Table = Group ? Group->FindComboTable(ROPGameplayTags::Combo_FableArt) : nullptr)
    {
        for (const FROPComboStart& Start : Table->Starts)
        {
            Tags.AppendTags(Start.RequiredTags);
        }
    }

    for (const FGameplayTag& Tag : Tags)
    {
        FableTagHandles.Add(Tag, ASC->RegisterGameplayTagEvent(Tag, EGameplayTagEventType::NewOrRemoved)
            .AddUObject(this, &ThisClass::HandleFableTagChanged));
    }
}

void UROPViewModelActiveWeapon::UnbindFableTags()
{
    if (UAbilitySystemComponent* ASC = BoundASC.Get())
    {
        for (const TPair<FGameplayTag, FDelegateHandle>& Pair : FableTagHandles)
        {
            ASC->RegisterGameplayTagEvent(Pair.Key, EGameplayTagEventType::NewOrRemoved).Remove(Pair.Value);
        }
    }
    FableTagHandles.Reset();
}

void UROPViewModelActiveWeapon::HandleFableChanged(const FOnAttributeChangeData& Data)
{
    const int32 OldUnits = FMath::FloorToInt32(Data.OldValue / UROPAttributeSetPlayer::FablePointsPerUnit);
    const int32 NewUnits = FMath::FloorToInt32(Data.NewValue / UROPAttributeSetPlayer::FablePointsPerUnit);
    const int32 Consumed = OldUnits - NewUnits;

    /* 페이블아츠가 쓴 것이면 어느 쪽이 썼는지 구분한다 (그 밖의 감소는 연출 없이 값만 바뀐다) */
    const FName ActionName = Consumed > 0 ? UROPGA_ComboAttackBase::FindCurrentActionName(BoundASC.Get(), ROPGameplayTags::Combo_FableArt) : FName();
    if (ActionName.IsNone())
    {
        RefreshFable();
        return;
    }

    if (IsHandleAction(ActionName))
    {
        HandleUsedUnits = ActionName == Fable.Handle.StartAction ? Consumed : HandleUsedUnits + Consumed;
        RefreshFable(0, Consumed);
    }
    else
    {
        /* 첫 동작이면 새로 센다 (3타 뒤 다시 1타로 이어진 경우 포함) */
        BladeUsedUnits = ActionName == Fable.Blade.StartAction ? Consumed : BladeUsedUnits + Consumed;
        RefreshFable(Consumed, 0);
    }
}

void UROPViewModelActiveWeapon::HandleFableTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    if (Tag == ROPGameplayTags::State_UseAbility_FableArt && NewCount == 0)
    {
        BladeUsedUnits = 0;
        HandleUsedUnits = 0;
    }

    RefreshFable();
}

void UROPViewModelActiveWeapon::HandleInputConfigsChanged()
{
    RefreshFable();
}

void UROPViewModelActiveWeapon::RefreshFable(int32 BladeJustConsumed, int32 HandleJustConsumed)
{
    FROPActiveWeaponFable NewFable;

    const UROPInventoryManagerComponent* Inventory = BoundInventory.Get();
    const FROPInventoryEntry* Entry = Inventory ? Inventory->GetActiveEntry(ROPGameplayTags::Item_EquipmentSlots_Weapons) : nullptr;
    const UAbilitySystemComponent* ASC = BoundASC.Get();
    if (Entry && ASC)
    {
        NewFable.EntryId = Entry->EntryId;
        NewFable.Units = FMath::FloorToInt32(ASC->GetNumericAttribute(UROPAttributeSetPlayer::GetFableAttribute()) / UROPAttributeSetPlayer::FablePointsPerUnit);
        NewFable.bInUse = ASC->HasMatchingGameplayTag(ROPGameplayTags::State_UseAbility_FableArt);

        /* 쓰는 도중 형태가 바뀌어 다른 페이블아츠가 됐으면 이어서 쓴 칸을 새로 센다 */
        if (FindFableStartAction(ROPGameplayTags::Input_Ability_FableArt) != Fable.Blade.StartAction)
        {
            BladeUsedUnits = 0;
        }

        NewFable.Blade = MakeFableSide(ROPGameplayTags::Input_Ability_FableArt, NewFable.Units, BladeUsedUnits, NewFable.bInUse);
        NewFable.Blade.JustConsumed = BladeJustConsumed;

        NewFable.Handle = MakeFableSide(ROPGameplayTags::Input_Ability_FableHandle, NewFable.Units, HandleUsedUnits, NewFable.bInUse);
        NewFable.Handle.JustConsumed = HandleJustConsumed;

        /* 지금 있는 페이블 버프는 둘 다 손잡이 페이블(형태 변환)이 건다 */
        NewFable.Handle.bBuffActive = ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Buff_Fable_StaminaUp)
            || ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Buff_Fable_Resolve);
    }

    if (const UROPInputComponent* Input = BoundInput.Get())
    {
        NewFable.BladeKey = Input->FindMappedKey(ROPGameplayTags::Input_Ability_FableArt).GetFName();
        NewFable.GuardKey = Input->FindMappedKey(ROPGameplayTags::Input_Ability_Guard).GetFName();
        NewFable.HandleKey = Input->FindMappedKey(ROPGameplayTags::Input_Ability_FableHandle).GetFName();
    }

    UE_MVVM_SET_PROPERTY_VALUE(Fable, NewFable);
}

FROPWeaponFableSide UROPViewModelActiveWeapon::MakeFableSide(const FGameplayTag& InputTag, int32 Units, int32 UsedUnits, bool bInUse) const
{
    FROPWeaponFableSide Side;
    Side.StartAction = FindFableStartAction(InputTag);

    const UROPActionGroupData* Group = FableActionGroup.Get();
    const FROPActionDefinition* Action = (Group && !Side.StartAction.IsNone()) ? Group->Actions.Find(Side.StartAction) : nullptr;
    const FROPActionProperty_FableDisplay* Display = Action ? Action->GetProperty<FROPActionProperty_FableDisplay>() : nullptr;
    if (!Display)
    {
        return Side;
    }

    const FROPActionProperty_FableCost* Cost = Action->GetProperty<FROPActionProperty_FableCost>();
    const int32 RequireUnits = Cost ? Cost->RequireUnits : 0;
    const bool bUsable = Units >= RequireUnits;

    Side.bValid = true;
    Side.Type = Display->Type;
    Side.InputStyle = Display->InputStyle;

    if (Display->InputStyle == EROPFableInputStyle::Press)
    {
        /* 필요한 칸이 다 모여야 한꺼번에 켜진다 */
        Side.SlotCount = RequireUnits;
        Side.ActiveCount = bUsable ? RequireUnits : 0;
        Side.EnabledKeyCount = bUsable ? 1 : 0;
    }
    else
    {
        /* 모인 만큼 켜지고, 쓰는 도중에는 남은 단계까지만 켜진다 */
        Side.SlotCount = ChainSlotCount;
        Side.ActiveCount = bUsable ? FMath::Clamp(FMath::Min(ChainSlotCount - UsedUnits, Units), 0, ChainSlotCount) : 0;

        /* 마지막 단계까지 썼어도 칸이 남아 있으면 첫 키는 다시 누를 수 있다 */
        Side.EnabledKeyCount = (Side.ActiveCount <= 0 && bUsable && bInUse) ? 1 : Side.ActiveCount;
    }

    return Side;
}

FName UROPViewModelActiveWeapon::FindFableStartAction(const FGameplayTag& InputTag) const
{
    const UROPActionGroupData* Group = FableActionGroup.Get();
    const FROPComboData* Table = Group ? Group->FindComboTable(ROPGameplayTags::Combo_FableArt) : nullptr;
    const UAbilitySystemComponent* ASC = BoundASC.Get();
    if (!Table || !ASC)
    {
        return NAME_None;
    }

    FGameplayTagContainer OwnerTags;
    ASC->GetOwnedGameplayTags(OwnerTags);
    return Table->FindStartAction(InputTag, OwnerTags);
}

bool UROPViewModelActiveWeapon::IsHandleAction(const FName& ActionName) const
{
    const UROPActionGroupData* Group = FableActionGroup.Get();
    const FROPComboData* Table = Group ? Group->FindComboTable(ROPGameplayTags::Combo_FableArt) : nullptr;
    if (!Table)
    {
        return false;
    }

    const FGameplayTag HandleInput = ROPGameplayTags::Input_Ability_FableHandle;
    for (const FROPComboStart& Start : Table->Starts)
    {
        if (Start.InputTag == HandleInput && Start.StartAction == ActionName)
        {
            return true;
        }
    }
    for (const TPair<FName, FROPComboStep>& Step : Table->Steps)
    {
        for (const FROPComboLink& Link : Step.Value.Links)
        {
            if (Link.InputTag == HandleInput && Link.NextAction == ActionName)
            {
                return true;
            }
        }
    }
    return false;
}
#pragma endregion
