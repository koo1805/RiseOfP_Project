// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/CapsuleComponent.h>
#include "ROPCapsuleComponent.generated.h"

/* 캡슐이 다른 캐릭터(Pawn 채널)를 어떻게 대하고 있는지 */
enum class EROPCapsulePawnState : uint8
{
    /* 평소 : 원래 응답 (보통 Block) */
    Normal,
    /* 통과 중 : Pawn 무시. 충돌 끄기 구간이 열려 있거나 기절·사망 */
    PassThrough,
    /* 떨어지기 대기 : 통과할 이유는 끝났는데 아직 다른 캐릭터와 겹쳐 있다. Pawn 응답을 Overlap으로 두고 떨어질 때까지 기다린다 */
    WaitingSeparation,
};

/*
 * 캐릭터의 루트 캡슐 (AROPCharacterBase가 ACharacter의 기본 캡슐 자리에 이 클래스를 쓴다)
 *
 * "다른 캐릭터를 통과하는 상태"를 캡슐 자신이 관리한다.
 *  - 통과할 이유 : 몽타주의 충돌 끄기 구간(원작 LAnimNotifyState_MoveCollisionDisable), 기절·사망
 *  - 바꾸는 것은 Pawn 채널 응답 하나뿐이다. 바닥·벽 충돌과 캡슐 콜리전 자체는 그대로 둔다.
 *  - 두 캡슐의 충돌 응답은 약한 쪽을 따르므로 한쪽만 무시해도 서로 통과한다.
 *
 * 떨어지기 대기
 *  - 통과할 이유가 끝나는 순간 다른 캐릭터와 겹쳐 있으면 충돌을 바로 켜지 않는다.
 *    (바로 켜면 겹친 채 서 있다가 다음 이동에서 엔진이 겹침을 풀며 최대 1 m 튄다. 서버와 클라이언트가 보는
 *     상대 위치가 지연만큼 달라 튀는 결과도 달라지고 위치 보정이 난다)
 *  - 대신 Pawn 응답을 Overlap으로 둔다 : 계속 통과하면서, 떨어지는 순간을 엔진의 겹침 종료 이벤트로 받는다.
 *    타이머로 다시 검사하지 않는다. 위치는 옮기지 않는다.
 *  - 겹친 캐릭터가 하나도 남지 않으면 원래 응답으로 되돌린다.
 *
 * 복제하지 않는다. 서버, 조작 중인 클라이언트, 다른 클라이언트가 각자 자기 화면의 위치로 판단한다
 * (위치를 옮기지 않으므로 판단이 조금 달라도 "잠깐 더 통과"일 뿐이다).
 */
UCLASS()
class RISEOFP_API UROPCapsuleComponent : public UCapsuleComponent
{
    GENERATED_BODY()

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
    /*
     * 기절·사망한 동안 다른 캐릭터를 통과시킨다 (다른 플레이어·몬스터가 밟고 지나감, 시체가 길을 막지 않음).
     * 기절·사망 태그가 복제되므로 태그 변화에서 부르면 서버와 모든 클라이언트에서 같이 바뀐다.
     */
    void SetIgnorePawnWhileDowned(bool bIgnore);

    /*
     * 충돌 끄기 구간 (구간 노티파이 UROPAnimNotifyState_MoveCollisionDisable가 시작에 Push, 끝에 Pop)
     * SourceId = 구간을 낸 몽타주 인스턴스 ID. 겹친 구간은 목록에 하나씩 쌓인다.
     * Pop은 그 ID가 목록에 있을 때만 하나 뺀다 (시작을 적용하지 않은 재생의 끝이 다른 재생의 구간을 닫지 않게).
     */
    void PushMoveCollisionDisable(int32 SourceId);
    void PopMoveCollisionDisable(int32 SourceId);

    EROPCapsulePawnState GetPawnState() const { return PawnState; }
    bool IsWaitingForPawnSeparation() const { return EROPCapsulePawnState::WaitingSeparation == PawnState; }

private:
    /* 통과할 이유가 있는지에 맞춰 상태와 Pawn 응답을 바꾼다 */
    void RefreshPawnState();

    /* 떨어지기 대기를 끝내고 원래 응답으로 되돌린다 (Reason = 로그용) */
    void FinishSeparationWait(const TCHAR* Reason);

    /* 지금 겹쳐 있는 "다른 캐릭터의 루트 캡슐"이 있는지 (월드에 직접 묻는다). 상대가 Pawn을 무시 중이면 세지 않는다 */
    bool HasOverlappingCharacterCapsule(FString* OutNames = nullptr) const;

    UFUNCTION()
    void HandleEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

    void HandleSeparationWaitTimeout();

    void LogPawnState(const TCHAR* Message, const FString& Detail = FString()) const;

protected:
    /* 떨어지기 대기의 상한 (초). 지나면 겹쳐 있어도 원래 응답으로 되돌리고 남은 겹침은 엔진에 맡긴다(튈 수 있다). 0 이하 = 상한 없음 */
    UPROPERTY(EditDefaultsOnly, Category = "ROP|Pawn Collision", meta = (ClampMin = "0.0"))
    float MaxSeparationWaitTime = 0.f;

private:
    /* 통과할 이유 : 기절·사망 중인지, 열려 있는 충돌 끄기 구간들의 출처(몽타주 인스턴스 ID) */
    bool bIgnoringPawnWhileDowned = false;
    TArray<int32> MoveCollisionDisableSources;

    EROPCapsulePawnState PawnState = EROPCapsulePawnState::Normal;

    /* Normal에서 벗어날 때 기억해 둔 Pawn 응답 (프로필이 무엇이든 그 값 그대로 되돌린다) */
    TEnumAsByte<ECollisionResponse> SavedPawnResponse = ECR_Block;

    /* 떨어지기 대기를 시작한 시각 (로그용), 상한 타이머 */
    double SeparationWaitStartTime = 0.0;
    FTimerHandle SeparationWaitTimeoutHandle;
};
