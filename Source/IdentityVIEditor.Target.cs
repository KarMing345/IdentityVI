using UnrealBuildTool;

public class IdentityVIEditorTarget : TargetRules
{
	public IdentityVIEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("IdentityVI");
	}
}
