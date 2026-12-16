// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

using System;
using UnrealBuildTool;

public class InteractiveStoryboardEditor : ModuleRules
{
    public InteractiveStoryboardEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

        if (Target.Type == TargetType.Game)
        {
            throw new InvalidOperationException("ERROR in InteractiveStoryboardEditor Module : Target.Type == TargetType.Game");
        }

        //Inactivate Unity builds to force devs to include all the necessary include files overywhere it is needed
        //Inactivate Code Optimization in Debug configurations
        //Because Engine modules and Engine Plugin Modules are always optimized by default
        //and we don't want that
        if (Target.Configuration == UnrealTargetConfiguration.Debug || Target.Configuration == UnrealTargetConfiguration.DebugGame)
        {
            bMergeUnityFiles = false;
            PCHUsage = ModuleRules.PCHUsageMode.NoPCHs;
            bUseUnity = false;
            OptimizeCode = CodeOptimization.Never;
        }

        PublicDependencyModuleNames.AddRange(
            new string[]
            {
                "Core",
                "CoreUObject",
            }
            );

        PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                // [RUNTIME]
                "Engine",
                "Slate",
                "SlateCore",
                "UMG",
                // [EDITOR]
                "AssetRegistry", // Assets created by the automation tests
                "AssetTools",
                "BlueprintGraph", // Tests of the Blueprint nodes
                "DirectoryWatcher", // Files written by the automation tests
                "GraphEditor", // SGraphPinNameList
                "PropertyEditor", // FInteractiveStoryboardSceneDetails
                "UMGEditor", // UWidgetBlueprintEditorSubsystem, FWidgetBlueprintEditor
                "UnrealEd",
                // [EDITOR] custom plugin dependencies
                "InteractiveStoryboardBoardEditor", // Editor opened by the asset type actions of the boards
                // [RUNTIME] custom plugin dependencies
                "InteractiveStoryboard",
                "InteractiveStoryboardBlueprintNodes", // Play Board node, tests of the Blueprint nodes
            }
            );
    }
}
