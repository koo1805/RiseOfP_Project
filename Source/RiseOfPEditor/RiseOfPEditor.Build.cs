using UnrealBuildTool;

/** Editor-only tools for RiseOfP (asset/level restoration helpers). Not part of the packaged game. */
public class RiseOfPEditor : ModuleRules
{
	public RiseOfPEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"DeveloperSettings"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"AIGraph",
			"AIModule",
			"AnimGraph",
			"AnimGraphRuntime",
			"BlueprintGraph",
			"AssetRegistry",
			"BehaviorTreeEditor",
			"ContentBrowser",
			"DesktopPlatform",
			"Foliage",
			"GameplayAbilities",
			"GameplayTags",
			"Json",
			"Landscape",
			"JsonUtilities",
			"RiseOfP",
			"NiagaraAnimNotifies",
			"LevelEditor",
			"MaterialEditor",
			"MovieScene",
			"MovieSceneTracks",
			"UMG",
			"UMGEditor",
			"Niagara",
			"NiagaraCore",
			"NiagaraEditor",
			"JsonUtilitiesEditor",
			"SourceControl",
			"RenderCore",
			"Settings",
			"Slate",
			"SlateCore",
			"ToolMenus",
			"UnrealEd"
		});
	}
}
