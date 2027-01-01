using UnrealBuildTool;

public class Outpost : ModuleRules
{
	public Outpost(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "NetCore", "Json", "JsonUtilities", "NavigationSystem", "Slate", "SlateCore" });
	}
}
