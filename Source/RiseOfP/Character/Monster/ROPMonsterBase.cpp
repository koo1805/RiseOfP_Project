// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPMonsterBase.h"
#include <GameFramework/CharacterMovementComponent.h>
#include <AbilitySystem/Component/ROPAbilitySystemComponent.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <AbilitySystem/Attributes/ROPAttributeSetMonster.h>
#include <Data/Abilities/AbilitySet/ROPAbilitySet.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <Character/Monster/AIController/ROPAIController.h>
#include <Character/Components/ROPMoveMontageComponent.h>
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <Components/CapsuleComponent.h>
#include <GlobalDefines/ROPGlobalEnums.h>
#include <Components/WidgetComponent.h>
#include <UI/Widget/HUD/ROPTargetLockMarkerWidget.h>
#include <Components/SkeletalMeshComponent.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <Character/Components/ROPHurtboxComponent.h>
#include <Character/Components/ROPHeadTagComponent.h>
#include <Game/Mode/ROPGameModeBase.h>

#include "Item/Components/ROPItemDropComponent.h"

AROPMonsterBase::AROPMonsterBase(const FObjectInitializer& ObjectInitializer)
    :Super(ObjectInitializer)
{
    //몬스터는 AI가 조종하므로 자기 자신에 AbilitySystemComponent를 만든다.
    //GameplayEffect는 서버에서만 다루고, 태그·큐만 클라이언트로 보내는 Minimal 모드를 쓴다.
    AbilitySystemComponent = CreateDefaultSubobject<UROPAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
    AbilitySystemComponent->SetIsReplicated(true);
    AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

    //AttributeSet은 AbilitySystemComponent의 소유 액터(몬스터)에 서브오브젝트로 만들면 자동으로 등록된다.
    AttributeSetCommon = CreateDefaultSubobject<UROPAttributeSetCommon>(TEXT("AttributeSetCommon"));
    AttributeSetMonster = CreateDefaultSubobject<UROPAttributeSetMonster>(TEXT("AttributeSetMonster"));

    /* 이동 몽타주는 복제되는 컴포넌트로 재생한다 (ACharacter::PlayAnimMontage는 복제되지 않음) */
    MoveMontageComponent = CreateDefaultSubobject<UROPMoveMontageComponent>(TEXT("MoveMontageComponent"));

    /* 스킬 쿨타임 (서버) */
    MonsterSkillComponent = CreateDefaultSubobject<UROPMonsterSkillComponent>(TEXT("MonsterSkillComponent"));

    /* 타겟잠금 마커 (잠근 플레이어 화면에만 보임, 기본 숨김). 붙는 위치는 PostInitializeComponents에서 소켓 유무로 정한다 */
    TargetLockMarkerComponent = CreateDefaultSubobject<UWidgetComponent>(TEXT("TargetLockMarker"));
    TargetLockMarkerComponent->SetupAttachment(GetMesh(), TargetLockSocketName);
    TargetLockMarkerComponent->SetWidgetSpace(EWidgetSpace::Screen);
    TargetLockMarkerComponent->SetDrawSize(FVector2D(72.f, 72.f));
    TargetLockMarkerComponent->SetPivot(FVector2D(0.5f, 0.5f));
    TargetLockMarkerComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TargetLockMarkerComponent->SetGenerateOverlapEvents(false);
    TargetLockMarkerComponent->SetCanEverAffectNavigation(false);
    TargetLockMarkerComponent->SetHiddenInGame(true);

    /* 머리 위 체력바 (원작 HeadTagComponent). 위치는 컴포넌트가 매 틱 소켓 기준으로 옮긴다 */
    HeadTagComponent = CreateDefaultSubobject<UROPHeadTagComponent>(TEXT("HeadTag"));
    HeadTagComponent->SetupAttachment(GetCapsuleComponent());

    /* Hurtbox (맞는 판정) -> 서버 판정 대상이라 서버에서 본을 매 프레임 갱신한다 */
    HurtboxComponent = CreateDefaultSubobject<UROPHurtboxComponent>(TEXT("HurtboxComponent"));
    bServerBoneRefresh = true;
    
    /* 아이템 드롭 컴포넌트 */
    ItemDropComponent = CreateDefaultSubobject<UROPItemDropComponent>(TEXT("ItemDropComponent"));

    /* 컨트롤러 Yaw Rotaiton Off */
    bUseControllerRotationYaw = false;

    UCharacterMovementComponent* MovementComp = GetCharacterMovement();
    checkf(MovementComp, TEXT("[%s]Invalid MovementComp"), LOG_CALLINFO);

    /* 이동방향으로 회전 off */
    MovementComp->bOrientRotationToMovement = false;
    
    /* 몸을 컨트롤러가 바라보는 방향으로 돌림 */
    MovementComp->bUseControllerDesiredRotation = true;

    /* 루트모션 몽타주 재생 중에도 위 두 회전을 허용함 */
    MovementComp->bAllowPhysicsRotationDuringAnimRootMotion = true;

    /* 배치되거나 스폰되면 ROPAIController가 빙의해 BehaviorTree를 실행한다 */
    AIControllerClass = AROPAIController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

    bGrantedInitialAbilitySet = false;
}

#pragma region[Interfaces]
UAbilitySystemComponent* AROPMonsterBase::GetAbilitySystemComponent() const
{
    return AbilitySystemComponent;
}

FGenericTeamId AROPMonsterBase::GetGenericTeamId() const
{
    return FGenericTeamId(static_cast<uint8>(TeamId::Monster));
}

bool AROPMonsterBase::CanBeTargetLocked() const
{
    if (!bCanBeTargetLocked || IsHidden())
    {
        return false;
    }

    /* 체력 정보가 아직 없으면(초기화 전) 잠글 수 있는 것으로 본다. 사망 처리가 생기면 사망 상태도 확인할 것 */
    return GetMaxHealth() <= 0.f || GetHealth() > 0.f;
}

FVector AROPMonsterBase::GetTargetLockLocation() const
{
    const USkeletalMeshComponent* MeshComp = GetMesh();
    if (MeshComp && !TargetLockSocketName.IsNone() && MeshComp->DoesSocketExist(TargetLockSocketName))
    {
        return MeshComp->GetSocketLocation(TargetLockSocketName) + TargetLockLocationOffset;
    }

    const UCapsuleComponent* CapsuleComp = GetCapsuleComponent();
    const float HalfHeight = CapsuleComp ? CapsuleComp->GetScaledCapsuleHalfHeight() : 0.f;
    return GetActorLocation() + FVector(0.f, 0.f, HalfHeight * TargetLockCapsuleHeightRatio) + TargetLockLocationOffset;
}

void AROPMonsterBase::SetTargetLockMarkerVisible(bool bVisible)
{
    if (nullptr == TargetLockMarkerComponent)
    {
        return;
    }

    TargetLockMarkerComponent->SetHiddenInGame(!bVisible);

    /* 잠근 동안 머리 위 체력바도 계속 보인다 (원작 UIW_HeadTag StartLockOn / FinishLockOn) */
    if (HeadTagComponent)
    {
        HeadTagComponent->SetLockedOn(bVisible);
    }

    if (bVisible)
    {
        if (UROPTargetLockMarkerWidget* Marker = Cast<UROPTargetLockMarkerWidget>(TargetLockMarkerComponent->GetUserWidgetObject()))
        {
            Marker->PlayLockOnIntro();
        }
    }
}

void AROPMonsterBase::GetTargetLockCheckPoints(TArray<FVector>& OutPoints) const
{
    OutPoints.Add(GetTargetLockLocation());

    /* 몸 일부만 보여도 잠글 수 있게 캡슐 중심과 위쪽도 본다 */
    const UCapsuleComponent* CapsuleComp = GetCapsuleComponent();
    const float HalfHeight = CapsuleComp ? CapsuleComp->GetScaledCapsuleHalfHeight() : 0.f;
    OutPoints.Add(GetActorLocation());
    OutPoints.Add(GetActorLocation() + FVector(0.f, 0.f, HalfHeight * 0.8f));
}

FVector AROPMonsterBase::GetAttackAimLocation() const
{
    const UCapsuleComponent* CapsuleComp = GetCapsuleComponent();
    if (nullptr == CapsuleComp)
    {
        return GetActorLocation();
    }

    return CapsuleComp->GetComponentLocation()
        + FVector(0.f, 0.f, CapsuleComp->GetScaledCapsuleHalfHeight() * AttackAimCapsuleHeightRatio);
}
#pragma endregion

#pragma region[Parent Functions Override]
void AROPMonsterBase::PostInitializeComponents()
{
    Super::PostInitializeComponents();

    //에디터가 아닌 실제 인게임에서만 호출되는 로직 실행
    if (GetWorld() && GetWorld()->IsGameWorld())
    {
        if (AbilitySystemComponent)
        {
            /* Owner = Avatar = 몬스터 자신 */
            AbilitySystemComponent->InitAbilityActorInfo(this, this);

            /* 기절·사망 태그(복제됨)가 바뀌면 캡슐의 Pawn 응답을 바꾼다. ASC가 몬스터 자신의 것이라 해제는 필요 없다 */
            AbilitySystemComponent->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed, EGameplayTagEventType::NewOrRemoved)
                .AddUObject(this, &ThisClass::HandleDownedOrDeadTagChanged);
            AbilitySystemComponent->RegisterGameplayTagEvent(ROPGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved)
                .AddUObject(this, &ThisClass::HandleDownedOrDeadTagChanged);

            if (HasAuthority() && !bGrantedInitialAbilitySet)
            {
                GiveInitialAbilitySet();
                bGrantedInitialAbilitySet = true;
            }
        }

        SetupTargetLockMarker();

        /* 스킬 테이블은 서버의 AI만 쓴다 */
        if (HasAuthority() && MonsterSkillComponent)
        {
            MonsterSkillComponent->SetSkillSet(SkillSet);
        }
    }
}

void AROPMonsterBase::BeginPlay()
{
    Super::BeginPlay();

    if (HasAuthority())
    {
        ApplyInitialEquipments();
    }
}
#pragma endregion

#pragma region[Downed / Dead]
void AROPMonsterBase::HandleDownedOrDeadTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    SetIgnorePawnWhileDowned(IsDownedOrDead());
    
    /* 사망 Ability는 끝나지 않아 State.Dead는 한 번만 붙는다 → 보상도 한 번 */
    if (HasAuthority() && NewCount > 0 && Tag == ROPGameplayTags::State_Dead)
    {
        GrantErgoReward();
        DropItems();
    }
}

void AROPMonsterBase::GrantErgoReward() const
{
    if (InitialStatData.StatDataTableHandle.IsNull())
    {
        return;
    }

    const FROPMonsterStatData* StatData = InitialStatData.StatDataTableHandle.GetRow<FROPMonsterStatData>(TEXT("GrantErgoReward"));
    AROPGameModeBase* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AROPGameModeBase>() : nullptr;
    if (StatData && GameMode)
    {
        GameMode->GrantErgoToAllPlayers(StatData->ErgoReward);
    }
}

void AROPMonsterBase::DropItems() const
{
    if (ItemDropComponent)
    {
        ItemDropComponent->DropItems();
    }
}
#pragma endregion

#pragma region[Equipment]
void AROPMonsterBase::ApplyInitialEquipments()
{
    UROPEquipmentActorComponent* EquipmentComp = GetEquipmentActorComponent();
    if (nullptr == EquipmentComp)
    {
        return;
    }

    for (const FROPMonsterInitialEquipment& Equipment : InitialEquipments)
    {
        if (!Equipment.SlotTag.IsValid() || !Equipment.ItemId.IsValid())
        {
            continue;
        }

        /* 장비 컴포넌트가 무기 액터를 스폰·부착하고 아이템 ID를 복제한다.
           주무기(Weapons)면 모든 머신에서 그 아이템의 액션 그룹이 적용된다 (AROPCharacterBase::OnHandleEquipmentActorChanged) */
        if (!EquipmentComp->SetEquipmentActor(Equipment.SlotTag, Equipment.ItemId))
        {
            ROP_LOG(LogROPItem, Warning, TEXT("Initial equipment failed : Monster[%s] Slot[%s] Item[%s]"),
                *GetName(), *Equipment.SlotTag.ToString(), *Equipment.ItemId.ToString());
        }
    }
}
#pragma endregion

#pragma region[AI]
int32 AROPMonsterBase::GetPassiveAllyCount() const
{
    if (InitialStatData.StatDataTableHandle.IsNull())
    {
        return 0;
    }

    const FROPMonsterStatData* StatData = InitialStatData.StatDataTableHandle.GetRow<FROPMonsterStatData>(TEXT("GetPassiveAllyCount"));
    return StatData ? StatData->PassiveAllyCount : 0;
}

bool AROPMonsterBase::CanBeWirePulled() const
{
    if (InitialStatData.StatDataTableHandle.IsNull())
    {
        return false;
    }

    const FROPMonsterStatData* StatData = InitialStatData.StatDataTableHandle.GetRow<FROPMonsterStatData>(TEXT("CanBeWirePulled"));
    return StatData && StatData->bCanBeWirePulled;
}
#pragma endregion

#pragma region[Target Lock]
void AROPMonsterBase::SetupTargetLockMarker()
{
    if (nullptr == TargetLockMarkerComponent)
    {
        return;
    }

    /* 마커 모양은 위젯 블루프린트에서 만든다 (지정이 없으면 마커 없음).
       위젯 컴포넌트는 BeginPlay에서 위젯을 만들므로 그 전에 클래스를 지정한다 */
    if (TargetLockMarkerWidgetClass)
    {
        TargetLockMarkerComponent->SetWidgetClass(TargetLockMarkerWidgetClass);
    }

    /* 붙는 곳 : 메시에 잠금 소켓이 있으면 소켓, 없으면 캡슐. 높이는 GetTargetLockLocation()과 같게 맞춘다
       (메시·소켓 이름은 BP에서 정해지므로 생성자에서는 알 수 없다) */
    USkeletalMeshComponent* MeshComp = GetMesh();
    if (MeshComp && !TargetLockSocketName.IsNone() && MeshComp->DoesSocketExist(TargetLockSocketName))
    {
        TargetLockMarkerComponent->AttachToComponent(MeshComp, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TargetLockSocketName);
    }
    else if (UCapsuleComponent* CapsuleComp = GetCapsuleComponent())
    {
        TargetLockMarkerComponent->AttachToComponent(CapsuleComp, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
    }

    TargetLockMarkerComponent->SetWorldLocation(GetTargetLockLocation());
}
#pragma endregion

#pragma region[Member Functions]
UROPMoveMontageComponent* AROPMonsterBase::GetMoveMontageComponent() const
{
    return MoveMontageComponent;
}

void AROPMonsterBase::GiveInitialAbilitySet()
{
    if (!IsValid(InitialAbilitySet) || !InitialAbilitySet->IsValid() ||
        !InitialStatData.IsValid() ||
        !IsValid(AbilitySystemComponent))
    {
        return;
    }

    /* 기본 스텟 지정 */
    const FROPMonsterStatData* StatData = InitialStatData.StatDataTableHandle.GetRow<FROPMonsterStatData>(TEXT("InitialAbilitySet"));
    if (!StatData)
    {
        return;
    }

    FGameplayEffectContextHandle Context = AbilitySystemComponent->MakeEffectContext();
    Context.AddSourceObject(this);

    FGameplayEffectSpecHandle SpecHandle = 
        AbilitySystemComponent->MakeOutgoingSpec(
            InitialStatData.InitStatGameplayEffect,
            1.f,
            Context);

    if (!SpecHandle.IsValid())
    {
        return;
    }

    SpecHandle.Data->MergeSetByCallerMagnitudes(StatData->StatValues);
    FGameplayEffectSpec* Spec = SpecHandle.Data.Get();
    AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*Spec);

    /* 초기 체력이 들어간 뒤부터 잃은 체력을 센다 */
    AttributeSetMonster->SetupHealthRegain(StatData->Regain);
    
    for (const FROPAbilityGrantInfo& AbilityGrantInfo : InitialAbilitySet->GrantAbilities)
    {
        AbilitySystemComponent->GrantAbilityFromInfo(AbilityGrantInfo);
    }

    for (const FROPApplyGameplayEffectInfo& Effect : InitialAbilitySet->GameplayEffects)
    {
        AbilitySystemComponent->ApplyGameplayEffectFromInfo(Effect);
    }
}
#pragma endregion
