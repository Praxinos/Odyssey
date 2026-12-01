// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

using UnrealBuildTool;

/**
 * Blueprint nodes (K2 nodes) of the Interactive Storyboard feature.
 *
 * UncookedOnly module: the nodes are only needed where Blueprint graphs exist
 * (editor, uncooked game), never in a cooked game.
 */
public class InteractiveStoryboardBlueprintNodes : ModuleRules
{
    public InteractiveStoryboardBlueprintNodes(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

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
                "Engine",
                // [UNCOOKED]
                "BlueprintGraph", // UK2Node
            }
            );

        PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                // [UNCOOKED]
                "KismetCompiler", // FKismetCompilerContext
                "SlateCore", // FSlateIcon, FAppStyle
                "UnrealEd",
                // [RUNTIME] custom plugin dependencies
                "InteractiveStoryboard",
            }
            );
    }
}
