#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPWidgetAnimEditorLibrary.generated.h"

class UWidgetBlueprint;

/**
 * Widget Blueprint animation helpers for editor Python (unreal.ROPWidgetAnimEditorLibrary), 2026-12-08.
 * Python cannot read or write UWidgetBlueprint::Animations (protected), so widget animations cannot be made from scripts.
 * Keys use cubic auto tangents. Times are seconds from the start of the animation.
 * Call the Blueprint compile and save from Python afterwards.
 */
UCLASS()
class RISEOFPEDITOR_API UROPWidgetAnimEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Creates the animation AnimName (or empties it if it exists: all bindings and tracks removed).
	 * Playback range = 0 .. Duration seconds. Returns false if the Blueprint is null or the name is empty.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|WidgetAnimation")
	static bool CreateOrResetWidgetAnimation(UWidgetBlueprint* WidgetBlueprint, FName AnimName, float Duration);

	/**
	 * Adds a float property track (e.g. "RenderOpacity") on widget WidgetName with keys (Times[i], Values[i]).
	 * The widget must be in the Blueprint's widget tree (inherited BindWidget widgets included).
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|WidgetAnimation")
	static bool AddFloatTrack(UWidgetBlueprint* WidgetBlueprint, FName AnimName, FName WidgetName, FName PropertyName,
		const TArray<float>& Times, const TArray<float>& Values);

	/** Adds a Render Transform track on widget WidgetName that keys only the scale (ScaleX[i], ScaleY[i] at Times[i]). */
	UFUNCTION(BlueprintCallable, Category = "ROP|WidgetAnimation")
	static bool AddRenderScaleTrack(UWidgetBlueprint* WidgetBlueprint, FName AnimName, FName WidgetName,
		const TArray<float>& Times, const TArray<float>& ScaleX, const TArray<float>& ScaleY);

	/** Adds a Render Transform track on widget WidgetName that keys only the translation (X[i], Y[i] in slate units at Times[i]). */
	UFUNCTION(BlueprintCallable, Category = "ROP|WidgetAnimation")
	static bool AddRenderTranslationTrack(UWidgetBlueprint* WidgetBlueprint, FName AnimName, FName WidgetName,
		const TArray<float>& Times, const TArray<float>& X, const TArray<float>& Y);

	/** One line per animation: name, playback range, bindings and tracks with their keys. */
	UFUNCTION(BlueprintCallable, Category = "ROP|WidgetAnimation")
	static FString DescribeWidgetAnimations(UWidgetBlueprint* WidgetBlueprint);
};
