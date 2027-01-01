using UnrealBuildTool;

public class OutpostServerTarget : TargetRules
{
	public OutpostServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Outpost");
	}
}
