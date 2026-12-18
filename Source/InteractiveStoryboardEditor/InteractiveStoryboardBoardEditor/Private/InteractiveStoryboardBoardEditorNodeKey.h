// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Misc/Guid.h"

namespace Odyssey
{
namespace InteractiveStoryboard
{

/** Kind of a node of a board, in the board editor. */
enum class EInteractiveStoryboardBoardEditorNodeKind : uint8
{
    /** An input value of the board. */
    InputValue,
    /** An output value of the board. */
    OutputValue,
    /** A panel of the board. */
    Panel,
};

/**
 * Identity of a node of a board, in the board editor.
 *
 * The views of the editor (graph, lists) designate a node by its key
 * and never by a pointer to a widget or to a graph node: a key stays
 * valid when the views are rebuilt, and after an undo.
 *
 * - A panel is designated by its id
 * - An input value or an output value is designated by its name
 */
struct FInteractiveStoryboardBoardEditorNodeKey
{
public:
    /** Return the key of an input value of the board. */
    static FInteractiveStoryboardBoardEditorNodeKey MakeInputValue( FName InValue )
    {
        FInteractiveStoryboardBoardEditorNodeKey Key;
        Key.Kind = EInteractiveStoryboardBoardEditorNodeKind::InputValue;
        Key.Value = InValue;
        return Key;
    }

    /** Return the key of an output value of the board. */
    static FInteractiveStoryboardBoardEditorNodeKey MakeOutputValue( FName InValue )
    {
        FInteractiveStoryboardBoardEditorNodeKey Key;
        Key.Kind = EInteractiveStoryboardBoardEditorNodeKind::OutputValue;
        Key.Value = InValue;
        return Key;
    }

    /** Return the key of a panel of the board. */
    static FInteractiveStoryboardBoardEditorNodeKey MakePanel( const FGuid& InPanelId )
    {
        FInteractiveStoryboardBoardEditorNodeKey Key;
        Key.Kind = EInteractiveStoryboardBoardEditorNodeKind::Panel;
        Key.PanelId = InPanelId;
        return Key;
    }

public:
    /** Return true if both keys designate the same node. */
    bool operator==( const FInteractiveStoryboardBoardEditorNodeKey& Other ) const
    {
        return Kind == Other.Kind && PanelId == Other.PanelId && Value == Other.Value;
    }

    /**
     * Return the kind of the node in the ids of its widgets, for the
     * tests driving the interface (see SLATEDRIVER_ID_WITH_KEY()):
     * Input, Output or Panel. The value following it is the name of
     * the value, or the id of the panel.
     */
    FName GetDriverKind() const
    {
        switch( Kind )
        {
            case EInteractiveStoryboardBoardEditorNodeKind::InputValue: return TEXT( "Input" );
            case EInteractiveStoryboardBoardEditorNodeKind::OutputValue: return TEXT( "Output" );
            default: return TEXT( "Panel" );
        }
    }

    /** Return the hash of a key, for the sets and the maps. */
    friend uint32 GetTypeHash( const FInteractiveStoryboardBoardEditorNodeKey& Key )
    {
        return HashCombine( HashCombine( GetTypeHash( static_cast<uint8>( Key.Kind ) ), GetTypeHash( Key.PanelId ) ), GetTypeHash( Key.Value ) );
    }

public:
    /** Kind of the node. */
    EInteractiveStoryboardBoardEditorNodeKind Kind { EInteractiveStoryboardBoardEditorNodeKind::Panel };

    /** Id of the panel, if Kind is Panel. */
    FGuid PanelId;

    /** Name of the value, if Kind is InputValue or OutputValue. */
    FName Value;
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
