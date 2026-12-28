using UnrealBuildTool;

public class WorldMemoLab : ModuleRules
{
    public WorldMemoLab(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new [] { "Core", "CoreUObject", "Engine", "InputCore" });
        PrivateDependencyModuleNames.AddRange(new [] {
            "WorldMemoRuntime", "ImageCore", "Slate", "SlateCore", "ApplicationCore", "Json", "RHI", "RenderCore"
        });
    }
}
