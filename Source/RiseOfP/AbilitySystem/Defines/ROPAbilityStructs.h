// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <GameplayTagContainer.h>
#include <GameplayAbilitySpecHandle.h>
#include <GameplayPrediction.h>
#include <StructUtils/InstancedStruct.h>
#include <Abilities/GameplayAbilityTargetTypes.h>
#include <Abilities/GameplayAbilityTypes.h>
#include "ROPAbilityStructs.generated.h"

class UROPGameplayAbility;
class UGameplayEffect;

USTRUCT(BlueprintType)
struct FROPAbilityGrantInfo
{
    GENERATED_BODY()

public:
    /* Ability가 부여될때 그 Ability에 추가할 DynamicTag */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    FGameplayTagContainer DynamicAbilityTags;

    /* 부여될 Ability Class */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    TSubclassOf<UROPGameplayAbility> AbilityClass;

    /* 부여될 Ability Level */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    int32 GrantAbilityLevel = 1;

public:
    bool IsValid() const;
};


USTRUCT(BlueprintType)
struct FROPApplyGameplayEffectInfo
{
    GENERATED_BODY()

public:
    /* 적용할 GameplayEffect Class */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    TSubclassOf<UGameplayEffect> ApplyGameplayEffectClass;

    /* 적용할 GameplayEffect Level */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    float Level = 1.f;
    
    /* SetByCaller로 값을 받는 GE에 전달할 값
     * 태그는 MMC가 가져다 사용할 값을 지정하기 위한 태그이다. (MMC는 지정한 태그에 대한 값만 가져다 사용한다)
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta=(Categories="Data"))
    TMap<FGameplayTag, float> SetByCallerMagnitudes;

public:
    bool IsValid() const;
};

/**
 * 서버가 받았지만 아직 어빌리티에 전달하지 못한 클라이언트 이벤트.
 * 받을 어빌리티가 아직 발동 전이거나 수신 델리게이트를 연결하기 전에 도착한 경우 잠시 보관한다.
 */
USTRUCT()
struct FROPPendingAbilityClientEvent
{
    GENERATED_BODY()

    /* 이벤트를 받을 어빌리티 */
    UPROPERTY()
    FGameplayAbilitySpecHandle AbilityHandle;

    /* 그 어빌리티의 어느 발동에 대한 이벤트인지 구분하는 키 (발동 예측 키) */
    UPROPERTY()
    FPredictionKey ActivationPredictionKey;

    /* 이벤트 종류 */
    UPROPERTY()
    FGameplayTag EventTag;

    /* 이벤트와 함께 온 데이터 (비어 있을 수 있다) */
    UPROPERTY()
    FInstancedStruct Payload;

    /* 클라이언트가 이 이벤트와 함께 연 예측 구간의 키 */
    UPROPERTY()
    FPredictionKey EventPredictionKey;

    /* 서버가 받은 시각 (월드 시간, 초) */
    double ReceivedTime = 0.0;
};

/**
 * 서버가 받았지만 아직 발동하지 못한 클라이언트의 어빌리티 발동 요청.
 * 정상 종료를 서버가 정하는 어빌리티(bServerDrivenEnd)가 서버에서 아직 끝나기 전에 다음 발동 요청이 먼저 도착한 경우,
 * 그 어빌리티가 끝날 때까지 잠시 보관한다.
 */
USTRUCT()
struct FROPPendingAbilityActivation
{
    GENERATED_BODY()

    /* 발동할 어빌리티 */
    UPROPERTY()
    FGameplayAbilitySpecHandle AbilityHandle;

    /* 클라이언트의 발동 예측 키 */
    UPROPERTY()
    FPredictionKey PredictionKey;

    /* 발동 요청과 함께 온 이벤트 데이터 (bHasEventData가 켜져 있을 때만 쓴다) */
    UPROPERTY()
    FGameplayEventData EventData;

    bool bHasEventData = false;

    bool bInputPressed = false;

    /* 서버가 받은 시각 (월드 시간, 초) */
    double ReceivedTime = 0.0;
};

/**
 * 회피 중 다시 회피 / 구르기를 요청할 때 조작 중인 클라이언트가 서버로 보내는 내용.
 * (방향 값의 뜻은 아래 EROPDodgeDirection. 서버는 범위와 구간을 스스로 확인한다)
 */
USTRUCT()
struct FROPDodgeChainPayload
{
    GENERATED_BODY()

    /* 이어 갈 회피 방향 (EROPDodgeDirection 값) */
    UPROPERTY()
    uint8 Direction = 0;

    /* 입력 방향 (월드 Yaw, 도). 입력 방향으로 돌아서는 회피에서만 쓴다 */
    UPROPERTY()
    float Yaw = 0.f;

    /* 클라이언트 기준 몇 번째 이어 가기인지 (0부터). 서버 값과 다르면 서로 다른 단계에 있다는 뜻이므로 거부한다 */
    UPROPERTY()
    int32 ChainCount = 0;
};

/**
 * 콤보 연결에 붙이는 확장 데이터의 부모 (내용 없음).
 * 연결(FROPComboLink)이 TInstancedStruct로 하나 가질 수 있다. 조건이 없는 연결은 비워 둔다.
 * 쓰는 쪽이 자식 구조체를 만들어 넣는다. 이 헤더(플레이어·몬스터가 같이 쓰는 헤더)는 자식 구조체의 내용을 모른다.
 *  - 플레이어 : ROPPlayerComboStructs.h (예 : FROPMarkComboLinkExtension = 표식이 있어야 넘어가는 연결)
 *  - 몬스터   : ROPMonsterComboStructs.h (FROPMonsterComboLinkExtension = 거리·각도·확률 조건)
 */
USTRUCT(BlueprintType)
struct FROPComboLinkExtension
{
    GENERATED_BODY()
};

/* 콤보 동작 하나에서 다음 동작으로 가는 연결 */
USTRUCT(BlueprintType)
struct FROPComboLink
{
    GENERATED_BODY()

    /* 꺼 두면 이 연결은 없는 것으로 친다 (찾기·판정에서 건너뛴다). 지우지 않고 남겨 두고 싶은 연결에 쓴다.
       (원작 연결 노티파이의 Enabled. 원작에서 꺼져 있던 연결은 꺼진 채로 옮겨 둔다) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    bool bEnabled = true;

    /* 이 입력이 들어오면 (플레이어 : 입력 태그, 몬스터 : 비워 둔다 = 입력 없이 구간이 열릴 때 Extension의 조건으로 판정) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (Categories = "Input.Ability"))
    FGameplayTag InputTag;

    /* 이 구간 안에서만 넘어갈 수 있다. 현재 동작의 몽타주에 이 태그를 WindowTag로 가진
       입력 구간 노티파이(Input Window (ROP))를 깔아 둔다. 반드시 지정한다 (비워 두면 넘어가지 못한다) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (Categories = "InputWindow.Apply"))
    FGameplayTag ApplyWindowTag;

    /* 이 동작으로 넘어간다 (ActionMontages의 동작 이름) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    FName NextAction;

    /* 다음 동작 몽타주를 이 섹션부터 재생한다 (원작 LinkSkillStartSectionOverride, 예: Link1). 비우면 처음부터 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    FName StartSection;

    /* 확장 데이터 (없어도 된다). 플레이어 연결은 비워 두고, 몬스터 연결은 FROPMonsterComboLinkExtension을 넣는다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (ExcludeBaseStruct))
    TInstancedStruct<FROPComboLinkExtension> Extension;
};

/* 콤보 동작 하나의 연결 목록(TMap Value 감싸기 용도) */
USTRUCT(BlueprintType)
struct FROPComboStep
{
    GENERATED_BODY()

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    TArray<FROPComboLink> Links;
};

/* 콤보가 실행 중이 아닐 때 입력별 시작 동작 */
USTRUCT(BlueprintType)
struct FROPComboStart
{
    GENERATED_BODY()

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (Categories = "Input.Ability"))
    FGameplayTag InputTag;

    /* 캐릭터가 이 태그들을 전부 갖고 있을 때만 해당한다. 비워 두면 조건 없음 (질주 공격, 가드 + 펼친 형태 등에 사용) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    FGameplayTagContainer RequiredTags;

    /* 직전에 재생하던 동작(끊고 들어온 콤보의 동작 이름)이 이 중 하나일 때만 해당한다. 비워 두면 조건 없음.
       이 칸을 채운 줄은 FindStartActionWithPrevious로만 골라진다 (변형 대검 : 직전 공격에 따라 변환 동작이 갈린다) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    TArray<FName> RequiredPreviousActions;

    /* 시작할 동작 (ActionMontages의 동작 이름) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    FName StartAction;
};

/**
 * 낙하 공격 (원작 E_FALLING_ATTACK, 몽타주 MT_<무기>_FA).
 * 낙하 중(State.Reaction.Falling)에 공격 입력이 오면 Starts를 보지 않고 FallAttacks에서 조건이 맞는 첫 줄의 FallAction으로 시작한다 (약 / 강 공통, 원작도 같다).
 * 몽타주는 낙하 루프 섹션이 반복되다가, 착지하면 LandSection으로 넘어가 내려찍는다.
 * 맞는 줄이 없으면 낙하 공격이 없는 무기다 (낙하 중에는 공격하지 못한다).
 */
USTRUCT(BlueprintType)
struct FROPComboFallAttack
{
    GENERATED_BODY()

    /* 캐릭터가 이 태그들을 전부 갖고 있을 때만 해당한다. 비워 두면 조건 없음 (변형 대검 : 펼친 형태면 다른 낙하 공격) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    FGameplayTagContainer RequiredTags;

    /* 낙하 중 공격 입력으로 시작할 동작 (ActionMontages의 동작 이름) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    FName FallAction;

    /* 착지하면 넘어갈 몽타주 섹션 (원작 _end_section_by_landing, 원작 몽타주는 End) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    FName LandSection = TEXT("End");

    /* 낙하 공격이 지정돼 있는지 */
    bool IsSet() const { return !FallAction.IsNone(); }
};

/**
 * 콤보 연결 데이터. 몽타주는 갖지 않고 동작 이름만 다룬다.
 * 서버와 클라이언트가 같은 함수로 다음 동작을 구하므로 동작 이름을 네트워크로 주고받을 필요가 없다.
 */
USTRUCT(BlueprintType)
struct FROPComboData
{
    GENERATED_BODY()

    /* 시작 동작 목록. 위에서부터 검사하므로 조건(RequiredTags)이 있는 항목을 위에 둔다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    TArray<FROPComboStart> Starts;

    /* 낙하 공격 목록. 낙하 중에는 Starts 대신 이것으로 시작한다. 위에서부터 검사하므로 조건(RequiredTags)이 있는 줄을 위에 둔다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    TArray<FROPComboFallAttack> FallAttacks;

    /* 동작 이름 → 그 동작에서 이어질 수 있는 연결 목록 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    TMap<FName, FROPComboStep> Steps;

    /* 입력과 캐릭터 태그에 맞는 시작 동작 이름. 없으면 NAME_None.
       직전 동작 조건(RequiredPreviousActions)이 있는 줄은 보지 않는다 */
    FName FindStartAction(const FGameplayTag& InputTag, const FGameplayTagContainer& OwnerTags) const;

    /* 직전 동작까지 보는 버전.
       직전 동작 조건이 있는 줄 중 (입력, 캐릭터 태그, 직전 동작)이 모두 맞는 줄을 먼저 찾고, 없으면 FindStartAction의 결과.
       → 직전 동작 조건이 있는 줄은 표의 어디에 있든 조건 없는 줄보다 먼저 검사된다 */
    FName FindStartActionWithPrevious(const FGameplayTag& InputTag, const FGameplayTagContainer& OwnerTags, const FName& PreviousAction) const;

    /* 현재 동작에서 (입력, 적용 구간)이 정확히 맞는 연결. 없으면 nullptr.
       같은 입력이라도 구간이 다르면 다른 연결이다 (강공격 + Charge 구간 → SA, 강공격 + Heavy 구간 → CA) */
    const FROPComboLink* FindLink(const FName& CurrentAction, const FGameplayTag& InputTag, const FGameplayTag& ApplyWindowTag) const;

    /* 현재 동작의 연결 목록. 없으면 nullptr (어빌리티가 조건에 맞는 연결을 고를 때 쓴다) */
    const TArray<FROPComboLink>* FindLinks(const FName& CurrentAction) const;

    /* 캐릭터 태그에 맞는 낙하 공격 (조건이 맞는 첫 줄). 없으면 nullptr */
    const FROPComboFallAttack* FindFallAttack(const FGameplayTagContainer& OwnerTags) const;
};

/* 콤보 넘김 요청 시 조작 중인 클라이언트가 서버로 보내는 내용 */
USTRUCT()
struct FROPComboAdvancePayload
{
    GENERATED_BODY()

    /* 어떤 입력으로 넘기는지 */
    UPROPERTY()
    FGameplayTag InputTag;

    /* 어느 적용 구간의 연결로 넘기는지. (InputTag, ApplyWindowTag)로 서버가 자기 연결표에서 연결을 찾는다 */
    UPROPERTY()
    FGameplayTag ApplyWindowTag;

    /* 클라이언트 기준 몇 번째 넘김인지 (0부터). 서버 값과 다르면 서로 다른 단계에 있다는 뜻이므로 거부한다 */
    UPROPERTY()
    int32 AdvanceCount = 0;
};

/* 몽타주 끝에서 이어 갈 동작을 서버가 정했을 때 조작 중인 클라이언트로 보내는 내용 (Event.Ability.Combo.FollowUp) */
USTRUCT()
struct FROPComboFollowUpPayload
{
    GENERATED_BODY()

    /* 어느 동작의 몽타주 끝에 대한 결정인지 */
    UPROPERTY()
    FName FromAction;

    /* 그 동작에 있을 때의 넘김 횟수 (서버 기준). 클라이언트가 같은 단계의 결정인지 확인하는 데 쓴다 */
    UPROPERTY()
    int32 AdvanceCount = 0;

    /* 이어 갈 동작 */
    UPROPERTY()
    FName NextAction;
};

/* 회피 방향. 발동하는 순간 조작 중인 클라이언트가 정해서 발동 요청에 실어 보낸다 (FROPGameplayAbilityTargetData_Dodge) */
UENUM()
enum class EROPDodgeDirection : uint8
{
    /* 타겟잠금 아님 : 입력 방향으로 돌아서 앞으로 */
    FreeForward,
    /* 타겟잠금 아님 : 입력 없음 → 지금 방향 그대로 뒤로 */
    FreeBack,
    /* 타겟잠금 중 : 대상을 본 채 앞 / 뒤 / 왼쪽 / 오른쪽 (입력 없음 = 뒤) */
    LockForward,
    LockBack,
    LockLeft,
    LockRight,
    /* 연속 회피(구르기) : 대시의 구르기 구간에서 다시 눌렀을 때. 입력 방향으로 돌아서 앞으로 / 입력 없음 → 뒤로 */
    RollForward,
    RollBack,

    /* 새 방향은 이 위에 추가한다 (값이 네트워크로 전달되므로 중간에 끼워 넣지 않는다) */
    Count UMETA(Hidden)
};

/**
 * 회피 발동 요청에 실어 보내는 내용 (UROPGA_Dodge).
 * 입력으로 발동할 때 이벤트 데이터의 TargetData에 담겨 발동 요청과 같은 RPC로 서버에 전달된다
 * (UROPGameplayAbility::FillActivationEventData → ActivateAbility의 TriggerEventData->TargetData).
 *
 * TargetData로 네트워크를 건너려면 아래 세 가지가 모두 있어야 한다. (엔진 FGameplayAbilityTargetDataHandle::NetSerialize)
 *  - GetScriptStruct 재정의 : 없으면 부모 타입으로 인식되어 필드가 전달되지 않는다.
 *  - NetSerialize          : 없으면 직렬화할 때 Fatal 로그로 종료된다.
 *  - TStructOpsTypeTraits의 WithNetSerializer
 * 구조체 타입 등록은 엔진이 시작할 때 FGameplayAbilityTargetData의 자식 구조체를 모두 찾아 자동으로 한다.
 */
USTRUCT()
struct FROPGameplayAbilityTargetData_Dodge : public FGameplayAbilityTargetData
{
    GENERATED_BODY()

    /* 회피 방향 */
    UPROPERTY()
    EROPDodgeDirection Direction = EROPDodgeDirection::FreeBack;

    /* 입력 방향 (월드 Yaw, 도). FreeForward에서만 쓴다 */
    UPROPERTY()
    float Yaw = 0.f;

public:
    virtual UScriptStruct* GetScriptStruct() const override
    {
        return FROPGameplayAbilityTargetData_Dodge::StaticStruct();
    }

    bool NetSerialize(FArchive& Ar, class UPackageMap* Map, bool& bOutSuccess)
    {
        uint8 DirectionValue = static_cast<uint8>(Direction);
        Ar << DirectionValue;
        Ar << Yaw;

        if (Ar.IsLoading())
        {
            Direction = static_cast<EROPDodgeDirection>(DirectionValue);
        }

        bOutSuccess = true;
        return true;
    }
};

template<>
struct TStructOpsTypeTraits<FROPGameplayAbilityTargetData_Dodge> : public TStructOpsTypeTraitsBase2<FROPGameplayAbilityTargetData_Dodge>
{
    enum
    {
        WithNetSerializer = true
    };
};

/**
 * 플레이어 콤보 공격 발동 요청에 실어 보내는 내용 (UROPGA_PlayerComboAttack).
 * 공격 키를 누른 순간 조작 중인 클라이언트가 판정한 값을 서버에 알린다.
 * (네트워크 전달 조건은 FROPGameplayAbilityTargetData_Dodge 설명과 같다)
 */
USTRUCT()
struct FROPGameplayAbilityTargetData_ComboStart : public FGameplayAbilityTargetData
{
    GENERATED_BODY()

    /* 질주 중(또는 질주를 막 놓은 직후)에 누른 공격인지 */
    UPROPERTY()
    bool bSprinting = false;

public:
    virtual UScriptStruct* GetScriptStruct() const override
    {
        return FROPGameplayAbilityTargetData_ComboStart::StaticStruct();
    }

    bool NetSerialize(FArchive& Ar, class UPackageMap* Map, bool& bOutSuccess)
    {
        uint8 Flags = bSprinting ? 1 : 0;
        Ar << Flags;

        if (Ar.IsLoading())
        {
            bSprinting = (Flags & 1) != 0;
        }

        bOutSuccess = true;
        return true;
    }
};

template<>
struct TStructOpsTypeTraits<FROPGameplayAbilityTargetData_ComboStart> : public TStructOpsTypeTraitsBase2<FROPGameplayAbilityTargetData_ComboStart>
{
    enum
    {
        WithNetSerializer = true
    };
};

/**
 * 아이템 사용 발동 요청에 실어 보내는 내용 (UROPGA_UseItem).
 * 단축키는 활성 퀵슬롯의 항목, 인벤토리 메뉴는 고른 항목을 담는다.
 * (네트워크 전달 조건은 FROPGameplayAbilityTargetData_Dodge 설명과 같다)
 */
USTRUCT()
struct FROPGameplayAbilityTargetData_ItemUse : public FGameplayAbilityTargetData
{
    GENERATED_BODY()

    /* 사용할 인벤토리 항목 */
    UPROPERTY()
        FGuid EntryId;

public:
    virtual UScriptStruct* GetScriptStruct() const override
    {
        return FROPGameplayAbilityTargetData_ItemUse::StaticStruct();
    }

    bool NetSerialize(FArchive& Ar, class UPackageMap* Map, bool& bOutSuccess)
    {
        Ar << EntryId;

        bOutSuccess = true;
        return true;
    }
};

template<>
struct TStructOpsTypeTraits<FROPGameplayAbilityTargetData_ItemUse> : public TStructOpsTypeTraitsBase2<FROPGameplayAbilityTargetData_ItemUse>
{
    enum
    {
        WithNetSerializer = true
    };
};