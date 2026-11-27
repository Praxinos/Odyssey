// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * Editor module of the Interactive Storyboard feature.
 *
 * Hold the editor tools of the feature, like the factory creating
 * scene Widget Blueprints from the Content Browser.
 */
class FInteractiveStoryboardEditorModule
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
