// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

public class RiseOfPServerTarget : TargetRules
{
	public RiseOfPServerTarget( TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("RiseOfP");

		// Shipping 서버에서도 로그를 남긴다 (소스 빌드 엔진 필요)
		bUseLoggingInShipping = true;
		//ExtraModuleNames.AddRange( new string[] { "RiseOfP", "RiseOfPEditor" } );
	}
}
