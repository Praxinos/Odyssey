// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

using System;
using System.IO;

namespace UnrealBuildTool.Rules
{
    public class OdysseyAnimation : ModuleRules
    {
        public OdysseyAnimation(ReadOnlyTargetRules Target) : base(Target)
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

            //bUseRTTI = true;

            PublicIncludePaths.AddRange(
                new string[] {
                    // ... add public include paths required here ...
                    Path.Combine(ModuleDirectory, "Public", "Media"),
                }
                );

            PrivateIncludePaths.AddRange(
                new string[] {
                    // ... add other private include paths required here ...
                    Path.Combine(ModuleDirectory, "Private", "Media"),
                }
                );

            PublicDependencyModuleNames.AddRange(
                new string[]
                {
                    "MediaAssets",
                    "OdysseyRendering",
                    "OdysseyPalette",
                    // ... add other public dependencies that you statically link with here ...
                }
            );

            PrivateDependencyModuleNames.AddRange(
                new string[]
                {
                    "Core",
                    "CoreUObject",
                    "DeveloperSettings",
                    "Engine",
                    "Media",
                    "RenderCore",
                    "Renderer",
                    "MovieScene",
                    "RHI",
                    "CinematicCamera",

                    "OdysseyCore",
                    "OdysseyRendering",
                    "OdysseyTelemetry",
                    // ... add private dependencies that you statically link with here ...
                }
                );

            DynamicallyLoadedModuleNames.AddRange(
                new string[]
                {
                    // ... add any modules that your module loads dynamically here ...
                }
                );

            //--- Editor Only Dependencies
            // Editor-only code (texture export of an animation, compression of its images at a cook) relies on editor modules

            if (Target.Type == TargetType.Editor)
            {
                PrivateDependencyModuleNames.AddRange(
                    new string[] {
                        "AssetTools",
                        "DerivedDataCache",
                        "ImageCore",
                        "TargetPlatform",
                        "TextureBuildUtilities",
                        "TextureCompressor",
                        "TextureFormat",
                        "UnrealEd",
                    }
                );
            }
        }
    }
}
