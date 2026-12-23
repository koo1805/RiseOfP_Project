// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPHitFxImportLibrary.generated.h"

class UDataTable;

/**
 * Original HitFxTable (FModel JSON) -> hit fx data table (FROPHitFxRow), for editor Python.
 *
 * Source   : <FModelContentRoot>/DataPackage/DataTable/HitFxTable.json (Project Settings > Plugins > RiseOfP)
 * Row name : original row name
 *
 * bApply = false : changes nothing, only builds the report
 * bApply = true  : empties the table and refills every row -> re-running gives the same result. Marks the table dirty (save it afterwards)
 *
 * Every row is imported, also rows whose Niagara system is not in the project yet (the soft path is kept, nothing plays until the system exists).
 * Not imported (unused so far) : UseElementalPartsHitFX, HasPeriodicEffect, Duration, BodyStainEventName, FX_Attach_End, FxParameters_*
 */
UCLASS()
class RISEOFPEDITOR_API UROPHitFxImportLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    /* Table must be a DataTable whose row struct is FROPHitFxRow. Returns the report string */
    UFUNCTION(BlueprintCallable, Category = "ROP|HitFx")
    static FString ImportHitFxTable(UDataTable* Table, bool bApply);

    /* Original HitSFXTable.json -> Table (row struct FROPHitSoundRow). Same rules as ImportHitFxTable. Not imported : HitSoundType (implied by Event) */
    UFUNCTION(BlueprintCallable, Category = "ROP|HitFx")
    static FString ImportHitSoundTable(UDataTable* Table, bool bApply);

    /* Same as the two above, but from any JSON file in the same shape ([{ Rows : { name : row } }]).
       Used for the per-weapon custom hit tables (row name = skill hit row name, Saved/KratImport/hitfx/build_custom_hit_tables.ps1) */
    UFUNCTION(BlueprintCallable, Category = "ROP|HitFx")
    static FString ImportHitFxTableFromFile(UDataTable* Table, const FString& JsonPath, bool bApply);

    UFUNCTION(BlueprintCallable, Category = "ROP|HitFx")
    static FString ImportHitSoundTableFromFile(UDataTable* Table, const FString& JsonPath, bool bApply);
};
