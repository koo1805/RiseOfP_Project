// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPItemDropComponent.h"
#include <GameFramework/Actor.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPCollisionDefines.h>
#include <Item/Data/ROPItemDropData.h>
#include <Game/Mode/ROPGameModeBase.h>
#include <Item/Pickup/ROPItemPickup.h>

UROPItemDropComponent::UROPItemDropComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UROPItemDropComponent::DropItems()
{
    const AActor* Owner = GetOwner();
    if (!Owner || !Owner->HasAuthority())
    {
        return;
    }

    DropItemsAt(FindGroundLocation());
}

void UROPItemDropComponent::DropItemsAt(const FVector& SpawnLocation)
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

    if (!PickupItems.IsEmpty())
    {
        SpawnPickup(PickupItems, SpawnLocation);
    }
}

FVector UROPItemDropComponent::FindGroundLocation() const
{
    const AActor* Owner = GetOwner();
    const UWorld* World = GetWorld();
    if (!Owner || !World)
    {
        return FVector::ZeroVector;
    }

    /* 발 IK 채널로 바닥을 찾는다 (캐릭터·트리거·보이지 않는 벽은 무시된다) */
    constexpr float TraceDistance = 1000.f;
    const FVector Start = Owner->GetActorLocation();
    const FVector End = Start - FVector(0.f, 0.f, TraceDistance);

    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ROPItemDrop), false, Owner);
    FHitResult Hit;
    const bool bHit = World->LineTraceSingleByChannel(Hit, Start, End, ROPCollision::LIK, QueryParams);
    return bHit ? FVector(Hit.ImpactPoint) : Start;
}


void UROPItemDropComponent::SpawnPickup(const TArray<FROPDropItem>& Items, const FVector& SpawnLocation) const
{
    const AActor* Owner = GetOwner();
    UWorld* World = GetWorld();
    if (!Owner || !World)
    {
        return;
    }

    if (!PickupClass)
    {
        UE_LOG(LogROPItem, Warning, TEXT("[Drop] %s : PickupClass가 없어 픽업을 떨어뜨리지 못했다"), *Owner->GetName());
        return;
    }

    /* 몬스터가 사라져도 남도록 Owner는 지정하지 않는다 */
    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    if (AROPItemPickup* Pickup = World->SpawnActor<AROPItemPickup>(PickupClass, SpawnLocation, FRotator::ZeroRotator, SpawnParams))
    {
        Pickup->SetItems(Items);
    }
}
