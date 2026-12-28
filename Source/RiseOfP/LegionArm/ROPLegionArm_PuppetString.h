// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/NetSerialization.h>
#include <LegionArm/ROPLegionArmBase.h>
#include "ROPLegionArm_PuppetString.generated.h"

class AROPActionCamera;
class UCableComponent;
class UCameraShakeBase;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/* 줄이 지금 하고 있는 일. 각 화면에서 스스로 진행한다 (복제하지 않는다) */
enum class EROPWirePhase : uint8
{
    Stored,  /* 팔에 감겨 있음 */
    Fire,    /* 갈고리가 목표로 날아가는 중 */
    Attached,/* 갈고리가 대상에 박혀 같이 끌려오는 중 */
    Rewind,  /* 갈고리가 팔로 돌아오는 중 */
};

/* 줄을 한 번 쏜 기록. 서버가 정해 다른 플레이어 화면에 알린다 */
USTRUCT()
struct FROPWireShot
{
    GENERATED_BODY()

    /* 갈고리가 날아갈 곳 (월드) */
    UPROPERTY()
    FVector_NetQuantize TargetLocation = FVector::ZeroVector;

    /* 맞은 대상. 빗나갔으면 비어 있다 */
    UPROPERTY()
    TObjectPtr<AActor> TargetActor = nullptr;

    /* 갈고리가 박히는 뼈 (맞은 자리에서 가장 가까운 뼈). 대상이 휘청이거나 팔을 움직여도 몸에 박힌 채 따라간다 */
    UPROPERTY()
    FName TargetBone = NAME_None;

    /* 대상을 끌어오는지. 끌어오는 동안 갈고리가 대상에 박혀 있는다 */
    UPROPERTY()
    bool bPullTarget = false;

    /* 쏜 시각 (서버 시각). 뒤늦게 이 캐릭터를 보게 된 화면이 지나간 발사를 다시 보여 주지 않게 한다 */
    UPROPERTY()
    float ServerTime = -1.f;

    /* 몇 번째 발사인지. 0은 아직 쏘지 않음. 같은 곳에 연달아 쏴도 새 발사로 알아보게 한다 */
    UPROPERTY()
    uint8 ShotCount = 0;
};

/**
 * 리전암 : 퍼펫 스트링 (원작 GrappleGun). 갈고리 달린 줄을 쏘는 팔
 *
 * 줄의 모습만 맡는다. 언제 어디로 쏘는지는 어빌리티(UROPGA_PuppetString)가 정한다.
 *  - 쏘는 순간 팔에 감긴 줄과 갈고리(메시의 본)를 숨기고, 따로 있는 갈고리 메시와 케이블을 보인다
 *  - 갈고리는 FireDuration 동안 목표로 날아가고, 닿으면 RewindDuration 동안 팔로 돌아온다
 *  - 대상을 끌어올 때는 PullDelay + PullDuration 동안 대상에 박혀 있다가 돌아온다 (대상을 옮기는 것은 UROPGA_WirePulled)
 *
 * 복제 : 발사 기록(FROPWireShot)만 보낸다. 갈고리 이동과 줄 휘어짐은 각 화면에서 계산하고 데디케이티드 서버는 계산하지 않는다.
 *        쏜 본인의 화면은 어빌리티가 바로 부르므로 복제 값을 기다리지 않는다.
 */
UCLASS()
class RISEOFP_API AROPLegionArm_PuppetString : public AROPLegionArmBase
{
    GENERATED_BODY()

public:
    AROPLegionArm_PuppetString();

public:
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

#pragma region[Member Functions]
public:
    /* 줄을 쏜다. 조작 중인 클라이언트와 서버의 어빌리티가 각자 부른다. 서버에서는 다른 플레이어 화면에도 알린다.
       TargetActor가 있으면 갈고리가 그 대상을 따라가 맞고, bPullTarget이면 끌려오는 동안 박혀 있는다 */
    void LaunchWire(const FVector& TargetLocation, AActor* TargetActor, bool bPullTarget);

    /* 방금 쏜 줄로 대상을 끌어오지 않는다 (날아가기로 바뀌었을 때). LaunchWire처럼 조작 중인 클라이언트와 서버가 각자 부른다 */
    void CancelPull();

    /* 줄이 나가는 곳 (월드) */
    FVector GetMuzzleLocation() const;

    float GetMaxWireDistance() const { return MaxWireDistance; }

    /* 쏜 뒤 갈고리가 목표에 닿기까지 걸리는 시간 */
    float GetFireDuration() const { return FireDuration; }

    /* 맞은 대상이 끌려오기 시작하기까지의 시간 / 끌려오는 시간 / 끌려온 뒤 당긴 캐릭터와의 거리 */
    float GetPullDelay() const { return PullDelay; }
    float GetPullDuration() const { return PullDuration; }
    float GetPullEndDistance() const { return PullEndDistance; }

private:
    UFUNCTION()
    void OnRep_WireShot();

    /* 이 화면에서 줄을 쏘는 모습을 시작한다 */
    void PlayWire(const FROPWireShot& Shot);

    /* 줄이 다 돌아왔다. 팔에 감긴 모습으로 되돌린다 */
    void FinishWire();

    /* 날아가는 줄과 팔에 감긴 줄 중 하나만 보이게 한다 */
    void SetWireOut(bool bOut);

    /* 갈고리를 옮기고, 그 거리에 맞게 줄 길이를 바꾼다 */
    void UpdateHook(const FVector& MuzzleLocation, const FVector& HookLocation);

    /* 갈고리가 따라갈 메시를 바꾼다 (nullptr이면 없음). 메시의 자세가 정해진 다음에 갈고리를 옮기도록 순서도 맞춘다 */
    void SetWireTargetMesh(USkeletalMeshComponent* TargetMesh);

    /* 쏜 사람을 이 머신에서 조작 중이면 화면을 흔든다 */
    void PlayCameraShake(TSubclassOf<UCameraShakeBase> ShakeClass) const;
#pragma endregion

#pragma region[Member Variables]
protected:
    /* 줄의 최대 길이 (cm, 원작 MaxDistance) */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm|Wire", meta = (ClampMin = "0"))
    float MaxWireDistance = 1200.f;

    /* 갈고리가 목표까지 날아가는 시간 (초, 원작 Time_Fire) */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm|Wire", meta = (ClampMin = "0.01"))
    float FireDuration = 0.4f;

    /* 갈고리가 팔로 돌아오는 시간 (초, 원작 Time_Rewind) */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm|Wire", meta = (ClampMin = "0.01"))
    float RewindDuration = 0.4f;

    /* 맞은 뒤 대상이 끌려오기 시작할 때까지의 시간 (초, 원작 TimeDelay_Before_Target_Pulling) */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm|Wire", meta = (ClampMin = "0"))
    float PullDelay = 0.2f;

    /* 대상이 끌려오는 시간 (초, 원작 Time_Pulling) */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm|Wire", meta = (ClampMin = "0.01"))
    float PullDuration = 0.35f;

    /* 끌려온 대상이 멈추는 거리 (cm, 두 캐릭터 중심 사이, 원작 PullingLocationOffset). 몸집이 커서 이보다 가까이 올 수 없으면 닿는 거리에서 멈춘다 */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm|Wire", meta = (ClampMin = "0"))
    float PullEndDistance = 80.f;

    /* 갈고리가 끌어올 대상에 박힐 때 쏜 사람 화면에 켜는 연출 카메라 */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm|Camera")
    TSubclassOf<AROPActionCamera> PullCameraClass;

    /* 쏜 사람 화면의 흔들림 : 갈고리가 대상에 박힐 때 / 대상이 끌려오기 시작할 때 */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm|Camera")
    TSubclassOf<UCameraShakeBase> AttachCameraShake;

    UPROPERTY(EditDefaultsOnly, Category = "LegionArm|Camera")
    TSubclassOf<UCameraShakeBase> PullCameraShake;

    /* 줄 길이 = 두 끝 사이 거리 x 이 값. 1보다 크면 그만큼 처진다 */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm|Wire", meta = (ClampMin = "1"))
    float FireSlack = 1.01f;

    UPROPERTY(EditDefaultsOnly, Category = "LegionArm|Wire", meta = (ClampMin = "1"))
    float RewindSlack = 1.06f;

    /* 줄이 나가 있는 동안 숨길 팔 메시의 본 (감긴 줄. 아래에 달린 갈고리도 같이 숨는다) */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm|Wire")
    FName StoredWireBoneName = TEXT("BN_Wire_01");

private:
    UPROPERTY(ReplicatedUsing = OnRep_WireShot)
    FROPWireShot WireShot;

    EROPWirePhase WirePhase = EROPWirePhase::Stored;

    /* 지금 단계가 시작된 뒤 지난 시간 */
    float PhaseTime = 0.f;

    FVector WireTargetLocation = FVector::ZeroVector;

    /* 이 화면에서 갈고리가 따라가는 대상과 박히는 뼈 */
    TWeakObjectPtr<AActor> WireTargetActor;
    TWeakObjectPtr<USkeletalMeshComponent> WireTargetMesh;
    FName WireTargetBone = NAME_None;
    bool bPullingTarget = false;

    /* 이 화면에서 마지막으로 보여 준 발사. 같은 발사의 값만 바뀐 복제에 줄을 다시 쏘지 않는다 */
    uint8 PlayedShotCount = 0;
#pragma endregion

#pragma region[Components]
protected:
    /* 팔과 갈고리를 잇는 줄. 팔 메시의 FX_Muzzle_03 소켓에서 시작한다 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LegionArm|Component")
    TObjectPtr<UCableComponent> WireCableComponent;

    /* 날아가는 갈고리. 팔을 따라 움직이지 않도록 월드 위치로 놓는다 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LegionArm|Component")
    TObjectPtr<UStaticMeshComponent> HookMeshComponent;
#pragma endregion
};
