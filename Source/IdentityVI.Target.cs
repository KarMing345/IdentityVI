using UnrealBuildTool;

public class IdentityVITarget : TargetRules
{
	public IdentityVITarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("IdentityVI");
	}
}
