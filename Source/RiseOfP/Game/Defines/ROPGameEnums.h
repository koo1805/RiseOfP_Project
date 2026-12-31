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
    Departing   UMETA(DisplayName = "Departing"),   // 출발 확정 : 전원이 앉으며 사라지는 연출 중 (취소할 수 없다)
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
    Cleared         UMETA(DisplayName = "Cleared"),         // 보스 처치 직후의 여유 구간 (처치 알림. 귀환 카운트다운은 아직 없다)
    Returning       UMETA(DisplayName = "Returning"),       // 클리어 뒤 호텔 귀환 카운트다운 중
    Aborted         UMETA(DisplayName = "Aborted"),         // 입장 실패(시간 초과 때 도착 0명) → 호텔 복귀 중
};

/* 보스방 입장 진행 단계. 통과 몽타주의 노티파이가 서버에서 넘기고 GameState가 복제한다 (FROPBossEntry::Stage). 뒤로 가지 않는다 */
UENUM(BlueprintType)
enum class EROPBossEntryStage : uint8
{
    Approaching     UMETA(DisplayName = "Approaching"),     // 막에 상호작용한 플레이어가 막으로 다가가 손을 뻗는 중 (막은 닫혀 있다)
    WallOpen        UMETA(DisplayName = "Wall Open"),       // 손이 막에 닿았다 → 막이 열려 있다
    WalkerInside    UMETA(DisplayName = "Walker Inside"),   // 안쪽에 들어섰다 → 막이 다시 닫힌다
};
