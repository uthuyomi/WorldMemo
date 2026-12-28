using UnrealBuildTool;

public class WorldMemoEditor : ModuleRules
{
    public WorldMemoEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new [] {
            "Core", "CoreUObject", "Engine", "UnrealEd", "LevelEditor", "ToolMenus",
            "Slate", "SlateCore", "InputCore", "WorldMemoRuntime", "Kismet", "BlueprintGraph"
        });
    }
}
