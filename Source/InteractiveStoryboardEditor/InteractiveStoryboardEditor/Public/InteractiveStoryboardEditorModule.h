// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

class IAssetTypeActions;
struct FGraphPanelPinFactory;

namespace Odyssey
{
namespace InteractiveStoryboard
{

class FInteractiveStoryboardBoardNodeRefresher;

/**
 * Editor module of the Interactive Storyboard feature.
 *
 * Hold the editor tools of the feature, like the factories creating
 * scene Widget Blueprints and boards from the Content Browser.
 *
 * When a scene opens in the Widget Blueprint editor, its root (the scene
 * itself) is selected, so the Details panel displays the scene settings
 * (output values, background) right away.
 *
 * For the Play Board nodes:
 * - their Input Value pin is edited with the list of the input values
 *   of their board (see FInteractiveStoryboardPinFactory)
 * - they are refreshed when their board changes (see
 *   FInteractiveStoryboardBoardNodeRefresher)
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
    /** Register the asset type actions of the boards. */
    void RegisterAssetTypeActions();

    /** Unregister the asset type actions of the boards. */
    void UnregisterAssetTypeActions();

    /** Listen to the asset editors opening, once the editor exists. */
    void RegisterAssetEditorOpened();

    /** Select the root of a scene opened in the Widget Blueprint editor. */
    void OnAssetEditorOpened( UObject* Asset );

private:
    /** Handle of the registration to the engine initialization, when the module starts before the editor. */
    FDelegateHandle PostEngineInitHandle;

    /** Handle of the registration to the asset editors opening. */
    FDelegateHandle AssetEditorOpenedHandle;

    /** Asset type actions of the boards. */
    TSharedPtr<IAssetTypeActions> BoardAssetTypeActions;

    /** Factory of the widgets of the Name pins edited with a list of values. */
    TSharedPtr<FGraphPanelPinFactory> PinFactory;

    /** Refresher of the Play Board nodes when their board changes. */
    TSharedPtr<FInteractiveStoryboardBoardNodeRefresher> BoardNodeRefresher;
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
