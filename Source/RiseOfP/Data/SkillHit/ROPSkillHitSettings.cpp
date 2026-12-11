// Fill out your copyright notice in the Description page of Project Settings.


#include "Data/SkillHit/ROPSkillHitSettings.h"
#include <Data/SkillHit/ROPSkillHitRow.h>
#include <Engine/DataTable.h>

UROPSkillHitSettings::UROPSkillHitSettings()
{
    // 기본 테이블 (Project Settings에서 바꾸지 않으면 이 값을 씀)
    SkillHitTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Data/Table/DT_SkillHit.DT_SkillHit")));
}

const UDataTable* UROPSkillHitSettings::GetSkillHitTable()
{
    const UROPSkillHitSettings* Settings = GetDefault<UROPSkillHitSettings>();

    // 이미 로드돼 있으면 그대로 아니면 동기 로드
    return Settings->SkillHitTable.LoadSynchronous();
}

const FROPSkillHitRow* UROPSkillHitSettings::FindSkillHitRow(FName RowName)
{
    // 예외 처리
    if (RowName.IsNone())
    {
        return nullptr;
    }

    const UDataTable* Table = GetSkillHitTable();
    if (nullptr == Table)
    {
        return nullptr;
    }

    // 행이 없을 때의 로그는 부르는 쪽(히트 태스크)에서 남김
    return Table->FindRow<FROPSkillHitRow>(RowName, TEXT("ROPSkillHitSettings"), false);
}

TArray<FName> UROPSkillHitSettings::GetSkillHitRowNameOptions()
{
    TArray<FName> Options;

    // 비우기용
    Options.Add(NAME_None);

    if (const UDataTable* Table = GetSkillHitTable())
    {
        Options.Append(Table->GetRowNames());
    }

    return Options;
}
