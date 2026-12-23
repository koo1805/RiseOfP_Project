// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Subsystems/GameInstanceSubsystem.h>
#include "ROPSkillHitSubsystem.generated.h"

// 전방 선언
class UDataTable;

struct FROPSkillHitRow;

/*  히트 데이터 테이블 보관 창구
    - 테이블 경로는 UROPSkillHitSettings(Project Settings)에 있고, 실제로 로드한 테이블은 여기서 붙잡는다
    - Initialize에서 한 번 로드 -> UPROPERTY로 보관 -> GameInstance가 살아 있는 동안 GC가 지우지 않음
    - 히트 태스크·방어 유예 컴포넌트는 FindSkillHitRow로 받은 행 포인터를 여러 프레임 보관한다
      -> 테이블이 지워지면 dangling pointer가 되므로 반드시 누군가 붙잡고 있어야 함

    왜 Settings에서 붙잡지 않나 (2026-12-17 패키징 서버 크래시 2건)
    - 아무도 안 붙잡음 : GC가 테이블을 지운 뒤 보관한 행 포인터를 읽고 크래시
    - Settings CDO의 UPROPERTY로 붙잡음 : 패키징 빌드에서 CDO는 'GC 제외 영역(Disregard for GC)'이라
      GC가 훑지 않음 -> 일반 오브젝트를 가리키면 엔진 검사(VerifyGCAssumptions)가 Fatal error로 멈춤
    - DeveloperSettings는 경로·값만 들고, 로드한 에셋은 일반 오브젝트(여기)가 붙잡는다 (CoopRules = GameState와 같은 구조)

    GameInstance마다 하나 -> 서버와 각 클라이언트가 따로 가진다
 */
UCLASS()
class RISEOFP_API UROPSkillHitSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

#pragma region[Parent Functions Override]
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
#pragma endregion

#pragma region[Member Functions]
public:
    /* WorldContextObject가 속한 GameInstance의 서브시스템 반환 (게임 월드가 아니면 nullptr) */
    static UROPSkillHitSubsystem* Get(const UObject* WorldContextObject);

    /* 행 이름으로 히트 데이터 찾기 -> 이름이 비었거나 행이 없으면 nullptr
       돌려준 포인터는 이 서브시스템이 살아 있는 동안 유효 */
    const FROPSkillHitRow* FindSkillHitRow(FName RowName) const;

    /* 행 포인터로 행 이름 찾기 (FindSkillHitRow가 돌려준 포인터만) -> 없으면 None */
    FName FindSkillHitRowName(const FROPSkillHitRow* Row) const;

    /* 보관 중인 테이블 (로드 실패면 nullptr) */
    const UDataTable* GetSkillHitTable() const { return SkillHitTable; }
#pragma endregion

private:
    /* 로드한 히트 데이터 테이블 (GC가 지우지 않게 붙잡음) */
    UPROPERTY(Transient)
    TObjectPtr<const UDataTable> SkillHitTable;

    /* 행 포인터 -> 행 이름 (로드할 때 한 번 만든다. 테이블은 실행 중에 바뀌지 않는다) */
    TMap<const FROPSkillHitRow*, FName> RowNames;
};
