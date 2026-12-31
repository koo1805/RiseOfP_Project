// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPItemSubsystem.h"
#include <Engine/AssetManager.h>
#include <Engine/Engine.h>
#include <Engine/GameInstance.h>
#include <Engine/StreamableManager.h>
#include <Engine/World.h>
#include <Item/Data/ROPItemData.h>
#include <GlobalDefines/ROPLogDefines.h>

void UROPItemSubsystem::Deinitialize()
{
    ReleaseAll();

    Super::Deinitialize();
}

UROPItemSubsystem* UROPItemSubsystem::Get(const UObject* WorldContextObject)
{
    if (!GEngine)
    {
        return nullptr;
    }

    const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
    if (!World)
    {
        return nullptr;
    }

    const UGameInstance* GameInstance = World->GetGameInstance();
    return GameInstance ? GameInstance->GetSubsystem<UROPItemSubsystem>() : nullptr;
}

const UROPItemData* UROPItemSubsystem::GetItemData(const FPrimaryAssetId& ItemId) const
{
    if (!ItemId.IsValid())
    {
        return nullptr;
    }

    const UAssetManager* AssetManager = UAssetManager::GetIfInitialized();
    if (!AssetManager)
    {
        return nullptr;
    }

    /* 메모리에 올라와 있는 경우에만 반환 (여기서 로드하지 않는다) */
    return AssetManager->GetPrimaryAssetObject<UROPItemData>(ItemId);
}

bool UROPItemSubsystem::IsItemDataLoaded(const FPrimaryAssetId& ItemId) const
{
    return GetItemData(ItemId) != nullptr;
}

void UROPItemSubsystem::RequestItemData(const FPrimaryAssetId& ItemId, FROPOnItemDataLoaded OnLoaded)
{
    if (!IsRegisteredItemId(ItemId))
    {
        UE_LOG(LogROPItem, Error, TEXT("[%s] Unregistered ItemId : %s"), ANSI_TO_TCHAR(__FUNCTION__), *ItemId.ToString());
        OnLoaded.ExecuteIfBound(ItemId, nullptr);
        return;
    }

    /* 이미 로드됨 → 즉시 콜백 */
    if (const UROPItemData* LoadedItemData = GetItemData(ItemId))
    {
        RequestedItemIds.Add(ItemId);
        KeepItemDataLoaded(ItemId);
        OnLoaded.ExecuteIfBound(ItemId, LoadedItemData);
        return;
    }

    /* 같은 아이템을 이미 로드 중 → 콜백만 추가 */
    if (TArray<FROPOnItemDataLoaded>* Callbacks = PendingCallbacks.Find(ItemId))
    {
        Callbacks->Add(MoveTemp(OnLoaded));
        return;
    }

    PendingCallbacks.Add(ItemId).Add(MoveTemp(OnLoaded));
    RequestedItemIds.Add(ItemId);

    /* 로드된 에셋은 UnloadPrimaryAsset을 부를 때까지 Asset Manager가 잡고 있는다 */
    UAssetManager::Get().LoadPrimaryAsset(ItemId, TArray<FName>(),
        FStreamableDelegate::CreateUObject(this, &ThisClass::OnItemDataLoadCompleted, ItemId));
}

const UROPItemData* UROPItemSubsystem::LoadItemDataSync(const FPrimaryAssetId& ItemId)
{
    if (!IsRegisteredItemId(ItemId))
    {
        UE_LOG(LogROPItem, Error, TEXT("[%s] Unregistered ItemId : %s"), ANSI_TO_TCHAR(__FUNCTION__), *ItemId.ToString());
        return nullptr;
    }

    RequestedItemIds.Add(ItemId);

    if (const UROPItemData* LoadedItemData = GetItemData(ItemId))
    {
        KeepItemDataLoaded(ItemId);
        return LoadedItemData;
    }

    const TSharedPtr<FStreamableHandle> Handle = UAssetManager::Get().LoadPrimaryAsset(ItemId);
    if (Handle.IsValid())
    {
        Handle->WaitUntilComplete();
    }

    const UROPItemData* LoadedItemData = GetItemData(ItemId);
    if (!LoadedItemData)
    {
        UE_LOG(LogROPItem, Error, TEXT("[%s] Load Fail : %s"), ANSI_TO_TCHAR(__FUNCTION__), *ItemId.ToString());
    }

    return LoadedItemData;
}

void UROPItemSubsystem::ReleaseAll()
{
    /* 대기 중인 콜백은 부르지 않고 버린다 */
    PendingCallbacks.Reset();

    if (RequestedItemIds.IsEmpty())
    {
        return;
    }

    if (UAssetManager* AssetManager = UAssetManager::GetIfInitialized())
    {
        AssetManager->UnloadPrimaryAssets(RequestedItemIds.Array());
    }

    RequestedItemIds.Reset();
}

bool UROPItemSubsystem::IsRegisteredItemId(const FPrimaryAssetId& ItemId) const
{
    if (!ItemId.IsValid())
    {
        return false;
    }

    const UAssetManager* AssetManager = UAssetManager::GetIfInitialized();
    return AssetManager && AssetManager->GetPrimaryAssetPath(ItemId).IsValid();
}

void UROPItemSubsystem::KeepItemDataLoaded(const FPrimaryAssetId& ItemId) const
{
    /* 이미 잡고 있거나 로드 중 */
    UAssetManager& AssetManager = UAssetManager::Get();
    if (AssetManager.GetPrimaryAssetHandle(ItemId).IsValid())
    {
        return;
    }

    /* 메모리에 있으므로 디스크에서 다시 읽지 않고 핸들만 만든다 */
    AssetManager.LoadPrimaryAsset(ItemId);
}

void UROPItemSubsystem::OnItemDataLoadCompleted(FPrimaryAssetId ItemId)
{
    /* ReleaseAll 이후에 도착한 완료 통지는 무시 */
    TArray<FROPOnItemDataLoaded> Callbacks;
    if (!PendingCallbacks.RemoveAndCopyValue(ItemId, Callbacks))
    {
        return;
    }

    const UROPItemData* LoadedItemData = GetItemData(ItemId);
    if (!LoadedItemData)
    {
        UE_LOG(LogROPItem, Error, TEXT("[%s] Load Fail : %s"), ANSI_TO_TCHAR(__FUNCTION__), *ItemId.ToString());
    }

    for (const FROPOnItemDataLoaded& Callback : Callbacks)
    {
        Callback.ExecuteIfBound(ItemId, LoadedItemData);
    }
}
