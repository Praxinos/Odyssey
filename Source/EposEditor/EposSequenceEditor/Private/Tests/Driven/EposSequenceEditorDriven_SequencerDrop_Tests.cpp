// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving a drag and drop onto the Sequencer of a board or of a
// shot, like the user does from the outliner of the level or from
// the class viewer: the drop reaches the customization of the
// sequence (FBoardSequenceCustomization, FShotSequenceCustomization)
// through the real widget of the Sequencer.
//
// These are the wiring tests of the drops, one per kind of drop and
// per customization: they fail when the customization is no more
// asked by the Sequencer (classes), or no more told about the actor
// the Sequencer has bound (actors). What the customizations answer
// is tested without interface (BoardCustomization and
// ShotCustomization tests), like the default tracks of a new actor
// (ToolkitHelpers tests). The drop of an asset runs no code of the
// customizations but an answer which is the default of the
// Sequencer: it is tested with the track editors (EposTracksEditor).
//
// The drag is a real drag and drop of Slate, started from a widget of
// the test window (see FDrivenTestSequencer::DragSource).
//
// Unlike the other tests of the Epos sequence editor, these tests need
// an editor which renders: they do nothing with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.

#include "Containers/Array.h"
#include "DragAndDrop/ActorDragDropOp.h"
#include "DragAndDrop/ClassDragDropOp.h"
#include "Engine/StaticMeshActor.h"
#include "Framework/Application/SlateApplication.h"
#include "ISequencer.h"
#include "Input/DragAndDrop.h"
#include "Layout/WidgetPath.h"
#include "MVVM/Views/SOutlinerView.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneBinding.h"
#include "Templates/Function.h"
#include "Templates/SharedPointer.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "UObject/Class.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "Board/BoardSequence.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorDrivenTestUtils.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-058: the drop of an actor the sequence cannot bind (notification of the refused actor).

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** Creates the operation dragged from the drag source of a driven Sequencer: called when the drag starts. */
using FSequencerDropOperationMaker = TFunction<TSharedPtr<FDragDropOperation>()>;

/**
 * A driven Sequencer for the drops of actors of the level: the world
 * of the editor gets back its actors, its selection and its modified
 * state at the end of the test.
 *
 * How to use it: create it with MakeShared, give it to each latent
 * step, spawn the actors with Actors, open Driven on a sequence of
 * Driven.Sequences, and call Driven.Close() in the last latent step.
 */
struct FDrivenTestSequencerDrop
{
    /** Restores the world of the editor: destroyed last. */
    FTestEditorWorldScope WorldScope;

    /** The actors of the level spawned by the test. */
    FTestEditorActors Actors;

    /** The Sequencer and its window: closed first. */
    FDrivenTestSequencer Driven;
};

/** Return the maker of the operation dragging an actor of the level, like the outliner of the level does. */
static FSequencerDropOperationMaker
MakeSequencerDropOperationOfActor( AActor* Actor )
{
    const TWeakObjectPtr<AActor> DraggedActor = Actor;

    return [DraggedActor]() -> TSharedPtr<FDragDropOperation>
    {
        const TSharedRef<FActorDragDropOp> Operation = MakeShared<FActorDragDropOp>();
        Operation->Init( { DraggedActor } );
        Operation->Construct();

        return Operation;
    };
}

/** Return the maker of the operation dragging a class, like the class viewer does. */
static FSequencerDropOperationMaker
MakeSequencerDropOperationOfClass( UClass* Class )
{
    const TWeakObjectPtr<UClass> DraggedClass = Class;

    return [DraggedClass]() -> TSharedPtr<FDragDropOperation>
    {
        return FClassDragDropOp::New( DraggedClass );
    };
}

/**
 * Add to a test the latent steps of a drag from the drag source of a
 * driven Sequencer to the middle of its outliner, like the user does
 * (see AddDragStartSteps()): the outliner receives the drop.
 *
 * The first step lets the editor draw the Sequencer. Before the
 * button of the mouse is released, a step checks that the drop is
 * going to reach the Sequencer: the editor drags the operation
 * created by the test, and the outliner of the Sequencer is under the
 * mouse. The test fails otherwise, and the drag is given up.
 *
 * After the steps, Steps->bIsGestureDone tells whether the operation
 * was dropped on the outliner.
 *
 * @param Test              Test doing the drag.
 * @param OperationMaker    Creates the dragged operation.
 */
static void
AddSequencerDropOnOutlinerSteps( FAutomationTestBase& Test, const TSharedRef<FDrivenTestSequencerDrop>& SequencerDrop, const TSharedRef<FDrivenTestSteps>& Steps, FSequencerDropOperationMaker OperationMaker )
{
    Test.AddCommand( new FDelayedFunctionLatentCommand( [&Test, SequencerDrop, Steps, OperationMaker]()
    {
        FDrivenTestSequencer& Driven = SequencerDrop->Driven;
        const TSharedPtr<SWidget> OutlinerView = Driven.GetSequencer()->GetOutlinerViewWidget();
        FVector2D SourcePoint = FVector2D::ZeroVector;
        FVector2D TargetPoint = FVector2D::ZeroVector;
        if( !Test.TestTrue( TEXT( "The drag source of the test window is shown" ), Driven.DragSource.IsValid() && GetWidgetCenterOnScreen( Driven.DragSource.ToSharedRef(), SourcePoint ) )
            || !Test.TestTrue( TEXT( "The outliner of the Sequencer is shown" ), OutlinerView.IsValid() && GetWidgetCenterOnScreen( OutlinerView.ToSharedRef(), TargetPoint ) ) )
            return;

        Driven.DraggedOperation = OperationMaker;
        Steps->MousePoint = SourcePoint;
        Steps->DragOffset = TargetPoint - SourcePoint;
        Steps->bIsGestureDone = true;
    }, DrawDelay ) );

    AddDragStartSteps( Test, Steps );

    Test.AddCommand( new FDelayedFunctionLatentCommand( [&Test, SequencerDrop, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        FSlateApplication& SlateApplication = FSlateApplication::Get();
        const FDrivenTestSequencer& Driven = SequencerDrop->Driven;
        const TSharedPtr<FDragDropOperation> DraggedContent = Driven.DraggedContent.Pin();
        const TSharedPtr<SWidget> OutlinerView = Driven.GetSequencer()->GetOutlinerViewWidget();
        // The widgets which are asked to take the drop, from the window to the widget under the mouse
        const FWidgetPath PathUnderMouse = SlateApplication.LocateWindowUnderMouse( Steps->MousePoint, SlateApplication.GetInteractiveTopLevelWindows(), /* bIgnoreEnabledStatus */ true );

        Steps->bIsGestureDone = Test.TestTrue( TEXT( "The editor is in a drag and drop once the mouse is dragged from the drag source to the outliner of the Sequencer" ), SlateApplication.IsDragDropping() )
            && Test.TestTrue( TEXT( "The operation dragged by the editor is the one created by the test" ), DraggedContent.IsValid() && SlateApplication.GetDragDroppingContent() == DraggedContent )
            && Test.TestTrue( TEXT( "The outliner of the Sequencer is under the mouse when the operation is dropped" ), OutlinerView.IsValid() && PathUnderMouse.IsValid() && PathUnderMouse.ContainsWidget( OutlinerView.Get() ) );

        if( !Steps->bIsGestureDone )
        {
            // Nothing is dropped: the drag is given up, and the button of the mouse released
            SlateApplication.CancelDragDrop();
            SlateApplication.ProcessMouseButtonUpEvent( MakeMouseEvent( Steps->MousePoint, Steps->MousePoint, /* bIsLeftButtonDown */ false, EKeys::LeftMouseButton ) );
        }
    }, DragMoveDelay ) );

    AddDragReleaseStep( Test, Steps );
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Actor of the level dropped on a board or on a shot
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenSequencerDropStaticMeshActorDroppedOnTheSequencerOfABoardIsBoundWithItsDefaultTransformTrackTest, "Odyssey.Epos.SequenceEditor.Driven.SequencerDrop.StaticMeshActorDroppedOnTheSequencerOfABoardIsBoundWithItsDefaultTransformTrack", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenSequencerDropStaticMeshActorDroppedOnTheSequencerOfABoardIsBoundWithItsDefaultTransformTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencerDrop> SequencerDrop = MakeShared<FDrivenTestSequencerDrop>();
    UBoardSequence* Board = SequencerDrop->Driven.Sequences.CreateBoard();
    Board->Resize( FramesToTicks( 48 ) );
    AStaticMeshActor* MeshActor = SequencerDrop->Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The static mesh actor of the level is spawned" ), MeshActor ) || !TestTrue( TEXT( "The Sequencer opens on the board" ), SequencerDrop->Driven.Open( Board ) ) )
    {
        SequencerDrop->Driven.Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddSequencerDropOnOutlinerSteps( *this, SequencerDrop, Steps, MakeSequencerDropOperationOfActor( MeshActor ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, SequencerDrop, Steps, Board, MeshActor]()
    {
        if( Steps->bIsGestureDone )
        {
            // The Sequencer binds the actor, then the customization of the boards, told about the new actor, gives it the default tracks of its class
            const FGuid MeshActorGuid = SequencerDrop->Driven.GetSequencer()->GetHandleToObject( MeshActor, /* bCreateHandleIfMissing */ false );
            const FMovieSceneBinding* MeshActorBinding = Board->GetMovieScene()->FindBinding( MeshActorGuid );
            if( TestNotNull( TEXT( "The static mesh actor dropped on the Sequencer of a board is bound to the board" ), MeshActorBinding ) )
            {
                TestEqual( TEXT( "The number of tracks of the binding of a static mesh actor dropped on the Sequencer of a board" ), MeshActorBinding->GetTracks().Num(), 1 );
                TestNotNull( TEXT( "The track of the binding of a static mesh actor dropped on the Sequencer of a board is a transform track" ), Board->GetMovieScene()->FindTrack<UMovieScene3DTransformTrack>( MeshActorGuid ) );
            }
        }

        SequencerDrop->Driven.Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenSequencerDropStaticMeshActorDroppedOnTheSequencerOfAShotIsBoundWithItsDefaultTransformTrackTest, "Odyssey.Epos.SequenceEditor.Driven.SequencerDrop.StaticMeshActorDroppedOnTheSequencerOfAShotIsBoundWithItsDefaultTransformTrack", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenSequencerDropStaticMeshActorDroppedOnTheSequencerOfAShotIsBoundWithItsDefaultTransformTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencerDrop> SequencerDrop = MakeShared<FDrivenTestSequencerDrop>();
    UShotSequence* Shot = SequencerDrop->Driven.Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
    AStaticMeshActor* MeshActor = SequencerDrop->Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The static mesh actor of the level is spawned" ), MeshActor ) || !TestTrue( TEXT( "The Sequencer opens on the shot" ), SequencerDrop->Driven.Open( Shot ) ) )
    {
        SequencerDrop->Driven.Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddSequencerDropOnOutlinerSteps( *this, SequencerDrop, Steps, MakeSequencerDropOperationOfActor( MeshActor ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, SequencerDrop, Steps, Shot, MeshActor]()
    {
        if( Steps->bIsGestureDone )
        {
            // The Sequencer binds the actor, then the customization of the shots, told about the new actor, gives it the default tracks of its class
            const FGuid MeshActorGuid = SequencerDrop->Driven.GetSequencer()->GetHandleToObject( MeshActor, /* bCreateHandleIfMissing */ false );
            const FMovieSceneBinding* MeshActorBinding = Shot->GetMovieScene()->FindBinding( MeshActorGuid );
            if( TestNotNull( TEXT( "The static mesh actor dropped on the Sequencer of a shot is bound to the shot" ), MeshActorBinding ) )
            {
                TestEqual( TEXT( "The number of tracks of the binding of a static mesh actor dropped on the Sequencer of a shot" ), MeshActorBinding->GetTracks().Num(), 1 );
                TestNotNull( TEXT( "The track of the binding of a static mesh actor dropped on the Sequencer of a shot is a transform track" ), Shot->GetMovieScene()->FindTrack<UMovieScene3DTransformTrack>( MeshActorGuid ) );
            }
        }

        SequencerDrop->Driven.Close();
    }, GestureDelay ) );

    return true;
}

//---
// Class dropped on a board or on a shot
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenSequencerDropClassDroppedOnTheSequencerOfABoardAddsNothingTest, "Odyssey.Epos.SequenceEditor.Driven.SequencerDrop.ClassDroppedOnTheSequencerOfABoardAddsNothing", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenSequencerDropClassDroppedOnTheSequencerOfABoardAddsNothingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencerDrop> SequencerDrop = MakeShared<FDrivenTestSequencerDrop>();
    UBoardSequence* Board = SequencerDrop->Driven.Sequences.CreateBoard();
    Board->Resize( FramesToTicks( 48 ) );
    if( !TestTrue( TEXT( "The Sequencer opens on the board" ), SequencerDrop->Driven.Open( Board ) ) )
    {
        SequencerDrop->Driven.Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    // A Sequencer left to itself adds an object binding spawning an actor of the dropped class
    AddSequencerDropOnOutlinerSteps( *this, SequencerDrop, Steps, MakeSequencerDropOperationOfClass( AStaticMeshActor::StaticClass() ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, SequencerDrop, Steps, Board]()
    {
        if( Steps->bIsGestureDone )
        {
            // The new binding would be of one kind or the other, depending on how the sequence spawns its objects
            TestEqual( TEXT( "The number of bindings of objects of the level of the board once the class of the static mesh actors is dropped on its Sequencer" ), Board->GetMovieScene()->GetPossessableCount(), 0 );
            TestEqual( TEXT( "The number of bindings of spawned objects of the board once the class of the static mesh actors is dropped on its Sequencer" ), Board->GetMovieScene()->GetSpawnableCount(), 0 );
        }

        SequencerDrop->Driven.Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenSequencerDropClassDroppedOnTheSequencerOfAShotAddsNothingTest, "Odyssey.Epos.SequenceEditor.Driven.SequencerDrop.ClassDroppedOnTheSequencerOfAShotAddsNothing", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenSequencerDropClassDroppedOnTheSequencerOfAShotAddsNothingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencerDrop> SequencerDrop = MakeShared<FDrivenTestSequencerDrop>();
    UShotSequence* Shot = SequencerDrop->Driven.Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
    if( !TestTrue( TEXT( "The Sequencer opens on the shot" ), SequencerDrop->Driven.Open( Shot ) ) )
    {
        SequencerDrop->Driven.Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    // A Sequencer left to itself adds an object binding spawning an actor of the dropped class
    AddSequencerDropOnOutlinerSteps( *this, SequencerDrop, Steps, MakeSequencerDropOperationOfClass( AStaticMeshActor::StaticClass() ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, SequencerDrop, Steps, Shot]()
    {
        if( Steps->bIsGestureDone )
        {
            // The new binding would be of one kind or the other, depending on how the sequence spawns its objects
            TestEqual( TEXT( "The number of bindings of objects of the level of the shot once the class of the static mesh actors is dropped on its Sequencer" ), Shot->GetMovieScene()->GetPossessableCount(), 0 );
            TestEqual( TEXT( "The number of bindings of spawned objects of the shot once the class of the static mesh actors is dropped on its Sequencer" ), Shot->GetMovieScene()->GetSpawnableCount(), 0 );
        }

        SequencerDrop->Driven.Close();
    }, GestureDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
