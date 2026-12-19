// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Ashbound : ModuleRules
{
	public Ashbound(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"NavigationSystem",
			"GameplayTags",
			"MotionWarping",
			"AnimGraphRuntime",
			"Niagara",
			"CascadeRuntime",
			"UMG",
			"Slate",
			"SlateCore",
			"EngineCameras"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"Ashbound"
		});
	}
}
