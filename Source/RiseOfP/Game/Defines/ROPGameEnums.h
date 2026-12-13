// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPGameEnums.generated.h"

/* 호텔 로비 진행 단계. 서버(GameMode)만 바꾸고 GameState가 복제한다. */
UENUM(BlueprintType)
enum class EROPLobbyPhase : uint8
{
    None        UMETA(Hidden),
    Gathering   UMETA(DisplayName = "Gathering"),   // 모집 중(평소 로비)
    Assembling  UMETA(DisplayName = "Assembling"),  // 출발 준비 : 지역이 정해졌고 별바라기 고리에 모이는 중
    AllReady    UMETA(DisplayName = "All Ready"),   // 전원이 고리 안 : 출발 카운트다운 중 (새 접속을 받지 않는다)
    Traveling   UMETA(DisplayName = "Traveling"),   // 인게임 맵으로 이동 중
};

/* 인게임(원정) 진행 단계. 서버(GameMode)만 바꾸고 GameState가 복제한다. */
UENUM(BlueprintType)
enum class EROPInGamePhase : uint8
{
    None            UMETA(Hidden),
    WaitingPlayers  UMETA(DisplayName = "Waiting Players"), // 전원 맵 로드 대기(캐릭터 스폰 보류)
    Exploring       UMETA(DisplayName = "Exploring"),       // 탐험 중
    BossFight       UMETA(DisplayName = "Boss Fight"),      // 보스전
    Wiped           UMETA(DisplayName = "Wiped"),           // 전멸 → 호텔 복귀 중
    Cleared         UMETA(DisplayName = "Cleared"),         // 클리어
    Aborted         UMETA(DisplayName = "Aborted"),         // 입장 실패(시간 초과 때 도착 0명) → 호텔 복귀 중
};
