using UnrealBuildTool;

public class IOExtendedDemoEditorTarget : TargetRules
{
	public IOExtendedDemoEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("IOExtendedDemo");
	}
}
