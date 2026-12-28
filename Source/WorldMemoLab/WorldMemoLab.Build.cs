using UnrealBuildTool;

public class WorldMemoLab : ModuleRules
{
    public WorldMemoLab(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        if (Target.Configuration != UnrealTargetConfiguration.Shipping)
        {
            // Inspection only. HTTP is disabled in the sample's configuration.
            PrivateDependencyModuleNames.Add("HTTP");
        }
        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.AddRange(new [] { "UnrealEd", "LevelEditor", "WorldMemoEditor" });
        }
        PublicDependencyModuleNames.AddRange(new [] { "Core", "CoreUObject", "Engine", "InputCore" });
        PrivateDependencyModuleNames.AddRange(new [] {
            "WorldMemoRuntime", "ImageCore", "Slate", "SlateCore", "ApplicationCore", "Json", "RHI", "RenderCore"
        });
    }
}
