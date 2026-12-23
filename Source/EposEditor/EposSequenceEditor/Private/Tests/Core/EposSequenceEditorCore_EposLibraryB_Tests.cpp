// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include <limits>

#include "CineCameraActor.h"
#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "Delegates/IDelegateInstance.h"
#include "GameFramework/Actor.h"
#include "HAL/Platform.h"
#include "ISequencer.h"
#include "Internationalization/Text.h"
#include "Logging/LogVerbosity.h"
#include "Math/Range.h"
#include "Misc/AutomationTest.h"
#include "Misc/CoreMisc.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameTime.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneBindingProxy.h"
#include "MovieSceneFolder.h"
#include "MovieSceneMarkedFrame.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequencePlayer.h"
#include "MovieSceneTimeUnit.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieScene3DTransformSection.h"
#include "Sections/MovieSceneSubSection.h"
#include "SequencerCurveEditorObject.h"
#include "SequencerSettings.h"
#include "Templates/UniquePtr.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "UObject/NameTypes.h"

#include "EposSequenceEditorBlueprintLibrary.h"
#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Functions of UEposSequenceEditorBlueprintLibrary covered here, in the order of their declaration: from SetLocalPosition to ForceUpdate.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-067: the selected keys of a channel of the same name in another section given by GetSelectedKeys;
// - EPOS-BUG-068: SelectKeys on a Sequencer whose root model stores no section model;
// - EPOS-BUG-069: GetPlaybackStartPosition and GetPlaybackEndPosition on a Sequencer without focused sequence;
// - new suspected bug, not yet in the document (no id yet): RefreshCurrentEposSequence is documented as refreshing the Sequencer on the next tick,
//   but it notifies a change of unknown kind, which makes the Sequencer refresh at once: the kind of change it notifies is not asserted.
//
// HasChannelNamed, the function of the .cpp which tells SelectChannels whether a name is a channel of a section, is also covered here,
// through its wrapper CallHasChannelNamed.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * A shot played by a Sequencer of the kind FTestSpawningSequencer, holding what the selection functions of the library select:
 *
 *   Shot (48 frames):
 *     - the binding of FirstCamera, at the root;
 *     - Folder, a root folder holding the binding of SecondCamera;
 *     - SecondFolder, an empty root folder;
 *     - a single camera cut track with one section over [0, 48), showing FirstCamera;
 *     - 3 marked frames, on the frames 5, 10 and 15: their indices are 0, 1 and 2.
 *
 * OtherShot is not played by the Sequencer: its camera cut track, its section, its folder and its binding belong to another sequence than the focused one.
 * Everything is added before the Sequencer is opened.
 */
struct FTestEposLibraryBSelectionShot
{
    FTestEposLibraryBSelectionShot()
    {
        Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
        OtherShot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );

        ACineCameraActor* FirstCamera = SpawnTestCineCamera( Actors );
        ACineCameraActor* SecondCamera = SpawnTestCineCamera( Actors );
        if( !FirstCamera || !SecondCamera )
        {
            return;
        }

        UMovieScene* MovieScene = Shot->GetMovieScene();
        FirstGuid = PossessTestActor( *Shot, *FirstCamera );
        SecondGuid = PossessTestActor( *Shot, *SecondCamera );
        CameraCutSection = AddTestSingleCameraCut( *Shot, FirstGuid );
        CameraCutTrack = MovieScene->GetCameraCutTrack();

        Folder = AddFolder( *MovieScene, TEXT( "FirstTestFolder" ) );
        Folder->AddChildObjectBinding( SecondGuid );
        SecondFolder = AddFolder( *MovieScene, TEXT( "SecondTestFolder" ) );

        MovieScene->AddMarkedFrame( FMovieSceneMarkedFrame( FrameToTick( 5 ) ) );
        MovieScene->AddMarkedFrame( FMovieSceneMarkedFrame( FrameToTick( 10 ) ) );
        MovieScene->AddMarkedFrame( FMovieSceneMarkedFrame( FrameToTick( 15 ) ) );

        UMovieScene* OtherMovieScene = OtherShot->GetMovieScene();
        OtherGuid = OtherMovieScene->AddPossessable( TEXT( "OtherBinding" ), AActor::StaticClass() );
        OtherCameraCutSection = AddTestSingleCameraCut( *OtherShot, OtherGuid );
        OtherCameraCutTrack = OtherMovieScene->GetCameraCutTrack();
        OtherFolder = AddFolder( *OtherMovieScene, TEXT( "OtherTestFolder" ) );

        if( !CameraCutSection || !CameraCutTrack || !OtherCameraCutSection || !OtherCameraCutTrack )
        {
            return;
        }

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Shot );
    }

    FTestEposLibraryBSelectionShot( const FTestEposLibraryBSelectionShot& ) = delete;
    FTestEposLibraryBSelectionShot& operator=( const FTestEposLibraryBSelectionShot& ) = delete;

    /** Return whether the content of the shots is created and the Sequencer is opened on Shot, with its 3 marked frames. */
    bool IsBuilt() const
    {
        return TestSequencer.IsValid() && TestSequencer->Sequencer.IsValid() && TestSequencer->Sequencer->GetFocusedMovieSceneSequence() == Shot && Shot->GetMovieScene()->GetMarkedFrames().Num() == 3;
    }

    /** Return the binding of FirstCamera, as the library takes it. */
    FMovieSceneBindingProxy GetFirstBinding() const
    {
        return FMovieSceneBindingProxy( FirstGuid, Shot );
    }

    /** Return the binding of SecondCamera, held by Folder, as the library takes it. */
    FMovieSceneBindingProxy GetSecondBinding() const
    {
        return FMovieSceneBindingProxy( SecondGuid, Shot );
    }

private:
    /** Add a root folder to a movie scene. */
    static UMovieSceneFolder* AddFolder( UMovieScene& MovieScene, const TCHAR* Name )
    {
        UMovieSceneFolder* NewFolder = NewObject<UMovieSceneFolder>( &MovieScene, NAME_None, RF_Transactional );
        NewFolder->SetFolderName( Name );
        MovieScene.AddRootFolder( NewFolder );

        return NewFolder;
    }

public:
    FTestSequences Sequences;
    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;

    /** The shot the Sequencer is opened on. */
    UShotSequence* Shot = nullptr;

    /** A shot the Sequencer does not play. */
    UShotSequence* OtherShot = nullptr;

    /** The binding of the first camera in Shot, at the root. */
    FGuid FirstGuid;

    /** The binding of the second camera in Shot, held by Folder. */
    FGuid SecondGuid;

    /** The binding of OtherShot. */
    FGuid OtherGuid;

    /** The camera cut track of Shot, or null if it is not created. */
    UMovieSceneTrack* CameraCutTrack = nullptr;

    /** The section of the camera cut track of Shot, over [0, 48), or null if it is not created. */
    UMovieSceneSingleCameraCutSection* CameraCutSection = nullptr;

    /** The root folder of Shot holding the binding of the second camera. */
    UMovieSceneFolder* Folder = nullptr;

    /** The empty root folder of Shot. */
    UMovieSceneFolder* SecondFolder = nullptr;

    /** The camera cut track of OtherShot, or null if it is not created. */
    UMovieSceneTrack* OtherCameraCutTrack = nullptr;

    /** The section of the camera cut track of OtherShot, or null if it is not created. */
    UMovieSceneSingleCameraCutSection* OtherCameraCutSection = nullptr;

    /** The root folder of OtherShot. */
    UMovieSceneFolder* OtherFolder = nullptr;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

/**
 * Focus the side shot of a hierarchy of one board: the root board plays it over its frames [24, 48),
 * so the frame N of the focused shot is the frame 24 + N of the root board.
 *
 * @return  Whether the hierarchy is built and the side shot is the focused sequence.
 */
static bool
FocusEposLibraryBSideShot( FTestBoardHierarchy& Hierarchy )
{
    return Hierarchy.IsBuilt() && Hierarchy.TestSequencer->Focus( *Hierarchy.SideShotSection );
}

/** Return the time of the root sequence of a Sequencer, in ticks. */
static int32
GetEposLibraryBGlobalTick( ISequencer& Sequencer )
{
    return Sequencer.GetGlobalTime().Time.GetFrame().Value;
}

/** Return the indices of the marked frames the library gives as selected, sorted: the selection keeps no order. */
static TArray<int32>
GetEposLibraryBSelectedMarkedFrames()
{
    TArray<int32> MarkedFrames = UEposSequenceEditorBlueprintLibrary::GetSelectedMarkedFrames();
    MarkedFrames.Sort();

    return MarkedFrames;
}

/**
 * Keeps the errors raised to the scripts (FFrame::KismetExecutionMessage) while it exists, instead of the log.
 *
 * The Blueprint libraries report a refused call that way when no script is running, which is the case of a test.
 */
struct FTestEposLibraryBScriptErrors
{
    FTestEposLibraryBScriptErrors()
        : Handler( [this]( ELogVerbosity::Type Verbosity, const TCHAR* Message, const TCHAR* StackMessage )
                   {
                       if( Verbosity == ELogVerbosity::Error )
                       {
                           Errors.Add( Message );
                       }
                   } )
    {
    }

    FTestEposLibraryBScriptErrors( const FTestEposLibraryBScriptErrors& ) = delete;
    FTestEposLibraryBScriptErrors& operator=( const FTestEposLibraryBScriptErrors& ) = delete;

    /** The message of each error raised since the fixture was created. */
    TArray<FString> Errors;

private:
    /** Takes the errors of the scripts of this thread, and gives them back to the previous handler on destruction. */
    FScopedScriptExceptionHandler Handler;
};

/**
 * Check that the call under test raised one error to the scripts, with the given message.
 *
 * @param Test          The running test.
 * @param ScriptErrors  The errors kept since before the call under test.
 * @param Message       The whole message expected.
 */
static void
TestEposLibraryBScriptError( FAutomationTestBase& Test, const FTestEposLibraryBScriptErrors& ScriptErrors, const TCHAR* Message )
{
    if( Test.TestEqual( TEXT( "1 error is raised to the script by the refused call" ), ScriptErrors.Errors.Num(), 1 ) )
    {
        Test.TestEqual( TEXT( "The error raised to the script by the refused call tells why it is refused" ), ScriptErrors.Errors[0], FString( Message ) );
    }
}

/**
 * A shot played by a Sequencer of the kind FTestSpawningSequencer, holding channels for the functions of the library which take a channel:
 *
 *   Shot (48 frames):
 *     - the binding of a camera, with a transform track displayed as "TestTransformTrack";
 *     - one section without start nor end in this track, with all the channels of a transform section:
 *         - the channels of the location, of the rotation and of the scale, each in the node of its group: "Location.X" is in the node of the location;
 *         - the channel "Weight", which has no group: it is directly in the node of the track.
 *
 * OtherShot is not played by the Sequencer: it holds the same track and the same section, which belong to another sequence than the focused one.
 * Everything is added before the Sequencer is opened.
 */
struct FTestEposLibraryBChannelShot
{
    FTestEposLibraryBChannelShot()
    {
        Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
        OtherShot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );

        ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
        if( !Camera )
        {
            return;
        }

        const FGuid Guid = PossessTestActor( *Shot, *Camera );
        TransformSection = AddTransformSection( *Shot->GetMovieScene(), Guid );

        UMovieScene* OtherMovieScene = OtherShot->GetMovieScene();
        const FGuid OtherGuid = OtherMovieScene->AddPossessable( TEXT( "OtherBinding" ), AActor::StaticClass() );
        OtherTransformSection = AddTransformSection( *OtherMovieScene, OtherGuid );

        if( !TransformSection || !OtherTransformSection )
        {
            return;
        }

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Shot );
    }

    FTestEposLibraryBChannelShot( const FTestEposLibraryBChannelShot& ) = delete;
    FTestEposLibraryBChannelShot& operator=( const FTestEposLibraryBChannelShot& ) = delete;

    /** Return whether the transform sections of the two shots are created and the Sequencer is opened on Shot. */
    bool IsBuilt() const
    {
        return TestSequencer.IsValid() && TestSequencer->Sequencer.IsValid() && TestSequencer->Sequencer->GetFocusedMovieSceneSequence() == Shot;
    }

private:
    /**
     * Give to a binding a transform track displayed as "TestTransformTrack", with one section without start nor end holding all the channels, the weight included.
     *
     * @return  The section, or null if it is not created.
     */
    static UMovieScene3DTransformSection* AddTransformSection( UMovieScene& MovieScene, const FGuid& Guid )
    {
        UMovieScene3DTransformTrack* Track = MovieScene.AddTrack<UMovieScene3DTransformTrack>( Guid );
        if( !Track )
        {
            return nullptr;
        }

        Track->SetDisplayName( FText::FromString( TEXT( "TestTransformTrack" ) ) );

        UMovieScene3DTransformSection* Section = Cast<UMovieScene3DTransformSection>( Track->CreateNewSection() );
        if( !Section )
        {
            return nullptr;
        }

        // The weight is not one of the channels of a new section: it is the only channel put directly in the node of the track
        Section->SetMask( FMovieSceneTransformMask( EMovieSceneTransformChannel::All ) );
        Section->SetRange( TRange<FFrameNumber>::All() );
        Track->AddSection( *Section );

        return Section;
    }

public:
    FTestSequences Sequences;
    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;

    /** The shot the Sequencer is opened on. */
    UShotSequence* Shot = nullptr;

    /** A shot the Sequencer does not play. */
    UShotSequence* OtherShot = nullptr;

    /** The section of the transform track of Shot, or null if it is not created. */
    UMovieScene3DTransformSection* TransformSection = nullptr;

    /** The section of the transform track of OtherShot, or null if it is not created. */
    UMovieScene3DTransformSection* OtherTransformSection = nullptr;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSetLocalPositionGoesToADisplayedFrameOfTheFocusedSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetLocalPositionGoesToADisplayedFrameOfTheFocusedSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSetLocalPositionGoesToADisplayedFrameOfTheFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 1 );
    if( !FocusEposLibraryBSideShot( Hierarchy ) )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s), or its side shot is not focused: the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    FMovieSceneSequencePlaybackParams Position;
    Position.Frame = FFrameTime( 5 );
    UEposSequenceEditorBlueprintLibrary::SetLocalPosition( Position );

    TestEqual( TEXT( "The time of the root board is on its frame 29 (24 + 5), in ticks, once the local position is set to the frame 5 of the shot focused over [24, 48)" ), GetEposLibraryBGlobalTick( *Hierarchy.GetSequencer() ), 29000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSetLocalPositionTakesAFrameInTicksAsItIsTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetLocalPositionTakesAFrameInTicksAsItIs", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSetLocalPositionTakesAFrameInTicksAsItIsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 1 );
    if( !FocusEposLibraryBSideShot( Hierarchy ) )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s), or its side shot is not focused: the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    FMovieSceneSequencePlaybackParams Position;
    Position.Frame = FFrameTime( 7000 );
    UEposSequenceEditorBlueprintLibrary::SetLocalPosition( Position, EMovieSceneTimeUnit::TickResolution );

    TestEqual( TEXT( "The time of the root board is on its tick 31000 (24000 + 7000) once the local position is set to the tick 7000 of the shot focused over [24, 48)" ), GetEposLibraryBGlobalTick( *Hierarchy.GetSequencer() ), 31000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSetLocalPositionGoesToATimeInSecondsTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetLocalPositionGoesToATimeInSeconds", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSetLocalPositionGoesToATimeInSecondsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 1 );
    if( !FocusEposLibraryBSideShot( Hierarchy ) )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s), or its side shot is not focused: the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    FMovieSceneSequencePlaybackParams Position;
    Position.PositionType = EMovieScenePositionType::Time;
    Position.Time = 0.5f;
    UEposSequenceEditorBlueprintLibrary::SetLocalPosition( Position );

    TestEqual( TEXT( "The time of the root board is on its frame 36 (24 + 12), in ticks, once the local position is set to 0.5 second (12 frames at 24 frames per second) of the shot focused over [24, 48)" ), GetEposLibraryBGlobalTick( *Hierarchy.GetSequencer() ), 36000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSetLocalPositionGoesToAMarkedFrameOfTheFocusedSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetLocalPositionGoesToAMarkedFrameOfTheFocusedSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSetLocalPositionGoesToAMarkedFrameOfTheFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 1 );
    if( !FocusEposLibraryBSideShot( Hierarchy ) )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s), or its side shot is not focused: the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    FMovieSceneMarkedFrame MarkedFrame( FrameToTick( 9 ) );
    MarkedFrame.Label = TEXT( "TestMark" );
    Hierarchy.SideShot->GetMovieScene()->AddMarkedFrame( MarkedFrame );

    FMovieSceneSequencePlaybackParams Position;
    Position.PositionType = EMovieScenePositionType::MarkedFrame;
    Position.MarkedFrame = TEXT( "TestMark" );
    UEposSequenceEditorBlueprintLibrary::SetLocalPosition( Position );

    TestEqual( TEXT( "The time of the root board is on its frame 33 (24 + 9), in ticks, once the local position is set to the marked frame put on the frame 9 of the shot focused over [24, 48)" ), GetEposLibraryBGlobalTick( *Hierarchy.GetSequencer() ), 33000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBGetLocalPositionGivesTheDisplayedFrameOfTheFocusedSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetLocalPositionGivesTheDisplayedFrameOfTheFocusedSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBGetLocalPositionGivesTheDisplayedFrameOfTheFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 1 );
    if( !FocusEposLibraryBSideShot( Hierarchy ) )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s), or its side shot is not focused: the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    Hierarchy.GetSequencer()->SetGlobalTime( FFrameTime( FrameToTick( 30 ) ) );

    const FMovieSceneSequencePlaybackParams Position = UEposSequenceEditorBlueprintLibrary::GetLocalPosition();

    TestEqual( TEXT( "The local position is the frame 6 (30 - 24) of the shot focused over [24, 48) while the time of the root board is on its frame 30" ), Position.Frame.AsDecimal(), 6. );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBGetLocalPositionGivesTheFrameInTicksWhenAskedTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetLocalPositionGivesTheFrameInTicksWhenAsked", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBGetLocalPositionGivesTheFrameInTicksWhenAskedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 1 );
    if( !FocusEposLibraryBSideShot( Hierarchy ) )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s), or its side shot is not focused: the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    Hierarchy.GetSequencer()->SetGlobalTime( FFrameTime( FrameToTick( 30 ) ) );

    const FMovieSceneSequencePlaybackParams Position = UEposSequenceEditorBlueprintLibrary::GetLocalPosition( EMovieSceneTimeUnit::TickResolution );

    TestEqual( TEXT( "The local position asked in ticks is the tick 6000 (30000 - 24000) of the shot focused over [24, 48) while the time of the root board is on its frame 30" ), Position.Frame.AsDecimal(), 6000. );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBGetLocalPositionGivesTheTimeInSecondsOfTheFocusedSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetLocalPositionGivesTheTimeInSecondsOfTheFocusedSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBGetLocalPositionGivesTheTimeInSecondsOfTheFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 1 );
    if( !FocusEposLibraryBSideShot( Hierarchy ) )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s), or its side shot is not focused: the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    Hierarchy.GetSequencer()->SetGlobalTime( FFrameTime( FrameToTick( 30 ) ) );

    const FMovieSceneSequencePlaybackParams Position = UEposSequenceEditorBlueprintLibrary::GetLocalPosition();

    TestEqual( TEXT( "The local position is 0.25 second (6 frames at 24 frames per second) in the shot focused over [24, 48) while the time of the root board is on its frame 30" ), Position.Time, 0.25f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSetPlaybackSpeedTakesANegativeSpeedTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetPlaybackSpeedTakesANegativeSpeed", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSetPlaybackSpeedTakesANegativeSpeedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    FTestSpawningSequencer TestSequencer( Sequences.CreateShot( ETestSequenceKind::Transient, 24 ) );

    UEposSequenceEditorBlueprintLibrary::SetPlaybackSpeed( -2.f );

    TestEqual( TEXT( "The playback speed of the Sequencer is -2 once set to -2, which plays in reverse" ), UEposSequenceEditorBlueprintLibrary::GetPlaybackSpeed(), -2.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSetPlaybackSpeedRefusesANullSpeedTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetPlaybackSpeedRefusesANullSpeed", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSetPlaybackSpeedRefusesANullSpeedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    FTestSpawningSequencer TestSequencer( Sequences.CreateShot( ETestSequenceKind::Transient, 24 ) );
    TestSequencer.Sequencer->SetPlaybackSpeed( 2.f );

    FTestEposLibraryBScriptErrors ScriptErrors;
    UEposSequenceEditorBlueprintLibrary::SetPlaybackSpeed( 0.f );

    TestEposLibraryBScriptError( *this, ScriptErrors, TEXT( "Playback speed must be non-zero and finite" ) );

    TestEqual( TEXT( "The playback speed of the Sequencer is still 2 once a null speed is refused" ), TestSequencer.Sequencer->GetPlaybackSpeed(), 2.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSetPlaybackSpeedRefusesAnInfiniteSpeedTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetPlaybackSpeedRefusesAnInfiniteSpeed", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSetPlaybackSpeedRefusesAnInfiniteSpeedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    FTestSpawningSequencer TestSequencer( Sequences.CreateShot( ETestSequenceKind::Transient, 24 ) );
    TestSequencer.Sequencer->SetPlaybackSpeed( 2.f );

    FTestEposLibraryBScriptErrors ScriptErrors;
    UEposSequenceEditorBlueprintLibrary::SetPlaybackSpeed( std::numeric_limits<float>::infinity() );

    TestEposLibraryBScriptError( *this, ScriptErrors, TEXT( "Playback speed must be non-zero and finite" ) );

    TestEqual( TEXT( "The playback speed of the Sequencer is still 2 once an infinite speed is refused" ), TestSequencer.Sequencer->GetPlaybackSpeed(), 2.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBGetLoopModeGivesTheLoopModeOfTheSettingsOfTheSequencerTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetLoopModeGivesTheLoopModeOfTheSettingsOfTheSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBGetLoopModeGivesTheLoopModeOfTheSettingsOfTheSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    FTestSpawningSequencer TestSequencer( Sequences.CreateShot( ETestSequenceKind::Transient, 24 ) );
    if( !FTestSpawningSequencer::SetSetting( TEXT( "LoopMode" ), TEXT( "SLM_Loop" ) ) )
    {
        AddError( TEXT( "The loop mode of the settings of the test Sequencer is not set: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The loop mode is the loop over the playback range while the settings of the Sequencer ask for it" ), UEposSequenceEditorBlueprintLibrary::GetLoopMode() == ESequencerLoopMode::SLM_Loop );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBGetPlaybackStartPositionGivesTheFirstDisplayedFrameOfThePlaybackRangeTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetPlaybackStartPositionGivesTheFirstDisplayedFrameOfThePlaybackRange", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBGetPlaybackStartPositionGivesTheFirstDisplayedFrameOfThePlaybackRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    Shot->GetMovieScene()->SetPlaybackRange( FramesToRange( 10, 34 ) );
    FTestSpawningSequencer TestSequencer( Shot );
    if( Shot->GetMovieScene()->GetPlaybackRange() != FramesToRange( 10, 34 ) )
    {
        AddError( TEXT( "The playback range of the test shot is not [10, 34) anymore once the Sequencer is opened: the test cannot run" ) );
        return true;
    }

    const FMovieSceneSequencePlaybackParams Position = UEposSequenceEditorBlueprintLibrary::GetPlaybackStartPosition();

    TestEqual( TEXT( "The playback start position of a shot whose playback range is [10, 34) is the frame 10" ), Position.Frame.AsDecimal(), 10. );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBGetPlaybackEndPositionGivesTheLastDisplayedFrameOfThePlaybackRangeTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetPlaybackEndPositionGivesTheLastDisplayedFrameOfThePlaybackRange", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBGetPlaybackEndPositionGivesTheLastDisplayedFrameOfThePlaybackRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    Shot->GetMovieScene()->SetPlaybackRange( FramesToRange( 10, 34 ) );
    FTestSpawningSequencer TestSequencer( Shot );
    if( Shot->GetMovieScene()->GetPlaybackRange() != FramesToRange( 10, 34 ) )
    {
        AddError( TEXT( "The playback range of the test shot is not [10, 34) anymore once the Sequencer is opened: the test cannot run" ) );
        return true;
    }

    const FMovieSceneSequencePlaybackParams Position = UEposSequenceEditorBlueprintLibrary::GetPlaybackEndPosition();

    TestEqual( TEXT( "The playback end position of a shot whose playback range is [10, 34) is the frame 33, the last one played" ), Position.Frame.AsDecimal(), 33. );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBGetPlaybackEndPositionInTicksIsOneDisplayedFrameBeforeTheEndTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetPlaybackEndPositionInTicksIsOneDisplayedFrameBeforeTheEnd", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBGetPlaybackEndPositionInTicksIsOneDisplayedFrameBeforeTheEndTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    Shot->GetMovieScene()->SetPlaybackRange( FramesToRange( 10, 34 ) );
    FTestSpawningSequencer TestSequencer( Shot );
    if( Shot->GetMovieScene()->GetPlaybackRange() != FramesToRange( 10, 34 ) )
    {
        AddError( TEXT( "The playback range of the test shot is not [10, 34) anymore once the Sequencer is opened: the test cannot run" ) );
        return true;
    }

    const FMovieSceneSequencePlaybackParams Position = UEposSequenceEditorBlueprintLibrary::GetPlaybackEndPosition( EMovieSceneTimeUnit::TickResolution );

    TestEqual( TEXT( "The playback end position asked in ticks, for a playback range ending at the tick 34000 with 1000 ticks per displayed frame, is the tick 33000" ), Position.Frame.AsDecimal(), 33000. );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBPlaybackGettersGiveTheirNeutralValuesWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.EposLibrary.PlaybackGettersGiveTheirNeutralValuesWithoutSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBPlaybackGettersGiveTheirNeutralValuesWithoutSequencerTest::RunTest( const FString& Parameters )
{
    if( UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().IsValid() )
    {
        AddError( TEXT( "A Sequencer is opened on an Epos sequence: the test cannot run" ) );
        return true;
    }

    TestEqual( TEXT( "The local position is the frame 0 without Sequencer" ), UEposSequenceEditorBlueprintLibrary::GetLocalPosition().Frame.AsDecimal(), 0. );
    TestEqual( TEXT( "The playback speed is 0 without Sequencer" ), UEposSequenceEditorBlueprintLibrary::GetPlaybackSpeed(), 0.f );
    TestTrue( TEXT( "The loop mode is no loop without Sequencer" ), UEposSequenceEditorBlueprintLibrary::GetLoopMode() == ESequencerLoopMode::SLM_NoLoop );
    TestEqual( TEXT( "The playback start position is the frame 0 without Sequencer" ), UEposSequenceEditorBlueprintLibrary::GetPlaybackStartPosition().Frame.AsDecimal(), 0. );
    TestEqual( TEXT( "The playback end position is the frame 0 without Sequencer" ), UEposSequenceEditorBlueprintLibrary::GetPlaybackEndPosition().Frame.AsDecimal(), 0. );
    TestFalse( TEXT( "Nothing is playing without Sequencer" ), UEposSequenceEditorBlueprintLibrary::IsPlaying() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectTracksSelectsATrackOfTheFocusedSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectTracksSelectsATrackOfTheFocusedSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectTracksSelectsATrackOfTheFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SelectTracks( { TestShot.CameraCutTrack } );

    const TArray<UMovieSceneTrack*> SelectedTracks = UEposSequenceEditorBlueprintLibrary::GetSelectedTracks();
    if( TestEqual( TEXT( "1 track is selected once the camera cut track of the focused shot is selected" ), SelectedTracks.Num(), 1 ) )
    {
        TestTrue( TEXT( "The selected track is the camera cut track of the focused shot" ), SelectedTracks[0] == TestShot.CameraCutTrack );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectTracksSelectsNothingWhenATrackIsOfAnotherSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectTracksSelectsNothingWhenATrackIsOfAnotherSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectTracksSelectsNothingWhenATrackIsOfAnotherSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    FTestEposLibraryBScriptErrors ScriptErrors;
    UEposSequenceEditorBlueprintLibrary::SelectTracks( { TestShot.CameraCutTrack, TestShot.OtherCameraCutTrack } );

    TestEposLibraryBScriptError( *this, ScriptErrors, TEXT( "All tracks must belong to the focused epos sequence" ) );

    TestEqual( TEXT( "No track is selected, not even the one of the focused shot, once a track of a shot which is not played is given with it" ), UEposSequenceEditorBlueprintLibrary::GetSelectedTracks().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectTracksSelectsNothingWhenATrackIsNullTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectTracksSelectsNothingWhenATrackIsNull", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectTracksSelectsNothingWhenATrackIsNullTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    FTestEposLibraryBScriptErrors ScriptErrors;
    UEposSequenceEditorBlueprintLibrary::SelectTracks( { TestShot.CameraCutTrack, nullptr } );

    TestEposLibraryBScriptError( *this, ScriptErrors, TEXT( "All tracks must belong to the focused epos sequence" ) );

    TestEqual( TEXT( "No track is selected, not even the one of the focused shot, once a null track is given with it" ), UEposSequenceEditorBlueprintLibrary::GetSelectedTracks().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectSectionsSelectsASectionOfTheFocusedSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectSectionsSelectsASectionOfTheFocusedSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectSectionsSelectsASectionOfTheFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SelectSections( { TestShot.CameraCutSection } );

    const TArray<UMovieSceneSection*> SelectedSections = UEposSequenceEditorBlueprintLibrary::GetSelectedSections();
    if( TestEqual( TEXT( "1 section is selected once the camera cut section of the focused shot is selected" ), SelectedSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The selected section is the camera cut section of the focused shot" ), SelectedSections[0] == TestShot.CameraCutSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectSectionsSelectsNothingWhenASectionIsOfAnotherSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectSectionsSelectsNothingWhenASectionIsOfAnotherSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectSectionsSelectsNothingWhenASectionIsOfAnotherSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    FTestEposLibraryBScriptErrors ScriptErrors;
    UEposSequenceEditorBlueprintLibrary::SelectSections( { TestShot.CameraCutSection, TestShot.OtherCameraCutSection } );

    TestEposLibraryBScriptError( *this, ScriptErrors, TEXT( "All sections must belong to the focused epos sequence" ) );

    TestEqual( TEXT( "No section is selected, not even the one of the focused shot, once a section of a shot which is not played is given with it" ), UEposSequenceEditorBlueprintLibrary::GetSelectedSections().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectFoldersSelectsAFolderOfTheFocusedSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectFoldersSelectsAFolderOfTheFocusedSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectFoldersSelectsAFolderOfTheFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SelectFolders( { TestShot.SecondFolder } );

    const TArray<UMovieSceneFolder*> SelectedFolders = UEposSequenceEditorBlueprintLibrary::GetDirectlySelectedFolders();
    if( TestEqual( TEXT( "1 folder is directly selected once the second folder of the focused shot is selected" ), SelectedFolders.Num(), 1 ) )
    {
        TestTrue( TEXT( "The directly selected folder is the second folder of the focused shot" ), SelectedFolders[0] == TestShot.SecondFolder );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectFoldersKeepsTheFoldersAlreadySelectedTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectFoldersKeepsTheFoldersAlreadySelected", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectFoldersKeepsTheFoldersAlreadySelectedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SelectFolders( { TestShot.Folder } );
    UEposSequenceEditorBlueprintLibrary::SelectFolders( { TestShot.SecondFolder } );

    const TArray<UMovieSceneFolder*> SelectedFolders = UEposSequenceEditorBlueprintLibrary::GetDirectlySelectedFolders();
    TestEqual( TEXT( "2 folders are directly selected once the two folders of the focused shot are selected one after the other" ), SelectedFolders.Num(), 2 );
    TestTrue( TEXT( "The folder selected first is still selected once the second one is selected" ), SelectedFolders.Contains( TestShot.Folder ) );
    TestTrue( TEXT( "The folder selected last is selected" ), SelectedFolders.Contains( TestShot.SecondFolder ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectFoldersSelectsNothingWhenAFolderIsOfAnotherSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectFoldersSelectsNothingWhenAFolderIsOfAnotherSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectFoldersSelectsNothingWhenAFolderIsOfAnotherSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    FTestEposLibraryBScriptErrors ScriptErrors;
    UEposSequenceEditorBlueprintLibrary::SelectFolders( { TestShot.SecondFolder, TestShot.OtherFolder } );

    TestEposLibraryBScriptError( *this, ScriptErrors, TEXT( "All folders must belong to the focused epos sequence" ) );

    TestEqual( TEXT( "No folder is directly selected, not even the one of the focused shot, once a folder of a shot which is not played is given with it" ), UEposSequenceEditorBlueprintLibrary::GetDirectlySelectedFolders().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBGetSelectedFoldersGivesTheFolderHoldingASelectedBindingTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetSelectedFoldersGivesTheFolderHoldingASelectedBinding", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBGetSelectedFoldersGivesTheFolderHoldingASelectedBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SelectBindings( { TestShot.GetSecondBinding() } );

    const TArray<UMovieSceneFolder*> SelectedFolders = UEposSequenceEditorBlueprintLibrary::GetSelectedFolders();
    if( TestEqual( TEXT( "1 folder is given as selected once the binding held by the first folder is selected" ), SelectedFolders.Num(), 1 ) )
    {
        TestTrue( TEXT( "The folder given as selected is the one holding the selected binding" ), SelectedFolders[0] == TestShot.Folder );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBGetDirectlySelectedFoldersLeavesOutTheFolderHoldingASelectedBindingTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetDirectlySelectedFoldersLeavesOutTheFolderHoldingASelectedBinding", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBGetDirectlySelectedFoldersLeavesOutTheFolderHoldingASelectedBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SelectBindings( { TestShot.GetSecondBinding() } );

    // Without the selected binding, no folder would be given whatever the function does
    if( UEposSequenceEditorBlueprintLibrary::GetSelectedBindings().Num() != 1 )
    {
        AddError( TEXT( "The binding held by the first folder is not selected: the test cannot run" ) );
        return true;
    }

    TestEqual( TEXT( "No folder is directly selected while only the binding held by the first folder is selected" ), UEposSequenceEditorBlueprintLibrary::GetDirectlySelectedFolders().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectBindingsSelectsABindingOfTheFocusedSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectBindingsSelectsABindingOfTheFocusedSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectBindingsSelectsABindingOfTheFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SelectBindings( { TestShot.GetFirstBinding() } );

    const TArray<FMovieSceneBindingProxy> SelectedBindings = UEposSequenceEditorBlueprintLibrary::GetSelectedBindings();
    if( TestEqual( TEXT( "1 binding is selected once the binding of the first camera of the focused shot is selected" ), SelectedBindings.Num(), 1 ) )
    {
        TestTrue( TEXT( "The selected binding is the one of the first camera" ), SelectedBindings[0].BindingID == TestShot.FirstGuid );
        TestTrue( TEXT( "The selected binding is given with the focused shot as its sequence" ), SelectedBindings[0].Sequence.Get() == TestShot.Shot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectBindingsSelectsNothingWhenABindingIsOfAnotherSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectBindingsSelectsNothingWhenABindingIsOfAnotherSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectBindingsSelectsNothingWhenABindingIsOfAnotherSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    FTestEposLibraryBScriptErrors ScriptErrors;
    UEposSequenceEditorBlueprintLibrary::SelectBindings( { TestShot.GetFirstBinding(), FMovieSceneBindingProxy( TestShot.OtherGuid, TestShot.OtherShot ) } );

    TestEposLibraryBScriptError( *this, ScriptErrors, TEXT( "All bindings must belong to the focused epos sequence" ) );

    TestEqual( TEXT( "No binding is selected, not even the one of the focused shot, once a binding of a shot which is not played is given with it" ), UEposSequenceEditorBlueprintLibrary::GetSelectedBindings().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectBindingsSelectsNothingWhenABindingIsUnknownInTheFocusedSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectBindingsSelectsNothingWhenABindingIsUnknownInTheFocusedSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectBindingsSelectsNothingWhenABindingIsUnknownInTheFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    FTestEposLibraryBScriptErrors ScriptErrors;
    UEposSequenceEditorBlueprintLibrary::SelectBindings( { TestShot.GetFirstBinding(), FMovieSceneBindingProxy( FGuid::NewGuid(), TestShot.Shot ) } );

    TestEposLibraryBScriptError( *this, ScriptErrors, TEXT( "All bindings must belong to the focused epos sequence" ) );

    TestEqual( TEXT( "No binding is selected, not even the existing one, once an identifier which is no binding of the focused shot is given with it" ), UEposSequenceEditorBlueprintLibrary::GetSelectedBindings().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBDeselectBindingsDeselectsOnlyTheGivenBindingTest, "Odyssey.Epos.SequenceEditor.EposLibrary.DeselectBindingsDeselectsOnlyTheGivenBinding", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBDeselectBindingsDeselectsOnlyTheGivenBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SelectBindings( { TestShot.GetFirstBinding(), TestShot.GetSecondBinding() } );
    if( UEposSequenceEditorBlueprintLibrary::GetSelectedBindings().Num() != 2 )
    {
        AddError( TEXT( "The two bindings of the focused shot are not selected: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::DeselectBindings( { TestShot.GetFirstBinding() } );

    const TArray<FMovieSceneBindingProxy> SelectedBindings = UEposSequenceEditorBlueprintLibrary::GetSelectedBindings();
    if( TestEqual( TEXT( "1 binding is selected once the first of the two selected bindings is deselected" ), SelectedBindings.Num(), 1 ) )
    {
        TestTrue( TEXT( "The binding still selected is the one of the second camera" ), SelectedBindings[0].BindingID == TestShot.SecondGuid );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectChannelsRaisesAnErrorWhenASectionIsOfAnotherSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectChannelsRaisesAnErrorWhenASectionIsOfAnotherSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectChannelsRaisesAnErrorWhenASectionIsOfAnotherSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    FTestEposLibraryBScriptErrors ScriptErrors;
    UEposSequenceEditorBlueprintLibrary::SelectChannels( { FSequencerChannelProxy( TEXT( "TestChannel" ), TestShot.OtherCameraCutSection ) } );

    TestEposLibraryBScriptError( *this, ScriptErrors, TEXT( "All channels must belong to the focused epos sequence" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectChannelsRaisesAnErrorWhenANameIsNoChannelOfItsSectionTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectChannelsRaisesAnErrorWhenANameIsNoChannelOfItsSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectChannelsRaisesAnErrorWhenANameIsNoChannelOfItsSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    FTestEposLibraryBScriptErrors ScriptErrors;
    UEposSequenceEditorBlueprintLibrary::SelectChannels( { FSequencerChannelProxy( TEXT( "TestChannel" ), TestShot.CameraCutSection ) } );

    TestEposLibraryBScriptError( *this, ScriptErrors, TEXT( "Channel 'TestChannel' does not exist on its section" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBEmptySelectionDeselectsTheSelectedTrackTest, "Odyssey.Epos.SequenceEditor.EposLibrary.EmptySelectionDeselectsTheSelectedTrack", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBEmptySelectionDeselectsTheSelectedTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SelectTracks( { TestShot.CameraCutTrack } );
    if( UEposSequenceEditorBlueprintLibrary::GetSelectedTracks().Num() != 1 )
    {
        AddError( TEXT( "The camera cut track of the focused shot is not selected: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::EmptySelection();

    TestEqual( TEXT( "No track is selected once the selection, which held the camera cut track, is emptied" ), UEposSequenceEditorBlueprintLibrary::GetSelectedTracks().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectMarkedFramesSelectsTheMarkedFramesOfTheGivenIndicesTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectMarkedFramesSelectsTheMarkedFramesOfTheGivenIndices", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectMarkedFramesSelectsTheMarkedFramesOfTheGivenIndicesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SelectMarkedFrames( { 0, 2 } );

    TestTrue( TEXT( "The selected marked frames are the first and the third ones of the focused shot once the indices 0 and 2 are selected" ), GetEposLibraryBSelectedMarkedFrames() == TArray<int32>{ 0, 2 } );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectMarkedFramesIgnoresTheIndicesWithoutMarkedFrameTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectMarkedFramesIgnoresTheIndicesWithoutMarkedFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectMarkedFramesIgnoresTheIndicesWithoutMarkedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SelectMarkedFrames( { -1, 1, 3 } );

    TestTrue( TEXT( "Only the second marked frame is selected once the indices -1, 1 and 3 are selected in a shot holding 3 marked frames" ), GetEposLibraryBSelectedMarkedFrames() == TArray<int32>{ 1 } );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBDeselectMarkedFramesDeselectsOnlyTheGivenIndicesTest, "Odyssey.Epos.SequenceEditor.EposLibrary.DeselectMarkedFramesDeselectsOnlyTheGivenIndices", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBDeselectMarkedFramesDeselectsOnlyTheGivenIndicesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SelectMarkedFrames( { 0, 1, 2 } );
    if( GetEposLibraryBSelectedMarkedFrames().Num() != 3 )
    {
        AddError( TEXT( "The 3 marked frames of the focused shot are not selected: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::DeselectMarkedFrames( { 1 } );

    TestTrue( TEXT( "The first and the third marked frames are still selected once the second of the 3 selected marked frames is deselected" ), GetEposLibraryBSelectedMarkedFrames() == TArray<int32>{ 0, 2 } );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBEmptyMarkedFrameSelectionDeselectsOnlyTheMarkedFramesTest, "Odyssey.Epos.SequenceEditor.EposLibrary.EmptyMarkedFrameSelectionDeselectsOnlyTheMarkedFrames", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBEmptyMarkedFrameSelectionDeselectsOnlyTheMarkedFramesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBSelectionShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the content to select is not built: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SelectFolders( { TestShot.SecondFolder } );
    UEposSequenceEditorBlueprintLibrary::SelectMarkedFrames( { 0, 1 } );
    if( GetEposLibraryBSelectedMarkedFrames().Num() != 2 || UEposSequenceEditorBlueprintLibrary::GetDirectlySelectedFolders().Num() != 1 )
    {
        AddError( TEXT( "The second folder and 2 marked frames of the focused shot are not selected together: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::EmptyMarkedFrameSelection();

    TestEqual( TEXT( "No marked frame is selected once the selection of the marked frames is emptied" ), GetEposLibraryBSelectedMarkedFrames().Num(), 0 );
    TestEqual( TEXT( "The folder selected with the marked frames is still selected once the selection of the marked frames is emptied" ), UEposSequenceEditorBlueprintLibrary::GetDirectlySelectedFolders().Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectTracksRaisesAnErrorWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectTracksRaisesAnErrorWithoutSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectTracksRaisesAnErrorWithoutSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().IsValid() )
    {
        AddError( TEXT( "A Sequencer is opened on an Epos sequence: the test cannot run" ) );
        return true;
    }

    FTestEposLibraryBScriptErrors ScriptErrors;
    UEposSequenceEditorBlueprintLibrary::SelectTracks( {} );

    TestEposLibraryBScriptError( *this, ScriptErrors, TEXT( "No epos sequence is open in Sequencer" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectionGettersGiveNothingWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectionGettersGiveNothingWithoutSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectionGettersGiveNothingWithoutSequencerTest::RunTest( const FString& Parameters )
{
    if( UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().IsValid() )
    {
        AddError( TEXT( "A Sequencer is opened on an Epos sequence: the test cannot run" ) );
        return true;
    }

    TestEqual( TEXT( "No track is selected without Sequencer" ), UEposSequenceEditorBlueprintLibrary::GetSelectedTracks().Num(), 0 );
    TestEqual( TEXT( "No section is selected without Sequencer" ), UEposSequenceEditorBlueprintLibrary::GetSelectedSections().Num(), 0 );
    TestEqual( TEXT( "No channel is selected without Sequencer" ), UEposSequenceEditorBlueprintLibrary::GetSelectedChannels().Num(), 0 );
    TestEqual( TEXT( "No channel has selected keys without Sequencer" ), UEposSequenceEditorBlueprintLibrary::GetChannelsWithSelectedKeys().Num(), 0 );
    TestEqual( TEXT( "No key of a channel is selected without Sequencer" ), UEposSequenceEditorBlueprintLibrary::GetSelectedKeys( FSequencerChannelProxy() ).Num(), 0 );
    TestEqual( TEXT( "No folder is selected without Sequencer" ), UEposSequenceEditorBlueprintLibrary::GetSelectedFolders().Num(), 0 );
    TestEqual( TEXT( "No folder is directly selected without Sequencer" ), UEposSequenceEditorBlueprintLibrary::GetDirectlySelectedFolders().Num(), 0 );
    TestEqual( TEXT( "No binding is selected without Sequencer" ), UEposSequenceEditorBlueprintLibrary::GetSelectedBindings().Num(), 0 );
    TestEqual( TEXT( "No marked frame is selected without Sequencer" ), UEposSequenceEditorBlueprintLibrary::GetSelectedMarkedFrames().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSetSelectionRangeStartTakesADisplayedFrameTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetSelectionRangeStartTakesADisplayedFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSetSelectionRangeStartTakesADisplayedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    // The Sequencer saves its settings when its first selection range switches its loop mode to the selection range: already on this mode, it saves nothing
    if( !FTestSpawningSequencer::SetSetting( TEXT( "LoopMode" ), TEXT( "SLM_LoopSelectionRange" ) ) )
    {
        AddError( TEXT( "The loop mode of the settings of the test Sequencer is not set: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SetSelectionRangeStart( 10 );

    TestEqual( TEXT( "The selection range of the focused shot starts at the tick 10000 once its start is set to the frame 10 (1000 ticks per displayed frame)" ), Shot->GetMovieScene()->GetSelectionRange().GetLowerBoundValue().Value, 10000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSetSelectionRangeEndTakesADisplayedFrameTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetSelectionRangeEndTakesADisplayedFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSetSelectionRangeEndTakesADisplayedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    // The Sequencer saves its settings when its first selection range switches its loop mode to the selection range: already on this mode, it saves nothing
    if( !FTestSpawningSequencer::SetSetting( TEXT( "LoopMode" ), TEXT( "SLM_LoopSelectionRange" ) ) )
    {
        AddError( TEXT( "The loop mode of the settings of the test Sequencer is not set: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SetSelectionRangeEnd( 30 );

    TestEqual( TEXT( "The selection range of the focused shot ends at the tick 30000 once its end is set to the frame 30 (1000 ticks per displayed frame)" ), Shot->GetMovieScene()->GetSelectionRange().GetUpperBoundValue().Value, 30000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBGetSelectionRangeStartGivesADisplayedFrameTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetSelectionRangeStartGivesADisplayedFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBGetSelectionRangeStartGivesADisplayedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
    Shot->GetMovieScene()->SetSelectionRange( FramesToRange( 12, 36 ) );
    FTestSpawningSequencer TestSequencer( Shot );

    TestEqual( TEXT( "The selection range starts at the frame 12 while the selection range of the focused shot is [12, 36), stored in ticks" ), UEposSequenceEditorBlueprintLibrary::GetSelectionRangeStart(), 12 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBGetSelectionRangeEndGivesADisplayedFrameTest, "Odyssey.Epos.SequenceEditor.EposLibrary.GetSelectionRangeEndGivesADisplayedFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBGetSelectionRangeEndGivesADisplayedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
    Shot->GetMovieScene()->SetSelectionRange( FramesToRange( 12, 36 ) );
    FTestSpawningSequencer TestSequencer( Shot );

    TestEqual( TEXT( "The selection range ends at the frame 36 while the selection range of the focused shot is [12, 36), stored in ticks" ), UEposSequenceEditorBlueprintLibrary::GetSelectionRangeEnd(), 36 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectionRangeGettersGiveTheFrame0WithoutSequencerTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectionRangeGettersGiveTheFrame0WithoutSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectionRangeGettersGiveTheFrame0WithoutSequencerTest::RunTest( const FString& Parameters )
{
    if( UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().IsValid() )
    {
        AddError( TEXT( "A Sequencer is opened on an Epos sequence: the test cannot run" ) );
        return true;
    }

    TestEqual( TEXT( "The selection range starts at the frame 0 without Sequencer" ), UEposSequenceEditorBlueprintLibrary::GetSelectionRangeStart(), 0 );
    TestEqual( TEXT( "The selection range ends at the frame 0 without Sequencer" ), UEposSequenceEditorBlueprintLibrary::GetSelectionRangeEnd(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBForceUpdateNotifiesAnImmediateRefreshTest, "Odyssey.Epos.SequenceEditor.EposLibrary.ForceUpdateNotifiesAnImmediateRefresh", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBForceUpdateNotifiesAnImmediateRefreshTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    FTestSpawningSequencer TestSequencer( Sequences.CreateShot( ETestSequenceKind::Transient, 24 ) );

    TArray<EMovieSceneDataChangeType> NotifiedChanges;
    const FDelegateHandle Handle = TestSequencer.Sequencer->OnMovieSceneDataChanged().AddLambda( [&NotifiedChanges]( EMovieSceneDataChangeType ChangeType ) { NotifiedChanges.Add( ChangeType ); } );

    UEposSequenceEditorBlueprintLibrary::ForceUpdate();

    TestSequencer.Sequencer->OnMovieSceneDataChanged().Remove( Handle );

    TestTrue( TEXT( "The Sequencer notifies an immediate refresh of everything once the update is forced" ), NotifiedChanges.Contains( EMovieSceneDataChangeType::RefreshAllImmediately ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBHasChannelNamedFindsAChannelOfTheSectionByItsNameTest, "Odyssey.Epos.SequenceEditor.EposLibrary.HasChannelNamedFindsAChannelOfTheSectionByItsName", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBHasChannelNamedFindsAChannelOfTheSectionByItsNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBChannelShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the channels is not built: the test cannot run" ) );
        return true;
    }

    const bool bFound = CallHasChannelNamed( *TestShot.TestSequencer->Sequencer, TestShot.TransformSection, TEXT( "Location.X" ) );

    TestTrue( TEXT( "The name of a channel of a transform section of the focused shot, Location.X, is found on this section" ), bFound );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBHasChannelNamedFindsTheNodeHoldingAChannelByItsLabelTest, "Odyssey.Epos.SequenceEditor.EposLibrary.HasChannelNamedFindsTheNodeHoldingAChannelByItsLabel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBHasChannelNamedFindsTheNodeHoldingAChannelByItsLabelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBChannelShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the channels is not built: the test cannot run" ) );
        return true;
    }

    // The node of the track holds the channel of the weight: its label is the name the track is displayed with
    const bool bFound = CallHasChannelNamed( *TestShot.TestSequencer->Sequencer, TestShot.TransformSection, TEXT( "TestTransformTrack" ) );

    TestTrue( TEXT( "The label of the node of the track, which holds the channel of the weight, is found on the section of this track" ), bFound );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBHasChannelNamedFindsNothingForANameWhichIsNoChannelOfTheSectionTest, "Odyssey.Epos.SequenceEditor.EposLibrary.HasChannelNamedFindsNothingForANameWhichIsNoChannelOfTheSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBHasChannelNamedFindsNothingForANameWhichIsNoChannelOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBChannelShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the channels is not built: the test cannot run" ) );
        return true;
    }

    const bool bFound = CallHasChannelNamed( *TestShot.TestSequencer->Sequencer, TestShot.TransformSection, TEXT( "TestChannel" ) );

    TestFalse( TEXT( "A name which is neither a channel of the transform section nor the label of a node holding one is not found on this section" ), bFound );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBHasChannelNamedFindsNothingOnASectionOfAnotherSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.HasChannelNamedFindsNothingOnASectionOfAnotherSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBHasChannelNamedFindsNothingOnASectionOfAnotherSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBChannelShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the channels is not built: the test cannot run" ) );
        return true;
    }

    const bool bFound = CallHasChannelNamed( *TestShot.TestSequencer->Sequencer, TestShot.OtherTransformSection, TEXT( "Location.X" ) );

    TestFalse( TEXT( "The name of a channel of a transform section, Location.X, is not found on the section of a shot which is not played by the Sequencer" ), bFound );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectChannelsSelectsAChannelOfTheFocusedSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectChannelsSelectsAChannelOfTheFocusedSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectChannelsSelectsAChannelOfTheFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBChannelShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the channels is not built: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SelectChannels( { FSequencerChannelProxy( TEXT( "Location.X" ), TestShot.TransformSection ) } );

    const TArray<FSequencerChannelProxy> SelectedChannels = UEposSequenceEditorBlueprintLibrary::GetSelectedChannels();
    if( TestEqual( TEXT( "1 channel is selected once the channel Location.X of the transform section of the focused shot is selected" ), SelectedChannels.Num(), 1 ) )
    {
        TestEqual( TEXT( "The selected channel is the one of the name given" ), SelectedChannels[0].ChannelName.ToString(), FString( TEXT( "Location.X" ) ) );
        TestTrue( TEXT( "The selected channel is given with the transform section as its section" ), SelectedChannels[0].Section.Get() == TestShot.TransformSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectChannelsSelectsNothingWhenASectionIsOfAnotherSequenceTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectChannelsSelectsNothingWhenASectionIsOfAnotherSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectChannelsSelectsNothingWhenASectionIsOfAnotherSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBChannelShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the channels is not built: the test cannot run" ) );
        return true;
    }

    // The error raised by the refused call is checked by SelectChannelsRaisesAnErrorWhenASectionIsOfAnotherSequence
    FTestEposLibraryBScriptErrors ScriptErrors;
    UEposSequenceEditorBlueprintLibrary::SelectChannels( { FSequencerChannelProxy( TEXT( "Location.X" ), TestShot.TransformSection ), FSequencerChannelProxy( TEXT( "Location.X" ), TestShot.OtherTransformSection ) } );

    TestEqual( TEXT( "No channel is selected, not even the one of the focused shot, once a channel of a shot which is not played is given with it" ), UEposSequenceEditorBlueprintLibrary::GetSelectedChannels().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryBSelectChannelsSelectsNothingWhenANameIsNoChannelOfItsSectionTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SelectChannelsSelectsNothingWhenANameIsNoChannelOfItsSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryBSelectChannelsSelectsNothingWhenANameIsNoChannelOfItsSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEposLibraryBChannelShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding the channels is not built: the test cannot run" ) );
        return true;
    }

    // The error raised by the refused call is checked by SelectChannelsRaisesAnErrorWhenANameIsNoChannelOfItsSection
    FTestEposLibraryBScriptErrors ScriptErrors;
    UEposSequenceEditorBlueprintLibrary::SelectChannels( { FSequencerChannelProxy( TEXT( "Location.X" ), TestShot.TransformSection ), FSequencerChannelProxy( TEXT( "TestChannel" ), TestShot.TransformSection ) } );

    TestEqual( TEXT( "No channel is selected, not even the existing one, once a name which is no channel of the section is given with it" ), UEposSequenceEditorBlueprintLibrary::GetSelectedChannels().Num(), 0 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
