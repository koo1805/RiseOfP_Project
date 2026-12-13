// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Data/Travel/ROPTravelStructs.h>
#include "ROPGameStructs.generated.h"

class APlayerState;
class AROPStargazer;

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
