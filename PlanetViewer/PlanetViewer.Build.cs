using UnrealBuildTool;

public class PlanetViewer : ModuleRules
{
	public PlanetViewer(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"PlanetCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "ProceduralMeshComponent" });
	}
}