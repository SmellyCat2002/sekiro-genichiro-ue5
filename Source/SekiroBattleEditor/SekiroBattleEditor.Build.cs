using UnrealBuildTool;
public class SekiroBattleEditor : ModuleRules
{
    public SekiroBattleEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new [] { "Core", "CoreUObject", "Engine", "InputCore", "SekiroBattle", "PhysicsUtilities" });
        PrivateDependencyModuleNames.AddRange(new [] { "UnrealEd", "AssetTools", "AssetRegistry", "Json", "JsonUtilities", "AnimGraph", "BlueprintGraph", "Kismet", "KismetCompiler", "AnimationBlueprintLibrary", "AnimationDataController", "EnhancedInput", "NavigationSystem", "AIModule", "UMG", "UMGEditor", "AnimGraphRuntime", "Niagara", "Slate", "SlateCore" });
    }
}
