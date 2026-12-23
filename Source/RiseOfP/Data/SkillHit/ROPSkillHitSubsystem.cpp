// Fill out your copyright notice in the Description page of Project Settings.

#include "Data/SkillHit/ROPSkillHitSubsystem.h"
#include <Data/SkillHit/ROPSkillHitRow.h>
#include <Data/SkillHit/ROPSkillHitSettings.h>
#include <GlobalDefines/ROPLogDefines.h>

#include <Engine/DataTable.h>
#include <Engine/Engine.h>
#include <Engine/GameInstance.h>
#include <Engine/World.h>

void UROPSkillHitSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Settings의 경로로 한 번 동기 로드 -> UPROPERTY로 보관
    const UROPSkillHitSettings* Settings = GetDefault<UROPSkillHitSettings>();
    SkillHitTable = Settings->SkillHitTable.LoadSynchronous();

    // ROP_LOG는 액터 전용이라 UE_LOG
    if (nullptr == SkillHitTable)
    {
        UE_LOG(LogROPAbility, Error, TEXT("SkillHitSubsystem : skill hit table load failed [%s]"),
            *Settings->SkillHitTable.ToString());
    }
    else if (SkillHitTable->GetRowStruct() == FROPSkillHitRow::StaticStruct())
    {
        // 행 포인터 -> 행 이름 (피격 큐가 무기 전용 연출을 찾을 때 씀)
        for (const TPair<FName, uint8*>& Pair : SkillHitTable->GetRowMap())
        {
            RowNames.Add(reinterpret_cast<const FROPSkillHitRow*>(Pair.Value), Pair.Key);
        }
    }
}

void UROPSkillHitSubsystem::Deinitialize()
{
    RowNames.Reset();
    SkillHitTable = nullptr;

    Super::Deinitialize();
}

UROPSkillHitSubsystem* UROPSkillHitSubsystem::Get(const UObject* WorldContextObject)
{
    if (nullptr == GEngine)
    {
        return nullptr;
    }

    const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
    if (nullptr == World)
    {
        return nullptr;
    }

    const UGameInstance* GameInstance = World->GetGameInstance();
    return GameInstance ? GameInstance->GetSubsystem<UROPSkillHitSubsystem>() : nullptr;
}

const FROPSkillHitRow* UROPSkillHitSubsystem::FindSkillHitRow(FName RowName) const
{
    // 예외 처리
    if (RowName.IsNone() || nullptr == SkillHitTable)
    {
        return nullptr;
    }

    // 행이 없을 때의 로그는 부르는 쪽(히트 태스크)에서 남김
    return SkillHitTable->FindRow<FROPSkillHitRow>(RowName, TEXT("ROPSkillHitSubsystem"), false);
}

FName UROPSkillHitSubsystem::FindSkillHitRowName(const FROPSkillHitRow* Row) const
{
    const FName* RowName = Row ? RowNames.Find(Row) : nullptr;
    return RowName ? *RowName : NAME_None;
}
