// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPPlayerState.h"
#include <AbilitySystem/Component/ROPAbilitySystemComponent.h>
#include <Item/Components/ROPInventoryManagerComponent.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>
#include <Player/Controller/ROPPlayerController.h>
#include <Data/Abilities/AbilitySet/ROPAbilitySet.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Net/UnrealNetwork.h>

#include "Player/Currency/ROPCurrencyManagerComponent.h"
#include "Player/Growth/ROPGrowthManagerComponent.h"

AROPPlayerState::AROPPlayerState()
{
    //플레이어 캐릭터의 경우 플레이어 상태 내에 AbilitySystemComponent를 생성한다. 
    //게임 진행 종류에 따라 플레이어의 캐릭터(Avatar)는 여러번 바뀔수가 있으며, 이 때 상태 정보등을 공유하기 위해 여기에 생성한다.
    //플레이어 캐릭터의 경우 네트워크를 통해 서버와 연결되므로(AutonomousProxy) Mixed를 설정한다.
    AbilitySystemComponent = CreateDefaultSubobject<UROPAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
    AbilitySystemComponent->SetIsReplicated(true);
    AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

    //AttributeSet은 AbilitySystemComponent의 소유 액터(PlayerState)에 서브오브젝트로 만들면 자동으로 등록된다.
    AttributeSetCommon = CreateDefaultSubobject<UROPAttributeSetCommon>(TEXT("AttributeSetCommon"));
    AttributeSetPlayer = CreateDefaultSubobject<UROPAttributeSetPlayer>(TEXT("AttributeSetPlayer"));

    /* 플레이어 인벤토리 컴포넌트 생성 */
    InventoryManagerComponent = CreateDefaultSubobject<UROPInventoryManagerComponent>(TEXT("InventoryManagerComponent"));
    
    /* 플레이어 재화 컴포넌트 생성 */
    CurrencyManagerComponent = CreateDefaultSubobject<UROPCurrencyManagerComponent>(TEXT("CurrencyManagerComponent"));
    
    /* 플레이어 강화 컴포넌트 생성 */
    GrowthManagerComponent = CreateDefaultSubobject<UROPGrowthManagerComponent>(TEXT("GrowthManagerComponent"));

    //해당 Actor의 초당 리플리케이션 횟수
    //PlayerState의 기본 넷 업데이트 빈도는 1로 설정되어 있기때문에 
    //PlayerState에 AbilitySystemComponet와 AttributeSet를 사용하기위해 업데이트 주기를 다음과 같이 설정
    SetNetUpdateFrequency(100.f);

    bBindingAbilityInput = false;
    bGrantedInitialAbilitySet = false;
}

UAbilitySystemComponent* AROPPlayerState::GetAbilitySystemComponent() const
{
    return AbilitySystemComponent;
}

void AROPPlayerState::PostInitializeComponents()
{
    Super::PostInitializeComponents();

    //에디터가 아닌 실제 인게임에서만 호출되는 로직 실행
    if (GetWorld() && GetWorld()->IsGameWorld())
    {
        /* Pawn 변경에 대한 이벤트 델리게이트 바인딩 */
        OnPawnSet.AddUniqueDynamic(this, &ThisClass::OnHandlePawnSet);

        /* Server - 인벤토리의 활성 아이템 변경 이벤트를 받아 플레이어 캐릭터의 장비 액터를 갱신한다 */
        if (HasAuthority() && InventoryManagerComponent)
        {
            InventoryManagerComponent->OnActiveEquipmentItemChanged.AddUObject(this, &ThisClass::OnHandleActiveEquipmentItemChanged);
        }

        /* Server - 기절·사망 태그로 생존 상태를 정해 모든 클라이언트에 복제 (태그 자체는 다른 클라이언트로 오지 않는다) */
        if (HasAuthority())
        {
            BindLifeStateTags();
        }

        if (APawn* CurrentPawn = GetPawn())
        {
            OnHandlePawnSet(this, CurrentPawn, nullptr);
        }
    }
}

void AROPPlayerState::SetOwner(AActor* NewOwner)
{
    if (nullptr == NewOwner)
    {
        UnbindingAbilityInputToController();
    }

    Super::SetOwner(NewOwner);

    if (GetOwner())
    {
        BindingAbilityInputToController();
    }
}

void AROPPlayerState::OnRep_Owner()
{
    Super::OnRep_Owner();

    if (GetOwner())
    {
        BindingAbilityInputToController();
    }
}

void AROPPlayerState::Destroyed()
{
    UnbindingAbilityInputToController();

    Super::Destroyed();
}

void AROPPlayerState::CopyProperties(APlayerState* PlayerState)
{
    ROP_LOG(LogROPPlayer, Log, TEXT("Begin, Current[%s], Other[%s]"), *GetPlayerName(), *PlayerState->GetPlayerName());

    Super::CopyProperties(PlayerState);

    //TODO : 맵전환 후 새로운 PlayerState에 기존 PlayerState의 값들을 복사해주어야 한다.
    
    /* 새 PlayerState에 기존 플레이어 재화량 값 및 인벤토리 복사해오기 */
    if (AROPPlayerState* NewPlayerState = Cast<AROPPlayerState>(PlayerState))
    {
        NewPlayerState->SetSavePlayerId(SavePlayerId);

        if (NewPlayerState->CurrencyManagerComponent)
        {
            NewPlayerState->CurrencyManagerComponent->CopyFrom(CurrencyManagerComponent);
        }
        
        if (NewPlayerState->InventoryManagerComponent)
        {
            NewPlayerState->InventoryManagerComponent->CopyFrom(InventoryManagerComponent);
        }
        
        if (NewPlayerState->GrowthManagerComponent)
        {
            NewPlayerState->GrowthManagerComponent->CopyFrom(GrowthManagerComponent);
        }
    }

    ROP_LOG(LogROPPlayer, Log, TEXT("End, Current[%s], Other[%s]"), *GetPlayerName(), *PlayerState->GetPlayerName());
}

void AROPPlayerState::OnHandlePawnSet(APlayerState* Player, APawn* NewPawn, APawn* OldPawn)
{
    /* AbilitySystem, Ability ActorInfo 지정 */
    if (AbilitySystemComponent)
    {
        APawn* CurrentPawn = GetPawn();
        AbilitySystemComponent->InitAbilityActorInfo(this, CurrentPawn);

        /* Authority, Pawn 설정 및 Ability가 아직 부여되지 않은 상태일때 초기 Ability 부여 */
        if (HasAuthority() && IsValid(CurrentPawn) && !bGrantedInitialAbilitySet)
        {
            ApplyInitialAbilitySet();
            bGrantedInitialAbilitySet = true;
        }
    }

    /* Server - 이전 캐릭터의 장비 액터를 제거하고 새 캐릭터에 슬롯 묶음별 현재 활성 아이템을 적용 */
    if (HasAuthority() && InventoryManagerComponent)
    {
        if (OldPawn && OldPawn != NewPawn)
        {
            if (UROPEquipmentActorComponent* OldEquipmentActorComponent = UROPGameplayFunctionLibrary::GetEquipmentActorComponent(OldPawn))
            {
                OldEquipmentActorComponent->ClearAllEquipmentActors();
            }
        }

        for (const FROPActiveEquipmentSlot& ActiveSlot : InventoryManagerComponent->GetActiveSlots())
        {
            ApplyActiveEquipmentToPawn(NewPawn, ActiveSlot.GroupTag, InventoryManagerComponent->GetActiveItemId(ActiveSlot.GroupTag));
        }
    }
}

void AROPPlayerState::OnHandleActiveEquipmentItemChanged(const FGameplayTag& GroupTag, const FPrimaryAssetId& ItemId)
{
    ApplyActiveEquipmentToPawn(GetPawn(), GroupTag, ItemId);
}

void AROPPlayerState::ApplyActiveEquipmentToPawn(APawn* TargetPawn, const FGameplayTag& GroupTag, const FPrimaryAssetId& ItemId)
{
    if (!HasAuthority() || !IsValid(TargetPawn))
    {
        return;
    }

    /* 장비 액터 컴포넌트가 없는 Pawn이면 아무것도 하지 않는다 */
    UROPEquipmentActorComponent* EquipmentActorComponent = UROPGameplayFunctionLibrary::GetEquipmentActorComponent(TargetPawn);
    if (!EquipmentActorComponent)
    {
        return;
    }

    /* 슬롯 묶음 태그를 그대로 장비 종류 키로 쓴다. ItemId가 비어 있으면 제거된다 */
    EquipmentActorComponent->SetEquipmentActor(GroupTag, ItemId);
}

void AROPPlayerState::BindingAbilityInputToController()
{
    if (bBindingAbilityInput)
    {
        return;
    }

    AROPPlayerController* OwnerPC = Cast<AROPPlayerController>(GetOwner());
    const bool bLocalController = IsValid(OwnerPC) ? OwnerPC->IsLocalPlayerController() : false;
    if (!bLocalController)
    {
        return;
    }

    checkf(AbilitySystemComponent, TEXT("[%s], Invalid LOPAbilitySystemComponent"), LOG_CALLINFO);
    OwnerPC->OnAbilityInputEvent_Started.AddUObject(AbilitySystemComponent, &UROPAbilitySystemComponent::OnAbilityInput, ETriggerEvent::Started);
    OwnerPC->OnAbilityInputEvent_Triggered.AddUObject(AbilitySystemComponent, &UROPAbilitySystemComponent::OnAbilityInput, ETriggerEvent::Triggered);
    OwnerPC->OnAbilityInputEvent_Ongoing.AddUObject(AbilitySystemComponent, &UROPAbilitySystemComponent::OnAbilityInput, ETriggerEvent::Ongoing);
    OwnerPC->OnAbilityInputEvent_Completed.AddUObject(AbilitySystemComponent, &UROPAbilitySystemComponent::OnAbilityInput, ETriggerEvent::Completed);
    OwnerPC->OnAbilityInputEvent_Canceled.AddUObject(AbilitySystemComponent, &UROPAbilitySystemComponent::OnAbilityInput, ETriggerEvent::Canceled);

    bBindingAbilityInput = true;
}

void AROPPlayerState::UnbindingAbilityInputToController()
{
    if (!bBindingAbilityInput)
    {
        return;
    }

    AROPPlayerController* OwnerPC = Cast<AROPPlayerController>(GetOwner());
    const bool bLocalController = OwnerPC ? OwnerPC->IsLocalPlayerController() : false;
    if (!bLocalController)
    {
        return;
    }

    if (AbilitySystemComponent)
    {
        OwnerPC->OnAbilityInputEvent_Started.RemoveAll(AbilitySystemComponent);
        OwnerPC->OnAbilityInputEvent_Triggered.RemoveAll(AbilitySystemComponent);
        OwnerPC->OnAbilityInputEvent_Ongoing.RemoveAll(AbilitySystemComponent);
        OwnerPC->OnAbilityInputEvent_Completed.RemoveAll(AbilitySystemComponent);
        OwnerPC->OnAbilityInputEvent_Canceled.RemoveAll(AbilitySystemComponent);
    }

    bBindingAbilityInput = false;
}

void AROPPlayerState::ApplyInitialAbilitySet()
{
    if (!IsValid(InitialAbilitySet) || 
        !IsValid(AbilitySystemComponent) ||
        !IsValid(InitialStatValues) ||
        !InitialStatValues->IsValid())
    {
        return;
    }

    /* 기본 스텟 지정 */
    if (InitialStatValues->StatValues.IsEmpty())
    {
        return;
    }

    FGameplayEffectContextHandle Context = AbilitySystemComponent->MakeEffectContext();
    Context.AddSourceObject(this);

    FGameplayEffectSpecHandle SpecHandle =
        AbilitySystemComponent->MakeOutgoingSpec(
            InitialStatValues->InitStatGameplayEffect,
            1.f,
            Context);

    if (!SpecHandle.IsValid())
    {
        return;
    }

    SpecHandle.Data->MergeSetByCallerMagnitudes(InitialStatValues->StatValues);

    FGameplayEffectSpec* Spec = SpecHandle.Data.Get();
    AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*Spec);
    
    /* 기본 스탯 위에 강화 보너스를 더한다. 현재 체력·스태미나를 최대치로 채우는 GE(아래 InitialAbilitySet)보다 먼저여야 한다 */
    if (GrowthManagerComponent)
    {
        GrowthManagerComponent->RefreshGrowthEffect();
    }

    for (const FROPAbilityGrantInfo& AbilityGrantInfo : InitialAbilitySet->GrantAbilities)
    {
        AbilitySystemComponent->GrantAbilityFromInfo(AbilityGrantInfo);
    }

    for (const FROPApplyGameplayEffectInfo& Effect : InitialAbilitySet->GameplayEffects)
    {
        AbilitySystemComponent->ApplyGameplayEffectFromInfo(Effect);
    }
}

void AROPPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AROPPlayerState, LifeState);
    DOREPLIFETIME_CONDITION(AROPPlayerState, bNotifySaveDisabled, COND_OwnerOnly);
}

void AROPPlayerState::SetPlayerName(const FString& S)
{
    Super::SetPlayerName(S);

    /* 서버는 OnRep이 오지 않으므로 직접 알린다 */
    OnPlayerNameChanged.Broadcast(this);
}

void AROPPlayerState::OnRep_PlayerName()
{
    Super::OnRep_PlayerName();
    OnPlayerNameChanged.Broadcast(this);
}

#pragma region[Life State]
void AROPPlayerState::BindLifeStateTags()
{
    if (nullptr == AbilitySystemComponent)
    {
        return;
    }

    AbilitySystemComponent->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::OnLifeStateTagChanged);
    AbilitySystemComponent->RegisterGameplayTagEvent(ROPGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::OnLifeStateTagChanged);

    RefreshLifeState();
}

void AROPPlayerState::OnLifeStateTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    RefreshLifeState();
}

void AROPPlayerState::RefreshLifeState()
{
    if (!HasAuthority() || nullptr == AbilitySystemComponent)
    {
        return;
    }

    /* 사망이 기절보다 우선 (사망 중에도 기절 태그가 남아 있을 수 있다) */
    EROPPlayerLifeState NewState = EROPPlayerLifeState::Alive;
    if (AbilitySystemComponent->HasMatchingGameplayTag(ROPGameplayTags::State_Dead))
    {
        NewState = EROPPlayerLifeState::Dead;
    }
    else if (AbilitySystemComponent->HasMatchingGameplayTag(ROPGameplayTags::State_Downed))
    {
        NewState = EROPPlayerLifeState::Downed;
    }

    if (LifeState == NewState)
    {
        return;
    }

    const EROPPlayerLifeState OldState = LifeState;
    LifeState = NewState;

    ROP_LOG(LogROPPlayer, Log, TEXT("Life state [%s] : %s -> %s"), *GetPlayerName(),
        *UEnum::GetValueAsString(OldState), *UEnum::GetValueAsString(NewState));

    /* 서버는 OnRep이 오지 않으므로 직접 알린다 */
    OnLifeStateChanged.Broadcast(this, LifeState, OldState);
}

void AROPPlayerState::OnRep_LifeState(EROPPlayerLifeState OldState)
{
    OnLifeStateChanged.Broadcast(this, LifeState, OldState);
}
#pragma endregion
