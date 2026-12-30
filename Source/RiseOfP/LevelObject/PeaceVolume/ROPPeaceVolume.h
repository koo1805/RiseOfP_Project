// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <LevelObject/ROPLevelObject.h>
#include <ActiveGameplayEffectHandle.h>
#include "ROPPeaceVolume.generated.h"

class AROPPlayerCharacter;
class UAbilitySystemComponent;
class UBoxComponent;
class UGameplayEffect;

/**
 * 비무장 구역 (원작 Peace_Volume : 호텔 안 전체에 깔려 있고 트레이닝 공간만 비어 있다)
 *
 * 플레이어가 구역 안에 있는 동안 서버가 PeaceEffectClass(State.Peace를 붙이는 무한 지속 GE)를 걸어 둔다.
 * 무기를 넣고 꺼내는 동작과 전투 행동 차단은 여기서 하지 않는다 (State.Peace 태그를 보는 쪽이 한다).
 *
 * 구역 모양 : 이 액터에 붙은 박스 컴포넌트 전부. 기본 박스(ZoneBox) 외에 BP나 배치한 액터에서 박스를 더 추가할 수 있다.
 * 어느 박스든 하나라도 겹쳐 있으면 안에 있는 것으로 본다. 이어지는 박스는 서로 조금 겹치게 놓는다.
 *
 * 판정은 서버에서만 하고 복제하지 않는다 (태그는 GE가 복제한다).
 */
UCLASS()
class RISEOFP_API AROPPeaceVolume : public AROPLevelObject
{
    GENERATED_BODY()

public:
    AROPPeaceVolume();

protected:
    virtual void PostInitializeComponents() override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

#pragma region [Member Functions]
private:
    UFUNCTION()
    void HandleZoneBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

    UFUNCTION()
    void HandleZoneEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

    /* 구역 안 캐릭터의 조종자가 바뀌었다. ASC가 PlayerState에 있어서, 구역 안에서 스폰된 캐릭터는 겹친 뒤에야 ASC가 정해진다 */
    UFUNCTION()
    void HandlePlayerControllerChanged(APawn* Pawn, AController* OldController, AController* NewController);

    /* 지금 겹친 박스가 있는지 보고 구역 안 목록에 넣거나 뺀다 */
    void RefreshPlayer(AROPPlayerCharacter* Player);

    /* 캐릭터의 캡슐이 구역 박스 중 하나라도 겹쳐 있는지 */
    bool IsInsideZone(const AROPPlayerCharacter* Player) const;

private:
    /* 구역 안 플레이어 하나와 그 플레이어에게 걸어 둔 GE */
    struct FPeaceEntry
    {
        TWeakObjectPtr<AROPPlayerCharacter> Player;
        TWeakObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;
        FActiveGameplayEffectHandle EffectHandle;

        /* 걸어 둔 GE를 뺀다 */
        void RemoveEffect();
    };

    /* 구역 안 목록에서 이 플레이어의 위치. 없으면 INDEX_NONE */
    int32 FindEntryIndex(const AROPPlayerCharacter* Player) const;

    /* 구역 안 캐릭터의 지금 ASC에 GE를 건다. ASC가 바뀌었으면 이전 ASC에서는 뺀다 */
    void ApplyPeace(FPeaceEntry& Entry);
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 구역 안에 있는 동안 걸어 둘 GE (State.Peace를 부여하는 무한 지속) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PeaceVolume")
    TSubclassOf<UGameplayEffect> PeaceEffectClass;

private:
    /* 구역 안에 있는 플레이어 (서버에서만 채운다) */
    TArray<FPeaceEntry> PlayersInside;

    /* 구역을 이루는 박스 전부 (게임 시작 때 모은다) */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UBoxComponent>> ZoneBoxes;
#pragma endregion

#pragma region [Components]
protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> SceneRoot;

    /* 기본 구역 박스. 크기·위치는 배치한 뒤 이 컴포넌트에서 맞춘다 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UBoxComponent> ZoneBox;
#pragma endregion
};
