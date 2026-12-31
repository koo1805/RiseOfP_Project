// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/Character.h>
#include <AbilitySystemInterface.h>
#include <Character/Defines/ROPCharacterStructs.h>
#include <GameplayTagAssetInterface.h>
#include "ROPCharacterBase.generated.h"

class UROPAttributeSetCommon;
class UMotionWarpingComponent;
class UROPEquipmentActorComponent;
class UROPActionGroupComponent;
class UROPDefenseWindowComponent;
class UROPMaterialVaryingComponent;
class UROPCapsuleComponent;
class UMaterialInterface;
class UROPItemData;
class UAnimMontage;
class UMeshComponent;
struct FGameplayTag;

UCLASS(Abstract)
class RISEOFP_API AROPCharacterBase : public ACharacter
                                    , public IAbilitySystemInterface
                                    , public IGameplayTagAssetInterface
{
	GENERATED_BODY()

public:
	AROPCharacterBase(const FObjectInitializer& ObjectInitializer);

#pragma region[Interfaces]
protected:
    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
    virtual void GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const override;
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

    /* 머티리얼 연출(몸 윤곽 빛남 등) 재생 컴포넌트 반환 */
    UFUNCTION(BlueprintPure, Category = "Character|Component|MaterialVarying")
    UROPMaterialVaryingComponent* GetMaterialVaryingComponent() const;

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

    /* 무기를 넣거나 꺼냈을 때 (서버와 모든 클라이언트에서 불린다) */
    void OnHandleWeaponSheathedChanged(bool bSheathed);

    /* 지금 무기 상태에 맞는 ActionGroup을 적용한다 : 넣고 있으면 비무장 그룹, 아니면 든 무기의 그룹 (무기가 없으면 기본 그룹) */
    void RefreshActionGroup();

    /**
     * 기절·사망한 동안 캐릭터 캡슐이 Pawn 채널을 무시하게 한다 (다른 플레이어·몬스터가 밟고 지나감, 시체가 길을 막지 않음).
     * 캡슐 콜리전 자체는 끄지 않는다 (바닥·벽 판정과 루트 모션 이동은 그대로).
     * 상태는 캡슐(UROPCapsuleComponent)이 관리한다. 여기는 전달만 한다.
     * 기절·사망 태그가 복제되므로, 태그 변화에서 부르면 서버와 모든 클라이언트에서 같이 바뀐다.
     * (플레이어 = 상호작용 상태 갱신에서, 몬스터 = 자기 ASC의 태그 이벤트에서 부른다)
     */
    void SetIgnorePawnWhileDowned(bool bIgnore);

public:
    /**
     * 몽타주 구간 동안 캡슐이 Pawn 채널을 무시하게 한다 (원작 LAnimNotifyState_MoveCollisionDisable, 다른 캐릭터를 뚫고 지나감).
     * 구간 노티파이(UROPAnimNotifyState_MoveCollisionDisable)가 시작에 Push, 끝에 Pop을 부른다.
     * SourceId = 구간을 낸 몽타주 인스턴스 ID (몽타주가 아니면 INDEX_NONE). 겹친 구간은 목록에 하나씩 쌓인다.
     * Pop은 그 ID가 목록에 있을 때만 하나 뺀다 (시작을 적용하지 않은 재생의 끝이 다른 재생의 구간을 닫지 않게).
     * 몽타주가 재생되는 모든 머신(서버, 조작 중인 클라이언트, 다른 클라이언트)에서 각자 바뀐다.
     * 캡슐 응답은 두 캡슐 중 약한 쪽을 따르므로 이쪽만 무시해도 상대 캡슐과 서로 통과한다.
     * 상태는 캡슐(UROPCapsuleComponent)이 관리한다 : 구간이 끝날 때 다른 캐릭터와 겹쳐 있으면 떨어질 때까지 통과를 이어 간다.
     */
    void PushMoveCollisionDisable(int32 SourceId);
    void PopMoveCollisionDisable(int32 SourceId);

    /* 루트 캡슐 (생성자에서 ACharacter의 기본 캡슐 자리에 UROPCapsuleComponent를 쓴다) */
    UROPCapsuleComponent* GetROPCapsuleComponent() const;

public:
    /**
     * 몽타주 구간 동안 캐릭터 메시(몸과 딸린 메시)와 장비 액터를 숨긴다 (원작 LAnimNotifyState_HideMesh).
     * 구간 노티파이(UROPAnimNotifyState_HideMesh)가 시작에 Push, 끝에 Pop을 부른다. SourceId 짝짓기는 충돌 끄기와 같다.
     * 각 머신에서 따로 숨긴다(복제하지 않음). 숨겨도 애니메이션은 계속 돈다(VisibilityBasedAnimTickOption).
     */
    void PushHideMesh(int32 SourceId);
    void PopHideMesh(int32 SourceId);

    /* 액터를 통째로 숨길 때 붙어 있는 장비 액터도 같이 숨긴다. 숨김 값은 엔진이 복제하고, 클라이언트에서도 이 함수가 불린다 */
    virtual void SetActorHiddenInGame(bool bNewHidden) override;

    /**
     * 몸 메시를 복사한 분신을 만들어 몽타주를 재생한다 (원작 LAnimNotifyState_PlayCopyMeshAnimation).
     * 딸린 메시(머리카락·얼굴 등)는 분신을 따라가게 복사하고, 장비 액터의 메시도 같은 소켓에 복사해 붙인다.
     * 분신은 순수 연출이다 : 충돌 없음, 복제하지 않음, 데디케이티드 서버에서는 만들지 않는다.
     * 분신 몽타주의 노티파이는 분신 메시에서 불린다 (나이아가라 노티파이는 분신에 붙은 무기 복사본의 소켓을 먼저 찾는다).
     * OverrideMaterial을 주면 분신의 모든 슬롯을 그 머티리얼로 그린다 (원작 분신의 푸른 반투명 몸).
     */
    void BeginCopyMeshAnimation(int32 SourceId, UAnimMontage* Montage, UMaterialInterface* OverrideMaterial = nullptr);
    void EndCopyMeshAnimation(int32 SourceId);

    /**
     * 지금 모습을 이루는 메시들. CreateAppearanceCopy가 복사하는 것과 같다 (바뀌었는지 볼 때도 이것으로 볼 것).
     * OutBodyMeshes = 몸에 붙은 이 캐릭터의 메시 (몸 자신은 빠짐), OutEquipmentMeshes = 장비 목록에 있는 장비 액터의 메시
     * ExcludedSlotTag를 주면 그 종류의 장비는 뺀다
     */
    void GetAppearanceMeshes(TArray<UMeshComponent*>& OutBodyMeshes, TArray<UMeshComponent*>& OutEquipmentMeshes, const FGameplayTag& ExcludedSlotTag) const;

    /**
     * 지금 모습(몸, 몸에 붙은 메시, 장비 액터의 메시)을 복사해 AttachParent에 붙인다. 충돌 없음, 자세는 부른 쪽이 재생한다.
     * 복사본은 AttachParent의 액터가 갖는다. 몸 복사본을 돌려주고, 만든 메시를 모두 OutComponents에 더한다 (몸이 맨 앞).
     * ExcludedSlotTag를 주면 그 종류의 장비는 복사하지 않는다 (빈 태그 = 전부 복사).
     */
    USkeletalMeshComponent* CreateAppearanceCopy(USceneComponent* AttachParent, const FTransform& BodyTransform, UMaterialInterface* OverrideMaterial, TArray<TObjectPtr<UMeshComponent>>& OutComponents, const FGameplayTag& ExcludedSlotTag) const;

    /* 지금 떠 있는 분신들의 메시 컴포넌트를 OutComponents에 더한다 */
    void GetCopyMeshComponents(TArray<UMeshComponent*>& OutComponents) const;

private:
    /* 숨김 구간이 하나라도 있으면 메시·장비를 숨기고, 없으면 숨긴 것만 되돌린다 */
    void RefreshMeshHidden();

    /* Source 메시와 같은 모양(메시·머티리얼·그림자)의 임시 메시 컴포넌트를 만든다. 등록·부착은 부르는 쪽이 한다 */
    UMeshComponent* CreateCopyMeshComponent(UObject* CopyOuter, const UMeshComponent* Source, UMaterialInterface* OverrideMaterial) const;

private:
    // bServerBoneRefresh가 true면 서버에서 Mesh를 AlwaysTickPoseAndRefreshBones로 바꾸고 URO(Update Rate Optimization)를 끔
    void ApplyServerBoneRefresh();
#pragma endregion

private:
    /* 메시 숨김 : 열려 있는 숨김 구간들의 출처, 숨김 구간이 숨긴 메시 컴포넌트들(원래 숨겨져 있던 것은 넣지 않아 되돌리지 않는다) */
    TArray<int32> HideMeshSources;
    TArray<TWeakObjectPtr<UMeshComponent>> MeshesHiddenByNotify;
    bool bEquipmentHiddenByNotify = false;

    /* 분신 (구간마다 하나) */
    UPROPERTY(Transient)
    TArray<FROPCopyMeshInstance> CopyMeshInstances;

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

    /* 머티리얼 연출 재생 컴포넌트 (각 머신에서 따로 재생, 복제 없음) */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UROPMaterialVaryingComponent> MaterialVaryingComponent;

protected:
    /* 서버 판정 대상 여부 플래그
       - true면 서버(데디케이티드, 리슨 호스트)에서 Mesh Bone을 화면과 상관없이 매 프레임 갱신
       - 플레이어/몬스터 생성자에서 켠다 (NPC는 판정 대상이 아니라 꺼 둔다) */
    UPROPERTY(VisibleDefaultsOnly, Category = "Character|Hit")
    uint8 bServerBoneRefresh : 1 = false;
};
