// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPCharacterBase.h"
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <Character/Components/ROPDefenseWindowComponent.h>
#include <Item/Data/ROPItemData.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <MotionWarpingComponent.h>
#include <Components/CapsuleComponent.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Components/SkeletalMeshComponent.h>


AROPCharacterBase::AROPCharacterBase(const FObjectInitializer& ObjectInitializer)
    :Super(ObjectInitializer.SetDefaultSubobjectClass<UROPCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
    MotionWarpingComponent = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarpingComponent"));
    checkf(MotionWarpingComponent, TEXT("Invalid MotionWarpingComponent"));

    EquipmentActorComponent = CreateDefaultSubobject<UROPEquipmentActorComponent>(TEXT("EquipmentActorComponent"));
    checkf(EquipmentActorComponent, TEXT("Invalid EquipmentActorComponent"));

    ActionGroupComponent = CreateDefaultSubobject<UROPActionGroupComponent>(TEXT("ActionGroupComponent"));
    checkf(ActionGroupComponent, TEXT("Invalid ActionGroupComponent"));

    DefenseWindowComponent = CreateDefaultSubobject<UROPDefenseWindowComponent>(TEXT("DefenseWindowComponent"));
    checkf(DefenseWindowComponent, TEXT("Invalid DefenseWindowComponent"));

	PrimaryActorTick.bCanEverTick = false;
}

#pragma region[Interfaces]
UAbilitySystemComponent* AROPCharacterBase::GetAbilitySystemComponent() const
{
    return nullptr;
}
#pragma endregion

#pragma region[Parent Functions Override]
void AROPCharacterBase::BeginPlay()
{
    // Mesh 플래그에 따라 값 초기화
    // Hurtbox컴포넌트의 안전장치보다 먼저 Mesh설정
    ApplyServerBoneRefresh();

    Super::BeginPlay();
}

void AROPCharacterBase::PostInitializeComponents()
{
    Super::PostInitializeComponents();

    //에디터가 아닌 실제 인게임에서만 호출되는 로직 실행
    if (GetWorld() && GetWorld()->IsGameWorld())
    {
        /* 장비 액터가 바뀌면(서버 / 모든 클라이언트) 그 장비에 맞는 ActionGroup을 적용한다 */
        if (EquipmentActorComponent)
        {
            EquipmentActorComponent->OnEquipmentActorChanged.AddUObject(this, &ThisClass::OnHandleEquipmentActorChanged);
        }
    }
}
#pragma endregion

#pragma region[Member Functions]
UMotionWarpingComponent* AROPCharacterBase::GetMotionWarpingComponent() const
{
    return MotionWarpingComponent;
}

UROPEquipmentActorComponent* AROPCharacterBase::GetEquipmentActorComponent() const
{
    return EquipmentActorComponent;
}

float AROPCharacterBase::GetHealth() const
{
    const UROPAttributeSetCommon* Common = GetCommonAttributeSet();
    return Common ? Common->GetHealth() : 0.f;
}

float AROPCharacterBase::GetMaxHealth() const
{
    const UROPAttributeSetCommon* Common = GetCommonAttributeSet();
    return Common ? Common->GetMaxHealth() : 0.f;
}

bool AROPCharacterBase::IsDownedOrDead() const
{
    const UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
    return ASC && (ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed) || ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Dead));
}

void AROPCharacterBase::SetIgnorePawnWhileDowned(bool bIgnore)
{
    if (bIgnoringPawnWhileDowned == bIgnore)
    {
        return;
    }

    UCapsuleComponent* CapsuleComp = GetCapsuleComponent();
    if (!CapsuleComp)
    {
        return;
    }

    bIgnoringPawnWhileDowned = bIgnore;

    if (bIgnore)
    {
        /* 원래 응답을 기억했다가 되돌린다 (프로필이 바뀌어도 그 값 그대로 복구) */
        SavedCapsulePawnResponse = CapsuleComp->GetCollisionResponseToChannel(ECC_Pawn);
        CapsuleComp->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
    }
    else
    {
        CapsuleComp->SetCollisionResponseToChannel(ECC_Pawn, SavedCapsulePawnResponse);
    }
}

void AROPCharacterBase::ApplyServerBoneRefresh()
{
    // 판정은 권한이 있는 쪽에서 처리함
    if (false == bServerBoneRefresh || GetNetMode() == NM_Client)
    {
        return;
    }

    USkeletalMeshComponent* MeshComp = GetMesh();
    if (nullptr == MeshComp)
    {
        return;
    }

    // AlwaysTickPose는 애니메이션 시간만 흐르고 Bone은 갱신하지 않음 -> 서버에는 화면이 없어 Bone이 멈춤
    MeshComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

    // URO가 켜져 있으면 화면에 안보이는 Mesh의 Bone 갱신이 몇프레임씩 건너뛰어짐
    MeshComp->bEnableUpdateRateOptimizations = false;

    ROP_LOG(LogROPCharacter, Log, TEXT("[%s] Server bone refresh : AlwaysTickPoseAndRefreshBones, URO off"), *GetName());
}

const UROPAttributeSetCommon* AROPCharacterBase::GetCommonAttributeSet() const
{
    const UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
    return ASC ? ASC->GetSet<UROPAttributeSetCommon>() : nullptr;
}

UROPActionGroupComponent* AROPCharacterBase::GetActionGroupComponent() const
{
    return ActionGroupComponent;
}

UROPDefenseWindowComponent* AROPCharacterBase::GetDefenseWindowComponent() const
{
    return DefenseWindowComponent;
}

void AROPCharacterBase::OnHandleEquipmentActorChanged(const FGameplayTag& SlotTag, const FPrimaryAssetId& ItemId, const UROPItemData* ItemData)
{
    /* ActionGroup은 무기 묶음의 장비만 바꾼다 */
    if (!ActionGroupComponent || !SlotTag.MatchesTagExact(ROPGameplayTags::Item_EquipmentSlots_Weapons))
    {
        return;
    }

    /* 무기가 없거나 Weapon 속성 / ActionGroup이 없으면 nullptr → 기본 그룹으로 돌아간다 */
    const FROPItemProperty_Weapon* WeaponProperty = ItemData ? ItemData->GetItemProperty<FROPItemProperty_Weapon>() : nullptr;
    ActionGroupComponent->SetActionGroup(WeaponProperty ? WeaponProperty->ActionGroup.Get() : nullptr);
}
#pragma endregion
