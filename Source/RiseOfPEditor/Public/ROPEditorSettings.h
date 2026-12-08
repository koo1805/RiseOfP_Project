#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "ROPEditorSettings.generated.h"

/** RiseOfP restoration tool paths (Project Settings > Plugins > RiseOfP, saved per user). */
UCLASS(config = EditorPerProjectUserSettings, meta = (DisplayName = "RiseOfP"))
class RISEOFPEDITOR_API UROPEditorSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UROPEditorSettings();

	virtual FName GetContainerName() const override { return TEXT("Project"); }
	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }
	virtual FName GetSectionName() const override { return TEXT("RiseOfP"); }

	/** umodel export root that mirrors /Game (…/ExtractFiles/Game). A psa at <root>/A/B/X.psa becomes /Game/A/B/X. */
	UPROPERTY(config, EditAnywhere, Category = "Paths")
	FDirectoryPath ExtractGameRoot;

	/** FModel JSON root that mirrors /Game (…/Exports/LiesofP/Content): settings of /Game/A/B/X from <root>/A/B/X.json. */
	UPROPERTY(config, EditAnywhere, Category = "Paths")
	FDirectoryPath FModelContentRoot;

	/** PSA menu: rebuild AnimSequences that already exist (otherwise they are skipped). */
	UPROPERTY(config, EditAnywhere, Category = "PSA Import")
	bool bReplaceExisting = false;

	static const UROPEditorSettings* Get() { return GetDefault<UROPEditorSettings>(); }
};
