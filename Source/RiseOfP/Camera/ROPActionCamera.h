// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Camera/PlayerCameraManager.h>
#include <GameFramework/Actor.h>
#include <GameplayTagContainer.h>
#include "ROPActionCamera.generated.h"

class ACharacter;
class APlayerController;
class UCameraComponent;

/**
 * 동작 중에 잠깐 바꿔 쓰는 연출 카메라의 베이스 (원작 ALCameraWork + CWBP_Template_AlignCurve)
 *
 *  - AROPPlayerCameraManager::PlayActionCamera()가 만든다. 조작 중인 플레이어의 머신에만 있고 복제하지 않는다
 *  - 뷰 타깃을 이 액터로 바꿨다가 Duration이 지나면 캐릭터로 돌려놓는다. 평소 카메라(스프링 암)의 값은 건드리지 않는다
 *  - 위치 = 캐릭터 뒤로 CameraDistance + 카메라 기준 오프셋. 벽에 막히면 앞으로 당긴다
 *  - 연출하는 동안 컨트롤 회전의 좌우를 연출 카메라 방향에 맞춘다 (돌아갈 때 보던 방향이 휙 바뀌지 않게). 그동안의 시점 입력은 좌우가 무시된다
 *
 * 자식은 어디를 볼지(CalculateRotation), 얼마나 옮길지(CalculateOffset), 화각을 얼마나 바꿀지(CalculateFOVOffset)만 정한다.
 */
UCLASS(Abstract)
class RISEOFP_API AROPActionCamera : public AActor
{
    GENERATED_BODY()

#pragma region[Override]
public:
    AROPActionCamera();

public:
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;
#pragma endregion

#pragma region[Member Functions]
public:
    /* 카메라 매니저가 화면을 바꾸기 전에 부른다. StartView = 지금 화면. 시작할 수 없는 연출이면 false */
    bool InitializeCamera(ACharacter* Character, AActor* Target, const FMinimalViewInfo& StartView);

    /* 평소 카메라로 돌아가기 시작한다. 이미 돌아가는 중이면 아무 일도 없다 */
    void Stop();

    /* 다른 연출이 화면을 이어받았다. 섞이는 동안(BlendTime)만 남아 있다가 사라진다 */
    void FinishAfter(float BlendTime);

    /* 평소 카메라로 돌아가는 중이거나 다른 연출에 넘겨준 상태인지 */
    bool IsStopping() const { return bStopping; }

    int32 GetPriority() const { return Priority; }
    const FViewTargetTransitionParams& GetBlendIn() const { return BlendIn; }

protected:
    /* 켜기 직전에 한 번. 시작할 때의 카메라(StartView)로 정해 둘 값이 있으면 재정의한다. false면 켜지 않는다 */
    virtual bool OnStartCamera(const FMinimalViewInfo& StartView);

    /* 카메라가 볼 방향. 지금 카메라 위치는 GetActorLocation() */
    virtual FRotator CalculateRotation() const;

    /* 카메라 기준 위치 오프셋 (앞, 오른쪽, 위) */
    virtual FVector CalculateOffset() const { return FVector::ZeroVector; }

    /* 평소 화각에 더할 값 (도) */
    virtual float CalculateFOVOffset() const { return 0.f; }

    ACharacter* GetOwnerCharacter() const { return OwnerCharacter.Get(); }
    AActor* GetTarget() const { return TargetActor.Get(); }

    /* 켜진 뒤 지난 시간 (초) */
    float GetCameraTime() const { return CameraTime; }

private:
    /* 연출을 그만둬야 하는 상태인지 (CancelTags) */
    bool ShouldCancel() const;

    /* 회전, 위치, 화각을 지금 시각의 값으로 옮긴다 */
    void UpdateCamera();

    /* 캐릭터에서 카메라까지 막는 것이 있으면 그 앞으로 당긴 위치 */
    FVector ResolveObstruction(const FVector& CameraLocation) const;
#pragma endregion

#pragma region[Member Variables]
private:
    TWeakObjectPtr<ACharacter> OwnerCharacter;
    TWeakObjectPtr<AActor> TargetActor;
    TWeakObjectPtr<APlayerController> OwnerController;

    /* 시작할 때의 화각 */
    float BaseFOV = 60.f;

    float CameraTime = 0.f;
    bool bStopping = false;

protected:
    /* 켜진 연출이 있을 때 새 연출이 이어받을 수 있는지 정한다. 켜진 쪽보다 낮으면 켜지지 않는다 */
    UPROPERTY(EditDefaultsOnly, Category = "ActionCamera")
    int32 Priority = 0;

    /* 유지 시간 (초). 지나면 돌아가기 시작한다 */
    UPROPERTY(EditDefaultsOnly, Category = "ActionCamera", meta = (ClampMin = "0"))
    float Duration = 1.f;

    /* 캐릭터 뒤로 떨어지는 거리 (cm) */
    UPROPERTY(EditDefaultsOnly, Category = "ActionCamera", meta = (ClampMin = "0"))
    float CameraDistance = 400.f;

    /* 연출 카메라로 넘어갈 때 / 평소 카메라로 돌아올 때 */
    UPROPERTY(EditDefaultsOnly, Category = "ActionCamera")
    FViewTargetTransitionParams BlendIn;

    UPROPERTY(EditDefaultsOnly, Category = "ActionCamera")
    FViewTargetTransitionParams BlendOut;

    /* 캐릭터에 이 태그가 하나라도 붙으면 바로 돌아간다 (하위 태그 포함) */
    UPROPERTY(EditDefaultsOnly, Category = "ActionCamera")
    FGameplayTagContainer CancelTags;
#pragma endregion

#pragma region[Components]
protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Component")
    TObjectPtr<UCameraComponent> CameraComponent;
#pragma endregion
};
