// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Abilities/Tasks/AbilityTask.h>
#include <GameplayTagContainer.h>
#include "ROPAbilityTask_TrackInputWindow.generated.h"

class UAnimMontage;
struct FGameplayEventData;

/* 추적 중인 몽타주에서 입력 구간이 열림 / 닫힘 (구간 태그) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnInputWindowChanged, const FGameplayTag& /*WindowTag*/);

/**
 * 입력 구간 추적 태스크. 몽타주를 재생하는 어빌리티가 시작할 때 하나 만들어 끝날 때까지 유지한다.
 *
 * 몽타주의 입력 구간 노티파이(UROPAnimNotifyState_InputWindow)가 보내는 열림 / 닫힘 GameplayEvent를 받아
 * "지금 어떤 입력 구간이 열려 있는지"를 기억한다. 구간 상태는 이 태스크가 직접 갖는다 (ASC에 태그를 붙이지 않는다).
 *
 *  - 추적 중인 몽타주(SetTrackedMontage)가 보낸 이벤트만 받는다.
 *    (이전 몽타주가 뒤늦게 보내는 닫힘, 다른 어빌리티가 재생한 몽타주의 구간은 버린다)
 *  - 추적할 몽타주를 바꾸면 열린 구간 목록을 비운다. 한 어빌리티 안에서 몽타주를 바꿔 재생하면(콤보 등)
 *    새 몽타주를 재생하기 전에 SetTrackedMontage를 부른다. (재생 직후 같은 프레임에 구간이 열릴 수 있다)
 *  - 태스크가 끝나면(어빌리티 종료) 목록도 함께 사라진다.
 *
 * 서버와 클라이언트가 각자 자기 몽타주 기준으로 관리한다 (복제하지 않는다).
 * 구간의 뜻(무엇으로 넘어가는지, 선입력 예약 등)은 이 태스크가 모른다. 쓰는 어빌리티가 정한다.
 */
UCLASS()
class RISEOFP_API UROPAbilityTask_TrackInputWindow : public UAbilityTask
{
    GENERATED_BODY()

public:
    /* TrackedMontage : 처음 추적할 몽타주. 아직 정해지지 않았으면 nullptr로 두고 재생 전에 SetTrackedMontage를 부른다 */
    static UROPAbilityTask_TrackInputWindow* CreateTrackInputWindowTask(UGameplayAbility* OwningAbility, const UAnimMontage* TrackedMontage = nullptr);

protected:
    virtual void Activate() override;
    virtual void OnDestroy(bool bInOwnerFinished) override;

public:
    /* 추적할 몽타주를 바꾼다. 열린 구간 목록을 비운다 (같은 몽타주를 다시 지정해도 비운다) */
    void SetTrackedMontage(const UAnimMontage* InMontage);

    /* 노티파이 없이 구간을 연다. 언제 열릴지 몽타주로 정할 수 없는 구간에 쓴다 (추적할 몽타주를 바꾸면 같이 닫힌다) */
    void OpenInputWindow(const FGameplayTag& WindowTag);

    /* 추적 중인 몽타주에서 그 입력 구간이 지금 열려 있는지 여부 */
    bool IsInputWindowOpen(const FGameplayTag& WindowTag) const;

    FORCEINLINE const UAnimMontage* GetTrackedMontage() const { return TrackedMontage.Get(); }
    FORCEINLINE const FGameplayTagContainer& GetOpenInputWindows() const { return OpenInputWindows; }

public:
    /* 추적 중인 몽타주에서 입력 구간이 열림 (열린 구간 목록에 넣은 뒤 호출) */
    FROPOnInputWindowChanged OnInputWindowOpened;

    /* 추적 중인 몽타주에서 입력 구간이 닫힘 (열린 구간 목록에서 뺀 뒤 호출) */
    FROPOnInputWindowChanged OnInputWindowClosed;

private:
    /* 입력 구간 노티파이가 보낸 이벤트 (Event.InputWindow.Open / Close) */
    void OnInputWindowEvent(FGameplayTag EventTag, const FGameplayEventData* Payload);

private:
    /* 추적 중인 몽타주 */
    TWeakObjectPtr<const UAnimMontage> TrackedMontage;

    /* 추적 중인 몽타주에서 열려 있는 입력 구간들 */
    FGameplayTagContainer OpenInputWindows;

    FDelegateHandle InputWindowEventHandle;
};
