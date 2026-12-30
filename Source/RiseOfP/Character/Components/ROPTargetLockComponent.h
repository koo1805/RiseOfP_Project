// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include "ROPTargetLockComponent.generated.h"

class APlayerController;

/* 잠금 대상이 바뀌었을 때 (이전 대상, 새 대상). 새 대상이 nullptr이면 잠금 해제 */
DECLARE_MULTICAST_DELEGATE_TwoParams(FROPOnLockedTargetChanged, AActor* /*OldTarget*/, AActor* /*NewTarget*/);

/**
 * 타겟잠금 컴포넌트 (플레이어 캐릭터)
 *
 * 대상 찾기는 조작 중인 클라이언트가 카메라 기준으로 한다 (카메라는 그 머신에만 있다).
 * 정한 대상은 서버로 보내고(ServerSetLockedTarget), 서버가 검증한 뒤 다른 클라이언트에 복제한다.
 * 서버는 이 대상으로 캐릭터 회전(이동 컴포넌트의 Focus 상태)을 계산한다.
 *
 * 대상 고르기
 *  - 처음 잠글 때 : 카메라 정면과의 각도 + 플레이어와의 거리 점수가 가장 낮은 대상 (화면 중앙 거리 기준이 아님)
 *  - 전환        : 플레이어 둘레 수평 각도(카메라 기준)로 현재 대상에서 입력 방향으로 가장 조금 돌아간 대상 + 거리 점수
 *  - 가림        : TargetOcclusion 채널로 대상의 여러 점에 선을 쏴 하나라도 보이면 보임.
 *                  잠근 뒤에는 OcclusionGraceTime 동안 계속 가려져야 해제된다.
 *
 * 입력은 어빌리티(UROPGA_TargetLock)가 잠금/해제를, 컨트롤러가 시점 입력(타겟 전환)을 넘겨준다.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class RISEOFP_API UROPTargetLockComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UROPTargetLockComponent();

#pragma region[Parent Functions Override]
public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
#pragma endregion

#pragma region[Member Functions]
public:
    /* 조작 중인 머신 : 카메라 기준으로 대상을 찾아 잠근다. 찾으면 true */
    bool TryLockOn();

    /* 조작 중인 머신 : 잠금 해제 */
    void ReleaseLock();

    /**
     * 조작 중인 머신 : 시점 입력(가로)을 넘겨받아 타겟 전환에 쓴다. (잠금 중에는 카메라를 돌리지 않는다)
     * 입력을 쌓아 SwitchInputThreshold를 넘으면 그 방향으로 한 번 전환한다.
     */
    void AddSwitchInput(float InputX);

public:
    /* 현재 잠금 대상 (조작 중인 머신 = 자기 판단, 서버 = 검증된 값, 다른 클라이언트 = 복제 값) */
    UFUNCTION(BlueprintPure, Category = "TargetLock")
    AActor* GetLockedTarget() const { return LockedTarget; }

    UFUNCTION(BlueprintPure, Category = "TargetLock")
    bool HasLockedTarget() const { return IsValid(LockedTarget); }

    /* 잠금 대상이 바라볼 위치. 대상이 없으면 false */
    bool GetLockedTargetLocation(FVector& OutLocation) const;

    /**
     * 공격 대상 (공격 높이 보정 등에 쓴다)
     *  - 잠금 대상이 있으면 그 대상
     *  - 없으면 앞쪽 AttackTargetSearchRadius·AttackTargetSearchHalfAngle 안에서 가장 가까운 잠금 가능 대상
     * 모든 머신에서 쓸 수 있다 (겹침 검사는 그 머신에서, 잠금 대상은 그 머신이 아는 값). 게임 스레드 전용.
     */
    AActor* FindAttackTarget() const;

    /* 소유 캐릭터의 앞쪽 HalfAngle(도)·Radius(cm) 안에서 가장 가까운 잠금 가능 대상. 잠금 대상은 따로 보지 않는다. 모든 머신에서 쓸 수 있다 */
    AActor* FindNearestTargetInFront(float Radius, float HalfAngle) const;

public:
    /* 잠금 대상이 바뀌었을 때 (모든 머신, 그 머신이 아는 값 기준) */
    FROPOnLockedTargetChanged OnLockedTargetChanged;

private:
    /* 소유 폰이 이 머신에서 조작 중인지 */
    bool IsLocallyControlledOwner() const;

    /* 조작 중인 플레이어 컨트롤러 (없으면 nullptr) */
    APlayerController* GetOwnerPlayerController() const;

    /* 카메라 위치·회전 (조작 중인 머신 전용) */
    bool GetViewPoint(FVector& OutLocation, FRotator& OutRotation) const;

    /* 대상 값을 바꾸고 알린다. bSendToServer면 서버에도 알린다 (조작 중인 클라이언트) */
    void SetLockedTarget(AActor* NewTarget, bool bSendToServer);

    /* 이 대상을 잠글 수 있는 거리 (지금 싸우는 보스면 BossLockOnDistance, 아니면 LockOnDistance) */
    float GetLockOnDistanceFor(const AActor* Target) const;

    /* 이 대상의 잠금이 풀리는 거리 (잠글 수 있는 거리에 LoseDistance / LockOnDistance 비율을 곱한 값) */
    float GetLoseDistanceFor(const AActor* Target) const;

    /* 소유 폰 주변(Radius)의 잠금 가능한 후보 */
    void GatherCandidates(float Radius, TArray<AActor*>& OutCandidates) const;

    /* 처음 잠글 대상 (ExcludeActor는 후보에서 뺀다) */
    AActor* FindBestTarget(const AActor* ExcludeActor) const;

    /* 현재 대상에서 Direction(+1 오른쪽, -1 왼쪽) 쪽으로 전환할 대상 */
    AActor* FindSwitchTarget(float Direction) const;

    /* 잠금 가능 + 거리 이내 */
    bool IsTargetUsable(const AActor* Target, float MaxDistance) const;

    /* ViewLocation에서 대상의 판정 점 중 하나라도 보이는지 */
    bool IsTargetVisible(const AActor* Target, const FVector& ViewLocation) const;

    /* 조작 중인 머신 : 잠금 유지 검사 (죽음·거리·가림) */
    void TickOwnerValidation(float DeltaTime);

    /* 서버 : 잠금 유지 검사 (죽음·거리) */
    void TickServerValidation();

    void UpdateTickEnabled();

private:
    UFUNCTION(Server, Reliable)
    void ServerSetLockedTarget(AActor* NewTarget);

    /* 서버가 요청을 받아들이지 않았을 때 서버 값으로 되돌린다 */
    UFUNCTION(Client, Reliable)
    void ClientRejectLockedTarget(AActor* ServerTarget);

    UFUNCTION()
    void OnRep_LockedTarget(AActor* OldTarget);
#pragma endregion

private:
    /* 잠금 대상. 조작 중인 클라이언트는 자기 값을 쓰므로 복제에서 뺀다 */
    UPROPERTY(Transient, ReplicatedUsing = OnRep_LockedTarget)
    TObjectPtr<AActor> LockedTarget;

    /* 대상이 계속 가려져 있던 시간 (조작 중인 머신) */
    float OccludedTime = 0.f;

    /* 쌓인 전환 입력 (조작 중인 머신) */
    float SwitchInputAccum = 0.f;

    /* 마지막 전환 시각 (조작 중인 머신) */
    double LastSwitchTime = -1000.0;

private:
    /* 잠글 수 있는 최대 거리 (플레이어 기준) */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|Search")
    float LockOnDistance = 2500.f;

    /* 지금 싸우는 보스(인게임 GameState의 CurrentBoss)를 잠글 수 있는 최대 거리.
       원작 보스 BP의 MonsterCameraModifier.CollectDistance (알레키노 등 보스 대부분 10000) */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|Search")
    float BossLockOnDistance = 10000.f;

    /* 잠금이 풀리는 거리 (플레이어 기준). 서버는 이 값의 ServerDistanceTolerance배까지 허용한다 */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|Search")
    float LoseDistance = 3000.f;

    /* 서버 검증 거리 여유 배율 (지연으로 위치가 어긋나는 것을 감안) */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|Search")
    float ServerDistanceTolerance = 1.25f;

    /* 처음 잠글 때 카메라 정면에서 허용하는 최대 각도 */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|Search", meta = (ClampMin = "1", ClampMax = "90"))
    float MaxLockAngle = 40.f;

    /* 점수 : 각도 가중치 (각도 / MaxLockAngle에 곱함) */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|Search")
    float AngleWeight = 1.f;

    /* 점수 : 거리 가중치 (거리 / LockOnDistance에 곱함). 클수록 가까운 대상을 먼저 고른다 */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|Search")
    float DistanceWeight = 0.75f;

    /* 잠근 뒤 대상이 이 시간 넘게 계속 가려지면 해제 */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|Search")
    float OcclusionGraceTime = 1.5f;

    /* 잠긴 대상이 죽거나 사라지면 다음 대상을 자동으로 잠글지 */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|Search")
    bool bAutoSwitchOnTargetLost = true;

    /* 전환 : 쌓인 가로 입력이 이 값을 넘으면 전환 (시점 입력 단위. IMC_Base의 마우스 배율 0.1 기준 약 40픽셀) */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|Switch")
    float SwitchInputThreshold = 4.f;

    /* 전환 : 쌓인 입력이 초당 줄어드는 비율 (천천히 흔들리는 입력은 전환하지 않게) */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|Switch")
    float SwitchInputDecay = 3.f;

    /* 전환 : 연속 전환 최소 간격 (초) */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|Switch")
    float SwitchCooldown = 0.3f;

    /* 전환 : 현재 대상에서 허용하는 최대 수평 각도 */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|Switch", meta = (ClampMin = "1", ClampMax = "180"))
    float MaxSwitchAngle = 150.f;

    /* 전환 : 거리 가중치 (거리 / LockOnDistance에 곱함, 각도 점수는 각도 / MaxSwitchAngle) */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|Switch")
    float SwitchDistanceWeight = 0.5f;

    /* 공격 대상 : 잠금 대상이 없을 때 찾는 반경 (플레이어 기준 수평 거리) */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|AttackTarget")
    float AttackTargetSearchRadius = 350.f;

    /* 공격 대상 : 잠금 대상이 없을 때 캐릭터 정면에서 허용하는 좌우 각도 */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|AttackTarget", meta = (ClampMin = "1", ClampMax = "180"))
    float AttackTargetSearchHalfAngle = 70.f;

    /* 디버그 : 후보와 가림 선 그리기 */
    UPROPERTY(EditDefaultsOnly, Category = "TargetLock|Debug")
    bool bDrawDebug = false;
};
