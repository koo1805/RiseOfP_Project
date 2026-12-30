// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <LevelObject/ROPLevelObject.h>
#include <Character/Interface/ROPInteractableInterface.h>
#include <Item/Defines/ROPItemStructs.h>
#include "ROPItemPickup.generated.h"

class UNiagaraSystem;
class UROPInteractableComponent;

/**
 * 떨어진 아이템 (몬스터 드랍)
 *
 * 서버가 스폰하고 모두에게 복제한다. 먼저 주운 한 명이 담긴 아이템을 전부 갖는다.
 * 상호작용하면 Event.Interact.Pickup을 돌려준다 → 줍기 Ability(UROPGA_Pickup)가 발동한다.
 * 담긴 아이템 목록은 서버에만 있다. 모양(메시·이펙트)은 BP 자식이 추가한다.
 */
UCLASS()
class RISEOFP_API AROPItemPickup : public AROPLevelObject, public IROPInteractableInterface
{
    GENERATED_BODY()

public:
    AROPItemPickup();

#pragma region [IROPInteractableInterface]
public:
    virtual FGameplayTag GetInteractionEventTag(const AActor* Interactor) const override;
    virtual FText GetInteractionDisplayName() const override { return DisplayName; }
#pragma endregion

public :
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void Destroyed() override;
    
protected:
    virtual void BeginPlay() override;
    
public:
    /* 서버 : 담을 아이템 지정 (스폰 직후) */
    void SetItems(const TArray<FROPDropItem>& InItems) { Items = InItems; }

    /* 서버 : 상호작용한 플레이어에게 준다. 하나라도 받았으면 픽업을 없애고 true, 하나도 못 받았으면 남기고 false */
    bool TryGiveItems(const AActor* Interactor);
    
private:
    void PlayLoopEffect();

protected:
    /* 안내 문구의 {Name}에 들어갈 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Pickup")
    FText DisplayName;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UROPInteractableComponent> InteractableComponent;
    
    /* 떨어지는 순간 */
    UPROPERTY(EditDefaultsOnly, Category = "Pickup|Effect")
    TObjectPtr<UNiagaraSystem> StartEffect;

    /* 바닥에 놓여 있는 동안 */
    UPROPERTY(EditDefaultsOnly, Category = "Pickup|Effect")
    TObjectPtr<UNiagaraSystem> LoopEffect;

    /* 주웠을 때 */
    UPROPERTY(EditDefaultsOnly, Category = "Pickup|Effect")
    TObjectPtr<UNiagaraSystem> EndEffect;

    /* StartEffect를 재생하고 LoopEffect로 넘어갈 때까지의 시간 (원본 0.93초) */
    UPROPERTY(EditDefaultsOnly, Category = "Pickup|Effect", meta = (ClampMin = "0.0"))
    float LoopStartDelay = 0.93f;

private:
    /* 서버 전용 */
    UPROPERTY(Transient)
    TArray<FROPDropItem> Items;
    
    /* 떨어진 서버 시각. 늦게 본 클라이언트가 StartEffect를 건너뛰는 데 쓴다 */
    UPROPERTY(Replicated)
    float DropServerTime = 0.f;
};