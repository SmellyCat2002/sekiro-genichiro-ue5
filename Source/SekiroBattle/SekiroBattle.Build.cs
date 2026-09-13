using UnrealBuildTool;
public class SekiroBattle : ModuleRules
{
    public SekiroBattle(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new [] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "AIModule", "NavigationSystem", "AnimGraphRuntime", "UMG", "Niagara" });
        PrivateDependencyModuleNames.AddRange(new [] { "Slate", "SlateCore", "Json", "JsonUtilities" });
    }
}
