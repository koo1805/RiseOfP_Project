// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Abilities/Tasks/AbilityTask.h>
#include <GameplayTagContainer.h>
#include <StructUtils/InstancedStruct.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include "ROPAbilityTask_AdvanceCombo.generated.h"

class UAnimMontage;
class UROPActionGroupComponent;
struct FGameplayEventData;
struct FROPComboLink;

/* 다음 동작으로 넘어감 (넘어간 동작 이름) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnComboAdvanced, const FName& /*NextAction*/);
/* 서버가 클라이언트의 넘김 요청을 거부함 (서버에서만 호출) */
DECLARE_MULTICAST_DELEGATE(FROPOnComboRejected);
/* 현재 동작의 몽타주에서 입력 구간이 열림 (열린 구간 태그) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnComboInputWindowOpened, const FGameplayTag& /*WindowTag*/);
/* 이 연결로 지금 넘어가도 되는지 어빌리티에 묻는다 (스태미나 등). false면 넘어가지 않는다 */
DECLARE_DELEGATE_RetVal_OneParam(bool, FROPCanAdvanceCombo, const FROPComboLink& /*Link*/);

/**
 * 콤보 넘김 태스크. 콤보 어빌리티가 시작할 때 하나 만들어 끝날 때까지 유지한다.
 *
 * 이 태스크가 갖는 것
 *  - 현재 동작 이름과 넘김 횟수
 *  - 현재 동작의 몽타주에서 열려 있는 입력 구간 목록
 *
 * 어빌리티가 하는 것
 *  - 몽타주 재생 (OnAdvanced를 받아 다음 몽타주 재생)
 *  - "지금 넘길지"의 판단 (입력, 선입력 예약). 판단이 끝나면 RequestAdvance를 부른다.
 *
 * 머신별 흐름
 *  - 조작 중인 클라이언트   : RequestAdvance → 다음 동작 계산 → 서버로 요청 전송 → OnAdvanced (예측)
 *  - 서버 (원격 플레이어)   : 요청 수신 → 검증 → 스스로 다음 동작 계산 → OnAdvanced, 틀리면 OnRejected
 *  - 서버가 조종하는 캐릭터 : RequestAdvance → 전송 없이 바로 OnAdvanced
 *
 * 클라이언트가 보내는 것은 입력 태그, 적용 구간 태그, 넘김 횟수뿐이다. 다음 동작 이름은 서버가 자기 연결표에서 스스로 구한다.
 * 콤보 연결과 몽타주는 아바타의 액션 그룹 컴포넌트(현재 액션 그룹)에서 읽는다.
 */
UCLASS()
class RISEOFP_API UROPAbilityTask_AdvanceCombo : public UAbilityTask
{
    GENERATED_BODY()

public:
    /* StartAction : 콤보의 첫 동작 이름 (어빌리티가 이미 재생을 시작한 동작) */
    static UROPAbilityTask_AdvanceCombo* CreateAdvanceComboTask(UGameplayAbility* OwningAbility, const FName& StartAction);

protected:
    virtual void Activate() override;
    virtual void OnDestroy(bool bInOwnerFinished) override;

#pragma region[Combo Advance]
public:
    /**
     * 넘김 요청. 캐릭터를 직접 조종하는 머신(조작 중인 클라이언트, 또는 서버가 조종하는 캐릭터)에서 부른다.
     * Link : 어빌리티가 고른 현재 동작의 연결 (GetCurrentLinks에서 고른다).
     * 넘어갔으면 true. 현재 동작의 연결표에 없는 연결이면 false.
     */
    bool RequestAdvance(const FROPComboLink& Link);

public:
    /* 현재 동작의 연결 목록. 없으면 nullptr (어빌리티가 조건에 맞는 연결을 고를 때 쓴다) */
    const TArray<FROPComboLink>* GetCurrentLinks() const;

public:
    FORCEINLINE const FName& GetCurrentAction() const { return CurrentAction; }
    FORCEINLINE int32 GetAdvanceCount() const { return AdvanceCount; }
    FORCEINLINE const FName& GetCurrentStartSection() const { return CurrentStartSection; }

public:
    /* 다음 콤보 진행 */
    FROPOnComboAdvanced OnAdvanced;

    /*
     * 넘어가기 직전에 어빌리티에 묻는 조건 (연결하지 않으면 항상 통과).
     *  - 조작 중인 클라이언트 / 서버가 조종하는 캐릭터 : false면 RequestAdvance가 false (입력이 무시되고 현재 동작이 끝까지 재생된다)
     *  - 서버 (원격 플레이어의 요청)                   : false면 거부 (OnRejected). 클라이언트가 같은 조건으로 먼저 걸렀으므로 정상 플레이에서는 나오지 않는다
     */
    FROPCanAdvanceCombo CanAdvance;

private:
    /* 현재 동작과 넘김 횟수를 갱신하고, 열린 구간 목록을 비운 뒤 OnAdvanced 호출 */
    void AdvanceTo(FName NextAction, FName StartSection);

    /* 현재 동작에서 (입력, 적용 구간)이 맞는 연결. 없으면 nullptr */
    const FROPComboLink* FindLink(const FGameplayTag& InputTag, const FGameplayTag& ApplyWindowTag) const;

    /* 아바타의 현재 액션 그룹의 콤보 데이터. 없으면 nullptr */
    const FROPComboData* GetComboData() const;

    /* 아바타의 액션 그룹 컴포넌트 */
    const UROPActionGroupComponent* GetActionGroupComponent() const;

private:
    /* 현재 동작 이름 (ActionMontages의 키) */
    FName CurrentAction;

    /* 지금까지 넘긴 횟수 */
    int32 AdvanceCount = 0;

    /* 현재 동작 몽타주의 시작 섹션 */
    FName CurrentStartSection;
#pragma endregion

#pragma region[Input Window]
    /*
     * 입력 구간 상태는 이 태스크가 직접 갖는다. (ASC에 태그를 붙이지 않는다)
     * 몽타주의 입력 구간 노티파이(UROPAnimNotifyState_InputWindow)가 보내는 열림 / 닫힘 GameplayEvent를 받아 관리한다.
     *
     *  - 현재 동작의 몽타주가 보낸 이벤트만 받는다. (이전 몽타주의 늦은 닫힘, 다른 어빌리티가 재생한 몽타주의 구간은 버린다)
     *  - 다음 동작으로 넘어가면 목록을 비운다.
     *  - 태스크가 끝나면(어빌리티 종료) 목록도 함께 사라진다.
     *
     * 서버와 클라이언트가 각자 자기 몽타주 기준으로 관리한다.
     */
public:
    /* 현재 동작의 몽타주에서 그 입력 구간이 지금 열려 있는지 여부 */
    bool IsInputWindowOpen(const FGameplayTag& WindowTag) const;

public:
    /* 현재 동작의 몽타주에서 입력 구간이 열림 (열린 구간 태그) */
    FROPOnComboInputWindowOpened OnInputWindowOpened;

private:
    /* 입력 구간 노티파이가 보낸 이벤트 (Event.InputWindow.Open / Close) */
    void OnInputWindowEvent(FGameplayTag EventTag, const FGameplayEventData* Payload);

    /* 현재 동작의 몽타주 */
    const UAnimMontage* GetCurrentActionMontage() const;

private:
    /* 현재 동작의 몽타주에서 열려 있는 입력 구간들 */
    FGameplayTagContainer OpenInputWindows;
    FDelegateHandle InputWindowEventHandle;
#pragma endregion

#pragma region[Server Request]
    /*
     * 서버가 조작 중인 클라이언트의 넘김 요청을 검증하는 부분. (서버의 원격 플레이어 어빌리티에서만 동작)
     *
     *  1. 넘김 횟수가 서버 값과 같은가 (서로 다른 단계에 있으면 거부)
     *  2. 서버가 아는 현재 동작에 그 입력의 연결이 있는가
     *  3. 그 연결의 적용 구간(ApplyWindowTag)이 서버에서도 열려 있는가
     *
     * 3번에서 구간이 아직 안 열렸으면 바로 거부하지 않고 ServerWindowWaitTime 동안 요청을 보관한다.
     * 선입력은 클라이언트에서 구간이 열리는 순간에 보내므로, 지연 흔들림과 서버 틱 간격 때문에
     * 서버의 구간 시작보다 조금 먼저 도착할 수 있다.
     */
public:
    /* 서버전용, 클라이언트의 다음 콤보 진행 거부 */
    FROPOnComboRejected OnRejected;

private:
    /* 구간이 열리기를 기다리며 보관 중인 넘김 요청 */
    struct FPendingRequest
    {
        FGameplayTag InputTag;
        FGameplayTag ApplyWindowTag;

        /* 요청과 함께 온 예측 키. 나중에 넘길 때 이 키로 예측 구간을 다시 연다 */
        FPredictionKey PredictionKey;
    };

    /* 클라이언트가 보낸 넘김 요청 수신 */
    void OnClientEventReceived(const FGameplayTag& EventTag, const FInstancedStruct& Payload);

    /* 보관 중인 요청의 구간이 열림 → 넘긴다 */
    void ResolvePendingRequest();

    /* 제한 시간 안에 구간이 열리지 않음 → 거부 */
    void OnPendingRequestTimeout();

    /* 보관 중인 요청과 타이머 정리 */
    void ClearPendingRequest();

    /* 넘김 요청 거부 (로그 + OnRejected) */
    void Reject(const TCHAR* Reason);

private:
    TOptional<FPendingRequest> PendingRequest;

    FTimerHandle PendingRequestTimer;

    /* 서버가 구간이 열리기를 기다려 주는 최대 시간 (초) */
    float ServerWindowWaitTime = 0.2f;

    FDelegateHandle ClientEventHandle;
#pragma endregion
};
