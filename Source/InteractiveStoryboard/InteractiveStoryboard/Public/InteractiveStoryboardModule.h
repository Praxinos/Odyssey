// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

/** Log category of the Interactive Storyboard runtime module. */
INTERACTIVESTORYBOARD_API DECLARE_LOG_CATEGORY_EXTERN( LogInteractiveStoryboard, Log, All );

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * Runtime module of the Interactive Storyboard feature.
 *
 * Hold the runtime types (scenes, ...) used to build interactive
 * storyboards from Widget Blueprints.
 */
class FInteractiveStoryboardModule
    : public IModuleInterface
{
public:
    //~ Begin IModuleInterface
    virtual void StartupModule() override;
    virtual void ShutdownModule() override;
    //~ End IModuleInterface
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
