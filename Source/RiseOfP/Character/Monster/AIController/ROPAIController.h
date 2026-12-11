// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AIController.h>
#include "ROPAIController.generated.h"

class UAIPerceptionComponent;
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

    // 쿨타임 첫 초기화
    UFUNCTION()
    void InitializedCooldown();

private:
    // Perception컴포넌트에 의해 감지된 타겟 캐릭터 후보
    UPROPERTY()
    TArray<TObjectPtr<AROPCharacterBase>> CandidateCharacter;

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

    // 스킬 모음
    UPROPERTY(EditDefaultsOnly, Category = SkillData, meta = (AllowPrivateAccess = "true"))
    TObjectPtr<class UROPMonsterSkillSetData> SkillsData;
};
