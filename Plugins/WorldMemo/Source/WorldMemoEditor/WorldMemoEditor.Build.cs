using UnrealBuildTool;

public class WorldMemoEditor : ModuleRules
{
    public WorldMemoEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new [] { "Core", "WorldMemoRuntime" });
        PrivateDependencyModuleNames.AddRange(new [] {
            "CoreUObject", "Engine", "UnrealEd", "LevelEditor", "ToolMenus",
            "Slate", "SlateCore", "InputCore", "Kismet", "BlueprintGraph"
        });
    }
}
