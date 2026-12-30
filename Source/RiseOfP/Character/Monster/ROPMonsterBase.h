// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Character/ROPCharacterBase.h>
#include <Data/Stat/ROPMonsterStatData.h>
#include <Character/Interface/ROPTargetLockInterface.h>
#include <GenericTeamAgentInterface.h>
#include <Character/Defines/ROPCharacterStructs.h>
#include <Character/Defines/ROPCharacterEnums.h>
#include <AI/Defines/ROPAIEnums.h>
#include "ROPMonsterBase.generated.h"

class UROPItemDropComponent;
class UROPAbilitySystemComponent;
class UROPAbilitySet;
class UROPAttributeSetCommon;
class UROPAttributeSetMonster;
class UBehaviorTree;
class UROPMoveMontageComponent;
class UROPMonsterSkillComponent;
class UROPMonsterSkillSetData;
class UROPHurtboxComponent;
class UROPHeadTagComponent;

/**
 * 캐릭터 - 몬스터 베이스 클래스
 *
 * 몬스터는 PlayerState가 없으므로 AbilitySystemComponent와 AttributeSet을 자기 자신이 가진다
 * (Owner = Avatar = 몬스터).
 */
UCLASS(Abstract)
class RISEOFP_API AROPMonsterBase : public AROPCharacterBase
                                  , public IROPTargetLockInterface
                                  , public IGenericTeamAgentInterface
{
	GENERATED_BODY()

public:
    AROPMonsterBase(const FObjectInitializer& ObjectInitializer);

#pragma region[Interfaces]
protected:
    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

public:
    /* IROPTargetLockInterface : 숨김이 아니고 체력이 남아 있으면 잠글 수 있다 */
    virtual bool CanBeTargetLocked() const override;

    /* IROPTargetLockInterface : TargetLockSocketName 소켓 위치 + TargetLockLocationOffset (소켓이 없으면 캡슐 기준) */
    virtual FVector GetTargetLockLocation() const override;

    /* IROPTargetLockInterface : 잠금 위치, 캡슐 중심, 캡슐 위쪽 */
    virtual void GetTargetLockCheckPoints(TArray<FVector>& OutPoints) const override;

    /* IROPTargetLockInterface : 캡슐 중심 + 절반 높이 × AttackAimCapsuleHeightRatio (자세와 무관) */
    virtual FVector GetAttackAimLocation() const override;

    /* IROPTargetLockInterface : 잠금 마커 위젯 컴포넌트 표시 (잠근 플레이어의 머신에서만 불림) */
    virtual void SetTargetLockMarkerVisible(bool bVisible) override;

    /**
     * IGenericTeamAgentInterface : 몬스터 팀. AI 감지가 다른 몬스터를 같은 팀(Friendly)으로 보게 한다.
     * (폰에 팀이 없으면 Neutral로 판정되고, AI 컨트롤러 BP의 시야 설정이 Neutral도 감지해서 몬스터끼리 대상으로 잡았다)
     */
    virtual FGenericTeamId GetGenericTeamId() const override;
#pragma endregion

#pragma region[Parent Functions Override]
protected:
    virtual void PostInitializeComponents() override;
    virtual void BeginPlay() override;
#pragma endregion

#pragma region[Downed / Dead]
private:
    /* State.Downed / State.Dead 태그 변화 → 기절·사망한 동안 캡슐이 Pawn을 무시 (시체가 길을 막지 않음). 모든 머신 */
    void HandleDownedOrDeadTagChanged(const FGameplayTag Tag, int32 NewCount);
    
    /* Server - 스탯 테이블의 에르고를 모든 플레이어에게 지급 */
    void GrantErgoReward() const;
    
    /* Server - 드랍 컴포넌트가 있으면 아이템을 떨어뜨린다 */
    void DropItems() const;
#pragma endregion

#pragma region[Equipment]
private:
    /* InitialEquipments를 장비 컴포넌트에 넣는다 (서버) */
    void ApplyInitialEquipments();
#pragma endregion

#pragma region[Target Lock]
private:
    /* 잠금 마커 위젯 클래스 지정 + 잠금 위치(소켓 또는 캡슐)에 붙이기. PostInitializeComponents(게임 월드)에서 호출 */
    void SetupTargetLockMarker();
#pragma endregion

#pragma region[AI]
public:
    /* 이 몬스터가 실행할 Behavior Tree (블랙보드는 트리 에셋에 지정된 것을 사용) */
    UFUNCTION(BlueprintPure, Category = "AI")
    UBehaviorTree* GetBehaviorTree() const { return BehaviorTree; }
    EROPMonsterInitialBehavior GetInitialBehavior() const { return InitialBehavior; }

    /* 화면에 보이는 이름 (보스 체력바 등). BP 기본값이라 클라이언트도 같은 값을 갖는다 */
    UFUNCTION(BlueprintPure, Category = "Character")
    const FText& GetDisplayName() const { return DisplayName; }

    /* 종족 (원작 _npc_kind). BP 기본값이라 클라이언트도 같은 값을 갖는다 */
    UFUNCTION(BlueprintPure, Category = "Character")
    EROPMonsterKind GetMonsterKind() const { return MonsterKind; }

    float GetReturnDistance() const { return ReturnDistance; }
    float GetRoamRadius() const { return RoamRadius; }

    /* 대상 주변에 다른 몬스터가 몇 마리 있으면 물러날지 (스탯 테이블의 PassiveAllyCount). 0이면 물러나지 않는다 */
    int32 GetPassiveAllyCount() const;

    /* 퍼펫 스트링에 맞으면 끌려오는 몬스터인지 (스탯 테이블의 bCanBeWirePulled). 테이블이 없으면 false */
    bool CanBeWirePulled() const;
private:
    /* 복귀 거리 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Return", meta = (AllowPrivateAccess))
    float ReturnDistance = 4000.0f;

    /* 배회 범위 */
    UPROPERTY(EditAnywhere, Category = "AI|Roam", meta = (ClampMin = "0"))
    float RoamRadius = 600.f;

#pragma endregion

#pragma region[Member Functions]
public:
    /* 이동 몽타주 컴포넌트 반환 */
    UFUNCTION(BlueprintPure, Category = "Character|Component|MoveMontage")
    UROPMoveMontageComponent* GetMoveMontageComponent() const;

    /* 스킬 쿨타임 컴포넌트 반환 */
    UFUNCTION(BlueprintPure, Category = "Character|Component|MonsterSkill")
    UROPMonsterSkillComponent* GetMonsterSkillComponent() const { return MonsterSkillComponent; }

    /* HeadTag(머리 위 HUD바) 컴포넌트 반환 */
    UFUNCTION(BlueprintPure, Category = "Character|Component|MonsterSkill")
    UROPHeadTagComponent* GetHeadTagComponent() const { return HeadTagComponent; }

    // Hurtbox 반환
    UFUNCTION(BlueprintPure, Category = "Character|Component|Hurtbox")
    UROPHurtboxComponent* GetHurtboxComponent() const { return HurtboxComponent; }

    // 초기 상태 설정.
    UFUNCTION(BlueprintCallable, Category = "Character|InitialBehavior")
    void SetInitialBehavior(EROPMonsterInitialBehavior Behavior) { InitialBehavior = Behavior; }
    
private:
    /* 초기 Ability 부여 및 GameplayEffect 적용 (서버) */
    void GiveInitialAbilitySet();
#pragma endregion

private:
    /* 초기 Ability 및 GameplayEffect 적용 여부 */
    uint8 bGrantedInitialAbilitySet : 1;

private:
    /* 이 몬스터가 실행할 Behavior Tree. 배치된 인스턴스에서 바꿀 수 있다. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (AllowPrivateAccess))
    TObjectPtr<UBehaviorTree> BehaviorTree;

    /* 이 몬스터의 스킬 세트. 몬스터 스킬 컴포넌트가 이걸로 스킬 테이블을 만든다 (초기 쿨타임 등).
       배치된 인스턴스에서 바꿀 수 있다 (같은 BP를 쓰는 무기형·맨손형 등) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (AllowPrivateAccess))
    TObjectPtr<UROPMonsterSkillSetData> SkillSet;

    /* 처음 생성됐을 때 하는 행동. AI 컨트롤러가 BT를 시작할 때 블랙보드 키(InitialBehavior)에 넣는다. 배치된 인스턴스에서 바꿀 수 있다. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (AllowPrivateAccess))
    EROPMonsterInitialBehavior InitialBehavior = EROPMonsterInitialBehavior::Opening;

    /* 화면에 보이는 이름 (보스 체력바 등) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character", meta = (AllowPrivateAccess))
    FText DisplayName;

    /* 종족 (원작 NPCInfo의 _npc_kind). 보스 처치 알림이 이 값으로 아이콘을 고른다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character", meta = (AllowPrivateAccess))
    EROPMonsterKind MonsterKind = EROPMonsterKind::None;

    /* 몬스터의 기본 스탯 초기화 정보 */
    UPROPERTY(EditDefaultsOnly, Category = "AbilitySystem", meta = (AllowPrivateAccess))
    FROPMonsterStatInitializeData InitialStatData;

    /**
     * 처음 장비. BP 기본값으로 정하고, 배치된 인스턴스에서 바꿀 수 있다
     * (원작은 같은 몬스터 BP라도 NPC 코드에 따라 무기를 들거나 맨손이다).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment", meta = (AllowPrivateAccess))
    TArray<FROPMonsterInitialEquipment> InitialEquipments;

private:
    /* 타겟잠금 대상이 될 수 있는지 (원작 소환물·장식용 몬스터 등은 끈다) */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock")
    bool bCanBeTargetLocked = true;

    /**
     * 잠금 위치 소켓. 원작은 몬스터 스켈레톤마다 LockOn_Base 소켓(대개 Bip001-Spine1/Spine2 + 앞쪽 오프셋)을 둔다.
     * 메시에 이 소켓이 없으면 캡슐 중심 + 절반 높이 × TargetLockCapsuleHeightRatio를 쓴다.
     */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock")
    FName TargetLockSocketName = TEXT("LockOn_Base");

    /* 잠금 위치 추가 오프셋 (월드 축). 원작 몬스터 BP의 MonsterCameraModifier.LockOnLocationOffset에 해당 */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock")
    FVector TargetLockLocationOffset = FVector::ZeroVector;

    /* 소켓이 없을 때 쓰는 높이 (캡슐 중심에서 절반 높이에 곱하는 비율) */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock")
    float TargetLockCapsuleHeightRatio = 0.4f;

    /**
     * 공격이 노릴 높이 (캡슐 중심에서 절반 높이에 곱하는 비율). 플레이어의 공격 높이 보정이 쓴다.
     * 사람형(절반 높이 100)이면 발 위 140 cm, 들개(40)면 56 cm.
     */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock")
    float AttackAimCapsuleHeightRatio = 0.4f;

    /* 잠금 마커 위젯 블루프린트 (UROPTargetLockMarkerWidget 자식). 몬스터 공용 BP(ROPMonsterCharacterBP)에서 지정한다 */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock")
    TSubclassOf<class UROPTargetLockMarkerWidget> TargetLockMarkerWidgetClass;

    /**
     * 잠금 마커 (화면 공간 위젯, 기본 숨김). 잠금 위치(소켓 또는 캡슐 기준)에 붙는다.
     * 띄울 위젯은 TargetLockMarkerWidgetClass(위젯 블루프린트)로 지정한다.
     */
    UPROPERTY(VisibleAnywhere, Category = "TargetLock")
    TObjectPtr<class UWidgetComponent> TargetLockMarkerComponent;

    /* 머리 위 체력바 (원작 HeadTagComponent). 위젯·소켓·높이·사용 여부는 몬스터 BP에서 정한다 */
    UPROPERTY(VisibleAnywhere, Category = "HeadTag")
    TObjectPtr<class UROPHeadTagComponent> HeadTagComponent;

private:
    /* 이동 몽타주 재생·복제 (BT 이동 태스크가 사용) */
    UPROPERTY(VisibleAnywhere, Category = "Character|Component|MoveMontage")
    TObjectPtr<UROPMoveMontageComponent> MoveMontageComponent;

    /* 스킬 쿨타임 (BT Use Skill 노드와 몬스터 콤보 어빌리티가 사용, 서버) */
    UPROPERTY(VisibleAnywhere, Category = "Character|Component|MonsterSkill")
    TObjectPtr<UROPMonsterSkillComponent> MonsterSkillComponent;

    // Hurtbox
    UPROPERTY(VisibleAnywhere, Category = "Character|Component|Hurtbox")
    TObjectPtr<UROPHurtboxComponent> HurtboxComponent;
    
    /*  아이템 드롭 컴포넌트 */
    UPROPERTY(VisibleAnywhere, Category="Character|Component|ItemDrop")
    TObjectPtr<UROPItemDropComponent> ItemDropComponent;

    /* 기본 부여할 Ability 및 GameplayEffect Set */
    UPROPERTY(EditDefaultsOnly, Category = "AbilitySystem", meta = (AllowPrivateAccess))
    TObjectPtr<UROPAbilitySet> InitialAbilitySet;

    /* Ability System Component */
    UPROPERTY(VisibleAnywhere, Category = "AbilitySystem")
    TObjectPtr<UROPAbilitySystemComponent> AbilitySystemComponent;

    /* 공통 Attribute (체력, 공격력, 방어력) */
    UPROPERTY(VisibleAnywhere, Category = "AbilitySystem")
    TObjectPtr<UROPAttributeSetCommon> AttributeSetCommon;

    /* 몬스터 전용 Attribute (그로기 게이지) */
    UPROPERTY(VisibleAnywhere, Category = "AbilitySystem")
    TObjectPtr<UROPAttributeSetMonster> AttributeSetMonster;
};
