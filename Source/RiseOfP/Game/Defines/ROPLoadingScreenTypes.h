// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPLoadingScreenTypes.generated.h"

class UTexture2D;

/* 로딩 화면 단계. 진행 바는 단계마다 정해진 구간 안에서 채워진다(실제 로드 %는 엔진이 주지 않음). */
UENUM(BlueprintType)
enum class EROPLoadingStage : uint8
{
    None            UMETA(Hidden),
    Traveling       UMETA(DisplayName = "Traveling"),        // 이동 시작 → 중간 맵(seamless)
    LoadingMap      UMETA(DisplayName = "Loading Map"),      // 목적지 맵 로드 중
    PreparingWorld  UMETA(DisplayName = "Preparing World"),  // 맵 로드 끝, GameState·컨트롤러 복제 대기
    WaitingPlayers  UMETA(DisplayName = "Waiting Players"),  // 인게임 입장 대기(다른 플레이어 로딩 중)
    Spawning        UMETA(DisplayName = "Spawning"),         // 캐릭터 스폰 대기
    Ready           UMETA(DisplayName = "Ready"),            // 준비 끝, 잠깐 유지 후 닫힘
};
