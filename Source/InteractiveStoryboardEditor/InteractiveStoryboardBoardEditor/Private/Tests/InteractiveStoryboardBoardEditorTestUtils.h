// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphSchema.h"
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Toolkits/AssetEditorToolkit.h"
#include "UObject/Package.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorModule.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardBoardTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

/** Flags of the automation tests of the board editor. */
inline constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** Create an empty board, in an empty transient package. */
inline UInteractiveStoryboardBoard*
CreateTestBoard()
{
    const FString PackageName = FString::Printf( TEXT( "/Temp/InteractiveStoryboardBoardEditorTests/Board_%s" ), *FGuid::NewGuid().ToString() );
    UPackage* Package = CreatePackage( *PackageName );
    Package->SetFlags( RF_Transient );

    return NewObject<UInteractiveStoryboardBoard>( Package, TEXT( "TestBoard" ), RF_Public | RF_Standalone | RF_Transient );
}

/** Return the asset editor subsystem, or nullptr if there is no editor. */
inline UAssetEditorSubsystem*
GetAssetEditorSubsystem()
{
    return GEditor ? GEditor->GetEditorSubsystem<UAssetEditorSubsystem>() : nullptr;
}

/** Close the editors of a test board, and destroy the board. */
inline void
DestroyTestBoard( UInteractiveStoryboardBoard* Board )
{
    if( !Board )
        return;

    if( UAssetEditorSubsystem* AssetEditorSubsystem = GetAssetEditorSubsystem() )
    {
        AssetEditorSubsystem->CloseAllEditorsForAsset( Board );
    }

    Board->MarkAsGarbage();
}

/** Open the board editor on a root board, and return it, or null if it did not open. */
inline FInteractiveStoryboardBoardEditorToolkit*
OpenTestBoardEditor( UInteractiveStoryboardBoard* RootBoard )
{
    UAssetEditorSubsystem* AssetEditorSubsystem = GetAssetEditorSubsystem();
    if( !AssetEditorSubsystem || !IInteractiveStoryboardBoardEditorModule::Get().OpenBoardEditor( EToolkitMode::Standalone, nullptr, RootBoard ) )
        return nullptr;

    IAssetEditorInstance* AssetEditor = AssetEditorSubsystem->FindEditorForAsset( RootBoard, /* bFocusIfOpen */ false );
    if( !AssetEditor || AssetEditor->GetEditorName() != FInteractiveStoryboardBoardEditorToolkit::ToolkitName )
        return nullptr;

    return static_cast<FInteractiveStoryboardBoardEditorToolkit*>( static_cast<FAssetEditorToolkit*>( AssetEditor ) );
}

/**
 * Return the action of the context menu of a graph with a name, or null.
 *
 * FromPin is the pin the user dragged a connection from to open the
 * menu, or null for a menu opened in the empty space of the graph.
 */
inline TSharedPtr<FEdGraphSchemaAction>
FindContextAction( const UEdGraph& Graph, const TCHAR* MenuDescription, const UEdGraphPin* FromPin = nullptr )
{
    FGraphContextMenuBuilder ContextMenuBuilder( &Graph );
    ContextMenuBuilder.FromPin = FromPin;
    Graph.GetSchema()->GetGraphContextActions( ContextMenuBuilder );

    for( int32 ActionIndex = 0; ActionIndex < ContextMenuBuilder.GetNumActions(); ActionIndex++ )
    {
        const TArray<TSharedPtr<FEdGraphSchemaAction>>& Actions = ContextMenuBuilder.GetAction( ActionIndex ).Actions;
        for( const TSharedPtr<FEdGraphSchemaAction>& Action : Actions )
        {
            if( Action.IsValid() && Action->GetMenuDescription().ToString() == MenuDescription )
                return Action;
        }
    }

    return nullptr;
}

/** Return the endpoint of a value of a panel. */
inline FInteractiveStoryboardEndpoint
PanelValue( const UInteractiveStoryboardPanel* Panel, const TCHAR* Value )
{
    return FInteractiveStoryboardEndpoint( Panel ? Panel->GetId() : FGuid(), FName( Value ) );
}

/** Return the endpoint of a value of the board itself. */
inline FInteractiveStoryboardEndpoint
BoardValue( const TCHAR* Value )
{
    return FInteractiveStoryboardEndpoint( FGuid(), FName( Value ) );
}

/** Return the key of the node of a panel. */
inline FInteractiveStoryboardBoardEditorNodeKey
PanelKey( const UInteractiveStoryboardPanel* Panel )
{
    return FInteractiveStoryboardBoardEditorNodeKey::MakePanel( Panel ? Panel->GetId() : FGuid() );
}

/** Return the key of the node of an input value of the board. */
inline FInteractiveStoryboardBoardEditorNodeKey
InputKey( const TCHAR* Value )
{
    return FInteractiveStoryboardBoardEditorNodeKey::MakeInputValue( FName( Value ) );
}

/** Return the key of the node of an output value of the board. */
inline FInteractiveStoryboardBoardEditorNodeKey
OutputKey( const TCHAR* Value )
{
    return FInteractiveStoryboardBoardEditorNodeKey::MakeOutputValue( FName( Value ) );
}

/**
 * Valid boards, without scenes:
 *
 *   Board 'Root' (inputs: Start / outputs: End)
 *   - Start     -> A.In
 *   - A.OutA    -> B.In
 *   - A.OutB    -> End
 *   - B.OutA    -> End
 *   (B.OutB has no link)
 *
 *   Board 'Sub' (inputs: In / outputs: OutA, OutB), without panels
 *
 * A and B are board panels playing Sub.
 */
struct FTestBoards
{
    /** Create the boards. */
    void Create()
    {
        Sub = CreateTestBoard();
        Sub->SetInputValues( { TEXT( "In" ) } );
        Sub->SetOutputValues( { TEXT( "OutA" ), TEXT( "OutB" ) } );

        Root = CreateTestBoard();
        Root->SetInputValues( { TEXT( "Start" ) } );
        Root->SetOutputValues( { TEXT( "End" ) } );

        A = NewObject<UInteractiveStoryboardBoardPanel>( Root );
        A->SetBoard( Sub );
        Root->AddPanel( A );
        B = NewObject<UInteractiveStoryboardBoardPanel>( Root );
        B->SetBoard( Sub );
        Root->AddPanel( B );

        Root->AddLink( BoardValue( TEXT( "Start" ) ), PanelValue( A, TEXT( "In" ) ) );
        Root->AddLink( PanelValue( A, TEXT( "OutA" ) ), PanelValue( B, TEXT( "In" ) ) );
        Root->AddLink( PanelValue( A, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) );
        Root->AddLink( PanelValue( B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) );
    }

    /** Destroy the boards. */
    void Destroy()
    {
        DestroyTestBoard( Root );
        DestroyTestBoard( Sub );
        Root = nullptr;
        Sub = nullptr;
    }

    /** Return true if a link of the root board goes from a source to a target. */
    bool HasLink( const FInteractiveStoryboardEndpoint& Source, const FInteractiveStoryboardEndpoint& Target ) const
    {
        return Root->GetLinks().ContainsByPredicate( [&Source, &Target]( const FInteractiveStoryboardLink& Link ) { return Link.Source == Source && Link.Target == Target; } );
    }

    UInteractiveStoryboardBoard* Root = nullptr;
    UInteractiveStoryboardBoard* Sub = nullptr;

    UInteractiveStoryboardBoardPanel* A = nullptr;
    UInteractiveStoryboardBoardPanel* B = nullptr;
};

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
