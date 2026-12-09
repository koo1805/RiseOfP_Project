#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPWidgetImportLibrary.generated.h"

/**
 * Rebuilds original UI widget blueprints (layout only) from the FModel JSON export (2026-12-08).
 * Called from editor Python as unreal.ROPWidgetImportLibrary (Scripts/import_ui_widgets.py).
 *
 * What is rebuilt: the widget tree (classes, names, properties such as brush / text / font / colour / visibility,
 * slot layout), nested UIW_* widgets (imported first, as dependencies), the parent class (UIW_* parent is imported first;
 * the original C++ parent LWidget -> UserWidget) and the widget animations (float / 2D transform / colour / byte /
 * margin / vector tracks; material, event tracks are reported and left out).
 * Not rebuilt: event graph, functions, variables, bindings (original logic is bytecode only).
 *
 * Cooked JSON leaves out properties that equal the class default -> those keep the UE 5.8 default.
 * Original-only widget classes are mapped (LListView -> ListView, LTileView -> TileView, LButton -> Button,
 * LTextBlock -> TextBlock, UIBP_LRichKeyTextBlock_C -> RichTextBlock, UIBP_ButtonWithTooltip_C -> Button);
 * other unknown classes become Overlay (with children) or Spacer (without), noted in the report.
 * Asset references (textures, materials, fonts) that do not exist in the project are set to none and listed as MISSING.
 */
UCLASS()
class RISEOFPEDITOR_API UROPWidgetImportLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Imports the widgets (/Game/UI/Widget/... paths, JSON from Project Settings > RiseOfP > FModel Content Root).
	 * Missing dependencies (parent / nested UIW widgets, list entry classes) are imported too. Listed widgets that
	 * already exist are rebuilt in place when bReplaceExisting (references to them stay valid), otherwise skipped;
	 * existing dependencies are never rebuilt. Each widget is compiled and saved. Returns the number built.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|WidgetImport")
	static int32 ImportFModelWidgets(const TArray<FString>& GamePaths, bool bReplaceExisting, FString& OutReport);

	/**
	 * Partial import of one widget: only KeepWidgetNames (with their ancestors and descendants) are built, animations are
	 * left out, and only the kept widgets' nested UIW classes are imported. E.g. UIW_HUD with {"LeftTop"}.
	 * Re-running the full import with bReplaceExisting later rebuilds the same asset completely.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|WidgetImport")
	static int32 ImportFModelWidgetPart(const FString& GamePath, const TArray<FString>& KeepWidgetNames, bool bReplaceExisting, FString& OutReport);

	/** Asset packages (textures, materials, fonts ...) referenced by the widgets (and their UIW dependencies) that do not exist in the project. */
	UFUNCTION(BlueprintCallable, Category = "ROP|WidgetImport")
	static TArray<FString> FindMissingWidgetAssets(const TArray<FString>& GamePaths);

	/**
	 * Text dump of a widget blueprint (read only) in the same layout as Saved/KratImport/ui/dump_widgets.ps1 for comparison:
	 * widget tree with class, canvas slot layout (anchors / offsets / alignment / auto size / z order), other slots' padding,
	 * image brush (resource, size, draw as, tint), colour, visibility, text; then the animations with track / key summary.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|WidgetImport")
	static FString DescribeWidgetBlueprint(const FString& WidgetBlueprintPath);
};
