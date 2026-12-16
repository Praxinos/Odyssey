// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Components/CanvasPanel.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphSchema.h"
#include "Editor.h"
#include "Editor/Transactor.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Toolkits/AssetEditorToolkit.h"
#include "UObject/Package.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintEditorSubsystem.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorModule.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardBoardTypes.h"
#include "InteractiveStoryboardScene.h"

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

/**
 * Create the blueprint of an empty scene, compiled, in an empty
 * transient package.
 *
 * @return  The blueprint of the scene, or null if it is not created.
 */
inline UWidgetBlueprint*
CreateTestScene()
{
    const FString PackageName = FString::Printf( TEXT( "/Temp/InteractiveStoryboardBoardEditorTests/Scene_%s" ), *FGuid::NewGuid().ToString() );
    UPackage* Package = CreatePackage( *PackageName );
    Package->SetFlags( RF_Transient );

    // Like the factory of the scenes does
    UWidgetBlueprint* SceneBlueprint = UWidgetBlueprintEditorSubsystem::CreateWidgetBlueprint( Package, TEXT( "WBP_TestScene" ), BPTYPE_Normal, UInteractiveStoryboardScene::StaticClass(), UCanvasPanel::StaticClass(), NAME_None, /* bRegisterAndCompile */ false );
    if( !SceneBlueprint )
        return nullptr;

    SceneBlueprint->SetFlags( RF_Public | RF_Standalone | RF_Transient );
    // Without garbage collection: the objects of the test only held by the test, like a graph, must stay alive
    FKismetEditorUtilities::CompileBlueprint( SceneBlueprint, EBlueprintCompileOptions::SkipGarbageCollection );

    return SceneBlueprint;
}

/** Compile the blueprint of a test scene again, like the Compile button of its editor does. */
inline void
CompileTestScene( UWidgetBlueprint* SceneBlueprint )
{
    // Without garbage collection: the objects of the test only held by the test, like a graph, must stay alive
    FKismetEditorUtilities::CompileBlueprint( SceneBlueprint, EBlueprintCompileOptions::SkipGarbageCollection );
}

/** Destroy the blueprint of a test scene, and its class. */
inline void
DestroyTestScene( UWidgetBlueprint* SceneBlueprint )
{
    if( !SceneBlueprint )
        return;

    if( UClass* SceneClass = SceneBlueprint->GeneratedClass )
    {
        SceneClass->ClassFlags |= CLASS_NewerVersionExists;
        SceneClass->MarkAsGarbage();
    }

    SceneBlueprint->MarkAsGarbage();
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

/** Return the board editor opened on a root board, or null if no board editor is opened on it. */
inline FInteractiveStoryboardBoardEditorToolkit*
FindTestBoardEditor( UInteractiveStoryboardBoard* RootBoard )
{
    UAssetEditorSubsystem* AssetEditorSubsystem = GetAssetEditorSubsystem();
    if( !AssetEditorSubsystem || !RootBoard )
        return nullptr;

    IAssetEditorInstance* AssetEditor = AssetEditorSubsystem->FindEditorForAsset( RootBoard, /* bFocusIfOpen */ false );
    if( !AssetEditor || AssetEditor->GetEditorName() != FInteractiveStoryboardBoardEditorToolkit::ToolkitName )
        return nullptr;

    return static_cast<FInteractiveStoryboardBoardEditorToolkit*>( static_cast<FAssetEditorToolkit*>( AssetEditor ) );
}

/** Open the board editor on a root board, and return it, or null if it did not open. */
inline FInteractiveStoryboardBoardEditorToolkit*
OpenTestBoardEditor( UInteractiveStoryboardBoard* RootBoard )
{
    if( !GetAssetEditorSubsystem() || !IInteractiveStoryboardBoardEditorModule::Get().OpenBoardEditor( EToolkitMode::Standalone, nullptr, RootBoard ) )
        return nullptr;

    return FindTestBoardEditor( RootBoard );
}

/** Forget the transactions of the editor: the transactions of a test must not be undone by another test. */
inline void
ResetTestTransactions()
{
    if( GEditor )
    {
        GEditor->ResetTransaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
    }
}

/** Return the name of the last transaction of the editor, or an empty name without transaction. */
inline FString
GetLastTestTransactionName()
{
    const UTransactor* Transactor = GEditor ? GEditor->Trans : nullptr;
    const FTransaction* Transaction = Transactor && Transactor->GetQueueLength() > 0 ? Transactor->GetTransaction( Transactor->GetQueueLength() - 1 ) : nullptr;

    return Transaction ? Transaction->GetTitle().ToString() : FString();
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
        const TSharedPtr<FEdGraphSchemaAction>& Action = ContextMenuBuilder.GetSchemaAction( ActionIndex );
        if( Action.IsValid() && Action->GetMenuDescription().ToString() == MenuDescription )
            return Action;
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
 * Fill two empty boards with the content of the boards of the tests
 * (see FTestBoards): the values of the boards, the two board panels
 * of the root board playing the sub-board, and the four links of the
 * root board.
 *
 * @param Root          Empty board becoming the board Root.
 * @param Sub           Empty board becoming the board Sub.
 * @param PanelFlags    Flags of the new panels.
 * @param OutA          The first panel added to the root board.
 * @param OutB          The second panel added to the root board.
 */
inline void
FillTestBoards( UInteractiveStoryboardBoard& Root, UInteractiveStoryboardBoard& Sub, EObjectFlags PanelFlags, UInteractiveStoryboardBoardPanel*& OutA, UInteractiveStoryboardBoardPanel*& OutB )
{
    Sub.SetInputValues( { TEXT( "In" ) } );
    Sub.SetOutputValues( { TEXT( "OutA" ), TEXT( "OutB" ) } );

    Root.SetInputValues( { TEXT( "Start" ) } );
    Root.SetOutputValues( { TEXT( "End" ) } );

    OutA = NewObject<UInteractiveStoryboardBoardPanel>( &Root, NAME_None, PanelFlags );
    OutA->SetBoard( &Sub );
    Root.AddPanel( OutA );
    OutB = NewObject<UInteractiveStoryboardBoardPanel>( &Root, NAME_None, PanelFlags );
    OutB->SetBoard( &Sub );
    Root.AddPanel( OutB );

    Root.AddLink( BoardValue( TEXT( "Start" ) ), PanelValue( OutA, TEXT( "In" ) ) );
    Root.AddLink( PanelValue( OutA, TEXT( "OutA" ) ), PanelValue( OutB, TEXT( "In" ) ) );
    Root.AddLink( PanelValue( OutA, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) );
    Root.AddLink( PanelValue( OutB, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) );
}

/** Return true if a link of a board goes from a source to a target; false without board. */
inline bool
HasTestLink( const UInteractiveStoryboardBoard* Board, const FInteractiveStoryboardEndpoint& Source, const FInteractiveStoryboardEndpoint& Target )
{
    return Board && Board->GetLinks().ContainsByPredicate( [&Source, &Target]( const FInteractiveStoryboardLink& Link ) { return Link.Source == Source && Link.Target == Target; } );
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
        Root = CreateTestBoard();
        FillTestBoards( *Root, *Sub, RF_NoFlags, A, B );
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
        return HasTestLink( Root, Source, Target );
    }

    /** Board Root, null before Create() and after Destroy(). */
    UInteractiveStoryboardBoard* Root = nullptr;

    /** Board Sub, played by the panels A and B; null before Create() and after Destroy(). */
    UInteractiveStoryboardBoard* Sub = nullptr;

    /** First board panel of the board Root, null before Create(). */
    UInteractiveStoryboardBoardPanel* A = nullptr;

    /** Second board panel of the board Root, null before Create(). */
    UInteractiveStoryboardBoardPanel* B = nullptr;
};

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
