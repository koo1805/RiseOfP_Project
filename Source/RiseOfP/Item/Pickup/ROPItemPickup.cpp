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
    /* 줍는 중이면 선점한 본인만 유효하다 (서버가 지급 직전에 다시 검사할 때 통과해야 한다).
       Claimer는 서버에만 있으므로 클라이언트에서는 모두 불가능으로 본다 */
    if (bClaimed && (!Interactor || Claimer.Get() != Interactor))
    {
        return FGameplayTag();
    }

    /* 아이템 목록은 클라이언트에 없으므로 여기서 비었는지 보지 않는다 */
    return ROPGameplayTags::Event_Interact_ItemPickup;
}

void AROPItemPickup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME_CONDITION(AROPItemPickup, DropServerTime, COND_InitialOnly);
    DOREPLIFETIME(AROPItemPickup, bClaimed);
}

void AROPItemPickup::Destroyed()
{
    /* 선점될 때 이미 재생했으면 건너뛴다 */
    if (!bClaimed)
    {
        PlayEndEffect();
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

    SpawnAttachedEffect(StartEffect);
    
    FTimerHandle LoopTimerHandle;
    GetWorldTimerManager().SetTimer(LoopTimerHandle, this, &ThisClass::PlayLoopEffect, LoopStartDelay, false);
}

bool AROPItemPickup::TryClaim(AActor* Interactor)
{
    if (!HasAuthority() || IsActorBeingDestroyed() || bClaimed || !IsValid(Interactor))
    {
        return false;
    }
    
    /* 받을 수 있는 아이템이 없으면 선점하지 않는다 → 픽업이 사라지지 않는다 (아이템 습득 전 습득 가능 여부 먼저 검사) */
    const UROPInventoryManagerComponent* Inventory = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(Interactor);
    if (!Inventory || !Inventory->CanGrantAnyItem(Items))
    {
        UE_LOG(LogROPItem, Log, TEXT("[Drop] %s : %s가 받을 수 있는 아이템이 없어 선점하지 않는다"), *GetName(), *GetNameSafe(Interactor));
        return false;
    }

    Claimer = Interactor;
    Interactor->OnDestroyed.AddUniqueDynamic(this, &ThisClass::HandleClaimerDestroyed);

    bClaimed = true;
    OnRep_Claimed(); // 서버에서는 자동으로 불리지 않는다
    ForceNetUpdate();
    return true;
}

void AROPItemPickup::ReleaseClaim(const AActor* Interactor)
{
    if (!HasAuthority() || IsActorBeingDestroyed() || !bClaimed || Claimer.Get() != Interactor)
    {
        return;
    }

    if (AActor* ClaimerActor = Claimer.Get())
    {
        ClaimerActor->OnDestroyed.RemoveDynamic(this, &ThisClass::HandleClaimerDestroyed);
    }
    Claimer.Reset();

    bClaimed = false;
    OnRep_Claimed();
    ForceNetUpdate();
}

bool AROPItemPickup::TryGiveItems(const AActor* Interactor)
{
    /* 선점한 플레이어에게만 준다 */
    if (!HasAuthority() || IsActorBeingDestroyed() || !Interactor || Claimer.Get() != Interactor)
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

void AROPItemPickup::OnRep_Claimed()
{
    /* SetActorHiddenInGame은 쓰지 않는다 : 루트에 콜리전이 없는 숨긴 액터는 네트워크 관련성에서 빠진다 */
    SceneRoot->SetVisibility(!bClaimed, true);
    InteractableComponent->SetInteractionEnabled(!bClaimed);

    /* 늦게 접속해 이미 선점된 상태로 받은 경우에는 재생하지 않는다 */
    if (bClaimed && HasActorBegunPlay())
    {
        PlayEndEffect();
    }
}

void AROPItemPickup::HandleClaimerDestroyed(AActor* DestroyedActor)
{
    ReleaseClaim(DestroyedActor);
}

void AROPItemPickup::PlayLoopEffect()
{
    SpawnAttachedEffect(LoopEffect);
}

void AROPItemPickup::PlayEndEffect() const
{
    /* 액터와 함께 사라지지 않도록 붙이지 않고 월드에 스폰한다 */
    const UWorld* World = GetWorld();
    if (EndEffect && World && World->IsGameWorld() && GetNetMode() != NM_DedicatedServer)
    {
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, EndEffect, GetActorLocation());
    }
}

void AROPItemPickup::SpawnAttachedEffect(UNiagaraSystem* Effect) const
{
    if (!Effect)
    {
        return;
    }

    UNiagaraComponent* EffectComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(Effect, SceneRoot, NAME_None,
        FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);

    /* 선점된 동안 타이머로 LoopEffect가 시작돼도 보이지 않게 한다 */
    if (EffectComponent && bClaimed)
    {
        EffectComponent->SetVisibility(false);
    }
}
