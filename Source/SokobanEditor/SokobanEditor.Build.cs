using UnrealBuildTool;

public class SokobanEditor : ModuleRules
{
    public SokobanEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "Slate", "SlateCore",
            "UnrealEd", "ToolMenus", "PropertyEditor", "AssetRegistry", "MySokobanGame" });
    }
}
