// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include <Character/Defines/ROPCharacterEnums.h>
#include <Game/Defines/ROPGameEnums.h>
#include "ROPViewModelAlertKill.generated.h"

class AROPGSInGame;

/**
 * 보스 처치 알림 ViewModel
 *
 * 스스로 채운다 : 인게임 GameState에 붙어(BindGameState) 단계가 BossFight → Cleared로 바뀌는 순간을 보고,
 *                 PlayDelay 뒤에 알림을 시작한다. 종족은 그때의 현재 보스에서 읽는다.
 *                 AROPHUD는 만들고 GameState를 알려 주기만 한다.
 * 보는 쪽 : 처치 알림 위젯 (UROPWidgetAlertKill). 연출이 끝나면 NotifyFinished로 알린다
 *
 *  - MonsterKind : 잡은 보스의 종족 (위젯이 이 값으로 아이콘을 고른다)
 *  - bPlaying    : 알림이 나오는 중. 켜지면 위젯이 재생을 시작하고, 위젯이 끝났다고 알리면 꺼진다
 *
 * 알림을 보여 줄 위젯이 없으면(AddView가 불린 적 없음) 시작하지 않는다 : 끝을 알려 줄 쪽이 없어 bPlaying이 켜진 채 남기 때문.
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelAlertKill : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    /* 인게임 GameState에 붙는다 (nullptr이면 뗀다). InPlayDelay = 보스를 잡은 뒤 알림이 뜨기까지의 시간 */
    void BindGameState(AROPGSInGame* InGameState, float InPlayDelay);
    void UnbindGameState();

    /* 위젯 : 연출이 끝났다 */
    void NotifyFinished();

    /* 위젯 : 이 ViewModel을 보고 있다 / 그만 본다 */
    void AddView() { ++ViewCount; }
    void RemoveView();

    bool HasView() const { return ViewCount > 0; }

    EROPMonsterKind GetMonsterKind() const { return MonsterKind; }
    bool GetPlaying() const { return bPlaying; }

private:
    /* GameState의 단계가 바뀜 → 보스를 잡은 순간이면 알림을 예약한다 */
    UFUNCTION()
    void HandleInGamePhaseChanged(EROPInGamePhase NewPhase, EROPInGamePhase OldPhase);

    /* 예약한 시간이 됨 → 현재 보스의 종족으로 알림을 시작한다 */
    void StartAlert();

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetMonsterKind, meta = (AllowPrivateAccess = "true"))
    EROPMonsterKind MonsterKind = EROPMonsterKind::None;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetPlaying, meta = (AllowPrivateAccess = "true"))
    bool bPlaying = false;

    TWeakObjectPtr<AROPGSInGame> BoundGameState;

    float PlayDelay = 0.f;
    FTimerHandle PlayTimerHandle;

    int32 ViewCount = 0;
};
