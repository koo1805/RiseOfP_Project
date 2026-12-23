// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPItemDropComponent.h"
#include <GameFramework/Actor.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Item/Data/ROPItemDropData.h>
#include <Game/Mode/ROPGameModeBase.h>

UROPItemDropComponent::UROPItemDropComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UROPItemDropComponent::DropItems()
{
    const AActor* Owner = GetOwner();
    if (!Owner || !Owner->HasAuthority() || !DropTable)
    {
        return;
    }

    TArray<FROPDropItem> DirectItems;
    TArray<FROPDropItem> PickupItems;
    DropTable->RollDrops(DirectItems, PickupItems);

    UE_LOG(LogROPItem, Log, TEXT("[Drop] %s : Direct %d, Pickup %d"), *Owner->GetName(), DirectItems.Num(), PickupItems.Num());

    for (const FROPDropItem& Item : DirectItems)
    {
        UE_LOG(LogROPItem, Log, TEXT("[Drop]   Direct %s x%d"), *Item.ItemId.ToString(), Item.Quantity);
    }

    for (const FROPDropItem& Item : PickupItems)
    {
        UE_LOG(LogROPItem, Log, TEXT("[Drop]   Pickup %s x%d"), *Item.ItemId.ToString(), Item.Quantity);
    }

    /* 직접 지급 : 접속 중인 전원의 인벤토리로 */
    if (!DirectItems.IsEmpty())
    {
        if (AROPGameModeBase* GameMode = GetWorld()->GetAuthGameMode<AROPGameModeBase>())
        {
            GameMode->GrantItemsToAllPlayers(DirectItems);
        }
    }
    // TODO 5단계 : PickupItems를 담은 픽업 스폰
}