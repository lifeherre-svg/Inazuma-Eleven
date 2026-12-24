using UnrealBuildTool;

public class RondaCeroTarget : TargetRules
{
	public RondaCeroTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("RondaCero");
	}
}
