// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPPlayerSaveConverter.h"
#include <AbilitySystemGlobals.h>
#include <AbilitySystemComponent.h>
#include <Dom/JsonObject.h>
#include <Engine/World.h>
#include <GameFramework/GameStateBase.h>
#include <HAL/IConsoleManager.h>
#include <Serialization/JsonReader.h>
#include <Serialization/JsonSerializer.h>
#include <Serialization/JsonWriter.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Game/PlayerData/ROPPlayerDataSubsystem.h>
#include <Item/Components/ROPInventoryManagerComponent.h>
#include <Item/Data/ROPItemData.h>
#include <Item/Subsystem/ROPItemSubsystem.h>
#include <Player/Currency/ROPCurrencyManagerComponent.h>
#include <Player/Growth/ROPGrowthManagerComponent.h>
#include <Player/State/ROPPlayerState.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

bool FROPPlayerSaveConverter::Capture(const AROPPlayerState& PlayerState, FROPPlayerSaveData& OutSaveData)
{
    const UROPInventoryManagerComponent* InventoryManagerComponent = PlayerState.GetInventoryManagerComponent();
    const UROPCurrencyManagerComponent* CurrencyManagerComponent = PlayerState.GetCurrencyManagerComponent();

    /* 활성 슬롯이 없으면 인벤토리가 구성되기 전이다 (맵 이동의 CopyFrom과 같은 판정) */
    if (!PlayerState.HasAuthority() || !InventoryManagerComponent || !CurrencyManagerComponent || InventoryManagerComponent->GetActiveSlots().IsEmpty())
    {
        return false;
    }

    TArray<TSharedPtr<FJsonValue>> EntryValues;
    for (const FROPInventoryEntry& Entry : InventoryManagerComponent->GetEntries())
    {
        /* 저장해야 하는 상태가 생기면 여기서 저장한다. 맵에서만 쓰는 상태(내구도)는 저장하지 않는다 */
        const bool bHasPersistentState = Entry.States.ContainsByPredicate([](const TInstancedStruct<FROPItemState>& State)
        {
            const FROPItemState* ItemState = State.GetPtr();
            return ItemState && EROPItemStateLifetime::Persistent == ItemState->GetLifetime();
        });
        if (bHasPersistentState)
        {
            UE_LOG(LogROPGame, Error, TEXT("[PlayerData] Item states are not saved yet : %s"), *Entry.ItemId.ToString());
        }

        const TSharedRef<FJsonObject> EntryObject = MakeShared<FJsonObject>();
        EntryObject->SetStringField(TEXT("entry_id"), Entry.EntryId.ToString(EGuidFormats::Digits));
        EntryObject->SetStringField(TEXT("item_id"), Entry.ItemId.PrimaryAssetName.ToString());
        EntryObject->SetNumberField(TEXT("quantity"), Entry.Quantity);
        EntryObject->SetNumberField(TEXT("storage_quantity"), Entry.StorageQuantity);
        if (Entry.IsEquipped())
        {
            EntryObject->SetStringField(TEXT("equipped_slot"), Entry.EquippedSlotTag.ToString());
        }
        EntryValues.Add(MakeShared<FJsonValueObject>(EntryObject));
    }

    TArray<TSharedPtr<FJsonValue>> ActiveSlotValues;
    for (const FROPActiveEquipmentSlot& ActiveSlot : InventoryManagerComponent->GetActiveSlots())
    {
        const TSharedRef<FJsonObject> ActiveSlotObject = MakeShared<FJsonObject>();
        ActiveSlotObject->SetStringField(TEXT("group"), ActiveSlot.GroupTag.ToString());
        ActiveSlotObject->SetStringField(TEXT("slot"), ActiveSlot.SlotTag.ToString());
        ActiveSlotValues.Add(MakeShared<FJsonValueObject>(ActiveSlotObject));
    }

    OutSaveData.Ergo = CurrencyManagerComponent->GetCurrency(ROPGameplayTags::Currency_Ergo);
    OutSaveData.Inventory = MakeShared<FJsonObject>();
    OutSaveData.Inventory->SetNumberField(TEXT("schema_version"), SchemaVersion);
    OutSaveData.Inventory->SetArrayField(TEXT("entries"), EntryValues);
    OutSaveData.Inventory->SetArrayField(TEXT("active_slots"), ActiveSlotValues);

    /* 강화 설정이 없으면 횟수를 알 수 없다 → 비워 두어 저장소의 값을 그대로 둔다 */
    OutSaveData.Growth.Reset();
    const UROPGrowthManagerComponent* GrowthManagerComponent = PlayerState.GetGrowthManagerComponent();
    if (GrowthManagerComponent && GrowthManagerComponent->GetGrowthData())
    {
        const TSharedRef<FJsonObject> Upgrades = MakeShared<FJsonObject>();
        for (const FROPGrowthStatEntry& Stat : GrowthManagerComponent->GetStats())
        {
            Upgrades->SetNumberField(Stat.StatTag.ToString(), Stat.Value - GrowthManagerComponent->GetInitialStat(Stat.StatTag));
        }

        OutSaveData.Growth = MakeShared<FJsonObject>();
        OutSaveData.Growth->SetNumberField(TEXT("schema_version"), GrowthSchemaVersion);
        OutSaveData.Growth->SetObjectField(TEXT("upgrades"), Upgrades);
    }
    else
    {
        UE_LOG(LogROPGame, Error, TEXT("[PlayerData] Growth is not saved : GrowthData is missing, Player[%s]"), *PlayerState.GetPlayerName());
    }

    return true;
}

bool FROPPlayerSaveConverter::Apply(const FROPPlayerSaveData& SaveData, AROPPlayerState& PlayerState, bool bRefill)
{
    UROPInventoryManagerComponent* InventoryManagerComponent = PlayerState.GetInventoryManagerComponent();
    UROPCurrencyManagerComponent* CurrencyManagerComponent = PlayerState.GetCurrencyManagerComponent();
    UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(&PlayerState);
    if (!PlayerState.HasAuthority() || !InventoryManagerComponent || !CurrencyManagerComponent || !ItemSubsystem || !SaveData.Inventory.IsValid())
    {
        return false;
    }

    /* 인벤토리를 되돌린 뒤에 잘못된 것을 알면 안 되므로 강화도 먼저 읽어 둔다 */
    TArray<FROPGrowthStatEntry> Upgrades;
    if (!ReadUpgrades(SaveData, Upgrades))
    {
        UE_LOG(LogROPGame, Error, TEXT("[PlayerData] Unreadable growth data : Player[%s]"), *PlayerState.GetPlayerName());
        return false;
    }

    int32 SavedVersion = 0;
    const TArray<TSharedPtr<FJsonValue>>* EntryValues = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* ActiveSlotValues = nullptr;
    if (!SaveData.Inventory->TryGetNumberField(TEXT("schema_version"), SavedVersion) || SavedVersion != SchemaVersion
        || !SaveData.Inventory->TryGetArrayField(TEXT("entries"), EntryValues)
        || !SaveData.Inventory->TryGetArrayField(TEXT("active_slots"), ActiveSlotValues))
    {
        UE_LOG(LogROPGame, Error, TEXT("[PlayerData] Unreadable inventory data : Player[%s], SchemaVersion[%d]"), *PlayerState.GetPlayerName(), SavedVersion);
        return false;
    }

    TArray<FROPInventoryEntry> Entries;
    TSet<FGuid> UsedEntryIds;
    for (const TSharedPtr<FJsonValue>& EntryValue : *EntryValues)
    {
        const TSharedPtr<FJsonObject>* EntryObject = nullptr;
        FString ItemName;
        FROPInventoryEntry Entry;
        if (!EntryValue.IsValid() || !EntryValue->TryGetObject(EntryObject)
            || !(*EntryObject)->TryGetStringField(TEXT("item_id"), ItemName)
            || !(*EntryObject)->TryGetNumberField(TEXT("quantity"), Entry.Quantity)
            || !(*EntryObject)->TryGetNumberField(TEXT("storage_quantity"), Entry.StorageQuantity))
        {
            UE_LOG(LogROPGame, Error, TEXT("[PlayerData] Unreadable inventory entry : Player[%s]"), *PlayerState.GetPlayerName());
            return false;
        }

        Entry.ItemId = UROPItemData::MakeItemId(FName(*ItemName));
        if (!ItemSubsystem->LoadItemDataSync(Entry.ItemId))
        {
            UE_LOG(LogROPGame, Error, TEXT("[PlayerData] Skipped unknown item : Player[%s], Item[%s], Quantity[%d], Storage[%d]"),
                *PlayerState.GetPlayerName(), *ItemName, Entry.Quantity, Entry.StorageQuantity);
            continue;
        }

        Entry.Quantity = FMath::Max(0, Entry.Quantity);
        Entry.StorageQuantity = FMath::Max(0, Entry.StorageQuantity);

        /* 항목 ID가 없거나 겹치면 새로 만든다 (장착 요청과 효과가 항목 ID로 구분된다) */
        FString EntryIdString;
        (*EntryObject)->TryGetStringField(TEXT("entry_id"), EntryIdString);
        if (!FGuid::Parse(EntryIdString, Entry.EntryId) || !Entry.EntryId.IsValid() || UsedEntryIds.Contains(Entry.EntryId))
        {
            Entry.EntryId = FGuid::NewGuid();
        }
        UsedEntryIds.Add(Entry.EntryId);

        FString SlotString;
        if ((*EntryObject)->TryGetStringField(TEXT("equipped_slot"), SlotString))
        {
            Entry.EquippedSlotTag = FGameplayTag::RequestGameplayTag(FName(*SlotString), false);
        }

        Entries.Add(MoveTemp(Entry));
    }

    /* 잘못된 활성 슬롯은 RestoreSavedInventory가 첫 슬롯으로 채운다 */
    TArray<FROPActiveEquipmentSlot> ActiveSlots;
    for (const TSharedPtr<FJsonValue>& ActiveSlotValue : *ActiveSlotValues)
    {
        const TSharedPtr<FJsonObject>* ActiveSlotObject = nullptr;
        FString GroupString;
        FString SlotString;
        if (ActiveSlotValue.IsValid() && ActiveSlotValue->TryGetObject(ActiveSlotObject)
            && (*ActiveSlotObject)->TryGetStringField(TEXT("group"), GroupString)
            && (*ActiveSlotObject)->TryGetStringField(TEXT("slot"), SlotString))
        {
            FROPActiveEquipmentSlot& ActiveSlot = ActiveSlots.AddDefaulted_GetRef();
            ActiveSlot.GroupTag = FGameplayTag::RequestGameplayTag(FName(*GroupString), false);
            ActiveSlot.SlotTag = FGameplayTag::RequestGameplayTag(FName(*SlotString), false);
        }
    }

    if (!InventoryManagerComponent->RestoreSavedInventory(Entries, ActiveSlots, bRefill))
    {
        return false;
    }

    CurrencyManagerComponent->RestoreCurrency(ROPGameplayTags::Currency_Ergo, SaveData.Ergo);
    if (UROPGrowthManagerComponent* GrowthManagerComponent = PlayerState.GetGrowthManagerComponent())
    {
        GrowthManagerComponent->RestoreUpgrades(Upgrades);
    }
    return true;
}

bool FROPPlayerSaveConverter::ReadUpgrades(const FROPPlayerSaveData& SaveData, TArray<FROPGrowthStatEntry>& OutUpgrades)
{
    if (!SaveData.Growth.IsValid())
    {
        return true;
    }

    int32 SavedVersion = 0;
    const TSharedPtr<FJsonObject>* UpgradeObject = nullptr;
    if (!SaveData.Growth->TryGetNumberField(TEXT("schema_version"), SavedVersion) || SavedVersion != GrowthSchemaVersion
        || !SaveData.Growth->TryGetObjectField(TEXT("upgrades"), UpgradeObject))
    {
        return false;
    }

    for (const auto& Field : (*UpgradeObject)->Values)
    {
        const FString StatName(Field.Key);
        FROPGrowthStatEntry Upgrade;
        /* TryGetNumber는 숫자가 아닌 글자도 0으로 읽으므로 종류부터 확인한다 */
        if (!Field.Value.IsValid() || Field.Value->Type != EJson::Number || !Field.Value->TryGetNumber(Upgrade.Value))
        {
            return false;
        }

        Upgrade.StatTag = FGameplayTag::RequestGameplayTag(FName(*StatName), false);
        if (!Upgrade.StatTag.IsValid())
        {
            UE_LOG(LogROPGame, Error, TEXT("[PlayerData] Skipped unknown stat : %s, Count[%d]"), *StatName, Upgrade.Value);
            continue;
        }

        OutUpgrades.Add(Upgrade);
    }

    return true;
}

#if !UE_BUILD_SHIPPING
/* 시험용 : 저장 변환 확인. 끝나면 원래 상태로 되돌린다 */
class FROPPlayerSaveConverterTest
{
public:
    static void Run(UWorld* World)
    {
        const AGameStateBase* GameState = World && World->GetNetMode() != NM_Client ? World->GetGameState() : nullptr;
        if (!GameState)
        {
            UE_LOG(LogROPGame, Warning, TEXT("[PlayerData] TestRoundTrip : server only"));
            return;
        }

        for (APlayerState* EachPlayerState : GameState->PlayerArray)
        {
            if (AROPPlayerState* PlayerState = Cast<AROPPlayerState>(EachPlayerState))
            {
                RunForPlayer(*PlayerState);
            }
        }
    }

private:
    static void RunForPlayer(AROPPlayerState& PlayerState)
    {
        const FString Original = CaptureToString(PlayerState);
        const FString OriginalState = DescribeState(PlayerState);
        UE_LOG(LogROPGame, Display, TEXT("[PlayerData] TestRoundTrip %s : %s"), *PlayerState.GetPlayerName(), *Original);

        /* 비운 뒤 되돌려야 복원이 실제로 일어난 것을 알 수 있다 */
        const bool bEmptied = ApplyFromString(TEXT("{\"ergo\":7,\"inventory\":{\"schema_version\":1,\"entries\":[],\"active_slots\":[]}}"), PlayerState);
        const FString EmptyState = DescribeState(PlayerState);
        const bool bCleared = bEmptied && PlayerState.GetInventoryManagerComponent()->GetEntries().IsEmpty() && CaptureToString(PlayerState) != Original;

        const bool bRestored = ApplyFromString(Original, PlayerState);
        const FString RestoredState = DescribeState(PlayerState);
        Report(TEXT("Clear"), bCleared, EmptyState);
        Report(TEXT("Restore data"), bRestored && CaptureToString(PlayerState) == Original, FString());
        Report(TEXT("Restore effects"), RestoredState == OriginalState, FString::Printf(TEXT("%s -> %s"), *OriginalState, *RestoredState));

        /* 읽을 수 없는 데이터는 상태를 바꾸지 않아야 한다 */
        const bool bRejected = !ApplyFromString(TEXT("{\"ergo\":7,\"inventory\":{\"schema_version\":999,\"entries\":[],\"active_slots\":[]}}"), PlayerState);
        const bool bRejectedEntry = !ApplyFromString(TEXT("{\"ergo\":7,\"inventory\":{\"schema_version\":1,\"entries\":[{\"item_id\":\"DA_RoseSword\"}],\"active_slots\":[]}}"), PlayerState);
        Report(TEXT("Reject unreadable"), bRejected && bRejectedEntry && CaptureToString(PlayerState) == Original, FString());

        /* 없는 아이템은 건너뛰고, 잘못된 장착 슬롯은 해제하고, 빠진 활성 슬롯은 채워야 한다 */
        const int32 GroupCount = PlayerState.GetInventoryManagerComponent()->GetActiveSlots().Num();
        const bool bRepaired = ApplyFromString(TEXT("{\"ergo\":7,\"inventory\":{\"schema_version\":1,\"entries\":["
            "{\"item_id\":\"DA_NoSuchItem\",\"quantity\":1,\"storage_quantity\":0},"
            "{\"item_id\":\"DA_RoseSword\",\"quantity\":1,\"storage_quantity\":0,\"equipped_slot\":\"No.Such.Slot\"}],"
            "\"active_slots\":[{\"group\":\"No.Such\",\"slot\":\"No.Such.Slot\"}]}}"), PlayerState);
        const TArray<FROPInventoryEntry>& Entries = PlayerState.GetInventoryManagerComponent()->GetEntries();
        Report(TEXT("Repair broken"), bRepaired && Entries.Num() == 1 && !Entries[0].IsEquipped()
            && PlayerState.GetInventoryManagerComponent()->GetActiveSlots().Num() == GroupCount, FString());

        /* 쓰다 남은 수량, 0개, 창고 수량, 에르고가 보충 없이 저장된 값 그대로 돌아와야 한다 */
        const bool bPartial = ApplyFromString(TEXT("{\"ergo\":1234,\"inventory\":{\"schema_version\":1,\"entries\":["
            "{\"item_id\":\"DA_PulseCell\",\"quantity\":2,\"storage_quantity\":0,\"equipped_slot\":\"Item.EquipmentSlots.QuickSlots.LowerSlots.1\"},"
            "{\"item_id\":\"DA_FableCatalyst\",\"quantity\":0,\"storage_quantity\":4}],\"active_slots\":[]}}"), PlayerState);
        const TArray<FROPInventoryEntry>& PartialEntries = PlayerState.GetInventoryManagerComponent()->GetEntries();
        Report(TEXT("Keep quantities"), bPartial && PartialEntries.Num() == 2
            && PartialEntries[0].Quantity == 2 && PartialEntries[0].IsEquipped()
            && PartialEntries[1].Quantity == 0 && PartialEntries[1].StorageQuantity == 4
            && PlayerState.GetCurrencyManagerComponent()->GetCurrency(ROPGameplayTags::Currency_Ergo) == 1234, FString());

        /* 강화 횟수가 시작 값에 더해지고, 없는 스탯은 건너뛰어야 한다 */
        const UROPGrowthManagerComponent* Growth = PlayerState.GetGrowthManagerComponent();
        const int32 InitialLevel = Growth->GetGrowthData() ? Growth->GetGrowthData()->InitialLevel : 0;
        const FGameplayTag Vitality = FGameplayTag::RequestGameplayTag(TEXT("Growth.Stat.Vitality"));
        const TCHAR* GrowthFormat = TEXT("{\"ergo\":7,\"inventory\":{\"schema_version\":1,\"entries\":[],\"active_slots\":[]},\"growth\":%s}");
        const bool bGrowth = ApplyFromString(FString(GrowthFormat).Replace(TEXT("%s"),
            TEXT("{\"schema_version\":1,\"upgrades\":{\"Growth.Stat.Vitality\":3,\"Growth.Stat.Technique\":2,\"Growth.Stat.NoSuch\":4}}")), PlayerState);
        Report(TEXT("Restore growth"), bGrowth && Growth->GetLevel() == InitialLevel + 5 && Growth->GetStat(Vitality) == Growth->GetInitialStat(Vitality) + 3,
            FString::Printf(TEXT("Level[%d]"), Growth->GetLevel()));

        const FString BeforeReject = CaptureToString(PlayerState);
        const bool bRejectedVersion = !ApplyFromString(FString(GrowthFormat).Replace(TEXT("%s"), TEXT("{\"schema_version\":99,\"upgrades\":{}}")), PlayerState);
        const bool bRejectedValue = !ApplyFromString(FString(GrowthFormat).Replace(TEXT("%s"), TEXT("{\"schema_version\":1,\"upgrades\":{\"Growth.Stat.Vitality\":\"x\"}}")), PlayerState);
        Report(TEXT("Reject growth"), bRejectedVersion && bRejectedValue && CaptureToString(PlayerState) == BeforeReject, FString());

        const bool bRestoredAgain = ApplyFromString(Original, PlayerState);
        Report(TEXT("Final state"), bRestoredAgain && CaptureToString(PlayerState) == Original && DescribeState(PlayerState) == OriginalState, FString());
    }

    static void Report(const TCHAR* Name, bool bPassed, const FString& Detail)
    {
        UE_LOG(LogROPGame, Display, TEXT("[PlayerData] TestRoundTrip %s : %s %s"), Name, bPassed ? TEXT("PASS") : TEXT("FAIL"), *Detail);
    }

    static FString CaptureToString(const AROPPlayerState& PlayerState)
    {
        FROPPlayerSaveData SaveData;
        if (!FROPPlayerSaveConverter::Capture(PlayerState, SaveData))
        {
            return FString();
        }

        const TSharedRef<FJsonObject> Row = MakeShared<FJsonObject>();
        Row->SetNumberField(TEXT("ergo"), SaveData.Ergo);
        Row->SetObjectField(TEXT("inventory"), SaveData.Inventory);
        if (SaveData.Growth.IsValid())
        {
            Row->SetObjectField(TEXT("growth"), SaveData.Growth);
        }

        FString Text;
        FJsonSerializer::Serialize(Row, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text));
        return Text;
    }

    static bool ApplyFromString(const FString& Text, AROPPlayerState& PlayerState)
    {
        TSharedPtr<FJsonObject> Row;
        const TSharedPtr<FJsonObject>* Inventory = nullptr;
        FROPPlayerSaveData SaveData;
        if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Row) || !Row.IsValid()
            || !Row->TryGetNumberField(TEXT("ergo"), SaveData.Ergo)
            || !Row->TryGetObjectField(TEXT("inventory"), Inventory))
        {
            return false;
        }

        const TSharedPtr<FJsonObject>* Growth = nullptr;
        if (Row->TryGetObjectField(TEXT("growth"), Growth))
        {
            SaveData.Growth = *Growth;
        }

        SaveData.Inventory = *Inventory;
        return FROPPlayerSaveConverter::Apply(SaveData, PlayerState, false);
    }

    /* 장착 효과(부여된 Ability, 적용 중인 GE)와 손에 든 무기 액터 */
    static FString DescribeState(const AROPPlayerState& PlayerState)
    {
        TArray<FString> AbilityNames;
        int32 EffectCount = 0;
        if (const UAbilitySystemComponent* AbilitySystemComponent = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&PlayerState))
        {
            for (const FGameplayAbilitySpec& Spec : AbilitySystemComponent->GetActivatableAbilities())
            {
                AbilityNames.Add(GetNameSafe(Spec.Ability));
            }
            EffectCount = AbilitySystemComponent->GetActiveEffects(FGameplayEffectQuery()).Num();
        }
        AbilityNames.Sort();

        const UROPEquipmentActorComponent* EquipmentActorComponent = PlayerState.GetPawn()
            ? UROPGameplayFunctionLibrary::GetEquipmentActorComponent(PlayerState.GetPawn()) : nullptr;
        const AActor* WeaponActor = EquipmentActorComponent
            ? EquipmentActorComponent->GetEquipmentActor(ROPGameplayTags::Item_EquipmentSlots_Weapons) : nullptr;

        return FString::Printf(TEXT("Abilities[%d:%08x] Effects[%d] Weapon[%s]"), AbilityNames.Num(),
            FCrc::StrCrc32(*FString::Join(AbilityNames, TEXT(","))), EffectCount, WeaponActor ? *WeaponActor->GetClass()->GetName() : TEXT("None"));
    }
};

static FAutoConsoleCommandWithWorld GROPPlayerDataTestRoundTripCommand(
    TEXT("ROP.PlayerData.TestRoundTrip"),
    TEXT("접속한 플레이어의 인벤토리, 에르고, 강화를 저장용 데이터로 꺼냈다가 되돌려 원래와 같은지 확인 (서버, 저장소는 쓰지 않음)"),
    FConsoleCommandWithWorldDelegate::CreateStatic(&FROPPlayerSaveConverterTest::Run));
#endif
