// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/CapsuleComponent.h>
#include <GameplayTagContainer.h>
#include "ROPInteractorComponent.generated.h"

class UROPInteractableComponent;
class APawn;
class AController;

/* 상호작용 대상이 바뀌었을 때 (이전 대상, 새 대상). 새 대상이 nullptr이면 대상 없음 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FROPOnInteractionTargetChanged, AActor*, OldTarget, AActor*, NewTarget);

/**
 * 상호작용자 캡슐 (플레이어 캐릭터, 프로필 ROPInteractCapsule)
 *
 * 대상 트리거(UROPInteractableComponent)와 겹친 액터 중 IROPInteractableInterface가 빈 태그가 아닌 것을 후보로 두고,
 * 거리 + 정면 각도 점수가 가장 좋은 하나를 현재 대상으로 고른다.
 *
 * 감지는 조작 중인 머신에서만 한다 (서버·다른 클라이언트에서는 콜리전을 꺼 둔다).
 * 서버는 감지 결과를 믿지 않고, 상호작용 어빌리티가 ValidateInteraction()으로 다시 검사한다.
 *
 * 대상 다시 고르기
 *  - 겹침 시작·끝, 후보의 상호작용 가능 여부 변경(OnInteractionStateChanged)
 *  - 후보가 둘 이상일 때만 틱 (몸을 돌리거나 움직이면 겹침 이벤트 없이 순위가 바뀌므로)
 *  - 입력 순간 (RefreshTarget()를 직접 부른다)
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class RISEOFP_API UROPInteractorComponent : public UCapsuleComponent
{
    GENERATED_BODY()

public:
    UROPInteractorComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

#pragma region[Parent Functions Override]
public:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
#pragma endregion

#pragma region[Member Functions]
public:
    /* 후보 중 대상을 다시 고른다 (조작 중인 머신). 입력 순간에 부르면 몸 방향이 바로 반영된다 */
    UFUNCTION(BlueprintCallable, Category = "Interaction")
    void RefreshTarget();

    /* 현재 대상 (조작 중인 머신만 의미 있음) */
    UFUNCTION(BlueprintPure, Category = "Interaction")
    AActor* GetCurrentTarget() const { return CurrentTarget.Get(); }

    /* 현재 대상에게 보낼 이벤트 태그 (대상이 없거나 지금 불가능하면 빈 태그) */
    UFUNCTION(BlueprintPure, Category = "Interaction")
    FGameplayTag GetCurrentEventTag() const;

    /* 현재 대상의 표시 이름 (대상이 없거나 이름이 없으면 빈 문구) */
    UFUNCTION(BlueprintPure, Category = "Interaction")
    FText GetCurrentDisplayName() const;

    /**
     * 감지를 막는다 (예 : 내가 기절·사망한 동안). 막으면 콜리전을 끄고 후보·대상을 비운다.
     * 조작 중인 머신이 아니면 막지 않아도 원래 꺼져 있다.
     */
    UFUNCTION(BlueprintCallable, Category = "Interaction")
    void SetDetectionBlocked(bool bBlocked);

    /* 서버 검증 거리 (상호작용자 위치 ~ 대상 GetInteractionLocation()) */
    float GetMaxInteractDistance() const { return MaxInteractDistance; }

    /**
     * 서버 검증 : Target이 인터페이스를 구현하고, Interactor에게 빈 태그가 아닌 이벤트 태그를 주고, 거리 안인지.
     * 통과하면 true와 이벤트 태그.
     */
    static bool ValidateInteraction(const AActor* Interactor, const AActor* Target, float MaxDistance, FGameplayTag& OutEventTag);

public:
    /* 대상이 바뀌었을 때 (조작 중인 머신) */
    UPROPERTY(BlueprintAssignable, Category = "Interaction")
    FROPOnInteractionTargetChanged OnInteractionTargetChanged;

private:
    /* 소유 폰이 이 머신에서 조작 중이고 막혀 있지 않으면 감지를 켜고, 아니면 끈다 */
    void UpdateDetectionEnabled();

    UFUNCTION()
    void HandleControllerChanged(APawn* Pawn, AController* OldController, AController* NewController);

    UFUNCTION()
    void HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

    UFUNCTION()
    void HandleEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

    void AddCandidate(UROPInteractableComponent* Interactable);
    void RemoveCandidate(UROPInteractableComponent* Interactable);
    void ClearCandidates();

    void HandleCandidateStateChanged(UROPInteractableComponent* Interactable);

    /* 점수 (낮을수록 좋음) */
    float ScoreCandidate(const AActor* Candidate) const;

    void SetCurrentTarget(AActor* NewTarget);
#pragma endregion

#pragma region[Member Variables]
protected:
    /* 검증 거리 (cm, 상호작용자 액터 위치 ~ 대상 GetInteractionLocation(). 대상의 GetInteractionRadius()만큼 더 허용한다).
       감지가 닿는 거리(캡슐 앞 85 + 반지름 55 + 대상 트리거 반경 120 = 약 260)보다 커야 감지된 대상이 검증에서 떨어지지 않는다 */
    UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "0"))
    float MaxInteractDistance = 300.f;

    /* 점수의 거리 기준 (cm). 거리 / 이 값 = 거리 점수 */
    UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "1"))
    float DistanceScoreScale = 200.f;

    /* 정면 각도 점수 가중치. (1 - 정면 내적) / 2 × 이 값 (정면 0, 옆 0.5, 뒤 1 × 가중치) */
    UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "0"))
    float FacingScoreWeight = 1.f;

private:
    struct FCandidate
    {
        TWeakObjectPtr<UROPInteractableComponent> Interactable;
        FDelegateHandle StateChangedHandle;
    };

    TArray<FCandidate> Candidates;

    TWeakObjectPtr<AActor> CurrentTarget;

    bool bDetectionEnabled = false;

    /* SetDetectionBlocked로 막힘 */
    bool bDetectionBlocked = false;
#pragma endregion
};
