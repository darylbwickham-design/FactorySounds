using UnrealBuildTool;

public class FactorySounds : ModuleRules
{
    public FactorySounds(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "FactoryGame", "FactoryParts" });
        PrivateDependencyModuleNames.Add("SML");
    }
}
