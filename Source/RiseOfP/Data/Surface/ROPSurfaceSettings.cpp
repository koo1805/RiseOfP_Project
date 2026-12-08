// Fill out your copyright notice in the Description page of Project Settings.

#include "Data/Surface/ROPSurfaceSettings.h"
#include "Data/Surface/ROPSurfaceStructs.h"
#include <Engine/DataTable.h>

UROPSurfaceSettings::UROPSurfaceSettings()
{
    SurfaceSoundTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/DataPackage/DataTable/PhysicalSurfaceSDTable.PhysicalSurfaceSDTable")));
}

uint64 UROPSurfaceSettings::MakeKey(FName EventName, EPhysicalSurface Surface, EROPSurfaceFXCondition Condition, EROPCharacterSoundType CharacterType)
{
    const uint64 NameHash = GetTypeHash(EventName);
    return (NameHash << 32) | (uint64(Surface) << 16) | (uint64(Condition) << 8) | uint64(CharacterType);
}

const FROPPhysicalSurfaceSoundRow* UROPSurfaceSettings::FindSoundRow(FName EventName, EPhysicalSurface Surface,
    EROPSurfaceFXCondition Condition, EROPCharacterSoundType CharacterType)
{
    /* 테이블 → 키 맵 캐시(테이블이 바뀌면 다시 만든다) */
    static TWeakObjectPtr<UDataTable> CachedTable;
    static TMap<uint64, const FROPPhysicalSurfaceSoundRow*> Cache;

    const UROPSurfaceSettings* Settings = GetDefault<UROPSurfaceSettings>();
    UDataTable* Table = Settings->SurfaceSoundTable.LoadSynchronous();
    if (Table == nullptr)
    {
        return nullptr;
    }

    if (CachedTable.Get() != Table)
    {
        Cache.Reset();
        CachedTable = Table;
        /* 에디터에서 테이블을 고치거나 다시 임포트하면 행 포인터가 바뀌므로 캐시를 버린다 */
        static TWeakObjectPtr<UDataTable> BoundTable;
        if (BoundTable.Get() != Table)
        {
            BoundTable = Table;
            Table->OnDataTableChanged().AddLambda([]()
                {
                    Cache.Reset();
                    CachedTable.Reset();
                });
        }
        Table->ForeachRow<FROPPhysicalSurfaceSoundRow>(TEXT("ROPSurfaceSettings"),
            [](const FName&, const FROPPhysicalSurfaceSoundRow& Row)
            {
                Cache.FindOrAdd(MakeKey(Row.EventName, Row.MaterialType, Row.Condition, Row.CharacterSoundType), &Row);
            });
    }

    const FROPPhysicalSurfaceSoundRow* const* Found = Cache.Find(MakeKey(EventName, Surface, Condition, CharacterType));
    if (Found == nullptr && Condition != EROPSurfaceFXCondition::Default)
    {
        Found = Cache.Find(MakeKey(EventName, Surface, EROPSurfaceFXCondition::Default, CharacterType));
    }
    if (Found == nullptr && CharacterType != EROPCharacterSoundType::None)
    {
        Found = Cache.Find(MakeKey(EventName, Surface, Condition, EROPCharacterSoundType::None));
    }
    if (Found == nullptr && Surface != SurfaceType_Default)
    {
        Found = Cache.Find(MakeKey(EventName, SurfaceType_Default, EROPSurfaceFXCondition::Default, EROPCharacterSoundType::None));
    }
    return Found ? *Found : nullptr;
}
