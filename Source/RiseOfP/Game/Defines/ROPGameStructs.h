// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Data/Travel/ROPTravelStructs.h>
#include <Game/Defines/ROPGameEnums.h>
#include "ROPGameStructs.generated.h"

class APlayerState;
class AROPStargazer;
class AROPBossGate;

/**
 * 인게임의 보스방 입장 내용 (어느 막에서, 누가 시작했고, 어디까지 진행됐는지).
 * 서버(AROPGMInGame)가 정하고 AROPGSInGame이 모든 머신에 복제한다. Gate가 비어 있으면 입장 중이 아니다.
 * 각 머신의 막(AROPBossGate)이 Stage를 보고 열리고 닫힌다.
 */
USTRUCT(BlueprintType)
struct FROPBossEntry
{
    GENERATED_BODY()

    /* 입장 중인지 */
    bool IsValid() const { return Gate != nullptr; }

    bool operator==(const FROPBossEntry& Other) const { return Gate == Other.Gate && Initiator == Other.Initiator && Stage == Other.Stage; }
    bool operator!=(const FROPBossEntry& Other) const { return !(*this == Other); }

    /* 입장하는 막 (레벨에 저장된 액터라 이름으로 네트워크 참조가 된다) */
    UPROPERTY(BlueprintReadOnly, Category = "InGame")
    TObjectPtr<AROPBossGate> Gate;

    /* 막에 상호작용한 플레이어 */
    UPROPERTY(BlueprintReadOnly, Category = "InGame")
    TObjectPtr<APlayerState> Initiator;

    /* 진행 단계 (통과 몽타주의 노티파이가 서버에서 넘긴다) */
    UPROPERTY(BlueprintReadOnly, Category = "InGame")
    EROPBossEntryStage Stage = EROPBossEntryStage::Approaching;
};

/**
 * 호텔 로비의 출발 준비 내용 (누가, 어느 별바라기에서, 어느 지역으로).
 * 서버(AROPGMLobby)가 정하고 AROPGSLobby가 모든 머신에 복제한다. Initiator가 비어 있으면 출발 준비 중이 아니다.
 */
USTRUCT(BlueprintType)
struct FROPLobbyDeparture
{
    GENERATED_BODY()

    /* 출발 준비 중인지 */
    bool IsValid() const { return Initiator != nullptr && Stargazer != nullptr && DestinationId.IsValid(); }

    /* 이동할 지역 */
    UPROPERTY(BlueprintReadOnly, Category = "Lobby")
    FROPTravelDestinationId DestinationId;

    /* 출발을 시작한 별바라기 (고리의 중심) */
    UPROPERTY(BlueprintReadOnly, Category = "Lobby")
    TObjectPtr<AROPStargazer> Stargazer;

    /* 출발을 시작한 플레이어 (이 플레이어만 취소할 수 있다) */
    UPROPERTY(BlueprintReadOnly, Category = "Lobby")
    TObjectPtr<APlayerState> Initiator;
};
