using UnrealBuildTool;

public class RondaCero : ModuleRules
{
	public RondaCero(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "AIModule", "Slate", "SlateCore"
		});
	}
}
