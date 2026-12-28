// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <LevelObject/ROPLevelObject.h>
#include <Character/Interface/ROPInteractableInterface.h>
#include <Game/Defines/ROPGameEnums.h>
#include "ROPBossGate.generated.h"

class UROPInteractableComponent;
class UBoxComponent;
class USphereComponent;
class UArrowComponent;
class UAbilitySystemComponent;
class AGameStateBase;
class AROPGSInGame;
class AROPBossGate;
class AController;
class APlayerState;

/* 플레이어가 막에 상호작용했다 (서버에서만). 받는 쪽(GameMode)이 입장시킬지 판단한다 */
DECLARE_MULTICAST_DELEGATE_TwoParams(FROPOnBossGateInteracted, AROPBossGate* /*Gate*/, AController* /*Interactor*/);

/* 이 막으로 들어가는 입장이 어느 단계에 닿았다 (서버에서만. 통과 Ability가 몽타주 노티파이를 받아 알린다) */
DECLARE_MULTICAST_DELEGATE_TwoParams(FROPOnBossGateEntryStageReached, AROPBossGate* /*Gate*/, EROPBossEntryStage /*Stage*/);

/* 이 막으로 들어가는 플레이어 한 명의 입장 동작(통과 또는 대기 후 등장)이 끝났다 (서버에서만. bCancelled = 끝까지 가지 못하고 끊김) */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FROPOnBossGateEntryFinished, AROPBossGate* /*Gate*/, AActor* /*Participant*/, bool /*bCancelled*/);

/* 지금 이 막으로 입장할 수 있는지 (AROPBossGate::CheckEntry) */
enum class EROPBossGateEntryCheck : uint8
{
    Ready,              // 입장할 수 있다
    NotExploring,       // 탐험 단계가 아니다 (인게임이 아닌 맵 포함)
    EntryInProgress,    // 이미 입장이 진행 중이다
    PlayerMissing,      // 캐릭터가 없는 플레이어가 있다 (또는 접속한 플레이어가 없다)
    PlayerDown,         // 쓰러졌거나 죽은 플레이어가 있다
    NotGathered,        // 모임 범위 밖에 있는 플레이어가 있다
};

/**
 * 보스방 입구의 막 (원작 LFogGateObject, 에르고 벽)
 *
 * 하는 일
 *  - 막는다 : 닫혀 있는 동안 차단 상자(Blocker)가 캐릭터와 카메라를 막는다
 *  - 상호작용 대상 : 입장할 수 있으면 Event.Interact.BossGate, 전원이 모이지 않았으면 Event.Interact.BossGateNotReady(안내 문구만)
 *  - 알린다 : 서버에서 상호작용을 받으면 OnInteracted, 통과 동작의 진행은 OnEntryStageReached / OnEntryFinished를 낸다.
 *            입장시킬지, 단계를 넘길지는 받는 쪽(AROPGMInGame)이 판단한다
 *  - 보여 준다 : AROPGSInGame의 보스방 입장 내용을 보고, 자기 막의 입장이 WallOpen 단계인 동안 열려 있다.
 *               열리고 닫힐 때 BP 이벤트(OnGateOpened / OnGateClosed)를 부르고 연출(머티리얼 디졸브 등)은 BP가 만든다
 *
 * 입장 가능 판정(CheckEntry) : 탐험 단계 + 진행 중인 입장 없음 + 접속한 전원이 쓰러지지 않은 채 모임 범위(GatherTrigger) 안.
 * 클라이언트의 판정은 안내 문구용이고, 실제 입장은 서버(GameMode)가 같은 함수로 다시 확인한다.
 *
 * 레벨에 배치하는 액터이고 복제하지 않는다 (상태는 GameState가 복제한다). SetOpen은 부른 머신에서만 바뀐다.
 * 모양(막 판 메시)은 BP 자식이 컴포넌트로 추가한다.
 */
UCLASS()
class RISEOFP_API AROPBossGate : public AROPLevelObject, public IROPInteractableInterface
{
    GENERATED_BODY()

public:
    AROPBossGate();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

#pragma region [IROPInteractableInterface]
public:
    virtual FGameplayTag GetInteractionEventTag(const AActor* Interactor) const override;
    virtual FVector GetInteractionLocation() const override;
    virtual float GetInteractionRadius() const override;
    virtual FText GetInteractionDisplayName() const override { return DisplayName; }
#pragma endregion

#pragma region [Member Functions]
public:
    /* 상호작용한 플레이어가 설 자리 (월드 기준 위치·방향) */
    UFUNCTION(BlueprintPure, Category = "BossGate")
    FTransform GetStandTransform() const;

    /* 대기하던 플레이어가 안쪽에서 등장할 자리들. 게임모드가 플레이어마다 하나씩 골라 대기 Ability에 넘긴다 */
    TArray<USceneComponent*> GetAppearPoints() const;

    /* 보스방 안쪽에 플레이어를 다시 세울 자리들 (통과자가 도착하는 자리, 등장 자리 두 곳 순서).
       보스 페이즈가 바뀔 때 게임모드가 플레이어마다 하나씩 골라 옮긴다 */
    TArray<USceneComponent*> GetResetPoints() const;

public:
    /* 막을 열거나 닫는다 (부른 머신에서만). 열리면 캐릭터를 막지 않고 상호작용할 수 없다.
       인게임에서는 GameState의 보스방 입장 내용이 바뀔 때 스스로 부른다 */
    UFUNCTION(BlueprintCallable, Category = "BossGate")
    void SetOpen(bool bNewOpen);

    UFUNCTION(BlueprintPure, Category = "BossGate")
    bool IsOpen() const { return bOpen; }

protected:
    /* 막이 열렸다 : 여기서 사라지는 연출을 재생한다 */
    UFUNCTION(BlueprintImplementableEvent, Category = "BossGate", meta = (DisplayName = "On Gate Opened"))
    void K2_OnGateOpened();

    /* 막이 닫혔다 : 여기서 나타나는 연출을 재생한다 */
    UFUNCTION(BlueprintImplementableEvent, Category = "BossGate", meta = (DisplayName = "On Gate Closed"))
    void K2_OnGateClosed();

private:
    /* 차단 상자의 충돌을 지금 상태(bOpen)에 맞춘다 */
    void RefreshBlocker();

public:
    /* 상호작용 Ability(UROPGA_EnterBossGate)가 서버에서 부른다 → OnInteracted */
    void NotifyInteracted(AController* Interactor);

    /* 입장 동작 Ability(UROPGA_BossEntryWalk / UROPGA_BossEntryFollow)가 서버에서 부른다 → OnEntryStageReached / OnEntryFinished */
    void NotifyEntryStageReached(EROPBossEntryStage Stage);
    void NotifyEntryFinished(AActor* Participant, bool bCancelled);

    /* 지금 이 막으로 입장할 수 있는지. 서버 = 실제 판정, 클라이언트 = 안내 문구용 */
    EROPBossGateEntryCheck CheckEntry() const;

    /* 로그용 */
    static const TCHAR* EntryCheckToString(EROPBossGateEntryCheck Check);

private:
    /* 인게임 GameState의 단계·보스방 입장 내용 변경을 구독한다 (인게임이 아닌 맵에서는 아무것도 하지 않는다) */
    void BindInGameGameState(AGameStateBase* GameState);
    void UnbindInGameGameState();

    UFUNCTION()
    void HandleInGamePhaseChanged(EROPInGamePhase NewPhase, EROPInGamePhase OldPhase);
    void HandleBossEntryChanged();

    /* 접속한 플레이어 목록이 바뀌었다 (클라이언트는 PlayerState가 캐릭터보다 늦게 복제될 수 있다) → 입장 가능 여부를 다시 본다 */
    void HandlePlayerStateListChanged(APlayerState* PlayerState);

    /* 단계나 입장 내용이 바뀌었다 → 이 막의 입장이 WallOpen 단계면 열고 아니면 닫는다 + 상호작용 안내 갱신 */
    void RefreshGateState();

    /* 진행 중인 보스방 입장이 이 막에서 시작됐는지 */
    bool IsEntryGate() const;

private:
    UFUNCTION()
    void HandleGatherBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

    UFUNCTION()
    void HandleGatherEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

    /* 모임 범위 안 플레이어의 기절·사망 태그 변화를 구독 / 해제 (안내 문구용. 화면이 있는 머신에서만) */
    void BindGatheredPlayer(AActor* PlayerActor);
    void UnbindGatheredPlayer(AActor* PlayerActor);
    void UnbindAllGatheredPlayers();
    void HandleGatheredPlayerTagChanged(const FGameplayTag Tag, int32 NewCount);

    /* 입장 가능 여부가 바뀌었으면 상호작용자가 대상(안내 문구)을 다시 고르게 한다 */
    void UpdateReady();

public:
    UROPInteractableComponent* GetInteractableComponent() const { return InteractableComponent; }
    UBoxComponent* GetBlocker() const { return Blocker; }
    USphereComponent* GetGatherTrigger() const { return GatherTrigger; }
#pragma endregion

public:
    /* 플레이어가 막에 상호작용했다 (서버에서만) */
    FROPOnBossGateInteracted OnInteracted;

    /* 입장이 어느 단계에 닿았다 / 통과 동작이 끝났다 (서버에서만) */
    FROPOnBossGateEntryStageReached OnEntryStageReached;
    FROPOnBossGateEntryFinished OnEntryFinished;

#pragma region [Member Variables]
protected:
    /* 표시 이름 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BossGate")
    FText DisplayName;

    /* 열려 있는지 여부 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BossGate")
    bool bOpen = false;

private:
    /* 모임 범위 안 플레이어 하나의 태그 구독 */
    struct FGatheredPlayerBinding
    {
        TWeakObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;
        FDelegateHandle DownedHandle;
        FDelegateHandle DeadHandle;
    };

    TMap<TWeakObjectPtr<AActor>, FGatheredPlayerBinding> GatheredPlayerBindings;

    TWeakObjectPtr<AROPGSInGame> BoundInGameGameState;
    FDelegateHandle GameStateSetHandle;
    FDelegateHandle BossEntryChangedHandle;
    FDelegateHandle PlayerStateAddedHandle;
    FDelegateHandle PlayerStateRemovedHandle;

    /* 마지막으로 알린 입장 가능 여부 (바뀔 때만 상호작용 안내를 갱신한다) */
    bool bLastReady = false;
#pragma endregion

#pragma region [Components]
protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> SceneRoot;

    /* 상호작용 대상 트리거 (구). 이 구의 중심이 거리 판정·UI 기준 위치다. 배치한 뒤 이 컴포넌트를 옮겨 맞춘다 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UROPInteractableComponent> InteractableComponent;

    /* 상호작용한 플레이어가 설 자리 : 위치와 바라볼 방향(화살표 방향 = 막 쪽). 에디터에서만 화살표로 보인다. 배치한 뒤 이 컴포넌트를 옮겨 맞춘다.
       통과 동작이 이 자리에서 시작하도록 맞추는 데 쓴다 (이후 단계) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UArrowComponent> StandPoint;

    /* 대기하던 플레이어가 안쪽에서 등장할 자리 두 곳 : 위치와 바라볼 방향. 에디터에서만 화살표로 보인다. 배치한 뒤 옮겨 맞춘다 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UArrowComponent> AppearPointA;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UArrowComponent> AppearPointB;

    /* 통과한 플레이어가 안쪽에 도착하는 자리 : 위치와 바라볼 방향. 에디터에서만 화살표로 보인다. 배치한 뒤 옮겨 맞춘다.
       통과 동작은 이 자리를 쓰지 않는다 (몽타주가 끝난 곳에 선다). 보스 페이즈가 바뀌어 플레이어를 다시 세울 때 쓴다 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UArrowComponent> WalkerArrivePoint;

    /* 닫혀 있는 동안 캐릭터(Pawn)와 카메라를 막는 상자. 크기·위치는 BP에서 막 판에 맞춘다 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UBoxComponent> Blocker;

    /* 모임 범위 (구). 접속한 전원의 캐릭터가 이 안에 있어야 입장할 수 있다. 반경은 BP·인스턴스에서 조정 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USphereComponent> GatherTrigger;
#pragma endregion
};
