using UnrealBuildTool;

public class ChessVR : ModuleRules
{
	public ChessVR(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"HeadMountedDisplay",
			"RHI",
			"RenderCore"
		});

		// The chess rules are plain C++ shared with the standalone tests.
		PrivateIncludePaths.Add(System.IO.Path.Combine(ModuleDirectory, "Private", "Chess"));
	}
}
