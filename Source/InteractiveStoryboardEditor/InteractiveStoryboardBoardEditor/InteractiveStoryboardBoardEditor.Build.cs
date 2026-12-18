// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

using System;
using UnrealBuildTool;

public class InteractiveStoryboardBoardEditor : ModuleRules
{
    public InteractiveStoryboardBoardEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

        if (Target.Type == TargetType.Game)
        {
            throw new InvalidOperationException("ERROR in InteractiveStoryboardBoardEditor Module : Target.Type == TargetType.Game");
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
                "InputCore", // EKeys, used by SListView
                "Slate",
                "SlateCore",
                "UMG", // UUserWidget, to draw the preview of a scene
                // [EDITOR]
                "AssetRegistry", // Assets created by the automation tests
                "DirectoryWatcher", // Files written by the automation tests
                "GraphEditor", // SGraphNode
                "PropertyEditor", // Details tab
                "ToolMenus", // Context menu of the graph
                "ToolWidgets", // SPositiveActionButton
                "UMGEditor", // FWidgetBlueprintEditorUtils, to draw the preview of a scene
                "UnrealEd", // FAssetEditorToolkit
                // [RUNTIME] custom plugin dependencies
                "InteractiveStoryboard",
                "OdysseyCore", // SLATEDRIVER_ID, the ids of the widgets for the tests driving the interface
            }
            );
    }
}
