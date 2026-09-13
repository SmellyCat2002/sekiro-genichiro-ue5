using UnrealBuildTool;
public class MyAssetTarget : TargetRules
{
    public MyAssetTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("SekiroBattle");
    }
}
