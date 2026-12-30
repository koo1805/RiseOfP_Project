// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPPeaceVolume.h"
#include <Character/Player/ROPPlayerCharacter.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <GameplayEffect.h>
#include <Components/BoxComponent.h>
#include <Components/CapsuleComponent.h>
#include <GameFramework/Controller.h>

AROPPeaceVolume::AROPPeaceVolume()
{
    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    checkf(SceneRoot, TEXT("[%s], Invalid SceneRoot"), LOG_CALLINFO);
    SetRootComponent(SceneRoot);

    ZoneBox = CreateDefaultSubobject<UBoxComponent>(TEXT("ZoneBox"));
    checkf(ZoneBox, TEXT("[%s], Invalid ZoneBox"), LOG_CALLINFO);
    ZoneBox->SetupAttachment(SceneRoot);
    ZoneBox->SetBoxExtent(FVector(300.f, 300.f, 200.f));
    ZoneBox->ShapeColor = FColor::Green;
    ZoneBox->SetCanEverAffectNavigation(false);
}

void AROPPeaceVolume::PostInitializeComponents()
{
    Super::PostInitializeComponents();

    /* 추가한 박스까지 전부 같은 충돌로 맞춘다 : 서버에서만 캐릭터 캡슐과 겹침을 보고, 클라이언트에서는 끈다 */
    const bool bDetectOverlap = GetNetMode() != NM_Client;

    TArray<UBoxComponent*> BoxComponents;
    GetComponents(BoxComponents);
    for (UBoxComponent* BoxComponent : BoxComponents)
    {
        BoxComponent->SetCollisionObjectType(ECC_WorldDynamic);
        BoxComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
        BoxComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
        BoxComponent->SetGenerateOverlapEvents(bDetectOverlap);
        BoxComponent->SetCollisionEnabled(bDetectOverlap ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);

        ZoneBoxes.Add(BoxComponent);
    }
}

void AROPPeaceVolume::BeginPlay()
{
    Super::BeginPlay();

    if (GetNetMode() == NM_Client)
    {
        return;
    }

    if (!PeaceEffectClass)
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Peace volume has no effect class : %s"), *GetName());
        return;
    }

    for (UBoxComponent* BoxComponent : ZoneBoxes)
    {
        BoxComponent->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::HandleZoneBeginOverlap);
        BoxComponent->OnComponentEndOverlap.AddDynamic(this, &ThisClass::HandleZoneEndOverlap);
    }

    /* 이미 구역 안에 있는 플레이어 */
    TArray<AActor*> OverlappingActors;
    GetOverlappingActors(OverlappingActors, AROPPlayerCharacter::StaticClass());
    for (AActor* OverlappingActor : OverlappingActors)
    {
        RefreshPlayer(Cast<AROPPlayerCharacter>(OverlappingActor));
    }
}

void AROPPeaceVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    for (UBoxComponent* BoxComponent : ZoneBoxes)
    {
        if (BoxComponent)
        {
            BoxComponent->OnComponentBeginOverlap.RemoveAll(this);
            BoxComponent->OnComponentEndOverlap.RemoveAll(this);
        }
    }

    for (FPeaceEntry& Entry : PlayersInside)
    {
        if (AROPPlayerCharacter* Player = Entry.Player.Get())
        {
            Player->ReceiveControllerChangedDelegate.RemoveDynamic(this, &ThisClass::HandlePlayerControllerChanged);
        }
        Entry.RemoveEffect();
    }
    PlayersInside.Empty();

    Super::EndPlay(EndPlayReason);
}

#pragma region [Member Functions]
void AROPPeaceVolume::HandleZoneBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
    RefreshPlayer(Cast<AROPPlayerCharacter>(OtherActor));
}

void AROPPeaceVolume::HandleZoneEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
    /* 다른 박스에 아직 겹쳐 있으면 그대로 둔다 */
    RefreshPlayer(Cast<AROPPlayerCharacter>(OtherActor));
}

void AROPPeaceVolume::HandlePlayerControllerChanged(APawn* Pawn, AController* OldController, AController* NewController)
{
    const int32 EntryIndex = FindEntryIndex(Cast<AROPPlayerCharacter>(Pawn));
    if (EntryIndex != INDEX_NONE)
    {
        ApplyPeace(PlayersInside[EntryIndex]);
    }
}

void AROPPeaceVolume::RefreshPlayer(AROPPlayerCharacter* Player)
{
    if (!Player)
    {
        return;
    }

    const int32 EntryIndex = FindEntryIndex(Player);
    const bool bInside = IsInsideZone(Player);
    if (bInside == (EntryIndex != INDEX_NONE))
    {
        return;
    }

    if (bInside)
    {
        FPeaceEntry& NewEntry = PlayersInside.AddDefaulted_GetRef();
        NewEntry.Player = Player;

        Player->ReceiveControllerChangedDelegate.AddUniqueDynamic(this, &ThisClass::HandlePlayerControllerChanged);
        ApplyPeace(NewEntry);
    }
    else
    {
        Player->ReceiveControllerChangedDelegate.RemoveDynamic(this, &ThisClass::HandlePlayerControllerChanged);

        PlayersInside[EntryIndex].RemoveEffect();
        PlayersInside.RemoveAt(EntryIndex);
    }

    ROP_LOG(LogROPGame, Log, TEXT("Peace volume %s : Player[%s] Volume[%s]"), bInside ? TEXT("entered") : TEXT("left"), *Player->GetName(), *GetName());
}

bool AROPPeaceVolume::IsInsideZone(const AROPPlayerCharacter* Player) const
{
    /* 캡슐만 본다 (캐릭터의 다른 컴포넌트가 걸쳐 있는 것은 세지 않는다) */
    const UCapsuleComponent* Capsule = Player->GetCapsuleComponent();
    for (const UBoxComponent* BoxComponent : ZoneBoxes)
    {
        if (BoxComponent && BoxComponent->IsOverlappingComponent(Capsule))
        {
            return true;
        }
    }

    return false;
}

int32 AROPPeaceVolume::FindEntryIndex(const AROPPlayerCharacter* Player) const
{
    if (!Player)
    {
        return INDEX_NONE;
    }

    return PlayersInside.IndexOfByPredicate([Player](const FPeaceEntry& Entry)
    {
        return Entry.Player.Get() == Player;
    });
}

void AROPPeaceVolume::ApplyPeace(FPeaceEntry& Entry)
{
    /* 아직 조종자가 없으면 null이다. 정해지면 HandlePlayerControllerChanged에서 다시 온다 */
    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Entry.Player.Get());
    if (Entry.AbilitySystemComponent.Get() == ASC)
    {
        return;
    }

    Entry.RemoveEffect();

    if (ASC)
    {
        Entry.AbilitySystemComponent = ASC;
        Entry.EffectHandle = ASC->ApplyGameplayEffectToSelf(PeaceEffectClass->GetDefaultObject<UGameplayEffect>(), 1.f, ASC->MakeEffectContext());
    }
}

void AROPPeaceVolume::FPeaceEntry::RemoveEffect()
{
    UAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
    if (ASC && EffectHandle.IsValid())
    {
        ASC->RemoveActiveGameplayEffect(EffectHandle);
    }

    AbilitySystemComponent.Reset();
    EffectHandle.Invalidate();
}
#pragma endregion
