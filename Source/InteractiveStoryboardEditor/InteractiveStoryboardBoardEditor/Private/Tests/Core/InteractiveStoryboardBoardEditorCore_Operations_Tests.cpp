// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardPanel.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsAddPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.AddPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsAddPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    UInteractiveStoryboardPanel* Panel = FInteractiveStoryboardBoardEditorOperations::AddPanel( *Boards.Root, UInteractiveStoryboardBoardPanel::StaticClass(), FIntPoint( 120, -40 ) );
    if( TestNotNull( TEXT( "A panel of a concrete class is created" ), Panel ) )
    {
        TestTrue( TEXT( "The new panel is a panel of the board, found by its id" ), Boards.Root->FindPanel( Panel->GetId() ) == Panel );
        TestTrue( TEXT( "The new panel is of the requested class" ), Panel->GetClass() == UInteractiveStoryboardBoardPanel::StaticClass() );
        TestTrue( TEXT( "The node of the new panel is at the requested position" ), Panel->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 120, -40 ) ) );
    }
    TestEqual( TEXT( "The board has one more panel" ), Boards.Root->GetPanels().Num(), 3 );

    TestNull( TEXT( "No panel is created from the abstract class of the panels" ), FInteractiveStoryboardBoardEditorOperations::AddPanel( *Boards.Root, UInteractiveStoryboardPanel::StaticClass(), FIntPoint::ZeroValue ) );
    TestNull( TEXT( "No panel is created without class" ), FInteractiveStoryboardBoardEditorOperations::AddPanel( *Boards.Root, nullptr, FIntPoint::ZeroValue ) );
    TestEqual( TEXT( "A refused panel is not added to the board" ), Boards.Root->GetPanels().Num(), 3 );

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsRemovePanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.RemovePanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsRemovePanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    // A is the target of Start, and the source of the links to B.In and to End
    const FGuid PanelId = Boards.A->GetId();
    TestTrue( TEXT( "A panel of the board is removed" ), FInteractiveStoryboardBoardEditorOperations::RemovePanel( *Boards.Root, Boards.A ) );
    TestNull( TEXT( "The removed panel is not found in the board anymore" ), Boards.Root->FindPanel( PanelId ) );
    TestEqual( TEXT( "The links from and to the removed panel are removed" ), Boards.Root->GetLinks().Num(), 1 );
    TestTrue( TEXT( "The link between other nodes is kept" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );

    TestFalse( TEXT( "A panel already removed is not removed again" ), FInteractiveStoryboardBoardEditorOperations::RemovePanel( *Boards.Root, Boards.A ) );
    TestFalse( TEXT( "A null panel is not removed" ), FInteractiveStoryboardBoardEditorOperations::RemovePanel( *Boards.Root, nullptr ) );
    TestEqual( TEXT( "A refused removal keeps the panels" ), Boards.Root->GetPanels().Num(), 1 );
    TestEqual( TEXT( "A refused removal keeps the links" ), Boards.Root->GetLinks().Num(), 1 );

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsRenamePanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.RenamePanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsRenamePanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    TestTrue( TEXT( "A panel of the board is renamed" ), FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Intro" ) ) ) );
    TestEqual( TEXT( "The board displays the new name of the panel" ), Boards.Root->GetPanelDisplayName( Boards.A ).ToString(), FString( TEXT( "Intro" ) ) );

    // A is a panel of Root, not of Sub
    TestFalse( TEXT( "A panel of another board is not renamed" ), FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Sub, Boards.A, FText::FromString( TEXT( "Other" ) ) ) );
    TestEqual( TEXT( "A refused rename keeps the name of the panel" ), Boards.Root->GetPanelDisplayName( Boards.A ).ToString(), FString( TEXT( "Intro" ) ) );

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsAddBoardValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.AddBoardValue", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsAddBoardValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    UInteractiveStoryboardBoard& Board = *Boards.Root;

    TestTrue( TEXT( "A new input value is added" ), FInteractiveStoryboardBoardEditorOperations::AddInputValue( Board, TEXT( "Retry" ), FIntPoint( -300, 80 ) ) );
    TestTrue( TEXT( "The input values keep their order, the new one last" ), Board.GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Retry" ) } );
    TestTrue( TEXT( "The node of the new input value is at the requested position" ), Board.GetInputValueNodePosition( TEXT( "Retry" ) ) == TOptional<FIntPoint>( FIntPoint( -300, 80 ) ) );
    TestTrue( TEXT( "The output values are untouched" ), Board.GetOutputValues() == TArray<FName> { TEXT( "End" ) } );

    // An output value can have the name of an input value: they are different lists
    TestTrue( TEXT( "An output value with the name of an input value is added" ), FInteractiveStoryboardBoardEditorOperations::AddOutputValue( Board, TEXT( "Start" ), FIntPoint::ZeroValue ) );
    TestTrue( TEXT( "The new output value is last" ), Board.GetOutputValues() == TArray<FName> { TEXT( "End" ), TEXT( "Start" ) } );

    FText DuplicateReason;
    TestFalse( TEXT( "An input value already in the board is refused" ), FInteractiveStoryboardBoardEditorOperations::AddInputValue( Board, TEXT( "Start" ), FIntPoint::ZeroValue, &DuplicateReason ) );
    TestEqual( TEXT( "The reason tells the name is already used" ), DuplicateReason.ToString(), FString( TEXT( "The board already has a value named 'Start'" ) ) );

    FText EmptyReason;
    TestFalse( TEXT( "An empty value is refused" ), FInteractiveStoryboardBoardEditorOperations::AddInputValue( Board, NAME_None, FIntPoint::ZeroValue, &EmptyReason ) );
    TestEqual( TEXT( "The reason tells the name is empty" ), EmptyReason.ToString(), FString( TEXT( "The name of a value cannot be empty" ) ) );

    TestTrue( TEXT( "The refused values are not added" ), Board.GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Retry" ) } );

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsMakeUniqueBoardValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.MakeUniqueBoardValue", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsMakeUniqueBoardValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    UInteractiveStoryboardBoard& Board = *Boards.Root;
    Board.SetInputValues( { TEXT( "Start" ), TEXT( "Start2" ) } );

    TestEqual( TEXT( "A free name is kept" ), FInteractiveStoryboardBoardEditorOperations::MakeUniqueInputValue( Board, TEXT( "Input" ) ), FName( TEXT( "Input" ) ) );
    TestEqual( TEXT( "A used name gets the first free index" ), FInteractiveStoryboardBoardEditorOperations::MakeUniqueInputValue( Board, TEXT( "Start" ) ), FName( TEXT( "Start3" ) ) );
    TestEqual( TEXT( "A name used by the input values is free for the output values" ), FInteractiveStoryboardBoardEditorOperations::MakeUniqueOutputValue( Board, TEXT( "Start" ) ), FName( TEXT( "Start" ) ) );

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsRenameBoardValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.RenameBoardValue", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsRenameBoardValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    UInteractiveStoryboardBoard& Board = *Boards.Root;
    Board.SetInputValueNodePosition( TEXT( "Start" ), FIntPoint( -300, 0 ) );

    TestTrue( TEXT( "An input value is renamed" ), FInteractiveStoryboardBoardEditorOperations::RenameInputValue( Board, TEXT( "Start" ), TEXT( "Begin" ) ) );
    TestTrue( TEXT( "The input values hold the new name" ), Board.GetInputValues() == TArray<FName> { TEXT( "Begin" ) } );
    TestTrue( TEXT( "The link of the renamed input follows the new name" ), Boards.HasLink( BoardValue( TEXT( "Begin" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );
    TestTrue( TEXT( "The node of the renamed input stays at its position" ), Board.GetInputValueNodePosition( TEXT( "Begin" ) ) == TOptional<FIntPoint>( FIntPoint( -300, 0 ) ) );

    TestTrue( TEXT( "An output value is renamed" ), FInteractiveStoryboardBoardEditorOperations::RenameOutputValue( Board, TEXT( "End" ), TEXT( "Finish" ) ) );
    TestTrue( TEXT( "A link to the renamed output follows the new name" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutB" ) ), BoardValue( TEXT( "Finish" ) ) ) );
    TestTrue( TEXT( "The other link to the renamed output follows the new name" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "Finish" ) ) ) );

    Board.SetInputValues( { TEXT( "Begin" ), TEXT( "Retry" ) } );

    FText DuplicateReason;
    TestFalse( TEXT( "The name of another input value is refused" ), FInteractiveStoryboardBoardEditorOperations::RenameInputValue( Board, TEXT( "Begin" ), TEXT( "Retry" ), &DuplicateReason ) );
    TestEqual( TEXT( "The reason tells the name is already used" ), DuplicateReason.ToString(), FString( TEXT( "The board already has a value named 'Retry'" ) ) );

    FText UnknownReason;
    TestFalse( TEXT( "A value the board does not have is not renamed" ), FInteractiveStoryboardBoardEditorOperations::RenameInputValue( Board, TEXT( "Unknown" ), TEXT( "Other" ), &UnknownReason ) );
    TestEqual( TEXT( "The reason tells the value is unknown" ), UnknownReason.ToString(), FString( TEXT( "The board has no value named 'Unknown'" ) ) );

    TestFalse( TEXT( "An empty new name is refused" ), FInteractiveStoryboardBoardEditorOperations::RenameInputValue( Board, TEXT( "Begin" ), NAME_None ) );
    TestTrue( TEXT( "The refused renames keep the input values" ), Board.GetInputValues() == TArray<FName> { TEXT( "Begin" ), TEXT( "Retry" ) } );

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsBoardValueNotificationTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.BoardValueNotification", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsBoardValueNotificationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    UInteractiveStoryboardBoard& Board = *Boards.Root;

    // The Play Board nodes refresh their pins on these notifications (see FInteractiveStoryboardBoardNodeRefresher)
    TArray<FName> ChangedProperties;
    const FDelegateHandle Handle = FCoreUObjectDelegates::OnObjectPropertyChanged.AddLambda( [&Board, &ChangedProperties]( UObject* Object, FPropertyChangedEvent& Event )
        {
            if( Object == &Board )
            {
                ChangedProperties.Add( Event.GetMemberPropertyName() );
            }
        } );

    FInteractiveStoryboardBoardEditorOperations::AddInputValue( Board, TEXT( "Retry" ), FIntPoint::ZeroValue );
    TestTrue( TEXT( "Adding an input value notifies a change of InputValues, once" ), ChangedProperties == TArray<FName> { TEXT( "InputValues" ) } );

    ChangedProperties.Reset();
    FInteractiveStoryboardBoardEditorOperations::RenameOutputValue( Board, TEXT( "End" ), TEXT( "Finish" ) );
    TestTrue( TEXT( "Renaming an output value notifies a change of OutputValues, once" ), ChangedProperties == TArray<FName> { TEXT( "OutputValues" ) } );

    ChangedProperties.Reset();
    FInteractiveStoryboardBoardEditorOperations::RemoveInputValue( Board, TEXT( "Retry" ) );
    TestTrue( TEXT( "Removing an input value notifies a change of InputValues, once" ), ChangedProperties == TArray<FName> { TEXT( "InputValues" ) } );

    ChangedProperties.Reset();
    FInteractiveStoryboardBoardEditorOperations::AddInputValue( Board, TEXT( "Start" ), FIntPoint::ZeroValue );
    TestTrue( TEXT( "A refused edition notifies nothing" ), ChangedProperties.IsEmpty() );

    FCoreUObjectDelegates::OnObjectPropertyChanged.Remove( Handle );
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsRemoveBoardValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.RemoveBoardValue", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsRemoveBoardValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    UInteractiveStoryboardBoard& Board = *Boards.Root;

    TestTrue( TEXT( "An input value is removed" ), FInteractiveStoryboardBoardEditorOperations::RemoveInputValue( Board, TEXT( "Start" ) ) );
    TestTrue( TEXT( "The board has no input value left" ), Board.GetInputValues().IsEmpty() );
    TestEqual( TEXT( "The link from the removed input value is removed" ), Board.GetLinks().Num(), 3 );
    TestTrue( TEXT( "The links of the other sources are kept" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );

    // End is reached from A.OutB and from B.OutA
    TestTrue( TEXT( "An output value is removed" ), FInteractiveStoryboardBoardEditorOperations::RemoveOutputValue( Board, TEXT( "End" ) ) );
    TestTrue( TEXT( "The board has no output value left" ), Board.GetOutputValues().IsEmpty() );
    TestEqual( TEXT( "All the links to the removed output value are removed" ), Board.GetLinks().Num(), 1 );
    TestTrue( TEXT( "The link between panels is kept" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );

    TestFalse( TEXT( "A value the board does not have is not removed" ), FInteractiveStoryboardBoardEditorOperations::RemoveInputValue( Board, TEXT( "Unknown" ) ) );
    TestEqual( TEXT( "A refused removal keeps the links" ), Board.GetLinks().Num(), 1 );

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsLinkTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.Link", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsLinkTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    UInteractiveStoryboardBoard& Board = *Boards.Root;

    const FInteractiveStoryboardEndpoint End = BoardValue( TEXT( "End" ) );

    // B.OutB has no link
    TestTrue( TEXT( "A source without link is linked" ), FInteractiveStoryboardBoardEditorOperations::Link( Board, PanelValue( Boards.B, TEXT( "OutB" ) ), End ) );
    TestTrue( TEXT( "The new link is in the board" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutB" ) ), End ) );
    TestEqual( TEXT( "The board has one more link" ), Board.GetLinks().Num(), 5 );

    // A.OutA is linked to B.In
    TestTrue( TEXT( "A source already linked is linked to another target" ), FInteractiveStoryboardBoardEditorOperations::Link( Board, PanelValue( Boards.A, TEXT( "OutA" ) ), End ) );
    TestTrue( TEXT( "The source leads to its new target" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), End ) );
    TestFalse( TEXT( "The previous link of the source is replaced" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
    TestEqual( TEXT( "A replaced link does not add a link" ), Board.GetLinks().Num(), 5 );

    FText Reason;
    TestFalse( TEXT( "A link to an input value of the board is refused" ), FInteractiveStoryboardBoardEditorOperations::Link( Board, PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "Start" ) ), &Reason ) );
    TestEqual( TEXT( "The reason tells the invalid target" ), Reason.ToString(), FString( TEXT( "The board value 'Start' is not an input value of one of the panels of the board, nor an output value of the board" ) ) );
    TestTrue( TEXT( "A refused link keeps the link of the source" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutB" ) ), End ) );
    TestEqual( TEXT( "A refused link keeps the links of the board" ), Board.GetLinks().Num(), 5 );

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsUnlinkTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.Unlink", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsUnlinkTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    UInteractiveStoryboardBoard& Board = *Boards.Root;

    TestTrue( TEXT( "The link of a source is removed" ), FInteractiveStoryboardBoardEditorOperations::Unlink( Board, PanelValue( Boards.A, TEXT( "OutB" ) ) ) );
    TestEqual( TEXT( "Only the link of the source is removed" ), Board.GetLinks().Num(), 3 );
    TestTrue( TEXT( "The other link to the same target is kept" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );

    TestFalse( TEXT( "A source without link has nothing to remove" ), FInteractiveStoryboardBoardEditorOperations::Unlink( Board, PanelValue( Boards.B, TEXT( "OutB" ) ) ) );
    TestEqual( TEXT( "The links are kept when nothing is removed" ), Board.GetLinks().Num(), 3 );

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsNodePositionTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.NodePosition", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsNodePositionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    UInteractiveStoryboardBoard& Board = *Boards.Root;

    TestFalse( TEXT( "A panel never placed has no position" ), Boards.A->GetEditorNodePosition().IsSet() );
    TestTrue( TEXT( "The node of a panel of the board is placed" ), FInteractiveStoryboardBoardEditorOperations::SetPanelNodePosition( Board, Boards.A, FIntPoint( 200, 16 ) ) );
    TestTrue( TEXT( "The panel is at its new position" ), Boards.A->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 200, 16 ) ) );

    // B is a panel of Root, not of Sub
    TestFalse( TEXT( "The node of a panel of another board is not placed" ), FInteractiveStoryboardBoardEditorOperations::SetPanelNodePosition( *Boards.Sub, Boards.B, FIntPoint( 1, 1 ) ) );
    TestFalse( TEXT( "A refused placement gives no position to the panel" ), Boards.B->GetEditorNodePosition().IsSet() );

    TestTrue( TEXT( "The node of an output value of the board is placed" ), FInteractiveStoryboardBoardEditorOperations::SetOutputValueNodePosition( Board, TEXT( "End" ), FIntPoint( 640, -32 ) ) );
    TestTrue( TEXT( "The output value is at its new position" ), Board.GetOutputValueNodePosition( TEXT( "End" ) ) == TOptional<FIntPoint>( FIntPoint( 640, -32 ) ) );

    // End is an output value, not an input value
    TestFalse( TEXT( "The node of a value the board does not have is not placed" ), FInteractiveStoryboardBoardEditorOperations::SetInputValueNodePosition( Board, TEXT( "End" ), FIntPoint( 1, 1 ) ) );
    TestFalse( TEXT( "A refused placement stores no position" ), Board.GetInputValueNodePosition( TEXT( "End" ) ).IsSet() );

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsDuplicatePanelsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.DuplicatePanels", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsDuplicatePanelsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    UInteractiveStoryboardBoard& Board = *Boards.Root;

    Boards.A->SetEditorNodePosition( FIntPoint( 100, 200 ) );
    Boards.A->SetLabel( FText::FromString( TEXT( "Intro" ) ) );

    // B was never placed in the graph; a panel of another board and a null panel are ignored
    UInteractiveStoryboardBoardPanel* PanelOfSub = NewObject<UInteractiveStoryboardBoardPanel>( Boards.Sub );
    Boards.Sub->AddPanel( PanelOfSub );
    const TArray<UInteractiveStoryboardPanel*> Duplicates = FInteractiveStoryboardBoardEditorOperations::DuplicatePanels( Board, { Boards.A, PanelOfSub, Boards.B, nullptr, Boards.A }, FIntPoint( 40, 30 ) );

    if( !TestEqual( TEXT( "Each panel of the board is duplicated once" ), Duplicates.Num(), 2 ) )
    {
        Boards.Destroy();
        return false;
    }
    const UInteractiveStoryboardBoardPanel* DuplicateOfA = Cast<UInteractiveStoryboardBoardPanel>( Duplicates[0] );
    const UInteractiveStoryboardBoardPanel* DuplicateOfB = Cast<UInteractiveStoryboardBoardPanel>( Duplicates[1] );
    if( !TestNotNull( TEXT( "The duplicate of a board panel is a board panel" ), DuplicateOfA ) || !TestNotNull( TEXT( "The duplicate of the second board panel is a board panel" ), DuplicateOfB ) )
    {
        Boards.Destroy();
        return false;
    }

    TestEqual( TEXT( "The duplicates are added to the board" ), Board.GetPanels().Num(), 4 );
    TestTrue( TEXT( "A duplicate is a panel of the board, found by its own id" ), Board.FindPanel( DuplicateOfA->GetId() ) == DuplicateOfA );
    TestTrue( TEXT( "The original is still found by its id" ), Board.FindPanel( Boards.A->GetId() ) == Boards.A );
    TestTrue( TEXT( "A duplicate has the content of its original" ), DuplicateOfA->GetBoard() == Boards.Sub );
    TestEqual( TEXT( "A duplicate has the name of its original" ), DuplicateOfA->GetDisplayName().ToString(), FString( TEXT( "Intro" ) ) );
    TestTrue( TEXT( "A duplicate is placed at the offset from the position of its original" ), DuplicateOfA->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 140, 230 ) ) );
    TestTrue( TEXT( "The original keeps its position" ), Boards.A->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 100, 200 ) ) );
    TestFalse( TEXT( "The duplicate of a panel never placed is not placed either" ), DuplicateOfB->GetEditorNodePosition().IsSet() );

    // A.OutA -> B.In is the only link between the two duplicated panels
    TestEqual( TEXT( "Only the links between duplicated panels are duplicated" ), Board.GetLinks().Num(), 5 );
    TestTrue( TEXT( "The link between the originals is duplicated between their duplicates" ), Boards.HasLink( PanelValue( DuplicateOfA, TEXT( "OutA" ) ), PanelValue( DuplicateOfB, TEXT( "In" ) ) ) );
    TestTrue( TEXT( "The link between the originals is kept" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );

    TestTrue( TEXT( "Nothing is duplicated from an empty list" ), FInteractiveStoryboardBoardEditorOperations::DuplicatePanels( Board, {}, FIntPoint::ZeroValue ).IsEmpty() );
    TestEqual( TEXT( "The board keeps its panels when nothing is duplicated" ), Board.GetPanels().Num(), 4 );

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsRenameValueCaseTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.RenameBoardValueCase", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsRenameValueCaseTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    UInteractiveStoryboardBoard& Board = *Boards.Root;

    // The names are compared without their case: the renamed value must not be refused as a duplicate of itself
    TestTrue( TEXT( "A value is renamed with another case" ), FInteractiveStoryboardBoardEditorOperations::RenameInputValue( Board, TEXT( "Start" ), TEXT( "START" ) ) );
    if( TestEqual( TEXT( "The board keeps one input value" ), Board.GetInputValues().Num(), 1 ) )
    {
        TestTrue( TEXT( "The value is displayed with its new case" ), Board.GetInputValues()[0].ToString().Equals( TEXT( "START" ), ESearchCase::CaseSensitive ) );
    }
    TestTrue( TEXT( "The link of the value is kept" ), Boards.HasLink( BoardValue( TEXT( "START" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );

    TestFalse( TEXT( "A value is not renamed with exactly its name" ), FInteractiveStoryboardBoardEditorOperations::CanRenameInputValue( Board, TEXT( "START" ), TEXT( "START" ) ) );

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsStalePositionsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.RemovedValueForgetsNodePosition", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsStalePositionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    UInteractiveStoryboardBoard& Board = *Boards.Root;

    FInteractiveStoryboardBoardEditorOperations::AddInputValue( Board, TEXT( "Retry" ), FIntPoint( 10, 20 ) );
    FInteractiveStoryboardBoardEditorOperations::RemoveInputValue( Board, TEXT( "Retry" ) );
    TestFalse( TEXT( "The position of the node of a removed value is forgotten" ), Board.GetInputValueNodePosition( TEXT( "Retry" ) ).IsSet() );

    // Start was never placed: once renamed, it must not get a position left under its new name
    Board.SetInputValueNodePosition( TEXT( "Begin" ), FIntPoint( 30, 40 ) );
    FInteractiveStoryboardBoardEditorOperations::RenameInputValue( Board, TEXT( "Start" ), TEXT( "Begin" ) );
    TestFalse( TEXT( "A value never placed is not placed by its rename" ), Board.GetInputValueNodePosition( TEXT( "Begin" ) ).IsSet() );

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsNoEditionTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.NoEditionNoNotification", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsNoEditionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    UInteractiveStoryboardBoard& Board = *Boards.Root;

    // The views of the board are rebuilt at each notification
    int32 NotificationCount = 0;
    const FDelegateHandle Handle = FInteractiveStoryboardBoardEditorOperations::OnBoardEdited().AddLambda( [&Board, &NotificationCount]( UInteractiveStoryboardBoard& EditedBoard )
        {
            if( &EditedBoard == &Board )
            {
                ++NotificationCount;
            }
        } );

    // A.OutA is already linked to B.In
    TestTrue( TEXT( "Setting a link the source already has succeeds" ), FInteractiveStoryboardBoardEditorOperations::Link( Board, PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
    TestEqual( TEXT( "Setting a link the source already has keeps the links" ), Board.GetLinks().Num(), 4 );
    TestEqual( TEXT( "Setting a link the source already has notifies nothing" ), NotificationCount, 0 );

    // B.OutB has no link, and nothing leads to the input value Start
    TestFalse( TEXT( "Removing the link of a source without link changes nothing" ), FInteractiveStoryboardBoardEditorOperations::Unlink( Board, PanelValue( Boards.B, TEXT( "OutB" ) ) ) );
    TestFalse( TEXT( "Removing the links to a target without link changes nothing" ), FInteractiveStoryboardBoardEditorOperations::UnlinkTarget( Board, BoardValue( TEXT( "Start" ) ) ) );
    TestEqual( TEXT( "Removing no link notifies nothing" ), NotificationCount, 0 );

    // The panel A plays a board created with the name TestBoard, and has no label
    TestFalse( TEXT( "Naming a panel with the name it already displays changes nothing" ), FInteractiveStoryboardBoardEditorOperations::RenamePanel( Board, Boards.A, FText::FromString( TEXT( "TestBoard" ) ) ) );
    TestEqual( TEXT( "Naming a panel with the name it already displays notifies nothing" ), NotificationCount, 0 );

    TestTrue( TEXT( "A real edition succeeds" ), FInteractiveStoryboardBoardEditorOperations::Unlink( Board, PanelValue( Boards.A, TEXT( "OutA" ) ) ) );
    TestEqual( TEXT( "A real edition notifies once" ), NotificationCount, 1 );

    FInteractiveStoryboardBoardEditorOperations::OnBoardEdited().Remove( Handle );
    Boards.Destroy();
    return true;
}
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsAddNewBoardValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.AddNewBoardValue", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsAddNewBoardValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    TestEqual( TEXT( "The first new input value gets the default name" ), FInteractiveStoryboardBoardEditorOperations::AddNewInputValue( *Boards.Root, FIntPoint( 10, 20 ) ), FName( TEXT( "Input" ) ) );
    TestEqual( TEXT( "The second new input value gets the default name with an index" ), FInteractiveStoryboardBoardEditorOperations::AddNewInputValue( *Boards.Root, FIntPoint( 30, 40 ) ), FName( TEXT( "Input2" ) ) );
    TestTrue( TEXT( "The new input values are added after the input values of the board" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Input" ), TEXT( "Input2" ) } );
    TestTrue( TEXT( "The node of a new input value is at the requested position" ), Boards.Root->GetInputValueNodePosition( TEXT( "Input2" ) ) == TOptional<FIntPoint>( FIntPoint( 30, 40 ) ) );

    TestEqual( TEXT( "A new output value gets the default name of the output values" ), FInteractiveStoryboardBoardEditorOperations::AddNewOutputValue( *Boards.Root, FIntPoint( 50, 60 ) ), FName( TEXT( "Output" ) ) );
    TestTrue( TEXT( "The new output value is added after the output values of the board" ), Boards.Root->GetOutputValues() == TArray<FName> { TEXT( "End" ), TEXT( "Output" ) } );
    TestTrue( TEXT( "The node of a new output value is at the requested position" ), Boards.Root->GetOutputValueNodePosition( TEXT( "Output" ) ) == TOptional<FIntPoint>( FIntPoint( 50, 60 ) ) );

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorOperationsPanelClassesTest, "Odyssey.InteractiveStoryboard.BoardEditor.Operations.PanelClasses", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorOperationsPanelClassesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    const TArray<UClass*> PanelClasses = FInteractiveStoryboardBoardEditorOperations::GetPanelClasses();

    TestTrue( TEXT( "The class of the board panels is a class of panels to add" ), PanelClasses.Contains( UInteractiveStoryboardBoardPanel::StaticClass() ) );
    TestFalse( TEXT( "The abstract class of the panels is not a class of panels to add" ), PanelClasses.Contains( UInteractiveStoryboardPanel::StaticClass() ) );

    // The board panels are displayed as Board, the scene panels as Scene
    const int32 BoardPanelIndex = PanelClasses.IndexOfByKey( UInteractiveStoryboardBoardPanel::StaticClass() );
    const int32 ScenePanelIndex = PanelClasses.IndexOfByPredicate( []( const UClass* PanelClass ) { return PanelClass->GetName() == TEXT( "InteractiveStoryboardScenePanel" ); } );
    TestNotEqual( TEXT( "The class of the scene panels is a class of panels to add" ), ScenePanelIndex, static_cast<int32>( INDEX_NONE ) );
    TestTrue( TEXT( "The classes are sorted by displayed name" ), BoardPanelIndex < ScenePanelIndex );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
