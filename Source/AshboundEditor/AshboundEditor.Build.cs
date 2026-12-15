using UnrealBuildTool;

public class AshboundEditor : ModuleRules
{
	public AshboundEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"Ashbound"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
			"UnrealEd",
			"AssetTools",
			"AssetRegistry",
			"EnhancedInput",
			"InputCore",
			"UMG",
			"UMGEditor",
			"Slate",
			"SlateCore",
			"Kismet",
			"KismetCompiler",
			"BlueprintGraph",
			"AnimGraph",
			"AnimationModifiers",
			"MeshDescription",
			"StaticMeshDescription",
			"NavigationSystem",
			"Niagara",
			"IKRig",
			"IKRigEditor",
			"EngineCameras",
			"MotionWarping"
		});
	}
}
