// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "ROPSkillHitSettings.generated.h"

// 전방 선언
class UDataTable;

struct FROPSkillHitRow;

/*  히트 데이터 설정
    - 팀 공용 설정 : Config = Game, DefaultConfig -> Project Settings에서 바꾸면 Config/DefaultGame.ini에 저장됨
    - 기본 테이블은 생성자에서 지정 (DT_SkillHit) -> 바꾸지 않으면 ini를 고치지 않아도 팀 전체가 같은 테이블을 씀
    - 노티파이에는 행 이름(FName)만 두고, 테이블은 여기 하나에서 가져옴
    - 히트 태스크는 판정 구간 시작 때 FindSkillHitRow 한 번 -> 행 포인터를 보관해서 씀 (히트마다 찾지 않음)

    주의
    - 테이블을 소프트 참조로만 가리키므로 패키징 때 쿡에서 빠질 수 있음 -> 패키징 테스트 때 DT_SkillHit 포함 여부 확인
    - 게임 실행 중(PIE)에 테이블을 다시 가져오면 보관한 행 포인터가 무효가 됨 -> 실행 중에는 가져오기 금지
    - 노티파이 가져오기 도구(RiseOfPEditor)도 이 테이블을 쓰므로 RISEOFP_API 필요
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "RiseOfP Skill Hit"))
class RISEOFP_API UROPSkillHitSettings : public UDeveloperSettings
{
	GENERATED_BODY()
	
public:
    UROPSkillHitSettings();

public:
    virtual FName GetCategoryName() const override { return TEXT("Game"); }

public:
    // 히트 데이터 테이블 -> 지정 안됐거나 로드 실패 시 nullptr -> 처음 한번은 동기 로드
    static const UDataTable* GetSkillHitTable();

    // 행 이름으로 히트 데이터 찾기 -> 이름이 비었거나 행이 없으면 nullptr
    static const FROPSkillHitRow* FindSkillHitRow(FName RowName);

    // 에디터 행 이름 선택창
    UFUNCTION()
    static TArray<FName> GetSkillHitRowNameOptions();

public:
    // 히트 데이터 테이블
    UPROPERTY(Config, EditAnywhere, Category = "SkillHit", meta = (RequiredAssetDataTags = "RowStructure=/Script/RiseOfP.ROPSkillHitRow"))
    TSoftObjectPtr<UDataTable> SkillHitTable;
};
