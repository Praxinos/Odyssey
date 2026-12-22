// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "Delegates/IDelegateInstance.h"
#include "Engine/EngineTypes.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/Platform.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "LevelSequence.h"
#include "Logging/LogVerbosity.h"
#include "Math/Rotator.h"
#include "Math/Vector.h"
#include "Misc/AutomationTest.h"
#include "Misc/CoreMisc.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameTime.h"
#include "Misc/Guid.h"
#include "Misc/QualifiedFrameTime.h"
#include "MovieSceneBindingProxy.h"
#include "MovieSceneFwd.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequencePlayer.h"
#include "MovieSceneTimeUnit.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/SharedPointer.h"
#include "UObject/Object.h"

#include "Board/BoardSequence.h"
#include "EposMovieSceneSequence.h"
#include "EposSequenceEditorBlueprintLibrary.h"
#include "EposSequenceEditorToolkit.h"
#include "Export/ImageSequence/ExportImageSequenceSettings.h"
#include "Export/PDF/ExportPDFSettings.h"
#include "Shot/ShotSequence.h"
#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Tests of the first third of UEposSequenceEditorBlueprintLibrary: from LocateBoundObjects_PATCHBefore543() to GetGlobalPosition().
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-017, EPOS-BUG-210: the root sequence asked while the hierarchy is not compiled, or while the root of the Sequencer is not an Epos sequence;
// - EPOS-BUG-055: two Sequencers opened on boards (or on shots) at the same time;
// - EPOS-BUG-085 to EPOS-BUG-099: the exports as a PDF and as an image sequence once a Sequencer is opened (they also render, which the tests cannot);
// - EPOS-BUG-292: MoveAndScaleActor(), SetCameraFocalLengthAndScaleActor() and FitActorToCameraView() on an actor bound in the opened Sequencer
//   (updating its channels calls a setter of the Sequencer, which saves its configuration file).
//
// Not tested for another reason:
// - OpenEposSequence() on a sequence: the asset editor subsystem opens the editor in standalone mode, which asserts in the engine without host;
// - FitActorToCameraView(): it only forwards, like MoveAndScaleActor() which has the round trip of the family (the tool itself is tested in EposTracksEditor);
// - the time code of GetGlobalPosition(): it is the one of the engine for a time given in ticks.
//
// Tested elsewhere, not repeated here (Core/EposSequenceEditorCore_FixtureProofs_Tests.cpp, the proofs of FTestBoardHierarchy):
// - FocusParentSequence() from a shot focused under 3 boards: FixtureProofs.FocusParentSequenceFocusesTheBoardAbove;
// - GetSubSequenceHierarchy() down to a shot focused under 3 boards: FixtureProofs.GetSubSequenceHierarchyGivesTheSectionsDownToTheFocusedShot.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** The error of a test whose Sequencer is not the one the Epos library works on. */
static const TCHAR* const EposLibraryACoreSequencerNotCurrentMessage = TEXT( "The Sequencer of the test is not opened, or is not the current Sequencer of the Epos library: the test cannot run" );

/** The error of a test which plays its Sequencer while the clean playback mode could not be disabled. */
static const TCHAR* const EposLibraryACoreCleanPlaybackNotDisabledMessage = TEXT( "The clean playback mode of the Sequencer of the test is not disabled: the test, which would change the level viewports, cannot run" );

/** The error of a test whose side shot could not be focused. */
static const TCHAR* const EposLibraryACoreSideShotNotFocusedMessage = TEXT( "The board playing two shots is not built, or its second shot is not focused: the test cannot run" );

/** The error of a test which gives the current time to a time setter while the time of its Sequencer is not the one it expects. */
static const TCHAR* const EposLibraryACoreTimeNotSetMessage = TEXT( "The time of the Sequencer of the test is not the one the test gave it: the test, which gives the same time through the library, cannot run" );

/**
 * Gives a Sequencer, or none, to the Epos Blueprint libraries while it exists, and gives them back the one they had on destruction.
 *
 * The libraries (UEposSequenceEditorBlueprintLibrary and the ones of the boards and of the shots) share one current Sequencer,
 * which is otherwise only set by the customizations of the boards and of the shots, and never reset.
 *
 * How to use it:
 * - a test which needs the libraries to have no Sequencer: FTestEposLibraryACoreCurrentSequencerGuard NoSequencer;
 * - a test which gives them a Sequencer of its own: declare the guard after the fixture of this Sequencer, so that the libraries
 *   get their Sequencer back before this one is closed.
 */
struct FTestEposLibraryACoreCurrentSequencerGuard
{
    explicit FTestEposLibraryACoreCurrentSequencerGuard( const TSharedPtr<ISequencer>& Sequencer = nullptr )
        : PreviousSequencer( GetBlueprintLibraryCurrentSequencer() )
    {
        GetBlueprintLibraryCurrentSequencer() = Sequencer;
    }

    ~FTestEposLibraryACoreCurrentSequencerGuard()
    {
        GetBlueprintLibraryCurrentSequencer() = PreviousSequencer;
    }

    FTestEposLibraryACoreCurrentSequencerGuard( const FTestEposLibraryACoreCurrentSequencerGuard& ) = delete;
    FTestEposLibraryACoreCurrentSequencerGuard& operator=( const FTestEposLibraryACoreCurrentSequencerGuard& ) = delete;

private:
    /** The Sequencer the libraries had when the guard was created. */
    TWeakPtr<ISequencer> PreviousSequencer;
};

/**
 * Keeps the errors raised to the scripts (FFrame::KismetExecutionMessage) while it exists, instead of the log.
 *
 * The Blueprint libraries report a refused call that way when no script is running, which is the case of a test.
 */
struct FTestEposLibraryACoreScriptErrors
{
    FTestEposLibraryACoreScriptErrors()
        : Handler( [this]( ELogVerbosity::Type Verbosity, const TCHAR* Message, const TCHAR* StackMessage )
                   {
                       if( Verbosity == ELogVerbosity::Error )
                       {
                           Errors.Add( Message );
                       }
                   } )
    {
    }

    FTestEposLibraryACoreScriptErrors( const FTestEposLibraryACoreScriptErrors& ) = delete;
    FTestEposLibraryACoreScriptErrors& operator=( const FTestEposLibraryACoreScriptErrors& ) = delete;

    /** The message of each error raised since the fixture was created. */
    TArray<FString> Errors;

private:
    /** Takes the errors of the scripts of this thread, and gives them back to the previous handler on destruction. */
    FScopedScriptExceptionHandler Handler;
};

/**
 * A root shot of 48 frames, empty, played by a Sequencer of the kind FTestSpawningSequencer.
 *
 * The shot has 1000 ticks per displayed frame: the displayed frame 12 is the tick 12000, and half a second.
 */
struct FTestEposLibraryACoreShotSequencer
{
    FTestEposLibraryACoreShotSequencer()
        : Shot( Sequences.CreateShot( ETestSequenceKind::Transient, 48 ) )
        , TestSequencer( Shot )
    {
    }

    FTestEposLibraryACoreShotSequencer( const FTestEposLibraryACoreShotSequencer& ) = delete;
    FTestEposLibraryACoreShotSequencer& operator=( const FTestEposLibraryACoreShotSequencer& ) = delete;

    /** Return whether the Sequencer is opened and is the one the Epos library works on. */
    bool IsBuilt() const
    {
        return TestSequencer.Sequencer.IsValid() && UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer() == TestSequencer.Sequencer;
    }

    /** Give a time to the Sequencer, in ticks of the root shot. */
    void SetGlobalTicks( int32 Ticks )
    {
        TestSequencer.Sequencer->SetGlobalTime( FFrameTime( FFrameNumber( Ticks ) ) );
    }

    /** Return the tick the time of the Sequencer is in, in the root shot. */
    int32 GetGlobalTicks() const
    {
        return TestSequencer.Sequencer->GetGlobalTime().Time.GetFrame().Value;
    }

    FTestSequences Sequences;

    /** The root shot: [0, 48). */
    UShotSequence* Shot;

    /** Declared last: the Sequencer is closed before the shot is destroyed. */
    FTestSpawningSequencer TestSequencer;
};

/**
 * Focus the second shot of a hierarchy of one board: the root board plays it over its frames [24, 48), from the frame 0 of the shot.
 *
 * @return  Whether the hierarchy is built and the shot is now the focused sequence.
 */
static bool
FocusEposLibraryACoreSideShot( FTestBoardHierarchy& Hierarchy )
{
    return Hierarchy.IsBuilt() && Hierarchy.TestSequencer->Focus( *Hierarchy.SideShotSection );
}

/** Return the tick the time of the Sequencer of a hierarchy is in, in the root board. */
static int32
GetEposLibraryACoreGlobalTicks( const FTestBoardHierarchy& Hierarchy )
{
    return Hierarchy.GetSequencer()->GetGlobalTime().Time.GetFrame().Value;
}

/**
 * Spawn a movable actor whose plane faces a camera looking along +X: the up vector of the actor is along +X.
 *
 * @param Actors    The fixture destroying the actor at the end of the test.
 * @param Location  The location of the actor.
 * @param Scale     The scale of the actor.
 * @return          The actor, or null if it is not spawned.
 */
static AStaticMeshActor*
SpawnEposLibraryACoreFacingActor( FTestEditorActors& Actors, const FVector& Location, const FVector& Scale )
{
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !Actor )
    {
        return nullptr;
    }

    Actor->SetMobility( EComponentMobility::Movable );
    Actor->SetActorLocationAndRotation( Location, FRotator( -90., 0., 0. ) );
    Actor->SetActorScale3D( Scale );

    return Actor;
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

// Some functions under test are deprecated for the C++ callers, and still offered to the Blueprints
PRAGMA_DISABLE_DEPRECATION_WARNINGS

//---
// LocateBoundObjects_PATCHBefore543
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryALocateBoundObjectsGivesTheActorBoundToThePossessableTest, "Odyssey.Epos.SequenceEditor.EposLibrary.LocateBoundObjects.GivesTheActorBoundToThePossessable", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryALocateBoundObjectsGivesTheActorBoundToThePossessableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    ACineCameraActor* FirstCamera = SpawnTestCineCamera( Actors );
    ACineCameraActor* SecondCamera = SpawnTestCineCamera( Actors );
    if( !FirstCamera || !SecondCamera )
    {
        AddError( TEXT( "The two cameras of the test are not spawned: the test cannot run" ) );
        return true;
    }
    PossessTestActor( *Shot, *FirstCamera );
    const FGuid SecondGuid = PossessTestActor( *Shot, *SecondCamera );

    const TArray<UObject*> BoundObjects = UEposSequenceEditorBlueprintLibrary::LocateBoundObjects_PATCHBefore543( Shot, FMovieSceneBindingProxy( SecondGuid, Shot ), FTestEditorActors::GetWorld() );

    if( TestEqual( TEXT( "One object is bound to the binding of the second camera possessed by the shot" ), BoundObjects.Num(), 1 ) )
    {
        TestTrue( TEXT( "The object bound to the binding of the second camera possessed by the shot is this camera" ), BoundObjects[0] == SecondCamera );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryALocateBoundObjectsWithoutSequenceGivesNoObjectTest, "Odyssey.Epos.SequenceEditor.EposLibrary.LocateBoundObjects.GivesNoObjectWithoutSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryALocateBoundObjectsWithoutSequenceGivesNoObjectTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryACoreScriptErrors ScriptErrors;

    const TArray<UObject*> BoundObjects = UEposSequenceEditorBlueprintLibrary::LocateBoundObjects_PATCHBefore543( nullptr, FMovieSceneBindingProxy( FGuid( 1, 2, 3, 4 ), nullptr ), FTestEditorActors::GetWorld() );

    TestEqual( TEXT( "No object is bound to a binding of no sequence" ), BoundObjects.Num(), 0 );
    TestEqual( TEXT( "One error is raised to the script asking the objects bound in no sequence" ), ScriptErrors.Errors.Num(), 1 );

    return true;
}

//---
// GetRootEposSequence, GetFocusedEposSequence
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAGetRootEposSequenceGivesTheRootBoardWhileAShotIsFocusedTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetRootEposSequence.GivesTheRootBoardWhileAShotPlayedDeeperIsFocused", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAGetRootEposSequenceGivesTheRootBoardWhileAShotIsFocusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    if( !Hierarchy.FocusSection( 1 ) )
    {
        AddError( TEXT( "The leaf shot of the hierarchy of 2 boards is not focused: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The root sequence is the root board while the shot played by the board it plays is focused" ), UEposSequenceEditorBlueprintLibrary::GetRootEposSequence() == Hierarchy.Boards[0] );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAGetFocusedEposSequenceGivesTheFocusedShotTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetFocusedEposSequence.GivesTheShotFocusedUnderTheRootBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAGetFocusedEposSequenceGivesTheFocusedShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    if( !Hierarchy.FocusSection( 1 ) )
    {
        AddError( TEXT( "The leaf shot of the hierarchy of 2 boards is not focused: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The focused sequence is the leaf shot once the Sequencer entered it" ), UEposSequenceEditorBlueprintLibrary::GetFocusedEposSequence() == Hierarchy.LeafShot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAGetFocusedEposSequenceGivesNothingOnALevelSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetFocusedEposSequence.GivesNothingWhileTheFocusedSequenceIsNotAnEposSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAGetFocusedEposSequenceGivesNothingOnALevelSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // A level sequence is not an Epos sequence: no customization of the boards or of the shots gives its Sequencer to the libraries
    ULevelSequence* LevelSequence = NewObject<ULevelSequence>( GetTransientPackage(), NAME_None, RF_Transient );
    LevelSequence->Initialize();

    {
        FTestBareSequencer BareSequencer( LevelSequence );
        // Declared after the Sequencer: the libraries get their Sequencer back before this one is closed
        FTestEposLibraryACoreCurrentSequencerGuard LibrarySequencer( BareSequencer.Sequencer );

        // Without it, the test would pass with libraries which have no Sequencer
        if( !BareSequencer.Sequencer.IsValid() || UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer() != BareSequencer.Sequencer
            || BareSequencer.Sequencer->GetFocusedMovieSceneSequence() != LevelSequence )
        {
            AddError( TEXT( "The Sequencer of the test is not opened on the level sequence, or is not the current Sequencer of the Epos library: the test cannot run" ) );
        }
        else
        {
            TestNull( TEXT( "There is no focused Epos sequence while the Sequencer of the library is focused on a level sequence" ), UEposSequenceEditorBlueprintLibrary::GetFocusedEposSequence() );
        }
    }

    LevelSequence->MarkAsGarbage();

    return true;
}

//---
// Without Sequencer
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryASequenceReadersGiveNothingWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.EposLibrary.WithoutSequencer.SequenceReadersGiveNothing", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryASequenceReadersGiveNothingWithoutSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The libraries have no Sequencer during the test, whatever is opened in the editor
    FTestEposLibraryACoreCurrentSequencerGuard NoSequencer;

    TestNull( TEXT( "There is no root sequence when no Sequencer is opened" ), UEposSequenceEditorBlueprintLibrary::GetRootEposSequence() );
    TestNull( TEXT( "There is no focused sequence when no Sequencer is opened" ), UEposSequenceEditorBlueprintLibrary::GetFocusedEposSequence() );
    TestEqual( TEXT( "There is no section down to the focused sequence when no Sequencer is opened" ), UEposSequenceEditorBlueprintLibrary::GetSubSequenceHierarchy().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryATimeReadersGiveZeroWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.EposLibrary.WithoutSequencer.TimeReadersGiveZero", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryATimeReadersGiveZeroWithoutSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The libraries have no Sequencer during the test, whatever is opened in the editor
    FTestEposLibraryACoreCurrentSequencerGuard NoSequencer;

    const FMovieSceneSequencePlaybackParams GlobalPosition = UEposSequenceEditorBlueprintLibrary::GetGlobalPosition( EMovieSceneTimeUnit::DisplayRate );

    TestEqual( TEXT( "The current frame is 0 when no Sequencer is opened" ), UEposSequenceEditorBlueprintLibrary::GetCurrentTime(), 0 );
    TestEqual( TEXT( "The current frame in the focused sequence is 0 when no Sequencer is opened" ), UEposSequenceEditorBlueprintLibrary::GetCurrentLocalTime(), 0 );
    TestEqual( TEXT( "The frame of the current position is 0 when no Sequencer is opened" ), GlobalPosition.Frame.GetFrame().Value, 0 );
    TestEqual( TEXT( "The time of the current position is 0 second when no Sequencer is opened" ), GlobalPosition.Time, 0.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAExportsFailWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.EposLibrary.WithoutSequencer.ExportsFail", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAExportsFailWithoutSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The libraries have no Sequencer during the test, whatever is opened in the editor
    FTestEposLibraryACoreCurrentSequencerGuard NoSequencer;

    // The options give no path: nothing can be written if an export goes on
    FExportPDFOptions PDFOptions;
    FExportImageSequenceOptions ImageSequenceOptions;

    TestFalse( TEXT( "The export as a PDF fails when no Sequencer is opened" ), UEposSequenceEditorBlueprintLibrary::ExportAsPDF( PDFOptions ) );
    TestFalse( TEXT( "The export as an image sequence fails when no Sequencer is opened" ), UEposSequenceEditorBlueprintLibrary::ExportAsImageSequence( ImageSequenceOptions ) );

    return true;
}

//---
// FocusEposSequence
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAFocusEposSequenceFocusesTheSequenceOfTheSectionTest, "Odyssey.Epos.SequenceEditor.EposLibrary.FocusEposSequence.FocusesTheSequencePlayedByTheSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAFocusEposSequenceFocusesTheSequenceOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::FocusEposSequence( Hierarchy.Sections[0] );

    TestTrue( TEXT( "The focused sequence of the Sequencer is the board played by the section of the root board given to the library" ), Hierarchy.GetSequencer()->GetFocusedMovieSceneSequence() == Hierarchy.Boards[1] );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAFocusEposSequenceWithoutSectionKeepsTheFocusedSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.FocusEposSequence.KeepsTheFocusedSequenceWithoutSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAFocusEposSequenceWithoutSectionKeepsTheFocusedSequenceTest::RunTest( const FString& Parameters )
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

    UEposSequenceEditorBlueprintLibrary::FocusEposSequence( nullptr );

    TestTrue( TEXT( "The board played by the root board stays the focused sequence when the library is given no section" ), Hierarchy.GetSequencer()->GetFocusedMovieSceneSequence() == Hierarchy.Boards[1] );

    return true;
}

//---
// FocusParentSequence
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAFocusParentSequenceOnTheRootKeepsTheRootFocusedTest, "Odyssey.Epos.SequenceEditor.EposLibrary.FocusParentSequence.KeepsTheRootBoardFocusedWhenItIsTheFocusedSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAFocusParentSequenceOnTheRootKeepsTheRootFocusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::FocusParentSequence();

    TestTrue( TEXT( "The root board stays the focused sequence of the Sequencer after focusing the parent of the root board" ), Hierarchy.GetSequencer()->GetFocusedMovieSceneSequence() == Hierarchy.Boards[0] );

    return true;
}

//---
// GetSubSequenceHierarchy
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAGetSubSequenceHierarchyIsEmptyOnTheRootTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetSubSequenceHierarchy.IsEmptyWhileTheRootBoardIsFocused", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAGetSubSequenceHierarchyIsEmptyOnTheRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    const TArray<UMovieSceneSubSection*> SubSections = UEposSequenceEditorBlueprintLibrary::GetSubSequenceHierarchy();

    // The root sequence is played by no section: it gives no entry, not even an empty one
    TestEqual( TEXT( "The hierarchy of the focused root board holds no section" ), SubSections.Num(), 0 );

    return true;
}

//---
// CloseEposSequence
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryACloseEposSequenceClosesTheEditorTest, "Odyssey.Epos.SequenceEditor.EposLibrary.CloseEposSequence.ClosesTheEditorOfTheRootBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryACloseEposSequenceClosesTheEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestSequences::AddSection( Board, Sequences.CreateShot( ETestSequenceKind::Transient, 48 ), 0, 48 );

    // Declared before the editor: the editor, which may still tell it is closed when its fixture is destroyed, is destroyed first
    int32 ClosedCount = 0;

    FTestSequenceEditorToolkit Editor( Board );
    if( !Editor.IsOpened() )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test board: the test cannot run" ) );
        return true;
    }
    Editor.Toolkit->OnClosed().AddLambda( [&ClosedCount]() { ++ClosedCount; } );

    UEposSequenceEditorBlueprintLibrary::CloseEposSequence();

    TestEqual( TEXT( "The editor opened on the root board tells once that it is closed when the library closes the Epos sequence" ), ClosedCount, 1 );

    return true;
}

//---
// MoveAndScaleActor, SetCameraFocalLengthAndScaleActor
//
// In the tests below, the camera is at (10, 20, 30) and looks along +X, with the test lens (sensor of 36 mm, focal length 18 mm),
// and the libraries are given no Sequencer: the library has no channel to update.
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAMoveAndScaleActorMovesTheActorToTheDistanceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.MoveAndScaleActor.MovesTheActorToTheDistanceFromTheCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAMoveAndScaleActorMovesTheActorToTheDistanceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The libraries have no Sequencer during the test, whatever is opened in the editor
    FTestEposLibraryACoreCurrentSequencerGuard NoSequencer;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = SpawnEposLibraryACoreFacingActor( Actors, FVector( 110., 20., 30. ), FVector( 2., 3., 1. ) );
    if( !Camera || !Actor )
    {
        AddError( TEXT( "The camera and the actor of the test are not spawned: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::MoveAndScaleActor( Actor, Camera, 250.f, EScaleActor::kNo );

    TestEqual( TEXT( "The actor facing the camera is 250 units in front of the camera once moved by the library" ), Actor->GetActorLocation(), FVector( 260., 20., 30. ), 0.001f );
    TestEqual( TEXT( "The scale of the actor moved by the library without scaling does not change" ), Actor->GetActorScale3D(), FVector( 2., 3., 1. ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryASetCameraFocalLengthScalesTheActorsGivenTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetCameraFocalLengthAndScaleActor.ScalesTheActorsGivenWithTheViewOfTheCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryASetCameraFocalLengthScalesTheActorsGivenTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The libraries have no Sequencer during the test, whatever is opened in the editor
    FTestEposLibraryACoreCurrentSequencerGuard NoSequencer;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* FirstActor = SpawnEposLibraryACoreFacingActor( Actors, FVector( 110., 20., 30. ), FVector( 2., 3., 1. ) );
    AStaticMeshActor* SecondActor = SpawnEposLibraryACoreFacingActor( Actors, FVector( 210., 20., 30. ), FVector( 4., 8., 1. ) );
    if( !Camera || !FirstActor || !SecondActor )
    {
        AddError( TEXT( "The camera and the two actors of the test are not spawned: the test cannot run" ) );
        return true;
    }

    TArray<AActor*> ActorsToScale;
    ActorsToScale.Add( FirstActor );
    ActorsToScale.Add( SecondActor );

    UEposSequenceEditorBlueprintLibrary::SetCameraFocalLengthAndScaleActor( ActorsToScale, Camera, 36.f, EScaleActor::kRelativeScale );

    // Sensor of 36 mm: from the focal length 18 to 36, the width and the height of the view at any distance are halved, its depth stays 1
    TestEqual( TEXT( "The focal length of the camera is the one given to the library" ), Camera->GetCineCameraComponent()->CurrentFocalLength, 36.f );
    TestEqual( TEXT( "The scale of the first actor given to the library follows the size of the view of the camera" ), FirstActor->GetActorScale3D(), FVector( 1., 1.5, 1. ), 0.01f );
    TestEqual( TEXT( "The scale of the second actor given to the library follows the size of the view of the camera" ), SecondActor->GetActorScale3D(), FVector( 2., 4., 1. ), 0.01f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryASetCameraFocalLengthWithoutCameraKeepsTheActorsTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetCameraFocalLengthAndScaleActor.KeepsTheScaleOfTheActorsWithoutCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryASetCameraFocalLengthWithoutCameraKeepsTheActorsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The libraries have no Sequencer during the test, whatever is opened in the editor
    FTestEposLibraryACoreCurrentSequencerGuard NoSequencer;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    AStaticMeshActor* Actor = SpawnEposLibraryACoreFacingActor( Actors, FVector( 110., 20., 30. ), FVector( 2., 3., 1. ) );
    if( !Actor )
    {
        AddError( TEXT( "The actor of the test is not spawned: the test cannot run" ) );
        return true;
    }

    TArray<AActor*> ActorsToScale;
    ActorsToScale.Add( Actor );

    UEposSequenceEditorBlueprintLibrary::SetCameraFocalLengthAndScaleActor( ActorsToScale, nullptr, 36.f, EScaleActor::kRelativeScale );

    TestEqual( TEXT( "The scale of an actor given to the library with no camera does not change" ), Actor->GetActorScale3D(), FVector( 2., 3., 1. ), 0.001f );

    return true;
}

//---
// Play, Pause
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAPlayCalledWhilePlayingKeepsPlayingTest, "Odyssey.Epos.SequenceEditor.EposLibrary.Play.KeepsPlayingWhenCalledWhilePlaying", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAPlayCalledWhilePlayingKeepsPlayingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryACoreShotSequencer ShotSequencer;
    if( !ShotSequencer.IsBuilt() )
    {
        AddError( EposLibraryACoreSequencerNotCurrentMessage );
        return true;
    }
    // With the clean playback mode, a playing Sequencer puts the level viewports in game view
    if( !FTestSpawningSequencer::SetSetting( TEXT( "bCleanPlaybackMode" ), TEXT( "false" ) ) )
    {
        AddError( EposLibraryACoreCleanPlaybackNotDisabledMessage );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::Play();

    // Without it, the test would pass with a library which never plays
    if( ShotSequencer.TestSequencer.Sequencer->GetPlaybackStatus() != EMovieScenePlayerStatus::Playing )
    {
        AddError( TEXT( "The Sequencer does not play after a first call of the library: the test cannot check a second call" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::Play();

    TestTrue( TEXT( "The Sequencer still plays when the library is asked to play while it plays" ), ShotSequencer.TestSequencer.Sequencer->GetPlaybackStatus() == EMovieScenePlayerStatus::Playing );

    ShotSequencer.TestSequencer.Sequencer->Pause();

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAPauseStopsThePlaybackTest, "Odyssey.Epos.SequenceEditor.EposLibrary.Pause.StopsThePlayingSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAPauseStopsThePlaybackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryACoreShotSequencer ShotSequencer;
    if( !ShotSequencer.IsBuilt() )
    {
        AddError( EposLibraryACoreSequencerNotCurrentMessage );
        return true;
    }
    // With the clean playback mode, a playing Sequencer puts the level viewports in game view
    if( !FTestSpawningSequencer::SetSetting( TEXT( "bCleanPlaybackMode" ), TEXT( "false" ) ) )
    {
        AddError( EposLibraryACoreCleanPlaybackNotDisabledMessage );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::Play();

    // Without it, the test would pass with a library which pauses nothing
    if( ShotSequencer.TestSequencer.Sequencer->GetPlaybackStatus() != EMovieScenePlayerStatus::Playing )
    {
        AddError( TEXT( "The Sequencer does not play after the library is asked to play: the test cannot check the pause" ) );
        ShotSequencer.TestSequencer.Sequencer->Pause();
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::Pause();

    TestTrue( TEXT( "The playing Sequencer is stopped once the library is asked to pause" ), ShotSequencer.TestSequencer.Sequencer->GetPlaybackStatus() == EMovieScenePlayerStatus::Stopped );

    // Does nothing more when the library paused; stops the playback when it did not
    ShotSequencer.TestSequencer.Sequencer->Pause();

    return true;
}

//---
// SetCurrentTime, GetCurrentTime
//
// The test sequences have 1000 ticks per displayed frame.
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryASetCurrentTimeMovesTheTimeToTheDisplayedFrameTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetCurrentTime.MovesTheTimeToTheDisplayedFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryASetCurrentTimeMovesTheTimeToTheDisplayedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryACoreShotSequencer ShotSequencer;
    if( !ShotSequencer.IsBuilt() )
    {
        AddError( EposLibraryACoreSequencerNotCurrentMessage );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SetCurrentTime( 12 );

    TestEqual( TEXT( "The time of the Sequencer is on the tick 12000 once the library set the displayed frame 12" ), ShotSequencer.GetGlobalTicks(), 12000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryASetCurrentTimeCountsFromTheStartOfTheRootTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetCurrentTime.CountsTheFrameFromTheStartOfTheRootBoardWhileAShotIsFocused", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryASetCurrentTimeCountsFromTheStartOfTheRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 1 );
    if( !FocusEposLibraryACoreSideShot( Hierarchy ) )
    {
        AddError( EposLibraryACoreSideShotNotFocusedMessage );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SetCurrentTime( 30 );

    TestEqual( TEXT( "The time of the Sequencer is on the tick 30000 of the root board once the library set the frame 30 while the second shot is focused" ), GetEposLibraryACoreGlobalTicks( Hierarchy ), 30000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryASetCurrentTimeOnTheCurrentFrameEvaluatesAgainTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetCurrentTime.EvaluatesAgainWhenGivenTheCurrentFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryASetCurrentTimeOnTheCurrentFrameEvaluatesAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // Declared before the Sequencer: the Sequencer, which may still evaluate when its fixture is destroyed, is destroyed first
    int32 EvaluationCount = 0;

    // Each evaluation of a stopped Sequencer with nothing selected empties the selection of the editor: it is restored once the Sequencer is closed
    FTestEditorWorldScope WorldScope;
    FTestEposLibraryACoreShotSequencer ShotSequencer;
    if( !ShotSequencer.IsBuilt() )
    {
        AddError( EposLibraryACoreSequencerNotCurrentMessage );
        return true;
    }
    ISequencer& Sequencer = *ShotSequencer.TestSequencer.Sequencer;
    ShotSequencer.SetGlobalTicks( 12000 );
    // Without it, the library would move the time, which evaluates too
    if( Sequencer.GetGlobalTime().Time != FFrameTime( FFrameNumber( 12000 ) ) )
    {
        AddError( EposLibraryACoreTimeNotSetMessage );
        return true;
    }
    // The Sequencer tells that its time changed each time it evaluates, and does not evaluate when it is given the time it is on
    const FDelegateHandle EvaluationHandle = Sequencer.OnGlobalTimeChanged().AddLambda( [&EvaluationCount]() { ++EvaluationCount; } );

    UEposSequenceEditorBlueprintLibrary::SetCurrentTime( 12 );

    Sequencer.OnGlobalTimeChanged().Remove( EvaluationHandle );

    TestEqual( TEXT( "The Sequencer evaluates once when the library sets the displayed frame 12 while the time is on the tick 12000" ), EvaluationCount, 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAGetCurrentTimeGivesTheDisplayedFrameHoldingTheTimeTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetCurrentTime.GivesTheDisplayedFrameHoldingTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAGetCurrentTimeGivesTheDisplayedFrameHoldingTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryACoreShotSequencer ShotSequencer;
    if( !ShotSequencer.IsBuilt() )
    {
        AddError( EposLibraryACoreSequencerNotCurrentMessage );
        return true;
    }
    // In the middle of the displayed frame 12, which spans the ticks [12000, 13000)
    ShotSequencer.SetGlobalTicks( 12500 );

    TestEqual( TEXT( "The current frame is 12 while the time of the Sequencer is on the tick 12500" ), UEposSequenceEditorBlueprintLibrary::GetCurrentTime(), 12 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAGetCurrentTimeCountsFromTheStartOfTheRootTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetCurrentTime.CountsTheFrameFromTheStartOfTheRootBoardWhileAShotIsFocused", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAGetCurrentTimeCountsFromTheStartOfTheRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 1 );
    if( !FocusEposLibraryACoreSideShot( Hierarchy ) )
    {
        AddError( EposLibraryACoreSideShotNotFocusedMessage );
        return true;
    }
    Hierarchy.GetSequencer()->SetGlobalTime( FFrameTime( FrameToTick( 30 ) ) );

    TestEqual( TEXT( "The current frame is 30 while the time is on the frame 30 of the root board and the second shot is focused" ), UEposSequenceEditorBlueprintLibrary::GetCurrentTime(), 30 );

    return true;
}

//---
// SetCurrentLocalTime, GetCurrentLocalTime
//
// The root board plays the focused shot over its frames [24, 48), from the frame 0 of the shot: the frame N of the shot is the frame 24 + N of the board.
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryASetCurrentLocalTimeCountsFromTheStartOfTheFocusedShotTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetCurrentLocalTime.CountsTheFrameFromTheStartOfTheFocusedShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryASetCurrentLocalTimeCountsFromTheStartOfTheFocusedShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 1 );
    if( !FocusEposLibraryACoreSideShot( Hierarchy ) )
    {
        AddError( EposLibraryACoreSideShotNotFocusedMessage );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SetCurrentLocalTime( 5 );

    // Frame 5 of the shot = frame 24 + 5 = 29 of the root board
    TestEqual( TEXT( "The time of the Sequencer is on the tick 29000 of the root board once the library set the frame 5 of the focused shot" ), GetEposLibraryACoreGlobalTicks( Hierarchy ), 29000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryASetCurrentLocalTimeOnTheCurrentFrameEvaluatesAgainTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetCurrentLocalTime.EvaluatesAgainWhenGivenTheCurrentFrameOfTheFocusedShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryASetCurrentLocalTimeOnTheCurrentFrameEvaluatesAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // Declared before the Sequencer: the Sequencer, which may still evaluate when its fixture is destroyed, is destroyed first
    int32 EvaluationCount = 0;

    // Each evaluation of a stopped Sequencer with nothing selected empties the selection of the editor: it is restored once the Sequencer is closed
    FTestEditorWorldScope WorldScope;
    FTestBoardHierarchy Hierarchy( 1 );
    if( !FocusEposLibraryACoreSideShot( Hierarchy ) )
    {
        AddError( EposLibraryACoreSideShotNotFocusedMessage );
        return true;
    }
    ISequencer& Sequencer = *Hierarchy.GetSequencer();
    // Frame 29 of the root board = frame 29 - 24 = 5 of the shot = tick 5000 of the shot
    Sequencer.SetGlobalTime( FFrameTime( FrameToTick( 29 ) ) );
    // Without it, the library would move the time, which evaluates too
    if( Sequencer.GetLocalTime().Time != FFrameTime( FFrameNumber( 5000 ) ) )
    {
        AddError( EposLibraryACoreTimeNotSetMessage );
        return true;
    }
    // The Sequencer tells that its time changed each time it evaluates, and does not evaluate when it is given the time it is on
    const FDelegateHandle EvaluationHandle = Sequencer.OnGlobalTimeChanged().AddLambda( [&EvaluationCount]() { ++EvaluationCount; } );

    UEposSequenceEditorBlueprintLibrary::SetCurrentLocalTime( 5 );

    Sequencer.OnGlobalTimeChanged().Remove( EvaluationHandle );

    TestEqual( TEXT( "The Sequencer evaluates once when the library sets the frame 5 of the focused shot while the time is on the tick 5000 of this shot" ), EvaluationCount, 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAGetCurrentLocalTimeCountsFromTheStartOfTheFocusedShotTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetCurrentLocalTime.CountsTheFrameFromTheStartOfTheFocusedShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAGetCurrentLocalTimeCountsFromTheStartOfTheFocusedShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 1 );
    if( !FocusEposLibraryACoreSideShot( Hierarchy ) )
    {
        AddError( EposLibraryACoreSideShotNotFocusedMessage );
        return true;
    }
    // In the middle of the frame 30 of the root board
    Hierarchy.GetSequencer()->SetGlobalTime( FFrameTime( FFrameNumber( 30500 ) ) );

    // Frame 30 of the root board = frame 30 - 24 = 6 of the shot
    TestEqual( TEXT( "The current frame in the focused shot is 6 while the time is on the tick 30500 of the root board" ), UEposSequenceEditorBlueprintLibrary::GetCurrentLocalTime(), 6 );

    return true;
}

//---
// SetGlobalPosition
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryASetGlobalPositionInDisplayedFramesTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetGlobalPosition.MovesTheTimeToTheFrameGivenInDisplayedFrames", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryASetGlobalPositionInDisplayedFramesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryACoreShotSequencer ShotSequencer;
    if( !ShotSequencer.IsBuilt() )
    {
        AddError( EposLibraryACoreSequencerNotCurrentMessage );
        return true;
    }
    FMovieSceneSequencePlaybackParams Position;
    Position.PositionType = EMovieScenePositionType::Frame;
    Position.Frame = FFrameTime( FFrameNumber( 12 ) );

    UEposSequenceEditorBlueprintLibrary::SetGlobalPosition( Position, EMovieSceneTimeUnit::DisplayRate );

    TestEqual( TEXT( "The time of the Sequencer is on the tick 12000 once the library set the frame 12 given in displayed frames" ), ShotSequencer.GetGlobalTicks(), 12000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryASetGlobalPositionInTicksTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetGlobalPosition.MovesTheTimeToTheFrameGivenInTicks", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryASetGlobalPositionInTicksTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryACoreShotSequencer ShotSequencer;
    if( !ShotSequencer.IsBuilt() )
    {
        AddError( EposLibraryACoreSequencerNotCurrentMessage );
        return true;
    }
    FMovieSceneSequencePlaybackParams Position;
    Position.PositionType = EMovieScenePositionType::Frame;
    Position.Frame = FFrameTime( FFrameNumber( 7000 ) );

    UEposSequenceEditorBlueprintLibrary::SetGlobalPosition( Position, EMovieSceneTimeUnit::TickResolution );

    TestEqual( TEXT( "The time of the Sequencer is on the tick 7000 once the library set the frame 7000 given in ticks" ), ShotSequencer.GetGlobalTicks(), 7000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryASetGlobalPositionInSecondsTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetGlobalPosition.MovesTheTimeToThePositionGivenInSeconds", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryASetGlobalPositionInSecondsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryACoreShotSequencer ShotSequencer;
    if( !ShotSequencer.IsBuilt() )
    {
        AddError( EposLibraryACoreSequencerNotCurrentMessage );
        return true;
    }
    // The frame of the position is not the one asked: only its time is to be read
    FMovieSceneSequencePlaybackParams Position;
    Position.PositionType = EMovieScenePositionType::Time;
    Position.Time = 0.5f;
    Position.Frame = FFrameTime( FFrameNumber( 3 ) );

    UEposSequenceEditorBlueprintLibrary::SetGlobalPosition( Position, EMovieSceneTimeUnit::DisplayRate );

    // 0.5 second at 24 displayed frames per second = frame 12 = tick 12000
    TestEqual( TEXT( "The time of the Sequencer is on the tick 12000 once the library set the position of half a second" ), ShotSequencer.GetGlobalTicks(), 12000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryASetGlobalPositionOnTheCurrentPositionEvaluatesAgainTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetGlobalPosition.EvaluatesAgainWhenGivenTheCurrentPosition", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryASetGlobalPositionOnTheCurrentPositionEvaluatesAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // Declared before the Sequencer: the Sequencer, which may still evaluate when its fixture is destroyed, is destroyed first
    int32 EvaluationCount = 0;

    // Each evaluation of a stopped Sequencer with nothing selected empties the selection of the editor: it is restored once the Sequencer is closed
    FTestEditorWorldScope WorldScope;
    FTestEposLibraryACoreShotSequencer ShotSequencer;
    if( !ShotSequencer.IsBuilt() )
    {
        AddError( EposLibraryACoreSequencerNotCurrentMessage );
        return true;
    }
    ISequencer& Sequencer = *ShotSequencer.TestSequencer.Sequencer;
    ShotSequencer.SetGlobalTicks( 12000 );
    // Without it, the library would move the time, which evaluates too
    if( Sequencer.GetGlobalTime().Time != FFrameTime( FFrameNumber( 12000 ) ) )
    {
        AddError( EposLibraryACoreTimeNotSetMessage );
        return true;
    }
    FMovieSceneSequencePlaybackParams Position;
    Position.PositionType = EMovieScenePositionType::Frame;
    Position.Frame = FFrameTime( FFrameNumber( 12 ) );
    // The Sequencer tells that its time changed each time it evaluates, and does not evaluate when it is given the time it is on
    const FDelegateHandle EvaluationHandle = Sequencer.OnGlobalTimeChanged().AddLambda( [&EvaluationCount]() { ++EvaluationCount; } );

    UEposSequenceEditorBlueprintLibrary::SetGlobalPosition( Position, EMovieSceneTimeUnit::DisplayRate );

    Sequencer.OnGlobalTimeChanged().Remove( EvaluationHandle );

    TestEqual( TEXT( "The Sequencer evaluates once when the library sets the frame 12 given in displayed frames while the time is on the tick 12000" ), EvaluationCount, 1 );

    return true;
}

//---
// GetGlobalPosition
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAGetGlobalPositionInDisplayedFramesKeepsThePartOfFrameTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetGlobalPosition.GivesTheFrameWithItsPartOfFrameInDisplayedFrames", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAGetGlobalPositionInDisplayedFramesKeepsThePartOfFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryACoreShotSequencer ShotSequencer;
    if( !ShotSequencer.IsBuilt() )
    {
        AddError( EposLibraryACoreSequencerNotCurrentMessage );
        return true;
    }
    ShotSequencer.SetGlobalTicks( 12500 );

    const FMovieSceneSequencePlaybackParams Position = UEposSequenceEditorBlueprintLibrary::GetGlobalPosition( EMovieSceneTimeUnit::DisplayRate );

    // Tick 12500 with 1000 ticks per displayed frame = frame 12 and a half
    TestEqual( TEXT( "The frame of the current position in displayed frames is 12 while the time is on the tick 12500" ), Position.Frame.GetFrame().Value, 12 );
    TestEqual( TEXT( "The part of frame of the current position in displayed frames is a half while the time is on the tick 12500" ), Position.Frame.GetSubFrame(), 0.5f, 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAGetGlobalPositionInTicksGivesTheTickTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetGlobalPosition.GivesTheTickInTicks", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAGetGlobalPositionInTicksGivesTheTickTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryACoreShotSequencer ShotSequencer;
    if( !ShotSequencer.IsBuilt() )
    {
        AddError( EposLibraryACoreSequencerNotCurrentMessage );
        return true;
    }
    ShotSequencer.SetGlobalTicks( 12500 );

    const FMovieSceneSequencePlaybackParams Position = UEposSequenceEditorBlueprintLibrary::GetGlobalPosition( EMovieSceneTimeUnit::TickResolution );

    TestEqual( TEXT( "The frame of the current position in ticks is 12500 while the time is on the tick 12500" ), Position.Frame.GetFrame().Value, 12500 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryAGetGlobalPositionGivesTheTimeInSecondsTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetGlobalPosition.GivesTheTimeInSeconds", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryAGetGlobalPositionGivesTheTimeInSecondsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryACoreShotSequencer ShotSequencer;
    if( !ShotSequencer.IsBuilt() )
    {
        AddError( EposLibraryACoreSequencerNotCurrentMessage );
        return true;
    }
    ShotSequencer.SetGlobalTicks( 12000 );

    const FMovieSceneSequencePlaybackParams Position = UEposSequenceEditorBlueprintLibrary::GetGlobalPosition( EMovieSceneTimeUnit::DisplayRate );

    // Tick 12000 at 24000 ticks per second = 0.5 second
    TestEqual( TEXT( "The time of the current position is half a second while the time is on the tick 12000" ), Position.Time, 0.5f, 0.0001f );

    return true;
}

PRAGMA_ENABLE_DEPRECATION_WARNINGS

#endif // WITH_DEV_AUTOMATION_TESTS
