// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraphPin.h"
#include "Editor.h"
#include "Editor/Transactor.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Commands/UICommandList.h"
#include "ScopedTransaction.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorTestUtils.h"
#include "InteractiveStoryboardBoardTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

/** Add an input value with a default name (Input) to a board, in its own transaction. */
inline void
AddInputValueInTransaction( UInteractiveStoryboardBoard& Board )
{
    const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
    FInteractiveStoryboardBoardEditorOperations::AddNewInputValue( Board, FIntPoint( 0, 0 ) );
}

/** Return the number of transactions of the editor which can be undone. */
inline int32
GetTestTransactionCount()
{
    const UTransactor* Transactor = GEditor ? GEditor->Trans : nullptr;

    return Transactor ? Transactor->GetQueueLength() - Transactor->GetUndoCount() : 0;
}

/** Make the editions of the root board of test boards, and of its panels, captured by the transactions. */
inline void
MakeTestBoardsTransactional( FTestBoards& Boards )
{
    Boards.Root->SetFlags( RF_Transactional );
    Boards.A->SetFlags( RF_Transactional );
    Boards.B->SetFlags( RF_Transactional );
}

/** Execute a command of the board editor, like its shortcut or its menu entry does; return false if it cannot be executed. */
inline bool
ExecuteTestCommand( const TSharedPtr<FUICommandList>& Commands, const TSharedPtr<FUICommandInfo>& Command )
{
    return Commands.IsValid() && Command.IsValid() && Commands->TryExecuteAction( Command.ToSharedRef() );
}

/** Return true if, in a graph, the pin of a source of links is connected to the pin of a target. */
inline bool
HasConnection( const UInteractiveStoryboardBoardGraph& Graph, const FInteractiveStoryboardEndpoint& Source, const FInteractiveStoryboardEndpoint& Target )
{
    const UEdGraphPin* SourcePin = Graph.FindEndpointPin( Source, /* bIsSource */ true );
    UEdGraphPin* TargetPin = Graph.FindEndpointPin( Target, /* bIsSource */ false );

    return SourcePin && TargetPin && SourcePin->LinkedTo.Contains( TargetPin );
}

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
