// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPItemPickup.h"
#include <Character/Components/ROPInteractableComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Item/Components/ROPInventoryManagerComponent.h>

#include "NiagaraFunctionLibrary.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

AROPItemPickup::AROPItemPickup()
{
    bReplicates = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    checkf(SceneRoot, TEXT("[%s], Invalid SceneRoot"), LOG_CALLINFO);
    SetRootComponent(SceneRoot);

    InteractableComponent = CreateDefaultSubobject<UROPInteractableComponent>(TEXT("InteractableComponent"));
    checkf(InteractableComponent, TEXT("[%s], Invalid InteractableComponent"), LOG_CALLINFO);
    InteractableComponent->SetupAttachment(SceneRoot);
}

FGameplayTag AROPItemPickup::GetInteractionEventTag(const AActor* Interactor) const
{
    /* 아이템 목록은 클라이언트에 없으므로 여기서 비었는지 보지 않는다 */
    return ROPGameplayTags::Event_Interact_ItemPickup;
}

void AROPItemPickup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME_CONDITION(AROPItemPickup, DropServerTime, COND_InitialOnly);
}

void AROPItemPickup::Destroyed()
{
    /* 액터와 함께 사라지지 않도록 붙이지 않고 월드에 스폰한다 */
    const UWorld* World = GetWorld();
    if (EndEffect && World && World->IsGameWorld() && GetNetMode() != NM_DedicatedServer)
    {
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, EndEffect, GetActorLocation());
    }

    Super::Destroyed();

}

void AROPItemPickup::BeginPlay()
{
    Super::BeginPlay();

    const AGameStateBase* GameState = GetWorld()->GetGameState();
    const float ServerTime = GameState ? static_cast<float>(GameState->GetServerWorldTimeSeconds()) : 0.f;

    if (HasAuthority())
    {
        DropServerTime = ServerTime;
    }

    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    /* 떨어진 지 오래된 픽업(늦은 접속, 멀리서 접근)은 바로 Loop */
    const bool bJustDropped = ServerTime - DropServerTime < LoopStartDelay;
    if (!StartEffect || !bJustDropped)
    {
        PlayLoopEffect();
        return;
    }

    UNiagaraFunctionLibrary::SpawnSystemAttached(StartEffect, SceneRoot, NAME_None,
        FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);

    FTimerHandle LoopTimerHandle;
    GetWorldTimerManager().SetTimer(LoopTimerHandle, this, &ThisClass::PlayLoopEffect, LoopStartDelay, false);
}

bool AROPItemPickup::TryGiveItems(const AActor* Interactor)
{
    /* 이미 다른 플레이어가 주워 없어지는 중이면 주지 않는다 */
    if (!HasAuthority() || IsActorBeingDestroyed())
    {
        return false;
    }

    UROPInventoryManagerComponent* Inventory = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(Interactor);
    if (!Inventory || !Inventory->GrantItems(Items))
    {
        UE_LOG(LogROPItem, Log, TEXT("[Drop] %s : %s가 받을 수 있는 아이템이 없어 픽업을 남긴다"), *GetName(), *GetNameSafe(Interactor));
        return false;
    }

    UE_LOG(LogROPItem, Log, TEXT("[Drop] %s : %s가 주웠다"), *GetName(), *GetNameSafe(Interactor));
    Destroy();
    return true;
}

void AROPItemPickup::PlayLoopEffect()
{
    if (LoopEffect)
    {
        UNiagaraFunctionLibrary::SpawnSystemAttached(LoopEffect, SceneRoot, NAME_None,
            FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
    }
}
