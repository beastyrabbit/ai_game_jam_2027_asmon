using UnrealBuildTool;

public class Outpost : ModuleRules
{
	public Outpost(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "GameplayTags", "InputCore", "NetCore", "Json", "JsonUtilities", "NavigationSystem", "Slate", "SlateCore" });
		PrivateDependencyModuleNames.AddRange(new[] { "CoreOnline", "RenderCore", "RHI" });
	}
}
