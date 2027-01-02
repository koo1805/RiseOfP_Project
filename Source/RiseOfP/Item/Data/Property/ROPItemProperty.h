// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <StructUtils/InstancedStruct.h>
#include <GameplayTagContainer.h>
#include <Item/Defines/ROPItemEnums.h>
#include <Item/Defines/ROPItemStructs.h>
#include "ROPItemProperty.generated.h"

class UROPActionGroupData;
class UROPActionSetData;
class UROPProjectileData;
class UTexture2D;
/* 아이템 고유 속성 기반 구조체 */
USTRUCT(BlueprintType)
struct FROPItemProperty
{
    GENERATED_BODY()
};

/* 착용시 표시되는 액터 관련 속성 */
USTRUCT(BlueprintType, DisplayName = "AttachActor")
struct FROPItemProperty_AttachActor : public FROPItemProperty
{
    GENERATED_BODY()

    /* 액터가 부착되는 Socket 정보 */
    UPROPERTY(EditDefaultsOnly, Category = "AttachActor")
    FName AttachSocketName;

    /* 생성되는 Actor Class
    TODO : 추후 클래스 지정 및 비동기로드 필요 */
    UPROPERTY(EditDefaultsOnly, Category = "AttachActor")
    TSubclassOf<AActor> ActorClass;
};

/* 장비 장착 관련 속성 */
USTRUCT(BlueprintType, DisplayName = "Equippable")
struct FROPItemProperty_Equippable : public FROPItemProperty
{
    GENERATED_BODY()

    /* 장착 가능한 장비 슬롯 */
    UPROPERTY(EditDefaultsOnly, Category = "Equippable", meta = (Categories = "Item.EquipmentSlots"))
    FGameplayTagContainer AllowedEquipmentSlots;
};

/* 무기 관련 속성 */
USTRUCT(BlueprintType, DisplayName = "Weapon")
struct FROPItemProperty_Weapon : public FROPItemProperty
{
    GENERATED_BODY()

public:
    /* 무기를 들었을 때(활성 무기일 때) 지정되는 애니메이션 Action Group. 비워 두면 캐릭터의 기본 그룹을 쓴다 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon")
    TObjectPtr<UROPActionGroupData> ActionGroup = nullptr;

    /* 공격이 맞았을 때 페이블 충전 기준값 (원작 날 _attack_gain_frenzy_point_active)
       실제 충전량 = 이 값 x 히트 데이터 FableGainRatio (원작 _attack_gain_frenzy_point_ratio / 1000) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Fable", meta = (ClampMin = "0.0"))
    float FableGainOnAttack = 0.f;

    /* 퍼펙트 가드에 성공했을 때 페이블 충전량 (원작 손잡이 _perfect_guard_gain_frenzy_point_passive) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Fable", meta = (ClampMin = "0.0"))
    float FableGainOnPerfectGuard = 0.f;

    /* 공격이 맞았을 때 가드 리게인으로 회복하는 비율 (원작 날 _guard_regain_attack_heal / 10000. 예: 장검 0.3807, 변형 대검 0.2230)
       회복량 = 최대 가드 리게인 x 이 값 x 히트 데이터 GuardRegainHealRatio, 지금 쌓인 리게인까지만 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Guard Regain", meta = (ClampMin = "0.0"))
    float GuardRegainAttackHeal = 0.f;

    /* 퍼펙트 가드에 성공했을 때 가드 리게인으로 회복하는 비율 (원작 날 _guard_regain_perfect_guard_heal / 1000. 예: 장검 0.247, 변형 대검 0.317) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Guard Regain", meta = (ClampMin = "0.0"))
    float GuardRegainPerfectGuardHeal = 0.f;

    /* 공격 스태미나 기준 소모량 (원작 날 _consume_stamina_point. 예: 장검 19, 변형 대검 23)
       타격의 소모량 = 히트 데이터 ConsumeStaminaPoint + 이 값 x 히트 데이터 ConsumeStaminaRatio */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Stamina", meta = (ClampMin = "0.0"))
    float BaseStaminaCost = 0.f;

    /* 최대 내구도 (원작 날 _sharpness_fine_point + normal + bad. 장검, 변형 대검 모두 10000). 0이면 닳지 않는 무기 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Durability", meta = (ClampMin = "0.0"))
    float MaxDurability = 0.f;

    /* 공격이 맞았을 때 내구도 기준 소모량 (원작 Sharpness_reduce_value 100 x 날 _sharpness_reduce_value_ratio / 1000. 장검 102.9, 변형 대검 132)
       실제 소모량 = 이 값 x 히트 데이터 DurabilityCostRatio. 원작 계산식은 C++에 있어 추정 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Durability", meta = (ClampMin = "0.0"))
    float DurabilityCostOnAttack = 0.f;

    /* 일반 가드로 막았을 때 내구도 기준 소모량 (원작 100 x 날 _sharpness_reduce_value_ratio_on_guard / 1000 = 250). 퍼펙트 가드는 닳지 않는다
       실제 소모량 = 이 값 x 막은 공격의 히트 데이터 GuardDurabilityCostRatio (추정) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Durability", meta = (ClampMin = "0.0"))
    float DurabilityCostOnGuard = 0.f;

    /* 튕김 저항 : 이 값보다 단단한 부위(FROPHitZone::RepulseLevel)를 때리면 튕긴다. 내구도 정상일 때 (원작 _sharpness_repulse_level_fine) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Repulse", meta = (ClampMin = "0"))
    int32 RepulseLevel = 0;

    /* 내구도 경고 단계의 튕김 저항 (원작 _sharpness_repulse_level_bad) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Repulse", meta = (ClampMin = "0"))
    int32 WarningRepulseLevel = 0;

    /* 파손 상태의 튕김 저항 (원작 _sharpness_repulse_level_break) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Repulse", meta = (ClampMin = "0"))
    int32 BrokenRepulseLevel = 0;

    /* 강인도 공격력 : 한 대 때릴 때 강인도를 깎는 양 (히트 데이터의 ToughDamageRatio를 곱한다) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Tough", meta = (ClampMin = "0.0"))
    float ToughPower = 1.f;

    /* 넉백 거리 배율 (원작 _knockback_distance_ratio. 장미검, 변형 대검 모두 0.3). 히트 데이터의 KnockbackDistance에 곱한다 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Knockback", meta = (ClampMin = "0.0"))
    float KnockbackDistanceRatio = 0.3f;
};

/* 리전암 기능 설명 한 줄 (교체 화면에 표시. 원작 SlaveArmTreeInfo의 이름과 설명) */
USTRUCT(BlueprintType)
struct FROPLegionArmFeature
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LegionArm")
    FText Name;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LegionArm", meta = (MultiLine = "true"))
    FText Description;
};

/* 리전암 관련 속성. 팔의 모습은 AttachActor(AROPLegionArmBase 자식, 소켓 비움), 어빌리티는 GrantAbility로 지정한다 */
USTRUCT(BlueprintType, DisplayName = "LegionArm")
struct FROPItemProperty_LegionArm : public FROPItemProperty
{
    GENERATED_BODY()

public:
    /* 이 리전암의 동작 (몽타주, 콤보 표). 자세는 들고 있는 무기를 따르므로 애님 레이어가 없는 동작 데이터를 쓴다 */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm")
    TObjectPtr<UROPActionSetData> ActionSet = nullptr;

    /* 물리 공격력 (원작 _slavearm_physical_attack). 리전암 타격은 캐릭터 공격력 대신 이 값으로 피해를 계산한다 */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm", meta = (ClampMin = "0.0"))
    float AttackPower = 0.f;

    /* 강인도 공격력 (원작 _rigidity. 무기의 ToughPower와 같은 값) */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm", meta = (ClampMin = "0.0"))
    float ToughPower = 1.f;

    /* 넉백 거리 배율 (1 = 히트 데이터 그대로). 히트 데이터를 바꾸지 않고 이 리전암으로 미는 거리만 줄일 때 쓴다 */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm", meta = (ClampMin = "0.0"))
    float KnockbackDistanceRatio = 1.0f;

    /* 공격 적중 시 페이블 충전 기준값 (원작 _attack_gain_frenzy_point_passive). 히트 데이터 FableGainRatio를 곱한다 */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm", meta = (ClampMin = "0.0"))
    float FableGainOnAttack = 0.f;

    /* 교체 화면에 보일 기능 설명 (예 : 추적 / 회피 / 공격 연계). 표시만 한다 */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm")
    TArray<FROPLegionArmFeature> Features;
};

/* 의상 관련 속성. 어느 부위인지는 Equippable의 슬롯(Item.EquipmentSlots.Costume.*)으로 정한다 */
USTRUCT(BlueprintType, DisplayName = "Costume")
struct FROPItemProperty_Costume : public FROPItemProperty
{
    GENERATED_BODY()

public:
    /* 입었을 때 보일 메시. 옷은 몸 메시를 교체하고, 모자·안경은 몸에 덧붙인다 */
    UPROPERTY(EditDefaultsOnly, Category = "Costume")
    TSoftObjectPtr<USkeletalMesh> Mesh;

    /* 기본 머리카락을 숨길지. 모자·가면은 메시에 머리카락이 들어 있거나 머리를 다 덮으므로 켠다 */
    UPROPERTY(EditDefaultsOnly, Category = "Costume")
    bool bHideHair = false;

    /* 같이 낀 안경을 숨길지 (원작 _hide_acc). 장착은 유지되고 보이지만 않는다 */
    UPROPERTY(EditDefaultsOnly, Category = "Costume")
    bool bHideEyewear = false;
};

// 아이템 사용 방법의 분기 처리를 위한 Enum -> 그라인더의 경우 홀드를 통해 아이템 사용
UENUM()
enum class EROPItemUseMode : uint8
{
    Instant = 0,
    Hold
};

USTRUCT(BlueprintType, DisplayName=Item)
struct FROPItemProperty_SlotItem : public FROPItemProperty
{
    GENERATED_BODY()
    
    // 아이템 사용 시 소모되는 아이템인지 여부
    UPROPERTY(EditDefaultsOnly, Category="Item")
    bool bConsumedOnUse = true;
    
    // 아이템이 즉발형인지, 혹은 홀드에 의한 지속형인지 분기
    UPROPERTY(EditDefaultsOnly, Category="Item")
    EROPItemUseMode UseMode = EROPItemUseMode::Instant;
    
    // 아이템 사용 중 이동이 가능한지 여부
    UPROPERTY(EditDefaultsOnly, Category="Item")
    bool bStopMovementWhileUsing = false;
    
    // 아이템 사용에 대한 애니메이션 정보를 담을 동작 데이터 (자세를 바꾸지 않으므로 부모 타입. 기존 ActionGroup 에셋도 넣을 수 있다)
    UPROPERTY(EditDefaultsOnly, Category="Item")
    TObjectPtr<UROPActionSetData> ActionGroup = nullptr;
    
    // 사용 동작 이름 (액션 그룹 Actions의 키). 비워 두면 어빌리티 기본 이름(UseItem / HoldUseItem)
    // ActionGroup에 없으면 캐릭터의 현재 ActionGroup → CommonMontages에서 같은 이름으로 찾는다
    UPROPERTY(EditDefaultsOnly, Category="Item")
    FName UseActionName;
    
    // 사용하는 동안 State.Action.Item에 더해 붙일 상태 태그 (예 : State.Action.Item.PulseCell). 비워 두면 붙이지 않는다
    UPROPERTY(EditDefaultsOnly, Category="Item", meta = (Categories = "State.Action.Item"))
    FGameplayTag UseStateTag;

    // 캐릭터에 이 상태 태그가 하나라도 있으면 사용할 수 없다 (예 : 그라인더 = State.Peace)
    UPROPERTY(EditDefaultsOnly, Category="Item", meta = (Categories = "State"))
    FGameplayTagContainer UseBlockedTags;
    
};

/* 투척 아이템 속성 : 사용에 성공하면 투사체를 던진다. 공격력은 캐릭터가 아니라 이 값을 쓴다 */
USTRUCT(BlueprintType, DisplayName = "Throwable")
struct FROPItemProperty_Throwable : public FROPItemProperty
{
    GENERATED_BODY()

public:
    /* 던질 투사체 (속도, 판정 크기, 메시) */
    UPROPERTY(EditDefaultsOnly, Category = "Throwable")
    TObjectPtr<UROPProjectileData> ProjectileData = nullptr;

    /* 물리 공격력 (원작 값 그대로. 전체 배율은 BPGA_QuickSlotUse의 ThrowPowerRatio) */
    UPROPERTY(EditDefaultsOnly, Category = "Throwable", meta = (ClampMin = "0.0"))
    float PhysicalAttack = 0.f;

    /* 속성 공격력 (수류탄, 장판). 속성 종류는 히트 데이터가 정한다 */
    UPROPERTY(EditDefaultsOnly, Category = "Throwable", meta = (ClampMin = "0.0"))
    float ElementAttack = 0.f;

    /* 강인도 공격력 (무기의 ToughPower와 같은 값) */
    UPROPERTY(EditDefaultsOnly, Category = "Throwable", meta = (ClampMin = "0.0"))
    float ToughPower = 1.f;
};

/* GameplayAbility 부여 속성 */
USTRUCT(BlueprintType, DisplayName = "GrantAbility")
struct FROPItemProperty_GrantAbility : public FROPItemProperty
{
    GENERATED_BODY()

public:
    /* 아이템 관련 이벤트 발생 시 부여할 Ability 리스트 
        OnEquip, OnActivate 시점에서 부여된 Ability는 짝이 되는 시점에 해제된다.
    */
    UPROPERTY(EditDefaultsOnly, Category = "Item|GAS")
    TMap<EROPItemPropertyTrigger, FROPItemGameplayAbilityContainer> GameplayAbilities;
};

/* GameplayEffect 적용 속성 */
USTRUCT(BlueprintType, DisplayName = "GameplayEffect")
struct FROPItemProperty_GameplayEffect : public FROPItemProperty
{
    GENERATED_BODY()

public:
    /* 아이템 관련 이벤트 발생 시 적용할 GameplayEffect 
        OnEquip, OnActivate 시점에서 적용된 GameplayEffect는 짝이 되는 시점에 해제된다.
    */
    UPROPERTY(EditDefaultsOnly, Category = "Item|GAS")
    TMap<EROPItemPropertyTrigger, FROPItemGameplayEffectContainer> GameplayEffects;

    /* 아이템 관련 이벤트 발생 시 제거할 GameplayEffect의 Asset Tags */
    UPROPERTY(EditDefaultsOnly, Category = "Item|GAS")
    TMap<EROPItemPropertyTrigger, FGameplayTagContainer> RemoveEffectTags;
};

/* 정보 창의 효과 줄 (원작 UIW_ItemInfo Group_Skill : 아이콘 + 효과 문구). 효과가 있는 아이템에만 넣는다 */
USTRUCT(BlueprintType, DisplayName = "BuffInfo")
struct FROPItemProperty_BuffInfo : public FROPItemProperty
{
    GENERATED_BODY()

public:
    /* 효과 아이콘(버프 아이콘). 비우면 문구만 보인다 */
    UPROPERTY(EditDefaultsOnly, Category = "BuffInfo")
    TSoftObjectPtr<UTexture2D> Icon;

    /* 효과 문구. 비우면 효과 줄 전체를 숨긴다 */
    UPROPERTY(EditDefaultsOnly, Category = "BuffInfo", meta = (MultiLine = true))
    FText Description;
};

/* 페이블 아츠 한 줄 (정보 창 List_Frenzy) */
USTRUCT(BlueprintType)
struct FROPWeaponFableArt
{
    GENERATED_BODY()

    UPROPERTY(EditDefaultsOnly, Category = "Fable")
    FText Name;

    /* 이름 앞 아이콘. 비우면 숨긴다 */
    UPROPERTY(EditDefaultsOnly, Category = "Fable")
    TSoftObjectPtr<UTexture2D> Icon;

    /* 소모 칸 수 */
    UPROPERTY(EditDefaultsOnly, Category = "Fable", meta = (ClampMin = "0", ClampMax = "6"))
    int32 Cost = 1;
};

/**
 * 정보 창 무기 능력치 페이지에 보일 값 (표시 전용 정적 값. 실제 전투 수치는 GAS 쪽에서 따로 계산한다)
 * 줄 이름은 UI(UROPWidgetItemInfo::WeaponLabels)가 가진다. 숫자 0 / 빈 문구인 줄은 숨긴다.
 * 원작과 다르게 일체형 무기만 사용한다 -> 분리에 관한 정보는 포함하지 않는다.
 */
USTRUCT(BlueprintType, DisplayName = "WeaponInfo")
struct FROPItemProperty_WeaponInfo : public FROPItemProperty
{
    GENERATED_BODY()

public:
    /* 날과 손잡이 아이콘 (페이블 아츠, 날 / 손잡이를 나눠 보이는 무기 칸) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|FableArtsIcon")
    TSoftObjectPtr<UTexture2D> BladeIcon;

    UPROPERTY(EditDefaultsOnly, Category = "Weapon|FableArtsIcon")
    TSoftObjectPtr<UTexture2D> HandleIcon;

    /* HUD 무기 칸에 날 / 손잡이 그림을 나눠 보일지. 끄면 일체형 무기로 보고 BasicInfo의 Icon 하나를 보인다 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|FableArtsIcon")
    bool bSeparatePartIcons = false;
    
    /* 무기 정보 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Info")
    FText BladeType;

    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Info", meta = (ClampMin = "0"))
    int32 Durability = 0;

    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Info", meta = (ClampMin = "0.0"))
    float Weight = 0.f;

    /* 공격 유형 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Motion")
    EROPWeaponMotionGrade SwingGrade = EROPWeaponMotionGrade::None;

    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Motion")
    EROPWeaponMotionGrade ThrustGrade = EROPWeaponMotionGrade::None;


    /* 공격 능력 등급 (예 : A, B, -) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Scaling")
    FText MotivityGrade;

    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Scaling")
    FText TechniqueGrade;

    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Scaling")
    FText AdvanceGrade;

    /* 공격력 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Attack", meta = (ClampMin = "0"))
    int32 PhysicalAttack = 0;
    
    /* 강화에 따른 보정 공격력 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Attack", meta = (ClampMin = "0"))
    int32 ReinforceAttackBonus = 0;

    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Attack", meta = (ClampMin = "0.0"))
    float PulseCellCharge = 0.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Attack", meta = (ClampMin = "0.0"))
    float FableCharge = 0.0f;

    /* 가드 능력 (감소율은 %) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Guard", meta = (ClampMin = "0.0", ClampMax = "100.0"))
    float PhysicalReduction = 0.0f;

    /* 가드 시 스태미나 소모 감소율 (%) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Guard", meta = (ClampMin = "0.0", ClampMax = "100.0"))
    float GuardStaminaReduction = 0.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Guard", meta = (ClampMin = "0.0"))
    float GuardRegain = 0.0f;

    /* 페이블 아츠 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Fable")
    TArray<FROPWeaponFableArt> FableArts;

    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Fable", meta = (MultiLine = true))
    FText FableTooltip;
};
