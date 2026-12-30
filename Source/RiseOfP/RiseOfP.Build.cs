// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class RiseOfP : ModuleRules
{
	public RiseOfP(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] 
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "EnhancedInput",
            "GameplayTags",
            "GameplayAbilities",
            "MotionWarping",
            "UMG",
            "DeveloperSettings",
            "Slate",
            "SlateCore",
            "StructUtils",
            "AIModule",
            "MoviePlayer",
            "NavigationSystem",
            "PhysicsCore",
            "LevelSequence",
            "MovieScene",
            "NiagaraAnimNotifies",
            "ModelViewViewModel",
            "FieldNotification"
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "CableComponent",
            "CinematicCamera",
            "EOSSDK",
            "EOSShared",
            "GameplayTasks",
            "HTTP",
            "Json",
            "NetCore",
            "Niagara",
            "NiagaraCore",
            "OnlineSubsystem",
            "OnlineSubsystemEOS",
            "OnlineSubsystemUtils"
        });

        /* 인클루드 경로 탐색을 위한 모듈 이름 추가. */
        PublicIncludePaths.AddRange(new string[]
        {
            "RiseOfP"
        });

        /* 에디터 빌드 모듈 종속성 추가 */
        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.Add("UnrealEd");
        }

        // Uncomment if you are using Slate UI
        // PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

    }
}
