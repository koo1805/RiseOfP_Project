// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPTreasureChest.h"
#include <Animation/AnimSequence.h>
#include <Components/SkeletalMeshComponent.h>
#include <GameFramework/GameStateBase.h>
#include <Net/UnrealNetwork.h>
#include <Character/Components/ROPInteractableComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Item/Components/ROPItemDropComponent.h>

#include "Components/ArrowComponent.h"

AROPTreasureChest::AROPTreasureChest()
{
    bReplicates = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    checkf(SceneRoot, TEXT("[%s], Invalid SceneRoot"), LOG_CALLINFO);
    SetRootComponent(SceneRoot);

    InteractableComponent = CreateDefaultSubobject<UROPInteractableComponent>(TEXT("InteractableComponent"));
    checkf(InteractableComponent, TEXT("[%s], Invalid InteractableComponent"), LOG_CALLINFO);
    InteractableComponent->SetupAttachment(SceneRoot);
    
    /* 원작 상자가 아이템 이펙트를 두는 높이 */
    ItemSpawnPoint = CreateDefaultSubobject<USceneComponent>(TEXT("ItemSpawnPoint"));
    checkf(ItemSpawnPoint, TEXT("[%s], Invalid ItemSpawnPoint"), LOG_CALLINFO);
    ItemSpawnPoint->SetupAttachment(SceneRoot);
    ItemSpawnPoint->SetRelativeLocation(FVector(0.f, 0.f, 30.f));
    
    StandPoint = CreateDefaultSubobject<UArrowComponent>(TEXT("StandPoint"));
    checkf(StandPoint, TEXT("[%s], Invalid StandPoint"), LOG_CALLINFO);
    StandPoint->SetupAttachment(SceneRoot);
    StandPoint->SetRelativeLocation(FVector(77.f, 0.f, 0.f));
    StandPoint->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
    StandPoint->SetHiddenInGame(true);

    ItemDropComponent = CreateDefaultSubobject<UROPItemDropComponent>(TEXT("ItemDropComponent"));
    checkf(ItemDropComponent, TEXT("[%s], Invalid ItemDropComponent"), LOG_CALLINFO);
}

#pragma region [IROPInteractableInterface]
FGameplayTag AROPTreasureChest::GetInteractionEventTag(const AActor* Interactor) const
{
    switch (ChestState)
    {
    case EROPTreasureChestState::Closed:
        return IsInFront(Interactor)
            ? FGameplayTag(ROPGameplayTags::Event_Interact_TreasureChest)
            : FGameplayTag();

    case EROPTreasureChestState::Opening:
        /* 선점한 본인만 유효하다 (서버가 열기 직전에 다시 검사할 때 통과해야 한다).
           Claimer는 서버에만 있으므로 클라이언트에서는 모두 불가능으로 본다 */
        return Interactor && Claimer.Get() == Interactor
            ? FGameplayTag(ROPGameplayTags::Event_Interact_TreasureChest)
            : FGameplayTag();

    default:
        return FGameplayTag();
    }
}

FVector AROPTreasureChest::GetInteractionLocation() const
{
    return InteractableComponent->GetComponentLocation();
}

float AROPTreasureChest::GetInteractionRadius() const
{
    return InteractableComponent->GetScaledSphereRadius();
}
#pragma endregion

#pragma region [Parent Functions Override]
void AROPTreasureChest::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AROPTreasureChest, ChestState);
    DOREPLIFETIME(AROPTreasureChest, OpenServerTime);
}

void AROPTreasureChest::PostInitializeComponents()
{
    Super::PostInitializeComponents();

    ChestMesh = FindComponentByClass<USkeletalMeshComponent>();
}
#pragma endregion

#pragma region [Member Functions]
bool AROPTreasureChest::TryClaim(AActor* Interactor)
{
    if (!HasAuthority() || IsActorBeingDestroyed() || !IsValid(Interactor)
        || ChestState != EROPTreasureChestState::Closed)
    {
        return false;
    }

    Claimer = Interactor;
    Interactor->OnDestroyed.AddUniqueDynamic(this, &ThisClass::HandleClaimerDestroyed);

    SetChestState(EROPTreasureChestState::Opening);
    return true;
}

void AROPTreasureChest::ReleaseClaim(const AActor* Interactor)
{
    if (!HasAuthority() || IsActorBeingDestroyed() || !Interactor
        || ChestState != EROPTreasureChestState::Opening || Claimer.Get() != Interactor)
    {
        return;
    }

    ClearClaimer();
    SetChestState(EROPTreasureChestState::Closed);
}

bool AROPTreasureChest::TryOpen(const AActor* Interactor)
{
    if (!HasAuthority() || IsActorBeingDestroyed() || !Interactor
        || ChestState != EROPTreasureChestState::Opening || Claimer.Get() != Interactor)
    {
        return false;
    }

    ClearClaimer();

    /* 상태보다 먼저 정한다 (SetChestState가 부르는 OnRep에서 쓴다) */
    const AGameStateBase* GameState = GetWorld()->GetGameState();
    OpenServerTime = GameState ? static_cast<float>(GameState->GetServerWorldTimeSeconds()) : 0.f;

    SetChestState(EROPTreasureChestState::Opened);
    
    /* 열림은 한 번뿐이므로 드랍도 한 번만 일어난다 */
    ItemDropComponent->DropItemsAt(ItemSpawnPoint->GetComponentLocation());

    UE_LOG(LogROPItem, Log, TEXT("[Chest] %s : %s가 열었다"), *GetName(), *GetNameSafe(Interactor));
    return true;
}

FTransform AROPTreasureChest::GetStandTransform() const
{
    return StandPoint->GetComponentTransform();
}

void AROPTreasureChest::SetChestState(EROPTreasureChestState NewState)
{
    ChestState = NewState;
    OnRep_ChestState(); // 서버에서는 자동으로 불리지 않는다
    ForceNetUpdate();
}

void AROPTreasureChest::ClearClaimer()
{
    if (AActor* ClaimerActor = Claimer.Get())
    {
        ClaimerActor->OnDestroyed.RemoveDynamic(this, &ThisClass::HandleClaimerDestroyed);
    }
    Claimer.Reset();
}

bool AROPTreasureChest::IsInFront(const AActor* Interactor) const
{
    if (!Interactor)
    {
        return false;
    }

    const FVector Front = -StandPoint->GetForwardVector().GetSafeNormal2D();
    const FVector ToInteractor = (Interactor->GetActorLocation() - GetInteractionLocation()).GetSafeNormal2D();

    /* 서버가 보는 원격 플레이어는 지연만큼 위치가 다를 수 있어 조금 더 허용한다 */
    const APawn* InteractorPawn = Cast<APawn>(Interactor);
    const bool bRemoteOnServer = HasAuthority() && InteractorPawn && !InteractorPawn->IsLocallyControlled();
    const float AllowedAngle = FMath::Min(OpenHalfAngle + (bRemoteOnServer ? 15.f : 0.f), 180.f);

    return FVector::DotProduct(Front, ToInteractor) >= FMath::Cos(FMath::DegreesToRadians(AllowedAngle));
}

void AROPTreasureChest::OnRep_ChestState()
{
    /* 닫혀 있을 때만 상호작용 대상이 된다 (안내 문구도 함께 사라진다) */
    InteractableComponent->SetInteractionEnabled(ChestState == EROPTreasureChestState::Closed);

    if (ChestState == EROPTreasureChestState::Opened)
    {
        PlayOpenAnimation();
    }
}

void AROPTreasureChest::HandleClaimerDestroyed(AActor* DestroyedActor)
{
    ReleaseClaim(DestroyedActor);
}

void AROPTreasureChest::PlayOpenAnimation() const
{
    if (!ChestMesh || !OpenAnimation)
    {
        UE_LOG(LogROPItem, Warning, TEXT("[Chest] %s : 상자 메시나 OpenAnimation이 없어 뚜껑을 열지 못했다"), *GetName());
        return;
    }

    const float AnimationLength = OpenAnimation->GetPlayLength();

    /* GameState가 아직 없으면 접속 직후이므로 이미 열린 상자로 본다 */
    float StartPosition = AnimationLength;
    if (const AGameStateBase* GameState = GetWorld()->GetGameState())
    {
        /* 지난 시간에 에셋의 배속(Rate Scale)을 곱해야 다른 플레이어가 보는 뚜껑 위치와 맞는다 */
        const float Elapsed = FMath::Max(0.f, static_cast<float>(GameState->GetServerWorldTimeSeconds()) - OpenServerTime);
        StartPosition = FMath::Min(OpenAnimationStartTime + Elapsed * OpenAnimation->RateScale, AnimationLength);
    }

    /* 반복하지 않으므로 끝나면 마지막 자세(열린 모습)로 멈춘다 */
    ChestMesh->PlayAnimation(OpenAnimation, false);
    ChestMesh->SetPosition(StartPosition, false);
}
#pragma endregion