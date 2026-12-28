// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include <GameplayTagContainer.h>
#include "ROPDefenseWindowComponent.generated.h"

/**
 * 방어 구간 기록 컴포넌트 (서버 전용 데이터, 복제하지 않는다).
 *
 * 회피 무적, 퍼펙트 가드, 패리처럼 "이 구간에 맞으면 피해를 받지 않는" 구간의 시작과 끝을 짧게 기록해 두고,
 * 피격 판정 쪽이 조회한다. 구간을 여닫는 것은 방어 어빌리티(회피 등)이고, 이 컴포넌트는 기록과 조회만 한다.
 *
 * 조회는 두 가지다.
 *  - IsDefenseActive(종류)             : 지금 그 방어 구간인가. (맞는 순간에 바로 판정할 때)
 *  - WasDefenseActiveAt(종류, 시각)    : 그 시각에 그 방어 구간이었는가. (판정을 잠깐 보류했다가 확정하는 '방어 유예'에서)
 *
 * 시각 기준 (GetDefenseTimeNow)
 *  - 원격 플레이어의 캐릭터 : 서버가 지금 처리 중인 클라이언트 이동의 시각.
 *    서버의 몽타주는 클라이언트 이동으로 진행되고 노티파이도 그 이동을 처리하는 동안 실행되므로,
 *    구간이 열릴 때의 이동 시각이 곧 그 플레이어의 화면에서 구간이 열린 시각이다.
 *    클라이언트가 시각을 따로 보내지 않으므로 조작할 수 없다.
 *  - 서버가 직접 움직이는 캐릭터(몬스터, 리슨 서버의 호스트) : 서버의 월드 시각.
 * 조회에 넣는 시각도 같은 기준이어야 한다. 판정 쪽은 맞은 순간의 GetDefenseTimeNow()를 받아 두고 필요한 만큼 더해 쓴다.
 *
 * 구간 종류는 DefenseWindow.* 태그로 구분한다. 조회는 하위 태그까지 맞춘다 (DefenseWindow로 물으면 모든 종류).
 * 닫힌 구간은 RecordLifetime 동안만 남긴다.
 */
UCLASS(ClassGroup = (ROP), meta = (BlueprintSpawnableComponent))
class RISEOFP_API UROPDefenseWindowComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UROPDefenseWindowComponent();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

#pragma region[Record]
public:
    /* 방어 구간 시작 (서버). 같은 종류를 겹쳐 열 수 있고, 연 만큼 닫아야 한다 */
    void OpenDefenseWindow(const FGameplayTag& WindowTag);

    /* 방어 키를 누른 시각을 기억한다 (서버). 바로 방어를 시작할 수 있는 상태에서 눌렀을 때만 부른다 */
    void NotifyDefenseInputPressed(const FGameplayTag& WindowTag);

    /* 방어 키로 시작하는 구간 (서버). 시작 시각을 키를 누른 시각으로 앞당긴다.
       키는 그 뒤의 첫 이동에서야 방어 상태가 되므로, 누른 시각과 구간 시작 사이에 이동 하나만큼 빈틈이 생기기 때문이다 */
    void OpenDefenseWindowFromInput(const FGameplayTag& WindowTag);

    /* 방어 구간 끝 (서버). 그 종류로 열려 있는 구간 중 가장 먼저 연 것을 닫는다.
       ExtraTime : 닫은 뒤에도 이 시간(초) 동안은 구간 안으로 친다 (WasDefenseActiveAt 조회에만 반영된다) */
    void CloseDefenseWindow(const FGameplayTag& WindowTag, float ExtraTime = 0.f);
#pragma endregion

#pragma region[Query]
public:
    /* 지금 그 방어 구간인지 (하위 태그 포함) */
    UFUNCTION(BlueprintPure, Category = "ROP | Defense Window")
    bool IsDefenseActive(FGameplayTag WindowTag) const;

    /* 그 시각에 그 방어 구간이었는지 (하위 태그 포함). TimeStamp는 GetDefenseTimeNow()와 같은 기준 */
    UFUNCTION(BlueprintPure, Category = "ROP | Defense Window")
    bool WasDefenseActiveAt(FGameplayTag WindowTag, float TimeStamp) const;

    /* 방어 구간 기록이 쓰는 현재 시각 (위 설명의 시각 기준) */
    UFUNCTION(BlueprintPure, Category = "ROP | Defense Window")
    float GetDefenseTimeNow() const;
#pragma endregion

private:
    /* 구간 하나의 기록 */
    struct FDefenseWindowRecord
    {
        FGameplayTag WindowTag;
        float StartTime = 0.f;
        float EndTime = 0.f;
        bool bOpen = true;
    };

    /* 시각 기준이 바뀌었으면(월드 시각 → 클라이언트 이동 시각) 기록을 정리하고, 오래된 닫힌 구간을 지운다 */
    void RefreshRecords(float Now);

    /* 클라이언트 이동 시각이 되돌려짐 (이동 컴포넌트가 알린다). 기록의 시각을 같은 양만큼 빼서 이후 시각과 계속 비교할 수 있게 한다 */
    void OnClientMoveTimeStampReset(float ResetAmount);

    /* 구간 기록을 추가한다. StartTime은 Now보다 앞설 수 있다 */
    void AddOpenRecord(const FGameplayTag& WindowTag, float StartTime, float Now);

    /* 이 머신이 서버인지 */
    bool HasOwnerAuthority() const;

    /* 소유 캐릭터의 이동 컴포넌트. 캐릭터가 아니면 nullptr */
    class UROPCharacterMovementComponent* GetOwnerMovementComponent() const;

private:
    TArray<FDefenseWindowRecord> Records;

    /* 아직 구간으로 이어지지 않은 방어 키 입력 (종류와 누른 시각). 구간을 열 때 쓰고 비운다 */
    FGameplayTag PressedWindowTag;
    float PressedTime = 0.f;

    FDelegateHandle TimeStampResetHandle;

    /* 마지막으로 기록을 다룬 시각 (시각 기준이 바뀌었는지 판단) */
    float LastRecordTime = 0.f;

    /* 닫힌 구간을 남겨 두는 시간 (초). 방어 유예의 보류 시간보다 길어야 한다 */
    UPROPERTY(EditDefaultsOnly, Category = "Defense Window", meta = (ClampMin = "0.1"))
    float RecordLifetime = 0.5f;

    /* 키를 누른 시각으로 앞당길 수 있는 최대 시간 (초). 이보다 오래 지나 열린 구간은 앞당기지 않는다 */
    UPROPERTY(EditDefaultsOnly, Category = "Defense Window", meta = (ClampMin = "0.0"))
    float MaxInputBackdateTime = 0.1f;

    /* 시각이 이보다 크게 건너뛰면 시각 기준이 바뀐 것으로 본다 (초).
       첫 이동 패킷이 오기 전에는 월드 시각을 쓰다가 이후 클라이언트 이동 시각으로 바뀌는 경우에 해당한다.
       (클라이언트 이동 시각이 주기적으로 되돌려지는 것은 OnClientMoveTimeStampReset에서 기록을 옮겨 맞추므로 여기에 걸리지 않는다) */
    UPROPERTY(EditDefaultsOnly, Category = "Defense Window", meta = (ClampMin = "1.0"))
    float TimeJumpThreshold = 60.f;
};
