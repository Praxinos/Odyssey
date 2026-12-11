// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Framework/Docking/TabManager.h"
#include "Toolkits/AssetEditorToolkit.h"
#include "UObject/GCObject.h"

class IDetailsView;
class SDockTab;
class SGraphEditor;
class UInteractiveStoryboardBoard;
class UInteractiveStoryboardBoardGraph;

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * Editor of a board of an interactive storyboard.
 *
 * The editor is made of five tabs:
 * - Preview: preview of the selected node
 * - Graph: the board as a graph of nodes (input values, output values,
 *   panels) and of links
 * - Palette: elements to add to the content of the selected node
 * - Board: list of the nodes of the board
 * - Details: properties of the selected node, or of the board when no
 *   node is selected
 *
 * Each tab is unique and has a fixed id: its content changes with the
 * selection, so the saved layouts stay valid whatever the kinds of
 * nodes.
 *
 * The graph is a transient view of the board (see
 * UInteractiveStoryboardBoardGraph): the board stays the only source
 * of truth, and is the only object saved.
 *
 * @note For now, the Graph tab and the Details tab (the properties of
 *       the board) have a content: the other tabs are placeholders.
 */
class FInteractiveStoryboardBoardEditorToolkit
    : public FAssetEditorToolkit
    , public FGCObject
{
public:
    FInteractiveStoryboardBoardEditorToolkit() = default;

public:
    /**
     * Open the editor on a board.
     *
     * @param Mode          Standalone or world-centric editor.
     * @param InToolkitHost Host of a world-centric editor, else null.
     * @param InBoard       Board to edit, not null.
     */
    void Initialize( EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InToolkitHost, UInteractiveStoryboardBoard* InBoard );

    //~ Begin FAssetEditorToolkit
    virtual void RegisterTabSpawners( const TSharedRef<FTabManager>& InTabManager ) override;
    virtual void UnregisterTabSpawners( const TSharedRef<FTabManager>& InTabManager ) override;
    virtual FName GetToolkitFName() const override;
    virtual FText GetBaseToolkitName() const override;
    virtual FString GetWorldCentricTabPrefix() const override;
    virtual FLinearColor GetWorldCentricTabColorScale() const override;
    //~ End FAssetEditorToolkit

    //~ Begin FGCObject
    virtual void AddReferencedObjects( FReferenceCollector& Collector ) override;
    virtual FString GetReferencerName() const override;
    //~ End FGCObject

private:
    /** Create the default layout of the tabs. */
    TSharedRef<FTabManager::FLayout> CreateLayout() const;

    /** Create a tab without content yet, displaying a message. */
    TSharedRef<SDockTab> SpawnPlaceholderTab( const FSpawnTabArgs& Args, FText Label, FText Message );

    /** Create the Graph tab. */
    TSharedRef<SDockTab> SpawnGraphTab( const FSpawnTabArgs& Args );

    /** Create the Details tab. */
    TSharedRef<SDockTab> SpawnDetailsTab( const FSpawnTabArgs& Args );

public:
    /** Name of the board editors, returned by GetToolkitFName(). */
    static const FName ToolkitName;

    /** Id of the Preview tab. */
    static const FName PreviewTabId;

    /** Id of the Graph tab. */
    static const FName GraphTabId;

    /** Id of the Palette tab. */
    static const FName PaletteTabId;

    /** Id of the Board tab. */
    static const FName BoardTabId;

    /** Id of the Details tab. */
    static const FName DetailsTabId;

private:
    /** Edited board. */
    TObjectPtr<UInteractiveStoryboardBoard> Board;

    /** Graph of the edited board, shown by the Graph tab. */
    TObjectPtr<UInteractiveStoryboardBoardGraph> Graph;

    /** Graph editor of the Graph tab. */
    TSharedPtr<SGraphEditor> GraphEditor;

    /** Details view of the Details tab. */
    TSharedPtr<IDetailsView> DetailsView;
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
