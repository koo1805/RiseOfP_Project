// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AIController.h>
#include <GameplayTagContainer.h>
#include <Game/State/InGame/ROPGSInGame.h>
#include "ROPAIController.generated.h"

class UAIPerceptionComponent;
class UAbilitySystemComponent;
class UBehaviorTree;
class AROPCharacterBase;

/**
 * AI Controller Base 클래스
 */
UCLASS()
class RISEOFP_API AROPAIController : public AAIController
{
	GENERATED_BODY()
public:
    AROPAIController();

    UFUNCTION(BlueprintCallable, Category = AI)
    virtual void RunAI();

    UFUNCTION(BlueprintCallable, Category = AI)
    virtual void StopAI();

    // 지금 퍼셉션이 감지하고 있는 타겟캐릭터 목록 (대상 선정은 BT 서비스가 한다)
    const TArray<TObjectPtr<AROPCharacterBase>>& GetCandidateCharacters() const { return CandidateCharacter; }

    /* 감지와 무관하게 항상 후보로 보는 대상을 정한다 (서버). 보스전처럼 대상이 시야 밖에 있어도 놓치지 않아야 할 때 쓴다.
       빈 목록을 넣으면 해제. 쓰러진 대상을 빼는 것은 지금처럼 대상 선정 서비스가 한다 */
    void SetForcedCandidates(const TArray<AROPCharacterBase*>& InCandidates);

protected:
    // 빙의하면 몬스터의 BehaviorTree를 실행하고, 빙의가 풀리면 멈춘다 (서버)
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;

    // 실행할 트리 = 몬스터에 지정된 트리, 없으면 이 컨트롤러의 DefaultBTAsset
    UBehaviorTree* FindBehaviorTree() const;

    // 몬스터의 시작 행동(AROPMonsterBase::InitialBehavior)을 블랙보드 키(InitialBehaviorKeyName)에 넣는다. 키가 없는 트리면 아무것도 안 함
    void WriteInitialBehavior();

private:
    // 시야에 액터 감지되었을 경우 실행되는 델리게이트용 함수. 
    UFUNCTION()
    void PerceptionUpdated(const TArray<AActor*>& Actor);

    /* 후보 목록을 다시 만든다 = 지금 감지 중인 캐릭터 + 항상 후보로 보는 대상 */
    void RefreshCandidates();

    /* 플레이어 전멸 시 발동할 델리케이트용 함수. */
    UFUNCTION()
    void OnInGamePhaseChanged(EROPInGamePhase NewPhase, EROPInGamePhase OldPhase);

private:
    /**
     * 낙하 / 착지 / 피격 중 트리 중단 (서버).
     * 폰의 ASC에 State.Reaction.Falling 또는 State.Reaction.Landing이 붙어 있는 동안 BehaviorTree를 멈추고,
     * 둘 다 빠지면 루트부터 다시 돌린다. 트리가 그대로 돌면 이동 태스크의 이동 몽타주가 낙하·착지 몽타주를 덮어쓴다.
     * 트리 에셋에 조건을 붙이지 않고 여기서 한 번에 처리한다 (몬스터 종류와 무관).
     *  - 감시하는 태그는 이 셋뿐이다. State.Reaction 가지 전체가 아니다 (피격 등 다른 반응에는 관여하지 않는다)
     *  - 이미 멈춰 있는 트리(사망 등)는 건드리지 않고, 쓰러졌거나 죽은 상태면 다시 돌리지 않는다
     *  - 확인 로그 : ROP.Debug.Falling 1 -> "AI tree SUSPEND / RESUME"
     */
    void BindReactionTags(APawn* InPawn);
    void UnbindReactionTags();
    void HandleReactionTagChanged(const FGameplayTag Tag, int32 NewCount);
    void RefreshReactionSuspend();


private:
    // 낙하 / 착지 / 피격 태그를 감시 중인 ASC와 연결 핸들
    TWeakObjectPtr<UAbilitySystemComponent> ReactionAbilitySystemComponent;
    FDelegateHandle FallingTagChangedHandle;
    FDelegateHandle LandingTagChangedHandle;
    FDelegateHandle HitTagChangedHandle;

    // 낙하 / 착지 때문에 이 컨트롤러가 트리를 멈춘 상태인지
    bool bTreeSuspendedByReaction = false;

private:
    // 타겟 캐릭터 후보 = Perception컴포넌트가 감지 중인 캐릭터 + 항상 후보로 보는 대상
    UPROPERTY()
    TArray<TObjectPtr<AROPCharacterBase>> CandidateCharacter;

    // 감지와 무관하게 항상 후보로 보는 대상 (SetForcedCandidates)
    TArray<TWeakObjectPtr<AROPCharacterBase>> ForcedCandidates;

private:
    // 몬스터에 트리가 지정되지 않았을 때 쓸 트리. 블랙보드는 트리 에셋에 지정된 것을 쓴다.
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = AI, meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UBehaviorTree> DefaultBTAsset;

    // 시작 행동을 넣을 블랙보드 enum 키 이름 (EROPMonsterInitialBehavior)
    UPROPERTY(EditDefaultsOnly, Category = AI, meta = (AllowPrivateAccess = "true"))
    FName InitialBehaviorKeyName = TEXT("InitialBehavior");

private:
    // AI 퍼셉션
    UPROPERTY(BlueprintReadWrite, Category = AI, meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UAIPerceptionComponent> PerceptionComp;
};
