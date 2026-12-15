// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/Character.h>
#include <AbilitySystemInterface.h>
#include "ROPCharacterBase.generated.h"

class UROPAttributeSetCommon;
class UMotionWarpingComponent;
class UROPEquipmentActorComponent;
class UROPActionGroupComponent;
class UROPDefenseWindowComponent;
class UROPItemData;
struct FGameplayTag;

UCLASS(Abstract)
class RISEOFP_API AROPCharacterBase : public ACharacter
                                    , public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AROPCharacterBase(const FObjectInitializer& ObjectInitializer);

#pragma region[Interfaces]
protected:
    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
#pragma endregion

#pragma region[Parent Functions Override]
protected:
    virtual void BeginPlay() override;
    virtual void PostInitializeComponents() override;
#pragma endregion

#pragma region[Member Functions]
public:
    /* 모션 워핑 컴포넌트 반환 */
    UFUNCTION(BlueprintPure, Category = "Character|Component|MotionWarping")
    UMotionWarpingComponent* GetMotionWarpingComponent() const;

    UFUNCTION(BlueprintPure, Category = "Character|Component|EquipmentActor")
    UROPEquipmentActorComponent* GetEquipmentActorComponent() const;

    /* 액션 그룹(애님 레이어, 몽타주) 관리 컴포넌트 반환 */
    UFUNCTION(BlueprintPure, Category = "Character|Component|ActionGroup")
    UROPActionGroupComponent* GetActionGroupComponent() const;

    /* 방어 구간 기록 컴포넌트 반환 (회피 무적, 퍼펙트 가드 등. 서버 전용 데이터) */
    UFUNCTION(BlueprintPure, Category = "Character|Component|DefenseWindow")
    UROPDefenseWindowComponent* GetDefenseWindowComponent() const;

    /* 현재 체력 / 최대 체력. 공통 AttributeSet이 없으면 0 */
    UFUNCTION(BlueprintPure, Category = "AbilitySystem|Attributes")
    float GetHealth() const;

    UFUNCTION(BlueprintPure, Category = "AbilitySystem|Attributes")
    float GetMaxHealth() const;

    /* 기절(State.Downed) 또는 사망(State.Dead) 상태인지. AbilitySystemComponent가 없으면(NPC, PlayerState 연결 전) false */
    UFUNCTION(BlueprintPure, Category = "AbilitySystem|State")
    bool IsDownedOrDead() const;

public:
    /*
     * 공통 AttributeSet. AttributeSet은 AbilitySystemComponent의 소유 액터에 있으므로
     * (플레이어 = PlayerState, 몬스터 = 자기 자신) AbilitySystemComponent를 거쳐 찾는다.
     * AbilitySystemComponent가 없으면(NPC, PlayerState 연결 전) nullptr.
     */
    const UROPAttributeSetCommon* GetCommonAttributeSet() const;

protected:
    /*
     * 장비 액터 변경 이벤트 처리 함수 (서버와 모든 클라이언트에서 불린다)
     * 무기 묶음이면 그 무기의 ActionGroup을 적용하고, 무기가 없어지면 기본 그룹으로 되돌린다.
     */
    virtual void OnHandleEquipmentActorChanged(const FGameplayTag& SlotTag, const FPrimaryAssetId& ItemId, const UROPItemData* ItemData);

    /**
     * 기절·사망한 동안 캐릭터 캡슐이 Pawn 채널을 무시하게 한다 (다른 플레이어·몬스터가 밟고 지나감, 시체가 길을 막지 않음).
     * 캡슐 콜리전 자체는 끄지 않는다 (바닥·벽 판정과 루트 모션 이동은 그대로).
     * 기절·사망 태그가 복제되므로, 태그 변화에서 부르면 서버와 모든 클라이언트에서 같이 바뀐다.
     * (플레이어 = 상호작용 상태 갱신에서, 몬스터 = 자기 ASC의 태그 이벤트에서 부른다)
     */
    void SetIgnorePawnWhileDowned(bool bIgnore);

private:
    // bServerBoneRefresh가 true면 서버에서 Mesh를 AlwaysTickPoseAndRefreshBones로 바꾸고 URO(Update Rate Optimization)를 끔
    void ApplyServerBoneRefresh();
#pragma endregion

private:
    /* SetIgnorePawnWhileDowned : 지금 Pawn을 무시 중인지, 무시하기 전 캡슐의 Pawn 응답 */
    bool bIgnoringPawnWhileDowned = false;
    TEnumAsByte<ECollisionResponse> SavedCapsulePawnResponse = ECR_Block;

private:
    /* 모션워핑 컴포넌트 */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UMotionWarpingComponent> MotionWarpingComponent;

    /* 장비 액터 관리 컴포넌트 반환 */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UROPEquipmentActorComponent> EquipmentActorComponent;

    /* 액션 그룹(애님 레이어, 몽타주) 관리 컴포넌트 */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UROPActionGroupComponent> ActionGroupComponent;

    /* 방어 구간 기록 컴포넌트 (서버 전용 데이터, 피격 판정이 조회한다) */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UROPDefenseWindowComponent> DefenseWindowComponent;

protected:
    /* 서버 판정 대상 여부 플래그
       - true면 서버(데디케이티드, 리슨 호스트)에서 Mesh Bone을 화면과 상관없이 매 프레임 갱신
       - 플레이어/몬스터 생성자에서 켠다 (NPC는 판정 대상이 아니라 꺼 둔다) */
    UPROPERTY(VisibleDefaultsOnly, Category = "Character|Hit")
    uint8 bServerBoneRefresh : 1 = false;
};
