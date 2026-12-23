// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "CineCameraActor.h"
#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "CurveEditorSettings.h"
#include "HAL/Platform.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Internationalization/Text.h"
#include "LevelSequence.h"
#include "Logging/LogVerbosity.h"
#include "Math/Color.h"
#include "Misc/AutomationTest.h"
#include "Misc/CoreMisc.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneObjectBindingID.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/SharedPointer.h"
#include "Templates/UnrealTemplate.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

#include "Board/BoardSequence.h"
#include "EposSequenceEditorBlueprintLibrary.h"
#include "MovieSceneSequenceExtensions2.h"
#include "Shot/ShotSequence.h"
#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Tests of the last third of UEposSequenceEditorBlueprintLibrary (from RestorePreAnimatedState() to GetCurrentSequencer()) and of UMovieSceneSequenceExtensions2.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-055: two Sequencers opened on boards (or on shots) at the same time;
// - EPOS-BUG-063: IsBoardInnerCameraCutLockedToViewport() and SetLockBoardInnerCameraCutToViewport(), the same as the functions which are not of the board;
// - EPOS-BUG-070: the deprecation texts of the functions of the custom colors of the channels.
//
// Not tested because the engine saves the configuration file of the user on the way:
// - a track filter really set active or inactive (the filter bar saves the settings of the Sequencer);
// - a custom color of a channel set, set for several channels with as many colors, set at random or deleted (the settings of the curve editor save themselves).
//
// The tests of the library without Sequencer take the current Sequencer of the library away (GetBlueprintLibraryCurrentSequencer()) and give it back when they end.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Keeps the errors raised to the scripts (FFrame::KismetExecutionMessage) while it exists, instead of the log.
 *
 * The Blueprint libraries report a refused call that way when no script is running, which is the case of a test.
 */
struct FTestEposLibraryCScriptErrors
{
    FTestEposLibraryCScriptErrors()
        : Handler( [this]( ELogVerbosity::Type Verbosity, const TCHAR* Message, const TCHAR* StackMessage )
                   {
                       if( Verbosity == ELogVerbosity::Error )
                       {
                           Errors.Add( Message );
                       }
                   } )
    {
    }

    FTestEposLibraryCScriptErrors( const FTestEposLibraryCScriptErrors& ) = delete;
    FTestEposLibraryCScriptErrors& operator=( const FTestEposLibraryCScriptErrors& ) = delete;

    /** The message of each error raised since the fixture was created. */
    TArray<FString> Errors;

private:
    /** Takes the errors of the scripts of this thread, and gives them back to the previous handler on destruction. */
    FScopedScriptExceptionHandler Handler;
};

/** Return the binding, relative to the sequence which holds it, of an object binding of a test sequence. */
static FMovieSceneObjectBindingID
MakeEposLibraryCLocalBindingID( const FGuid& Guid )
{
    const FMovieSceneObjectBindingID BindingID{ UE::MovieScene::FRelativeObjectBindingID( Guid ) };

    return BindingID;
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCCurrentSequencerIsTheOpenedSequencerTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetCurrentSequencer.IsTheSequencerOpenedOnAShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCCurrentSequencerIsTheOpenedSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );

    FTestSpawningSequencer TestSequencer( Shot );

    TestTrue( TEXT( "The current Sequencer of the Epos library is the Sequencer opened on a shot" ), UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer() == TestSequencer.Sequencer );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCCurrentSequencerIsNoneOnceClosedTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetCurrentSequencer.IsNoneOnceTheSequencerIsClosed", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCCurrentSequencerIsNoneOnceClosedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );

    FTestSpawningSequencer TestSequencer( Shot );

    // Without it, the test would pass with a library which never knows any Sequencer
    if( !UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().IsValid() )
    {
        AddError( TEXT( "The Epos library has no current Sequencer while a Sequencer is opened on a shot: the test cannot run" ) );
        return true;
    }

    TestSequencer.Close();

    TestFalse( TEXT( "The Epos library has no current Sequencer once the Sequencer opened on a shot is closed" ), UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCSetSequencerMakesTheGivenSequencerTheCurrentOneTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetSequencer.MakesTheGivenSequencerTheCurrentOne", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCSetSequencerMakesTheGivenSequencerTheCurrentOneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );

    FTestSpawningSequencer TestSequencer( Shot );

    // The library forgets the Sequencer its opening gave: only the call under test can give it back
    const TGuardValue<TWeakPtr<ISequencer>> CurrentSequencerGuard( GetBlueprintLibraryCurrentSequencer(), TWeakPtr<ISequencer>() );

    UEposSequenceEditorBlueprintLibrary::SetSequencer( TestSequencer.Sequencer.ToSharedRef() );

    TestTrue( TEXT( "The current Sequencer of the Epos library is the Sequencer given to SetSequencer" ), UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer() == TestSequencer.Sequencer );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCSetLockEposSequenceLocksNothingWithoutCurrentSequencerTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetLockEposSequence.LocksNothingOfASequencerWhichIsNotTheCurrentOne", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCSetLockEposSequenceLocksNothingWithoutCurrentSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // Without it, the test would pass with a library which never knows the Sequencer of the test
    if( UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().Get() != Hierarchy.GetSequencer() )
    {
        AddError( TEXT( "The Sequencer of the test is not the current Sequencer of the Epos library: the test cannot run" ) );
        return true;
    }

    // The Sequencer stays opened on the root board, but the library does not know it anymore
    const TGuardValue<TWeakPtr<ISequencer>> CurrentSequencerGuard( GetBlueprintLibraryCurrentSequencer(), TWeakPtr<ISequencer>() );

    UEposSequenceEditorBlueprintLibrary::SetLockEposSequence( true );

    TestFalse( TEXT( "The root board focused in a Sequencer the library does not know is not read-only after a lock" ), Hierarchy.GetRootBoard()->GetMovieScene()->IsReadOnly() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCIsEposSequenceLockedIgnoresASequencerWhichIsNotTheCurrentOneTest, "Odyssey.Epos.SequenceEditor.EposLibrary.IsEposSequenceLocked.IgnoresTheReadOnlySequenceOfASequencerWhichIsNotTheCurrentOne", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCIsEposSequenceLockedIgnoresASequencerWhichIsNotTheCurrentOneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    Hierarchy.GetRootBoard()->GetMovieScene()->SetReadOnly( true );

    // Without it, the test would pass with a library which never sees the lock of the root board
    if( !UEposSequenceEditorBlueprintLibrary::IsEposSequenceLocked() )
    {
        AddError( TEXT( "The read-only root board is not locked for the Epos library while its Sequencer is the current one: the test cannot run" ) );
        return true;
    }

    // The Sequencer stays opened on the read-only root board, but the library does not know it anymore
    const TGuardValue<TWeakPtr<ISequencer>> CurrentSequencerGuard( GetBlueprintLibraryCurrentSequencer(), TWeakPtr<ISequencer>() );

    TestFalse( TEXT( "The Epos sequence is not locked when the read-only board is focused in a Sequencer the library does not know" ), UEposSequenceEditorBlueprintLibrary::IsEposSequenceLocked() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCSetLockCameraCutToViewportLeavesASequencerWhichIsNotTheCurrentOneTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetLockCameraCutToViewport.LeavesTheLockOfASequencerWhichIsNotTheCurrentOne", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCSetLockCameraCutToViewportLeavesASequencerWhichIsNotTheCurrentOneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );

    // A current viewport which pilots nothing: the customizations of the Epos sequences change the lock for a piloted camera
    FTestLevelViewportClient Viewport;
    FTestSpawningSequencer TestSequencer( Shot );

    UEposSequenceEditorBlueprintLibrary::SetLockCameraCutToViewport( true );

    // Without it, the test would pass with a Sequencer whose viewport is never locked to the camera cuts
    if( !TestSequencer.Sequencer->IsPerspectiveViewportCameraCutEnabled() )
    {
        AddError( TEXT( "The viewport of the Sequencer of the test is not locked to the camera cuts once the lock is set: the test cannot run" ) );
        return true;
    }

    {
        // The Sequencer stays opened on the shot, but the library does not know it anymore
        const TGuardValue<TWeakPtr<ISequencer>> CurrentSequencerGuard( GetBlueprintLibraryCurrentSequencer(), TWeakPtr<ISequencer>() );

        UEposSequenceEditorBlueprintLibrary::SetLockCameraCutToViewport( false );
    }

    TestTrue( TEXT( "The viewport of a Sequencer the library does not know stays locked to the camera cuts after the lock is removed" ), TestSequencer.Sequencer->IsPerspectiveViewportCameraCutEnabled() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCReadersGiveNothingWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.EposLibrary.WithoutSequencer.ReadersGiveNothing", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCReadersGiveNothingWithoutSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The library knows no Sequencer during the test, whatever is opened in the editor
    const TGuardValue<TWeakPtr<ISequencer>> CurrentSequencerGuard( GetBlueprintLibraryCurrentSequencer(), TWeakPtr<ISequencer>() );

    TestEqual( TEXT( "No object is bound to a binding when no Sequencer is opened" ), UEposSequenceEditorBlueprintLibrary::GetBoundObjects( MakeEposLibraryCLocalBindingID( FGuid( 1, 2, 3, 4 ) ) ).Num(), 0 );
    TestFalse( TEXT( "The Epos sequence is not locked when no Sequencer is opened" ), UEposSequenceEditorBlueprintLibrary::IsEposSequenceLocked() );
    TestFalse( TEXT( "The viewport is not locked to the camera cuts when no Sequencer is opened" ), UEposSequenceEditorBlueprintLibrary::IsCameraCutLockedToViewport() );
    TestFalse( TEXT( "A track filter is not active when no Sequencer is opened" ), UEposSequenceEditorBlueprintLibrary::IsTrackFilterActive( FText::FromString( TEXT( "Audio" ) ) ) );
    TestEqual( TEXT( "There is no track filter name when no Sequencer is opened" ), UEposSequenceEditorBlueprintLibrary::GetTrackFilterNames().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCGetBoundObjectsGivesTheActorBoundInTheRootShotTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetBoundObjects.GivesTheActorBoundInTheRootShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCGetBoundObjectsGivesTheActorBoundInTheRootShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned: the test cannot run" ) );
        return true;
    }
    const FGuid CameraGuid = PossessTestActor( *Shot, *Camera );

    FTestSpawningSequencer TestSequencer( Shot );

    const TArray<UObject*> BoundObjects = UEposSequenceEditorBlueprintLibrary::GetBoundObjects( MakeEposLibraryCLocalBindingID( CameraGuid ) );

    if( TestEqual( TEXT( "One object is bound to the binding of the camera possessed by the root shot" ), BoundObjects.Num(), 1 ) )
    {
        TestTrue( TEXT( "The object bound to the binding of the camera possessed by the root shot is this camera" ), BoundObjects[0] == Camera );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCGetBoundObjectsGivesTheActorBoundInTheFocusedSubSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetBoundObjects.GivesTheActorBoundInTheFocusedSubSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCGetBoundObjectsGivesTheActorBoundInTheFocusedSubSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 0, 24 );
    if( !Camera || !ShotSection )
    {
        AddError( TEXT( "The camera of the test is not spawned, or the section playing the shot is not created: the test cannot run" ) );
        return true;
    }
    const FGuid CameraGuid = PossessTestActor( *Shot, *Camera );

    FTestSpawningSequencer TestSequencer( Board );
    if( !TestSequencer.Focus( *ShotSection ) )
    {
        AddError( TEXT( "The shot played by the board is not focused: the test cannot run" ) );
        return true;
    }

    const TArray<UObject*> BoundObjects = UEposSequenceEditorBlueprintLibrary::GetBoundObjects( MakeEposLibraryCLocalBindingID( CameraGuid ) );

    if( TestEqual( TEXT( "One object is bound to the binding of the camera possessed by the focused shot of a board" ), BoundObjects.Num(), 1 ) )
    {
        TestTrue( TEXT( "The object bound to the binding of the camera possessed by the focused shot of a board is this camera" ), BoundObjects[0] == Camera );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCGetBoundObjectsGivesNothingForABindingOfASequenceNotFocusedTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetBoundObjects.GivesNothingForABindingOfASequenceWhichIsNotFocused", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCGetBoundObjectsGivesNothingForABindingOfASequenceNotFocusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    const UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 0, 24 );
    if( !Camera || !ShotSection )
    {
        AddError( TEXT( "The camera of the test is not spawned, or the section playing the shot is not created: the test cannot run" ) );
        return true;
    }
    const FGuid CameraGuid = PossessTestActor( *Shot, *Camera );

    FTestSpawningSequencer TestSequencer( Board );

    // Without it, the test would pass with a library which knows no Sequencer
    if( UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer() != TestSequencer.Sequencer )
    {
        AddError( TEXT( "The Sequencer of the test is not the current Sequencer of the Epos library: the test cannot run" ) );
        return true;
    }

    // Without it, the test would pass with a camera the Sequencer finds in no sequence
    if( TestSequencer.GetPlayer().FindBoundObjects( CameraGuid, ShotSection->GetSequenceID() ).Num() != 1 )
    {
        AddError( TEXT( "The Sequencer does not find the camera possessed by the shot played by the board: the test cannot run" ) );
        return true;
    }

    // The board stays the focused sequence: the binding is looked for in the board, which does not hold it
    const TArray<UObject*> BoundObjects = UEposSequenceEditorBlueprintLibrary::GetBoundObjects( MakeEposLibraryCLocalBindingID( CameraGuid ) );

    TestEqual( TEXT( "No object is bound, in the focused board, to the binding of the camera possessed by the shot it plays" ), BoundObjects.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCIsEposSequenceLockedIsFalseWhenNoPlayedSequenceIsReadOnlyTest, "Odyssey.Epos.SequenceEditor.EposLibrary.IsEposSequenceLocked.IsFalseWhenNoPlayedSequenceIsReadOnly", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCIsEposSequenceLockedIsFalseWhenNoPlayedSequenceIsReadOnlyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // Without it, the test would pass with a library which knows no Sequencer
    if( UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().Get() != Hierarchy.GetSequencer() )
    {
        AddError( TEXT( "The Sequencer of the test is not the current Sequencer of the Epos library: the test cannot run" ) );
        return true;
    }

    TestFalse( TEXT( "The focused root board is not locked when neither the board nor a sequence it plays is read-only" ), UEposSequenceEditorBlueprintLibrary::IsEposSequenceLocked() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCIsEposSequenceLockedIsTrueWhenTheFocusedSequenceIsReadOnlyTest, "Odyssey.Epos.SequenceEditor.EposLibrary.IsEposSequenceLocked.IsTrueWhenTheFocusedSequenceIsReadOnly", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCIsEposSequenceLockedIsTrueWhenTheFocusedSequenceIsReadOnlyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    Hierarchy.GetRootBoard()->GetMovieScene()->SetReadOnly( true );

    TestTrue( TEXT( "The focused root board is locked when it is read-only" ), UEposSequenceEditorBlueprintLibrary::IsEposSequenceLocked() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCIsEposSequenceLockedIsTrueWhenASequencePlayedDeeperIsReadOnlyTest, "Odyssey.Epos.SequenceEditor.EposLibrary.IsEposSequenceLocked.IsTrueWhenASequencePlayedDeeperIsReadOnly", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCIsEposSequenceLockedIsTrueWhenASequencePlayedDeeperIsReadOnlyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // The leaf shot is played by the board the root board plays: two levels under the focused sequence
    Hierarchy.LeafShot->GetMovieScene()->SetReadOnly( true );

    TestTrue( TEXT( "The focused root board is locked when the shot played by the board it plays is read-only" ), UEposSequenceEditorBlueprintLibrary::IsEposSequenceLocked() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCIsEposSequenceLockedIgnoresTheReadOnlyParentOfTheFocusedSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.IsEposSequenceLocked.IgnoresTheReadOnlyParentOfTheFocusedSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCIsEposSequenceLockedIgnoresTheReadOnlyParentOfTheFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    if( !Hierarchy.FocusSection( 0 ) )
    {
        AddError( TEXT( "The board played by the root board is not focused: the test cannot run" ) );
        return true;
    }

    // Without it, the test would pass with a library which knows no Sequencer
    if( UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().Get() != Hierarchy.GetSequencer() )
    {
        AddError( TEXT( "The Sequencer of the test is not the current Sequencer of the Epos library: the test cannot run" ) );
        return true;
    }
    Hierarchy.GetRootBoard()->GetMovieScene()->SetReadOnly( true );

    TestFalse( TEXT( "The focused board is not locked when only the root board playing it is read-only" ), UEposSequenceEditorBlueprintLibrary::IsEposSequenceLocked() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCSetLockEposSequenceLocksTheFocusedSequenceWithEverySequenceItPlaysTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetLockEposSequence.LocksTheFocusedSequenceWithEverySequenceItPlays", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCSetLockEposSequenceLocksTheFocusedSequenceWithEverySequenceItPlaysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SetLockEposSequence( true );

    TestTrue( TEXT( "The focused root board is read-only once locked" ), Hierarchy.Boards[0]->GetMovieScene()->IsReadOnly() );
    TestTrue( TEXT( "The board played by the root board is read-only once the root board is locked" ), Hierarchy.Boards[1]->GetMovieScene()->IsReadOnly() );
    TestTrue( TEXT( "The shot played by the root board is read-only once the root board is locked" ), Hierarchy.SideShot->GetMovieScene()->IsReadOnly() );
    TestTrue( TEXT( "The shot played by the board the root board plays is read-only once the root board is locked" ), Hierarchy.LeafShot->GetMovieScene()->IsReadOnly() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCSetLockEposSequenceLeavesTheSequencesOutsideTheFocusedOneUnlockedTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetLockEposSequence.LeavesTheSequencesOutsideTheFocusedOneUnlocked", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCSetLockEposSequenceLeavesTheSequencesOutsideTheFocusedOneUnlockedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    if( !Hierarchy.FocusSection( 0 ) )
    {
        AddError( TEXT( "The board played by the root board is not focused: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SetLockEposSequence( true );

    // Without the lock of the focused board, the test would pass with a function which locks nothing
    if( !Hierarchy.Boards[1]->GetMovieScene()->IsReadOnly() )
    {
        AddError( TEXT( "The focused board is not read-only once locked: the test cannot check what the lock leaves" ) );
        return true;
    }

    TestFalse( TEXT( "The root board is not read-only once the board it plays is locked" ), Hierarchy.Boards[0]->GetMovieScene()->IsReadOnly() );
    TestFalse( TEXT( "The shot played by the root board next to the locked board is not read-only" ), Hierarchy.SideShot->GetMovieScene()->IsReadOnly() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCSetLockEposSequenceUnlocksTheFocusedSequenceWithEverySequenceItPlaysTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetLockEposSequence.UnlocksTheFocusedSequenceWithEverySequenceItPlays", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCSetLockEposSequenceUnlocksTheFocusedSequenceWithEverySequenceItPlaysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    Hierarchy.Boards[0]->GetMovieScene()->SetReadOnly( true );
    Hierarchy.Boards[1]->GetMovieScene()->SetReadOnly( true );
    Hierarchy.SideShot->GetMovieScene()->SetReadOnly( true );
    Hierarchy.LeafShot->GetMovieScene()->SetReadOnly( true );

    UEposSequenceEditorBlueprintLibrary::SetLockEposSequence( false );

    TestFalse( TEXT( "The focused root board is not read-only anymore once unlocked" ), Hierarchy.Boards[0]->GetMovieScene()->IsReadOnly() );
    TestFalse( TEXT( "The board played by the root board is not read-only anymore once the root board is unlocked" ), Hierarchy.Boards[1]->GetMovieScene()->IsReadOnly() );
    TestFalse( TEXT( "The shot played by the root board is not read-only anymore once the root board is unlocked" ), Hierarchy.SideShot->GetMovieScene()->IsReadOnly() );
    TestFalse( TEXT( "The shot played by the board the root board plays is not read-only anymore once the root board is unlocked" ), Hierarchy.LeafShot->GetMovieScene()->IsReadOnly() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCSetLockCameraCutToViewportIsReadBackTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetLockCameraCutToViewport.IsReadBackByIsCameraCutLockedToViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCSetLockCameraCutToViewportIsReadBackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );

    // A current viewport which pilots nothing: the customizations of the Epos sequences change the lock for a piloted camera
    FTestLevelViewportClient Viewport;
    FTestSpawningSequencer TestSequencer( Shot );

    UEposSequenceEditorBlueprintLibrary::SetLockCameraCutToViewport( true );

    TestTrue( TEXT( "The viewport is locked to the camera cuts once the lock is set" ), UEposSequenceEditorBlueprintLibrary::IsCameraCutLockedToViewport() );

    UEposSequenceEditorBlueprintLibrary::SetLockCameraCutToViewport( false );

    TestFalse( TEXT( "The viewport is not locked to the camera cuts anymore once the lock is removed" ), UEposSequenceEditorBlueprintLibrary::IsCameraCutLockedToViewport() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCSetTrackFilterActiveRaisesAnErrorWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetTrackFilterActive.RaisesAnErrorWithoutSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCSetTrackFilterActiveRaisesAnErrorWithoutSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The library knows no Sequencer during the test, whatever is opened in the editor
    const TGuardValue<TWeakPtr<ISequencer>> CurrentSequencerGuard( GetBlueprintLibraryCurrentSequencer(), TWeakPtr<ISequencer>() );

    FTestEposLibraryCScriptErrors ScriptErrors;

    UEposSequenceEditorBlueprintLibrary::SetTrackFilterActive( FText::FromString( TEXT( "Audio" ) ), true );

    if( TestEqual( TEXT( "One error is raised when a track filter is set active while no Sequencer is opened" ), ScriptErrors.Errors.Num(), 1 ) )
    {
        TestEqual( TEXT( "The error raised says that no Epos sequence is opened" ), ScriptErrors.Errors[0], FString( TEXT( "No epos sequence is open in Sequencer" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCSetTrackFilterActiveRaisesAnErrorForAnUnknownFilterNameTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetTrackFilterActive.RaisesAnErrorForAnUnknownFilterName", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCSetTrackFilterActiveRaisesAnErrorForAnUnknownFilterNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );

    FTestSpawningSequencer TestSequencer( Shot );
    FTestEposLibraryCScriptErrors ScriptErrors;

    UEposSequenceEditorBlueprintLibrary::SetTrackFilterActive( FText::FromString( TEXT( "EposLibraryCNoSuchFilter" ) ), true );

    if( TestEqual( TEXT( "One error is raised when a track filter which does not exist is set active" ), ScriptErrors.Errors.Num(), 1 ) )
    {
        TestEqual( TEXT( "The error raised names the track filter which does not exist" ), ScriptErrors.Errors[0], FString( TEXT( "No track filter is named 'EposLibraryCNoSuchFilter'" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCGetCustomColorForChannelIsWhiteWithoutCustomColorTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetCustomColorForChannel.IsWhiteForAChannelWithoutCustomColor", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCGetCustomColorForChannelIsWhiteWithoutCustomColorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // No user gives a custom color to a channel of this name
    PRAGMA_DISABLE_DEPRECATION_WARNINGS
    const FLinearColor Color = UEposSequenceEditorBlueprintLibrary::GetCustomColorForChannel( UMovieSceneSection::StaticClass(), TEXT( "EposLibraryCChannelWithoutCustomColor" ) );
    PRAGMA_ENABLE_DEPRECATION_WARNINGS

    TestTrue( TEXT( "The custom color of a channel which has none is white" ), Color.Equals( FLinearColor( 1.f, 1.f, 1.f, 1.f ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCSetCustomColorForChannelsSetsNothingWithAnotherNumberOfColorsTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetCustomColorForChannels.SetsNothingWithAnotherNumberOfColorsThanChannels", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCSetCustomColorForChannelsSetsNothingWithAnotherNumberOfColorsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The call is refused before the settings are changed and saved; the guard gives back the colors of the user in memory if it is not
    TTestSettingsGuard<UCurveEditorSettings> CurveEditorSettings;
    const FString Identifier( TEXT( "EposLibraryCChannelOfTheRefusedColors" ) );

    PRAGMA_DISABLE_DEPRECATION_WARNINGS
    UEposSequenceEditorBlueprintLibrary::SetCustomColorForChannels( UMovieSceneSection::StaticClass(), { Identifier }, { FLinearColor::Red, FLinearColor::Green } );
    const bool bHasCustomColor = UEposSequenceEditorBlueprintLibrary::HasCustomColorForChannel( UMovieSceneSection::StaticClass(), Identifier );
    PRAGMA_ENABLE_DEPRECATION_WARNINGS

    TestFalse( TEXT( "A channel has no custom color after 2 colors were given for 1 channel" ), bHasCustomColor );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCSequenceExtensionsGetDisplayNameGivesTheDisplayNameOfTheSequenceTest, "Odyssey.Epos.SequenceEditor.MovieSceneSequenceExtensions2.GetDisplayName.GivesTheDisplayNameOfTheSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCSequenceExtensionsGetDisplayNameGivesTheDisplayNameOfTheSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // A level sequence displays its object name, whatever the naming convention of the Epos sequences is
    ULevelSequence* Sequence = NewObject<ULevelSequence>( GetTransientPackage(), TEXT( "EposLibraryCDisplayNameSequence" ), RF_Transient );

    const FText DisplayName = UMovieSceneSequenceExtensions2::GetDisplayName( Sequence );

    TestEqual( TEXT( "The display name of a level sequence named EposLibraryCDisplayNameSequence" ), DisplayName.ToString(), FString( TEXT( "EposLibraryCDisplayNameSequence" ) ) );

    Sequence->MarkAsGarbage();

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCSequenceExtensionsGetDisplayNameRaisesAnErrorForNoSequenceTest, "Odyssey.Epos.SequenceEditor.MovieSceneSequenceExtensions2.GetDisplayName.RaisesAnErrorForNoSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCSequenceExtensionsGetDisplayNameRaisesAnErrorForNoSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryCScriptErrors ScriptErrors;

    const FText DisplayName = UMovieSceneSequenceExtensions2::GetDisplayName( nullptr );

    TestTrue( TEXT( "The display name of no sequence is empty" ), DisplayName.IsEmpty() );
    if( TestEqual( TEXT( "One error is raised when the display name of no sequence is asked" ), ScriptErrors.Errors.Num(), 1 ) )
    {
        TestEqual( TEXT( "The error raised says that the sequence is null" ), ScriptErrors.Errors[0], FString( TEXT( "Cannot call GetDisplayName on a null sequence" ) ) );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
