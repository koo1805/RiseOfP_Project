// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPSkillHitImportLibrary.generated.h"

class UDataTable;

/**
 * Original SkillHitInfo (FModel JSON) -> hit data table (FROPSkillHitRow), for editor Python / editor utilities.
 *
 * Source   : <FModelContentRoot>/ContentInfo/InfoAsset/SkillHitInfo.json (Project Settings > Plugins > RiseOfP)
 * Row name : original _code_name
 *
 * bApply = false : changes nothing, only builds the report (row count, values that could not be converted, unregistered tags)
 * bApply = true  : empties the table and refills every row -> re-running gives the same result. Marks the table dirty (save it afterwards)
 *
 * Conversion
 *  - Ratios      : original 1000 = 1.0x
 *  - Times       : original milliseconds -> seconds
 *  - Damage type : original enum -> Damage.Type.* tag. A tag that is not registered yet is left empty and listed in the report
 *  - Hit direction basis / hit motion : original enum -> EROPHitDirectionBasis / EROPHitMotionType. Unknown values use the default and are listed in the report
 */
UCLASS()
class RISEOFPEDITOR_API UROPSkillHitImportLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
	
public:
    /* Table must be a DataTable whose row struct is FROPSkillHitRow. Returns the report string */
    UFUNCTION(BlueprintCallable, Category = "ROP|SkillHit")
    static FString ImportSkillHitTable(UDataTable* Table, bool bApply);
};
