using UnrealBuildTool;

public class WorldMemoLabTarget : TargetRules
{
    public WorldMemoLabTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
        ExtraModuleNames.Add("WorldMemoLab");
    }
}
