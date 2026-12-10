// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <GameplayTagContainer.h>
#include <GameplayAbilitySpecHandle.h>
#include <GameplayPrediction.h>
#include <StructUtils/InstancedStruct.h>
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
 * 콤보 연결 조건 (몬스터용). 구간이 열렸을 때 대상과의 거리·각도·확률을 보고 이 연결로 넘어갈지 정한다.
 * 원작 LAnimNotifyState_NPCSkillLink의 SkillLinkOverride { ConditionRange, SkillDistMax, SkillRangeAngleStart/End }에 대응.
 * bEnabled가 꺼져 있으면(플레이어 연결의 기본) 조건 없이 통과한다.
 */
USTRUCT(BlueprintType)
struct FROPComboLinkCondition
{
    GENERATED_BODY()

    /* 조건 사용 여부. 끄면 항상 통과 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    bool bEnabled = false;

    /* 대상까지 거리(cm, 수평) 최소 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (EditCondition = "bEnabled", ClampMin = "0"))
    float DistanceMin = 0.f;

    /* 대상까지 거리(cm, 수평) 최대. 0이면 제한 없음 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (EditCondition = "bEnabled", ClampMin = "0"))
    float DistanceMax = 0.f;

    /*
     * 대상 방향 각도 범위(도). 원작 표기 그대로 몬스터 기준 시계 모양:
     *
     *                0 (정면)
     *        300             60
     *     270 (왼쪽)        90 (오른쪽)
     *        240            120
     *               180 (뒤)
     *
     * Start에서 출발해 시계 방향(오른쪽으로 도는 방향)으로 End까지가 허용 범위다.
     *  - 300 -> 60  : 300(왼쪽 앞) -> 0(정면) -> 60(오른쪽 앞) = 정면 좌우 60도씩 (앞쪽 120도 부채꼴)
     *  - 300 -> 150 : 300(왼쪽 앞) -> 0 -> 150(오른쪽 뒤쪽) = 왼쪽 60도, 오른쪽 150도까지
     *  - 60 -> 300  : 오른쪽 앞에서 뒤를 돌아 왼쪽 앞까지 = 뒤쪽 240도 (숫자 순서가 다르면 다른 범위)
     * Start와 End가 같으면 방향 제한 없음.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (EditCondition = "bEnabled", ClampMin = "0", ClampMax = "360"))
    float AngleStart = 0.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (EditCondition = "bEnabled", ClampMin = "0", ClampMax = "360"))
    float AngleEnd = 0.f;

    /* 위 조건이 맞을 때 실제로 넘어갈 확률(%) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (EditCondition = "bEnabled", ClampMin = "0", ClampMax = "100"))
    float Chance = 100.f;

public:
    /* 거리·각도 조건 (확률 제외). bEnabled가 꺼져 있으면 true */
    bool IsTargetInRange(const FVector& SelfLocation, const FRotator& SelfRotation, const FVector& TargetLocation) const;

    /* 확률 굴림. bEnabled가 꺼져 있으면 true */
    bool RollChance() const;

    /* 정면 기준 시계 방향 각도(0~360)가 [AngleStart -> AngleEnd] 범위 안인지 */
    bool IsAngleInRange(float ClockwiseAngle) const;
};

/* 콤보 동작 하나에서 다음 동작으로 가는 연결 */
USTRUCT(BlueprintType)
struct FROPComboLink
{
    GENERATED_BODY()

    /* 이 입력이 들어오면 (플레이어 : 입력 태그, 몬스터 : 비워 둔다 = 입력 없이 구간이 열릴 때 조건으로 판정) */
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

    /* 넘어가기 위한 대상 조건 (몬스터용, 플레이어는 꺼 둔다) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    FROPComboLinkCondition Condition;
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

    /* 캐릭터가 이 태그를 갖고 있을 때만 해당한다. 비워 두면 조건 없음 (질주 공격 등에 사용) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    FGameplayTag RequiredTag;

    /* 시작할 동작 (ActionMontages의 동작 이름) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    FName StartAction;
};

/**
 * 콤보 연결 데이터. 몽타주는 갖지 않고 동작 이름만 다룬다.
 * 서버와 클라이언트가 같은 함수로 다음 동작을 구하므로 동작 이름을 네트워크로 주고받을 필요가 없다.
 */
USTRUCT(BlueprintType)
struct FROPComboData
{
    GENERATED_BODY()

    /* 시작 동작 목록. 위에서부터 검사하므로 조건(RequiredTag)이 있는 항목을 위에 둔다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    TArray<FROPComboStart> Starts;

    /* 동작 이름 → 그 동작에서 이어질 수 있는 연결 목록 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    TMap<FName, FROPComboStep> Steps;

    /* 입력과 캐릭터 태그에 맞는 시작 동작 이름. 없으면 NAME_None */
    FName FindStartAction(const FGameplayTag& InputTag, const FGameplayTagContainer& OwnerTags) const;

    /* 현재 동작에서 (입력, 적용 구간)이 정확히 맞는 연결. 없으면 nullptr.
       같은 입력이라도 구간이 다르면 다른 연결이다 (강공격 + Charge 구간 → SA, 강공격 + Heavy 구간 → CA) */
    const FROPComboLink* FindLink(const FName& CurrentAction, const FGameplayTag& InputTag, const FGameplayTag& ApplyWindowTag) const;

    /* 현재 동작의 연결 목록. 없으면 nullptr (어빌리티가 조건에 맞는 연결을 고를 때 쓴다) */
    const TArray<FROPComboLink>* FindLinks(const FName& CurrentAction) const;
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
