// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "UMGEditorModule.h"

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * Editor module of the Interactive Storyboard feature.
 *
 * Fill the widget tree of every new Widget Blueprint deriving from
 * UInteractiveStoryboardScene with the default scene hierarchy.
 */
class FInteractiveStoryboardEditorModule
    : public IModuleInterface
{
public:
    //~ Begin IModuleInterface
    virtual void StartupModule() override;
    virtual void ShutdownModule() override;
    //~ End IModuleInterface

private:
    /** Build the default scene hierarchy when a scene blueprint is created. */
    void OnWidgetBlueprintCreated( IUMGEditorModule::FWidgetBlueprintCreatedArgs Args );

private:
    /** Handle of the binding to IUMGEditorModule::OnWidgetBlueprintCreated(). */
    FDelegateHandle WidgetBlueprintCreatedHandle;
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
