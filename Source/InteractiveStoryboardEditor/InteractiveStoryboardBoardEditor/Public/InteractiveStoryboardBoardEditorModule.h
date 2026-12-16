// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "Toolkits/IToolkit.h"

class IToolkitHost;
class UInteractiveStoryboardBoard;

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * Module of the editor of the boards of interactive storyboards.
 *
 * The board editor shows a board as a graph (its input values, its
 * output values, its panels and their links), with a preview, a
 * palette and the details of the selected node.
 *
 * The module depends on nothing of the InteractiveStoryboardEditor
 * module: that module opens the board editor from the asset type
 * actions of the boards, through OpenBoardEditor().
 */
class IInteractiveStoryboardBoardEditorModule
    : public IModuleInterface
{
public:
    /** Return the module, loaded if needed. */
    static IInteractiveStoryboardBoardEditorModule& Get()
    {
        return FModuleManager::LoadModuleChecked<IInteractiveStoryboardBoardEditorModule>( "InteractiveStoryboardBoardEditor" );
    }

public:
    /**
     * Open a board in a new board editor.
     *
     * @param Mode          Standalone or world-centric editor.
     * @param ToolkitHost   Host of a world-centric editor, else null.
     * @param RootBoard     Root board: the board to edit.
     * @return              True if the editor is opened, false if RootBoard is null.
     */
    virtual bool OpenBoardEditor( EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& ToolkitHost, UInteractiveStoryboardBoard* RootBoard ) = 0;

    /**
     * Return the name of the board editors.
     *
     * It is the name returned by IAssetEditorInstance::GetEditorName()
     * for an asset opened in a board editor.
     */
    virtual FName GetBoardEditorName() const = 0;
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
