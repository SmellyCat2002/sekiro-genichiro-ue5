using UnrealBuildTool;
public class MyAssetEditorTarget : TargetRules
{
    public MyAssetEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.AddRange(new [] { "SekiroBattle", "SekiroBattleEditor" });
    }
}
