// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <LevelObject/ROPLevelObject.h>
#include <Character/Interface/ROPInteractableInterface.h>
#include "ROPTreasureChest.generated.h"

class UArrowComponent;
class UROPItemDropComponent;
class UAnimSequence;
class USkeletalMeshComponent;
class UROPInteractableComponent;

UENUM(BlueprintType)
enum class EROPTreasureChestState : uint8
{
    Closed,     // 닫힘 (누구나 열 수 있다)
    Opening,    // 한 명이 여는 중 (다른 플레이어는 상호작용할 수 없다)
    Opened      // 열림 (되돌아가지 않는다)
};

/**
 * 보물 상자 (원작 BP_PropChest_*)
 *
 * 상호작용하면 Event.Interact.TreasureChest를 돌려준다 → 여는 Ability가 발동한다.
 * 상태는 서버가 정하고 모두에게 복제한다. 먼저 선점한 한 명만 열 수 있다.
 * 저장하지 않으므로 맵을 다시 불러오면(다음 원정) 닫힌 상태로 돌아간다.
 *
 * 모양(스켈레탈 메시)은 BP 자식이 컴포넌트로 추가한다.
 */
UCLASS()
class RISEOFP_API AROPTreasureChest : public AROPLevelObject, public IROPInteractableInterface
{
    GENERATED_BODY()

public:
    AROPTreasureChest();

#pragma region [IROPInteractableInterface]
public:
    virtual FGameplayTag GetInteractionEventTag(const AActor* Interactor) const override;
    virtual FVector GetInteractionLocation() const override;
    virtual float GetInteractionRadius() const override;
    virtual FText GetInteractionDisplayName() const override { return DisplayName; }
    /* 닫혀 있을 때는 서 있는 각도에 따라 가능 여부가 바뀐다 */
    virtual bool NeedsContinuousCheck() const override { return ChestState == EROPTreasureChestState::Closed; }
#pragma endregion

#pragma region [Parent Functions Override]
public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void PostInitializeComponents() override;
#pragma endregion

#pragma region [Member Functions]
public:
    /* 서버 : 열기 시작. 먼저 부른 한 명만 true */
    bool TryClaim(AActor* Interactor);

    /* 서버 : 열기 전에 끊겼을 때 닫힘으로 되돌린다. 선점한 본인이 아니거나 이미 열렸으면 무시 */
    void ReleaseClaim(const AActor* Interactor);

    /* 서버 : 뚜껑을 연다. 선점한 본인이 처음 불렀을 때만 true */
    bool TryOpen(const AActor* Interactor);
    
    /* 여는 플레이어가 설 자리와 바라볼 방향 */
    FTransform GetStandTransform() const;

private:
    /* 서버 : 상태를 바꾸고 복제한다 */
    void SetChestState(EROPTreasureChestState NewState);

    /* 서버 : 선점한 플레이어 정보를 지운다 */
    void ClearClaimer();
    
    /* 상자 정면의 열 수 있는 각도 안에 있는지 */
    bool IsInFront(const AActor* Interactor) const;

    UFUNCTION()
    void OnRep_ChestState();

    /* 여는 중에 플레이어가 사라졌을 때 (접속 종료 등) */
    UFUNCTION()
    void HandleClaimerDestroyed(AActor* DestroyedActor);

    /* 열린 뒤 지난 시간에 맞춰 뚜껑을 재생한다. 이미 다 열렸을 시간이면 열린 자세로 둔다 */
    void PlayOpenAnimation() const;
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 안내 문구의 {Name}에 들어갈 이름 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TreasureChest")
    FText DisplayName;

    /* 뚜껑이 열리는 애니메이션 (원작 AS_Open). 마지막 자세가 열린 모습이다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "TreasureChest|Animation")
    TObjectPtr<UAnimSequence> OpenAnimation;

    /* 애니메이션에서 뚜껑이 열리기 시작하는 시간 (원작 MT_TreasureChest는 2.49초부터 재생한다) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "TreasureChest|Animation", meta = (ClampMin = "0.0", ForceUnits = "s"))
    float OpenAnimationStartTime = 2.49f;
    
    /* 정면에서 좌우로 이 각도 안에서만 열 수 있다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "TreasureChest", meta = (ClampMin = "0.0", ClampMax = "180.0", ForceUnits = "deg"))
    float OpenHalfAngle = 60.f;

private:
    UPROPERTY(ReplicatedUsing = OnRep_ChestState)
    EROPTreasureChestState ChestState = EROPTreasureChestState::Closed;

    /* 열린 서버 시각. 늦게 본 클라이언트가 뚜껑 애니메이션을 건너뛰는 데 쓴다 */
    UPROPERTY(Replicated)
    float OpenServerTime = 0.f;

    /* 서버 전용 : 여는 중인 플레이어 */
    TWeakObjectPtr<AActor> Claimer;
#pragma endregion

#pragma region [Components]
protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> SceneRoot;

    /* 상호작용 대상 트리거. 구의 중심이 거리 판정의 기준점이다 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UROPInteractableComponent> InteractableComponent;
    
    /* 아이템이 나타나는 위치 (상자 안). BP에서 옮길 수 있다 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> ItemSpawnPoint;

    /* 드랍 테이블과 픽업 BP는 상자 BP마다 지정한다 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UROPItemDropComponent> ItemDropComponent;
    
    /* 여는 플레이어가 설 자리. 화살표는 상자를 바라보게 둔다 (화살표의 반대쪽이 상자의 정면이다) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UArrowComponent> StandPoint;

private:
    /* BP 자식이 추가한 상자 메시 */
    UPROPERTY(Transient)
    TObjectPtr<USkeletalMeshComponent> ChestMesh;
#pragma endregion
};