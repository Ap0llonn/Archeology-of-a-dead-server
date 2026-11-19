using UnrealBuildTool;
public class DesktopUIEditor : ModuleRules
{
    public DesktopUIEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage=PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "DesktopUI" });
        PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "UMG", "UMGEditor", "Slate", "SlateCore", "AssetRegistry", "Kismet", "KismetCompiler", "AssetTools" });
    }
}
