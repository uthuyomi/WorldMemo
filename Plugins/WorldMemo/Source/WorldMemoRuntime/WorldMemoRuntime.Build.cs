using UnrealBuildTool;

public class WorldMemoRuntime : ModuleRules
{
    public WorldMemoRuntime(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new [] {
            "Core", "CoreUObject", "Engine", "InputCore", "DeveloperSettings"
        });
        PrivateDependencyModuleNames.AddRange(new [] {
            "Slate", "SlateCore", "ApplicationCore", "Json", "ImageWrapper", "ImageCore",
            "SQLiteCore", "Projects", "RenderCore", "RHI", "EngineSettings"
        });
    }
}
