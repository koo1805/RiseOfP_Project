// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPSkillHitSettings.h"
#include <Engine/DataTable.h>

UROPSkillHitSettings::UROPSkillHitSettings()
{
    // 기본 테이블 (Project Settings에서 바꾸지 않으면 이 값을 씀)
    SkillHitTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Data/Table/DT_SkillHit.DT_SkillHit")));
}

TArray<FName> UROPSkillHitSettings::GetSkillHitRowNameOptions()
{
    TArray<FName> Options;

    // 비우기용
    Options.Add(NAME_None);

    // 행 이름만 복사하고 테이블은 보관하지 않음 (에디터 선택창용)
    const UROPSkillHitSettings* Settings = GetDefault<UROPSkillHitSettings>();
    if (const UDataTable* Table = Settings->SkillHitTable.LoadSynchronous())
    {
        Options.Append(Table->GetRowNames());
    }

    return Options;
}
