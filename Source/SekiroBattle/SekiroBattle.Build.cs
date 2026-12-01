using UnrealBuildTool;
public class SekiroBattle : ModuleRules
{
    public SekiroBattle(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new [] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "AIModule", "NavigationSystem", "AnimGraphRuntime", "UMG", "Niagara" });
        PrivateDependencyModuleNames.AddRange(new [] { "Slate", "SlateCore", "Json", "JsonUtilities" });
        const string Original = "$(ProjectDir)/Content/Sekiro/Genichiro/AI_Source/OriginalBytecode/";
        foreach (string Name in new[] {"ai_define", "goal_list", "common_battle_func", "common_func_FDP", "common_func_NTC"})
            RuntimeDependencies.Add(Original + "common/" + Name + ".lua", StagedFileType.UFS);
        foreach (string Name in new[] {"710000_battle", "711000_battle"})
            RuntimeDependencies.Add(Original + "characters/" + Name + ".lua", StagedFileType.UFS);
        RuntimeDependencies.Add("$(ProjectDir)/Content/Sekiro/BattleRuntime/GoalAdapter.lua", StagedFileType.UFS);
    }
}
