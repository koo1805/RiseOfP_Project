// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include <GameplayEffectTypes.h>
#include <Character/Defines/ROPHitResult.h>
#include "ROPPendingHitComponent.generated.h"

// 전방 선언
class UROPCharacterMovementComponent;

struct FROPSkillHitRow;

/*  방어 유예(피해 보류) 컴포넌트 (서버 전용, 복제하지 않음)
    몬스터 공격이 플레이어에게 맞으면 데미지를 바로 주지 않고 보류했다가, 피격자 화면에서 공격이 닿은 시각까지 피격자의 입력이 서버에 도착한 뒤 확정

    시각 (방어 구간 기록과 같은 기준, UROPDefenseWindowComponent::GetDefenseTimeNow)
    - M0 (HitTime)   : 서버에서 맞은 순간 피격자의 이동 시각
    - M1 (QueryTime) : M0 + 왕복 지연 = 피격자 화면에서 공격이 닿은 시각 (왕복 지연은 MaxHoldTime까지)
    - 피격자의 이동 시각이 M1을 지나면 확정 -> 이동 패킷이 오지 않으면 서버 시간으로 MaxHoldTime 뒤에 확정
    - 클라이언트 이동 시각이 되돌려지면(240초마다) 보관한 M0 | M1도 같은 양만큼 옮김

    확정은 맞은 순서대로 진행 (앞 히트가 아직이면 뒤 히트도 기다림)
*/
UCLASS( ClassGroup=(ROP), meta=(BlueprintSpawnableComponent) )
class RISEOFP_API UROPPendingHitComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	// Sets default values for this component's properties
	UROPPendingHitComponent();

protected:
	// Called when the game starts
	virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:	
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

public:
    // Hit를 보류 목록에 넣음 -> 무효 Spec은 무시함 (데미지 0 등등...)
    void AddPendingHit(const FGameplayEffectSpecHandle& SpecHandle, const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow);

private:
    // 보류중인 Hit 정보
    struct FPendingHit
    {
        FGameplayEffectSpecHandle SpecHandle;
        FROPHitResult HitResult;
        const FROPSkillHitRow* SkillHitRow = nullptr;

        float HitTime = 0.f;         // M0
        float QueryTime = 0.f;       // M1
        double AddedServerTime = 0.0;
    };

    // 확정할 수 있는 히트를 맞은 순서대로 확정
    void ProcessPendingHits();

    // 확정 : 데미지 스펙 적용
    void ConfirmPendingHit(const FPendingHit& PendingHit, bool bTimedOut, double ServerNow) const;

    // 방어 구간 기록과 같은 기준의 현재 시각
    float GetDefenseTimeNow() const;

    // 소유 플레이어의 왕복 지연 (초) -> 원격 접속이 아니면 0
    float GetOwnerRoundTripTime() const;

    // 클라이언트 이동 시각이 되돌려짐 -> 보관한 M0 | M1을 같은 양만큼 뺌
    void OnClientMoveTimeStampReset(float ResetAmount);

    UROPCharacterMovementComponent* GetOwnerMovementComponent() const;

private:
    TArray<FPendingHit> PendingHits;

    FDelegateHandle TimeStampResetHandle;

    // 보류 상한 (초) -> 왕복 지연이 이보다 크면 이 값까지만 보정
    UPROPERTY(EditDefaultsOnly, Category = "Pending Hit", meta = (ClampMin = "0.0", ClampMax = "0.5"))
    float MaxHoldTime = 0.2f;
};
