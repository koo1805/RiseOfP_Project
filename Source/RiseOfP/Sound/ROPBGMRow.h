// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataTable.h>
#include "ROPBGMRow.generated.h"

class USoundBase;
class AROPMonsterBase;

/**
 * 배경 음악 표의 한 행 (원작 DataPackage/DataTable/BGMSoundTable 의 LBGMTableRowType)
 *
 * 행 이름 = 곡 이름. 트는 쪽은 이 이름만 안다 (UROPSoundSubsystem::PlayBGMByName, Boss BGM (ROP) 노티파이, GameState의 기본 곡 이름 등).
 * 원작 표에 있는 곡은 원작 행 이름을 그대로 쓴다 (예 : TitleD1_P, DLC_CH05_Puppet_Arlecchino_Boss_00).
 */
USTRUCT(BlueprintType)
struct FROPBGMRow : public FTableRowBase
{
    GENERATED_BODY()

    /* 재생할 곡 (원작 SoundCue). 틀 때 불러온다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM")
    TSoftObjectPtr<USoundBase> Sound;

    /* 곡 제목 (원작 SoundLocalizeName. 곡 이름 알림 등에 쓴다) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM")
    FText Title;

    /* 이 곡을 쓰는 보스 (원작 BossCodeNameList. 원작은 NPC 코드, 우리는 보스 클래스).
       보스 페이즈가 바뀌어 새 보스가 나올 때, 그 보스가 여기 적힌 곡으로 넘어간다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM")
    TArray<TSoftClassPtr<AROPMonsterBase>> BossClasses;
};
