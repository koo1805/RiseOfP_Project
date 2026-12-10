// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Game/State/ROPGameStateBase.h>
#include <Game/Defines/ROPGameEnums.h>
#include "ROPGSLobby.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FROPOnLobbyPhaseChanged, EROPLobbyPhase, NewPhase, EROPLobbyPhase, OldPhase);

/**
 * 호텔 로비 GameState. 로비 진행 단계를 모든 머신에 복제한다.
 */
UCLASS()
class RISEOFP_API AROPGSLobby : public AROPGameStateBase
{
    GENERATED_BODY()

public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    /* 서버 전용(GameMode가 호출). */
    void SetLobbyPhase(EROPLobbyPhase NewPhase);

    UFUNCTION(BlueprintPure, Category = "Lobby")
    EROPLobbyPhase GetLobbyPhase() const { return LobbyPhase; }

    /* 현재 단계가 시작된 서버 월드 시각(초). */
    UFUNCTION(BlueprintPure, Category = "Lobby")
    double GetPhaseStartServerTime() const { return PhaseStartServerTime; }

    /* 서버·모든 클라이언트에서 호출. */
    UPROPERTY(BlueprintAssignable, Category = "Lobby")
    FROPOnLobbyPhaseChanged OnLobbyPhaseChanged;

private:
    UFUNCTION()
    void OnRep_LobbyPhase(EROPLobbyPhase OldPhase);

    UPROPERTY(ReplicatedUsing = OnRep_LobbyPhase)
    EROPLobbyPhase LobbyPhase = EROPLobbyPhase::None;

    UPROPERTY(Replicated)
    double PhaseStartServerTime = 0.0;
};
