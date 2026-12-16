// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <StructUtils/InstancedStruct.h>
#include <GameplayTagContainer.h>
#include <Item/Defines/ROPItemEnums.h>
#include <Item/Defines/ROPItemStructs.h>
#include "ROPItemProperty.generated.h"

class UROPActionGroupData;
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
    
    // 아이템 사용에 대한 애니메이션 정보를 담을 ActionGroup
    UPROPERTY(EditDefaultsOnly, Category="Item")
    TObjectPtr<UROPActionGroupData> ActionGroup = nullptr;
    
    // 사용 동작 이름 (ActionGroup.ActionMontages의 키). 비워 두면 어빌리티 기본 이름(UseItem / HoldUseItem)
    // ActionGroup에 없으면 캐릭터의 현재 ActionGroup → CommonMontages에서 같은 이름으로 찾는다
    UPROPERTY(EditDefaultsOnly, Category="Item")
    FName UseActionName;
    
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