// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Channels/MovieSceneChannelHandle.h"
#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneDoubleChannel.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Containers/Array.h"
#include "Containers/ArrayView.h"
#include "Containers/UnrealString.h"
#include "Curves/KeyHandle.h"
#include "Curves/RealCurve.h"
#include "Engine/EngineTypes.h"
#include "Engine/StaticMeshActor.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "KeyParams.h"
#include "LevelEditorViewport.h"
#include "Math/Rotator.h"
#include "Math/Transform.h"
#include "Math/Vector.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "Misc/Optional.h"
#include "Misc/QualifiedFrameTime.h"
#include "MovieScene.h"
#include "MovieSceneObjectBindingID.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"
#include "Templates/UnrealTemplate.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "TransformData.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "ArrangeSectionsType.h"
#include "Board/BoardSequence.h"
#include "EposSequenceHelpers.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationActor.h"
#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "Tests/Access/EposTracksEditorTestAccess_ShotSequenceTools.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Tests of the tools of the cameras (Private/Tools/EposSequenceTools_Camera.cpp): creation, snap to the viewport, keys, pilot and eject,
// camera positions, focal length.
// The private functions of ShotSequenceTools (CreateCamera, SpawnCamera, CreateCameraCut, and the overloads of SnapCameraToViewport and
// StopPilotingCamera taking the sequence) are called through ShotSequenceTools::FTest (Tests/Access/EposTracksEditorTestAccess_ShotSequenceTools.h).
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-019: the order of the camera positions when the channels of the camera are not keyed on the same frames (every key is made by a snap here, on every channel);
// - EPOS-BUG-139: ShotSequenceTools::GotoPreviousCameraPosition and GotoNextCameraPosition on a shot opened as the root sequence (they are called on a shot focused inside a board);
// - EPOS-BUG-145: DeleteCameraKey with a handle which is not the one of a key of a double channel;
// - EPOS-BUG-148: the overloads of BoardSequenceTools taking a time instead of a section, on a nested board (only the Can* functions, which have the guard, are tested there);
// - EPOS-BUG-193 (fixed by the commit cb63ab42c, now tested in EposTracksEditorCore_BoardSequenceHelpers_Tests.cpp): a Sequencer opened on a board whose shot holds a timeline section without animation (every animation actor created here has its animation);
// - EPOS-BUG-213: a shot possessing several cameras;
// - EPOS-BUG-251: the name of a second camera created while a shot is the root sequence;
// - suspected bug without id yet (Private/Tools/EposSequenceTools_Camera.cpp:572-584): the default value of a channel of the camera once it has 2 keys or more
//   (the snap only sets it while the channel has 1 key at most; only the default after the first snap is tested);
// - EPOS-BUG-266: the crop settings and the overscan of a spawned camera, which are not taken from the settings;
// - EPOS-BUG-273: the undo of StopPilotingCamera (no Undo test of it).
// Not tested either:
// - under a board, an animation holding a cell: not tested yet here. It crashed the editor run without rendering before the commit 2c604d41d (EPOS-BUG-343, see FTestSpawningSequencer);
// - SetCameraFocalLengthAndScaleActor with a Sequencer: updating the channels of an actor calls a setter of the Sequencer, which saves its configuration file.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Index of the channel of the X location in a transform section. */
static constexpr int32 ToolsCameraTestLocationXChannel = 0;

/** Index of the channel of the Y location in a transform section. */
static constexpr int32 ToolsCameraTestLocationYChannel = 1;

/** Index of the channel of the Z location in a transform section. */
static constexpr int32 ToolsCameraTestLocationZChannel = 2;

/** Index of the channel of the yaw in a transform section. */
static constexpr int32 ToolsCameraTestYawChannel = 5;

/** Return the arguments creating a camera. */
static FCameraArgs
MakeToolsCameraTestCameraArgs( bool bSpawnable, const FString& Name = FString() )
{
    FCameraArgs CameraArgs;
    CameraArgs.mName = Name;
    CameraArgs.mSpawnable = bSpawnable;

    return CameraArgs;
}

/** Return the arguments creating an animation actor named by the naming convention, displaying an animation of the test. */
static FAnimationArgs
MakeToolsCameraTestAnimationArgs( UOdysseyAnimation* Animation, bool bSpawnable )
{
    FAnimationArgs AnimationArgs;
    AnimationArgs.mAnimation = Animation;
    AnimationArgs.mSpawnable = bSpawnable;

    return AnimationArgs;
}

/** Create a test shot of 48 frames without any track. */
static UShotSequence*
CreateToolsCameraTestShot( FTestSequences& Sequences, ETestSequenceKind Kind )
{
    UShotSequence* Shot = Sequences.CreateShot( Kind );
    Shot->Resize( FramesToTicks( 48 ) );

    return Shot;
}

/** Return the only section of the transform track of a camera of a shot, or null without such a section. */
static UMovieSceneSection*
FindToolsCameraTestTransformSection( const UMovieSceneSequence* Shot, const FGuid& CameraBinding )
{
    if( !CameraBinding.IsValid() )
    {
        return nullptr;
    }

    const UMovieSceneTrack* TransformTrack = Shot->GetMovieScene()->FindTrack( UMovieScene3DTransformTrack::StaticClass(), CameraBinding );
    if( !TransformTrack )
    {
        return nullptr;
    }

    const TArray<UMovieSceneSection*>& TransformSections = TransformTrack->GetAllSections();

    return TransformSections.Num() == 1 ? TransformSections[0] : nullptr;
}

/** Return a channel of the transform section of a camera of a shot, or null without such a channel. */
static FMovieSceneDoubleChannel*
FindToolsCameraTestTransformChannel( const UMovieSceneSequence* Shot, const FGuid& CameraBinding, int32 ChannelIndex )
{
    const UMovieSceneSection* TransformSection = FindToolsCameraTestTransformSection( Shot, CameraBinding );
    if( !TransformSection )
    {
        return nullptr;
    }

    const TArrayView<FMovieSceneDoubleChannel*> Channels = TransformSection->GetChannelProxy().GetChannels<FMovieSceneDoubleChannel>();

    return Channels.IsValidIndex( ChannelIndex ) ? Channels[ChannelIndex] : nullptr;
}

/** Lock a viewport to an actor, like a piloted actor, without the tools. */
static void
LockToolsCameraTestViewport( FLevelEditorViewportClient& ViewportClient, AActor* Actor )
{
    ViewportClient.SetCinematicActorLock( nullptr );
    ViewportClient.SetActorLock( Actor );
}

/** Unlock a viewport from any actor, without the tools. */
static void
UnlockToolsCameraTestViewport( FLevelEditorViewportClient& ViewportClient )
{
    ViewportClient.SetCinematicActorLock( nullptr );
    ViewportClient.SetActorLock( nullptr );
}

/**
 * A test shot of 48 frames opened as the root sequence of a Sequencer spawning its actors, with every fixture the tools of the cameras need.
 *
 * The view of the current viewport is at (100, 200, 300), looking along the Y axis (yaw of 90 degrees).
 */
struct FToolsCameraTestShot
{
    FToolsCameraTestShot()
        : Shot( CreateToolsCameraTestShot( Sequences, ETestSequenceKind::Transient ) )
        , TestSequencer( Shot )
    {
    }

    FToolsCameraTestShot( const FToolsCameraTestShot& ) = delete;
    FToolsCameraTestShot& operator=( const FToolsCameraTestShot& ) = delete;

    /** Return the Sequencer playing the shot. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer.Sequencer.Get();
    }

    /** Return the binding of the camera of the shot, invalid without camera. */
    FGuid GetCameraBinding() const
    {
        return ShotSequenceHelpers::GetCameraBinding( TestSequencer.GetPlayer(), Shot, MovieSceneSequenceID::Root );
    }

    /** Return the camera of the shot in the world, or null without camera. */
    ACineCameraActor* GetCamera() const
    {
        return ShotSequenceHelpers::GetCameraSpawned( TestSequencer.GetPlayer(), Shot, MovieSceneSequenceID::Root, GetCameraBinding() );
    }

    /** Return the transform section of the camera of the shot, or null without it. */
    UMovieSceneSection* GetCameraTransformSection() const
    {
        return FindToolsCameraTestTransformSection( Shot, GetCameraBinding() );
    }

    /** Return a channel of the transform section of the camera of the shot, or null without it. */
    FMovieSceneDoubleChannel* GetCameraTransformChannel( int32 ChannelIndex ) const
    {
        return FindToolsCameraTestTransformChannel( Shot, GetCameraBinding(), ChannelIndex );
    }

    /**
     * Create the camera of the shot and its animation actor with the tool, and return the camera in the world, or null if it is not created.
     *
     * @param bSpawnable    Whether the camera and the animation actor are spawned by the Sequencer.
     * @param CameraName    The name of the camera, empty to let the naming convention give it.
     */
    ACineCameraActor* CreateCamera( bool bSpawnable = true, const FString& CameraName = FString() )
    {
        ShotSequenceTools::CreateCameraWithAnimation( GetSequencer(), MakeToolsCameraTestCameraArgs( bSpawnable, CameraName ), MakeToolsCameraTestAnimationArgs( Animations.Create(), bSpawnable ) );

        return GetCamera();
    }

    /** Move the view of the viewport to a location, then snap the camera of the shot to it at a displayed frame, with the tool. */
    void SnapCamera( int32 Frame, const FVector& ViewLocation )
    {
        Viewport.Client->SetViewLocation( ViewLocation );
        ShotSequenceTools::SnapCameraToViewport( GetSequencer(), FrameToTick( Frame ) );
    }

    /** Return whether the X location of the camera of the shot has a number of keys. */
    bool HasCameraKeys( int32 KeyCount ) const
    {
        const FMovieSceneDoubleChannel* LocationX = GetCameraTransformChannel( ToolsCameraTestLocationXChannel );

        return LocationX && LocationX->GetNumKeys() == KeyCount;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSequences Sequences;
    FTestAnimations Animations;

    /** The shot: the root sequence of the Sequencer. */
    UShotSequence* Shot;

    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;
    FTestSpawningSequencer TestSequencer;
};

/**
 * A test board opened as the root sequence of a Sequencer spawning its actors, with every fixture the tools of the cameras need:
 *
 *   Board: [0, 48) FirstShot    [48, 96) SecondShot
 *
 * The frame F of the board, from 48, is the frame F - 48 of SecondShot.
 * The view of the current viewport is at (100, 200, 300), looking along the Y axis (yaw of 90 degrees).
 */
struct FToolsCameraTestBoard
{
    FToolsCameraTestBoard()
        : ArrangeSections( EArrangeSections::OnOneRow )
        , Board( Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset ) )
        , FirstShot( CreateToolsCameraTestShot( Sequences, ETestSequenceKind::InMemoryAsset ) )
        , SecondShot( CreateToolsCameraTestShot( Sequences, ETestSequenceKind::InMemoryAsset ) )
        , FirstShotSection( FTestSequences::AddSection( Board, FirstShot, 0, 48 ) )
        , SecondShotSection( FTestSequences::AddSection( Board, SecondShot, 48, 48 ) )
        , TestSequencer( Board )
    {
    }

    FToolsCameraTestBoard( const FToolsCameraTestBoard& ) = delete;
    FToolsCameraTestBoard& operator=( const FToolsCameraTestBoard& ) = delete;

    /** Return whether the sections of the 2 shots are created. */
    bool IsBuilt() const
    {
        return FirstShotSection && SecondShotSection;
    }

    /** Return the Sequencer playing the board. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer.Sequencer.Get();
    }

    /** Return the binding of the camera of the shot of a section of the board, invalid without camera. */
    FGuid GetCameraBinding( const UMovieSceneSubSection& Section ) const
    {
        return BoardSequenceHelpers::GetCameraBinding( TestSequencer.GetPlayer(), Section, MovieSceneSequenceID::Root );
    }

    /** Return the camera of the shot of a section of the board in the world, or null without camera or while it is not spawned. */
    ACineCameraActor* GetCamera( const UMovieSceneSubSection& Section ) const
    {
        return BoardSequenceHelpers::GetCameraSpawned( TestSequencer.GetPlayer(), Section, MovieSceneSequenceID::Root, GetCameraBinding( Section ) );
    }

    /** Return the transform section of the camera of SecondShot, or null without it. */
    UMovieSceneSection* GetSecondCameraTransformSection() const
    {
        return FindToolsCameraTestTransformSection( SecondShot, GetCameraBinding( *SecondShotSection ) );
    }

    /** Return a channel of the transform section of the camera of SecondShot, or null without it. */
    FMovieSceneDoubleChannel* GetSecondCameraTransformChannel( int32 ChannelIndex ) const
    {
        return FindToolsCameraTestTransformChannel( SecondShot, GetCameraBinding( *SecondShotSection ), ChannelIndex );
    }

    /**
     * Move the time to the frame 50 of the board, inside SecondShot, then create the camera of SecondShot and its animation actor with the tool.
     *
     * The animation has no cell: it was the only kind allowed under a board before the commit 2c604d41d (see FTestSpawningSequencer).
     *
     * @return  The camera in the world, or null if it is not created.
     */
    ACineCameraActor* CreateSecondCamera()
    {
        TestSequencer.GoToFrame( 50 );
        BoardSequenceTools::CreateCameraWithAnimation( GetSequencer(), *SecondShotSection, FrameToTick( 50 ), MakeToolsCameraTestCameraArgs( true ), MakeToolsCameraTestAnimationArgs( Animations.CreateWithoutCell(), true ) );

        return GetCamera( *SecondShotSection );
    }

    /** Move the view of the viewport to a location, then snap the camera of SecondShot to it at a displayed frame of the board, with the tool. */
    void SnapSecondCamera( int32 BoardFrame, const FVector& ViewLocation )
    {
        Viewport.Client->SetViewLocation( ViewLocation );
        BoardSequenceTools::SnapCameraToViewport( GetSequencer(), *SecondShotSection, FrameToTick( BoardFrame ) );
    }

    /** Return whether the X location of the camera of SecondShot has a number of keys. */
    bool HasSecondCameraKeys( int32 KeyCount ) const
    {
        const FMovieSceneDoubleChannel* LocationX = GetSecondCameraTransformChannel( ToolsCameraTestLocationXChannel );

        return LocationX && LocationX->GetNumKeys() == KeyCount;
    }

    FTestArrangeSectionsSetting ArrangeSections;
    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSequences Sequences;
    FTestAnimations Animations;

    /** The board: the root sequence of the Sequencer. */
    UBoardSequence* Board;

    /** The shot played by the frames 0 to 48 of the board. */
    UShotSequence* FirstShot;

    /** The shot played by the frames 48 to 96 of the board. */
    UShotSequence* SecondShot;

    /** The section of the board playing FirstShot, or null if it is not created. */
    UMovieSceneSubSection* FirstShotSection;

    /** The section of the board playing SecondShot, or null if it is not created. */
    UMovieSceneSubSection* SecondShotSection;

    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;
    FTestSpawningSequencer TestSequencer;
};

/**
 * A test board holding a nested board, opened as the root sequence of a Sequencer spawning its actors:
 *
 *   RootBoard:   [0, 48) NestedBoard
 *   NestedBoard: [0, 48) NestedShot
 *
 * No sequence is an asset: adding a section resizes no parent board.
 */
struct FToolsCameraTestNestedBoard
{
    FToolsCameraTestNestedBoard()
        : ArrangeSections( EArrangeSections::OnOneRow )
        , NestedShot( CreateToolsCameraTestShot( Sequences, ETestSequenceKind::Transient ) )
        , NestedBoard( Sequences.CreateBoard() )
        , RootBoard( Sequences.CreateBoard() )
        , NestedShotSection( FTestSequences::AddSection( NestedBoard, NestedShot, 0, 48 ) )
        , NestedBoardSection( FTestSequences::AddSection( RootBoard, NestedBoard, 0, 48 ) )
        , TestSequencer( RootBoard )
    {
    }

    FToolsCameraTestNestedBoard( const FToolsCameraTestNestedBoard& ) = delete;
    FToolsCameraTestNestedBoard& operator=( const FToolsCameraTestNestedBoard& ) = delete;

    /** Return whether the sections of the nested shot and of the nested board are created. */
    bool IsBuilt() const
    {
        return NestedShotSection && NestedBoardSection;
    }

    /** Return the Sequencer playing the root board. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer.Sequencer.Get();
    }

    FTestArrangeSectionsSetting ArrangeSections;
    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSequences Sequences;
    FTestAnimations Animations;

    /** The shot played by the nested board. */
    UShotSequence* NestedShot;

    /** The board played by the root board. */
    UBoardSequence* NestedBoard;

    /** The board: the root sequence of the Sequencer. */
    UBoardSequence* RootBoard;

    /** The section of the nested board playing NestedShot, or null if it is not created. */
    UMovieSceneSubSection* NestedShotSection;

    /** The section of the root board playing NestedBoard, or null if it is not created. */
    UMovieSceneSubSection* NestedBoardSection;

    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;
    FTestSpawningSequencer TestSequencer;
};

/** Return the only section of the camera cut track of a sequence, or null without camera cut track or when it does not hold exactly 1 single camera cut section. */
static const UMovieSceneSingleCameraCutSection*
FindToolsCameraTestOnlyCameraCut( const UMovieSceneSequence* Sequence )
{
    const UMovieSceneTrack* CameraCutTrack = Sequence->GetMovieScene()->GetCameraCutTrack();
    if( !CameraCutTrack )
    {
        return nullptr;
    }

    const TArray<UMovieSceneSection*>& CameraCutSections = CameraCutTrack->GetAllSections();

    return CameraCutSections.Num() == 1 ? Cast<UMovieSceneSingleCameraCutSection>( CameraCutSections[0] ) : nullptr;
}

/**
 * Snap the camera of a root shot to a location, without rotation, at a displayed frame, with the private tool taking the transform.
 *
 * The view of the viewport is not read: it stays at (100, 200, 300).
 *
 * @return  The result of the tool: whether the camera is snapped.
 */
static bool
SnapToolsCameraTestShotCameraToLocation( const FToolsCameraTestShot& TestShot, int32 Frame, const FVector& Location, EMovieSceneKeyInterpolation Interpolation )
{
    return ShotSequenceTools::FTest::SnapCameraToViewport( TestShot.TestSequencer.GetPlayer(), TestShot.Shot, MovieSceneSequenceID::Root, TestShot.GetCameraBinding(), FrameToTick( Frame ), FTransform( FRotator::ZeroRotator, Location ), Interpolation );
}

/** Stop piloting the camera of a root shot at a displayed frame, the pilot leaving it at a location without rotation, with the private tool taking the sequence. */
static void
StopPilotingToolsCameraTestShotCamera( const FToolsCameraTestShot& TestShot, ACineCameraActor* Camera, int32 Frame, const FVector& Location )
{
    ShotSequenceTools::FTest::StopPilotingCamera( *TestShot.GetSequencer(), TestShot.Shot, MovieSceneSequenceID::Root, FrameToTick( Frame ), Camera, TOptional<FTransformData>(), FTransformData( Location, FRotator::ZeroRotator, FVector::OneVector ) );
}

/** Message of the error of a test whose board is not built. */
static const TCHAR* const ToolsCameraTestBoardNotBuiltMessage = TEXT( "The sections of the board of the test are not created" );

/** Message of the error of a test whose camera is not created. */
static const TCHAR* const ToolsCameraTestCameraNotCreatedMessage = TEXT( "The camera of the test is not created" );

/** Message of the error of a test whose camera has no transform channel. */
static const TCHAR* const ToolsCameraTestNoChannelMessage = TEXT( "The camera of the test has no transform section with its channels" );

/** Message of the error of a test whose camera is not keyed by the 2 snaps of its setup. */
static const TCHAR* const ToolsCameraTestNotKeyedTwiceMessage = TEXT( "The camera of the test is not keyed on 2 frames" );

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotCanCreateCameraIsTrueWithoutCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotCanCreateCameraIsTrueWithoutCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotCanCreateCameraIsTrueWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    TestTrue( TEXT( "A camera can be created in a shot without camera" ), ShotSequenceTools::CanCreateCamera( TestShot.GetSequencer() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotCanCreateCameraIsFalseWithCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotCanCreateCameraIsFalseWithCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotCanCreateCameraIsFalseWithCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    TestFalse( TEXT( "No camera can be created in a shot which has its camera" ), ShotSequenceTools::CanCreateCamera( TestShot.GetSequencer() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreatedCameraIsSpawnedAtTheViewLocationTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreatedCameraIsSpawnedAtTheViewLocation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreatedCameraIsSpawnedAtTheViewLocationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    const ACineCameraActor* Camera = TestShot.CreateCamera();

    if( TestNotNull( TEXT( "The camera created in the root shot is spawned" ), Camera ) )
    {
        TestEqual( TEXT( "The created camera is at the location of the view of the viewport" ), Camera->GetActorLocation(), FVector( 100., 200., 300. ), 0.01f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreatedCameraTakesTheViewRotationTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreatedCameraTakesTheViewRotation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreatedCameraTakesTheViewRotationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    const ACineCameraActor* Camera = TestShot.CreateCamera();

    if( TestNotNull( TEXT( "The camera created in the root shot is spawned" ), Camera ) )
    {
        TestEqual( TEXT( "The created camera has the rotation of the view of the viewport" ), Camera->GetActorRotation(), FRotator( 0., 90., 0. ), 0.01f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreatedCameraTakesTheFocalLengthOfTheSettingsTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreatedCameraTakesTheFocalLengthOfTheSettings", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreatedCameraTakesTheFocalLengthOfTheSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.TracksEditorSettings.Settings->CameraSettings.CurrentFocalLength = 35.f;

    const ACineCameraActor* Camera = TestShot.CreateCamera();

    if( TestNotNull( TEXT( "The camera created in the root shot is spawned" ), Camera ) )
    {
        TestEqual( TEXT( "The focal length of the created camera is the one of the settings" ), Camera->GetCineCameraComponent()->CurrentFocalLength, 35.f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreatedCameraTakesTheApertureOfTheSettingsTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreatedCameraTakesTheApertureOfTheSettings", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreatedCameraTakesTheApertureOfTheSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.TracksEditorSettings.Settings->CameraSettings.CurrentAperture = 5.6f;

    const ACineCameraActor* Camera = TestShot.CreateCamera();

    if( TestNotNull( TEXT( "The camera created in the root shot is spawned" ), Camera ) )
    {
        TestEqual( TEXT( "The aperture of the created camera is the one of the settings" ), Camera->GetCineCameraComponent()->CurrentAperture, 5.6f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreatedCameraTakesTheFilmbackOfTheSettingsTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreatedCameraTakesTheFilmbackOfTheSettings", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreatedCameraTakesTheFilmbackOfTheSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.TracksEditorSettings.Settings->CameraSettings.Filmback.SensorWidth = 30.f;

    const ACineCameraActor* Camera = TestShot.CreateCamera();

    if( TestNotNull( TEXT( "The camera created in the root shot is spawned" ), Camera ) )
    {
        TestEqual( TEXT( "The width of the sensor of the created camera is the one of the settings" ), Camera->GetCineCameraComponent()->Filmback.SensorWidth, 30.f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreatedCameraIsLabelledByTheNamingConventionTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreatedCameraIsLabelledByTheNamingConvention", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreatedCameraIsLabelledByTheNamingConventionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    const ACineCameraActor* Camera = TestShot.CreateCamera();

    // Pattern "tc_{camera-index}", first index 9, on 3 digits
    if( TestNotNull( TEXT( "The camera created in the root shot is spawned" ), Camera ) )
    {
        TestEqual( TEXT( "The label of a first camera created without name follows the pattern of the naming convention" ), Camera->GetActorLabel(), FString( TEXT( "tc_009" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreatedCameraIsLabelledByTheGivenNameTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreatedCameraIsLabelledByTheGivenName", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreatedCameraIsLabelledByTheGivenNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    const ACineCameraActor* Camera = TestShot.CreateCamera( true, TEXT( "HeroCamera" ) );

    if( TestNotNull( TEXT( "The camera created in the root shot is spawned" ), Camera ) )
    {
        TestEqual( TEXT( "The label of a camera created with a name is this name" ), Camera->GetActorLabel(), FString( TEXT( "HeroCamera" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSpawnableCameraLeavesTheWorldWithTheSequencerTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SpawnableCameraLeavesTheWorldWithTheSequencer", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSpawnableCameraLeavesTheWorldWithTheSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.CreateCamera( true );
    if( TestShot.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num() != 1 )
    {
        AddError( TEXT( "The world does not hold 1 new camera while the Sequencer plays the shot" ) );
        return false;
    }

    TestShot.TestSequencer.Close();

    TestEqual( TEXT( "The world holds no camera created as spawnable once the Sequencer is closed" ), TestShot.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraPossessableCameraStaysInTheWorldWithoutTheSequencerTest, "Odyssey.Epos.TracksEditor.ToolsCamera.PossessableCameraStaysInTheWorldWithoutTheSequencer", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraPossessableCameraStaysInTheWorldWithoutTheSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.CreateCamera( false );

    TestShot.TestSequencer.Close();

    TestEqual( TEXT( "The world still holds the camera created as possessable once the Sequencer is closed" ), TestShot.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreatedCameraIsBoundToTheCameraCutTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreatedCameraIsBoundToTheCameraCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreatedCameraIsBoundToTheCameraCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    TestShot.CreateCamera();

    const FGuid CameraBinding = TestShot.GetCameraBinding();
    const UMovieSceneTrack* CameraCutTrack = TestShot.Shot->GetMovieScene()->GetCameraCutTrack();
    if( !TestTrue( TEXT( "The shot has a camera binding once its camera is created" ), CameraBinding.IsValid() ) || !TestNotNull( TEXT( "The shot has a camera cut track once its camera is created" ), CameraCutTrack ) )
    {
        return true;
    }

    const TArray<UMovieSceneSection*>& CameraCutSections = CameraCutTrack->GetAllSections();
    if( TestEqual( TEXT( "The camera cut track of the shot has 1 section once its camera is created" ), CameraCutSections.Num(), 1 ) )
    {
        const UMovieSceneSingleCameraCutSection* CameraCutSection = Cast<UMovieSceneSingleCameraCutSection>( CameraCutSections[0] );
        if( TestNotNull( TEXT( "The section of the camera cut track is a single camera cut section" ), CameraCutSection ) )
        {
            TestTrue( TEXT( "The camera cut of the shot is bound to the created camera" ), CameraCutSection->GetCameraBindingID().GetGuid() == CameraBinding );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreateCameraKeepsTheCameraOfTheShotTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreateCameraKeepsTheCameraOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreateCameraKeepsTheCameraOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    TestShot.CreateCamera();

    TestEqual( TEXT( "The world holds 1 new camera once a camera is asked twice for the same shot" ), TestShot.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreateCameraDoesNothingInReadOnlyShotTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreateCameraDoesNothingInReadOnlyShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreateCameraDoesNothingInReadOnlyShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.Shot->GetMovieScene()->SetReadOnly( true );

    TestShot.CreateCamera();

    TestEqual( TEXT( "The world holds no new camera once a camera is asked for a read-only shot" ), TestShot.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num(), 0 );

    TestShot.Shot->GetMovieScene()->SetReadOnly( false );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreateCameraDoesNothingWithoutCurrentViewportTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreateCameraDoesNothingWithoutCurrentViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreateCameraDoesNothingWithoutCurrentViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    {
        const TGuardValue<FLevelEditorViewportClient*> NoCurrentViewport( GCurrentLevelEditingViewportClient, nullptr );
        TestShot.CreateCamera();
    }

    TestEqual( TEXT( "The world holds no new camera once a camera is asked without current viewport" ), TestShot.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreatedCameraIsPilotedTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreatedCameraIsPiloted", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreatedCameraIsPilotedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    const ACineCameraActor* Camera = TestShot.CreateCamera();

    if( TestNotNull( TEXT( "The camera created in the root shot is spawned" ), Camera ) )
    {
        TestTrue( TEXT( "The current viewport is locked to the created camera" ), TestShot.Viewport.Client->IsActorLocked( Camera ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotCanSnapCameraIsFalseWithoutCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotCanSnapCameraIsFalseWithoutCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotCanSnapCameraIsFalseWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    TestFalse( TEXT( "No camera can be snapped to the viewport in a shot without camera" ), ShotSequenceTools::CanSnapCameraToViewport( TestShot.GetSequencer(), FrameToTick( 10 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotCanSnapCameraIsTrueWithCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotCanSnapCameraIsTrueWithCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotCanSnapCameraIsTrueWithCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    TestTrue( TEXT( "The camera of a shot can be snapped to the viewport" ), ShotSequenceTools::CanSnapCameraToViewport( TestShot.GetSequencer(), FrameToTick( 10 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSnapMovesTheCameraToTheViewLocationTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SnapMovesTheCameraToTheViewLocation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSnapMovesTheCameraToTheViewLocationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    TestShot.SnapCamera( 10, FVector( -50., 60., 70. ) );

    const ACineCameraActor* Camera = TestShot.GetCamera();
    if( TestNotNull( TEXT( "The camera of the root shot is spawned once snapped" ), Camera ) )
    {
        TestEqual( TEXT( "The snapped camera is at the new location of the view of the viewport" ), Camera->GetActorLocation(), FVector( -50., 60., 70. ), 0.01f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSnapKeysTheLocationAtTheFrameTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SnapKeysTheLocationAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSnapKeysTheLocationAtTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.CreateCamera();
    const FMovieSceneDoubleChannel* LocationX = TestShot.GetCameraTransformChannel( ToolsCameraTestLocationXChannel );
    if( !LocationX )
    {
        AddError( ToolsCameraTestNoChannelMessage );
        return false;
    }

    TestShot.SnapCamera( 10, FVector( -50., 60., 70. ) );

    // The frame 10 is the tick 10000
    if( TestEqual( TEXT( "The X location of a camera snapped once has 1 key" ), LocationX->GetNumKeys(), 1 ) )
    {
        TestEqual( TEXT( "The key of the X location of the snapped camera is at the frame of the snap" ), LocationX->GetTimes()[0].Value, 10000 );
        TestEqual( TEXT( "The key of the X location of the snapped camera is the X location of the view" ), LocationX->GetValues()[0].Value, -50., 0.01 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSnapKeysTheRotationAtTheFrameTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SnapKeysTheRotationAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSnapKeysTheRotationAtTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.CreateCamera();
    const FMovieSceneDoubleChannel* Yaw = TestShot.GetCameraTransformChannel( ToolsCameraTestYawChannel );
    if( !Yaw )
    {
        AddError( ToolsCameraTestNoChannelMessage );
        return false;
    }

    TestShot.Viewport.Client->SetViewRotation( FRotator( 0., 45., 0. ) );
    ShotSequenceTools::SnapCameraToViewport( TestShot.GetSequencer(), FrameToTick( 10 ) );

    // The frame 10 is the tick 10000
    if( TestEqual( TEXT( "The yaw of a camera snapped once has 1 key" ), Yaw->GetNumKeys(), 1 ) )
    {
        TestEqual( TEXT( "The key of the yaw of the snapped camera is at the frame of the snap" ), Yaw->GetTimes()[0].Value, 10000 );
        TestEqual( TEXT( "The key of the yaw of the snapped camera is the yaw of the view" ), Yaw->GetValues()[0].Value, 45., 0.01 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraFirstSnapSetsTheDefaultOfTheChannelTest, "Odyssey.Epos.TracksEditor.ToolsCamera.FirstSnapSetsTheDefaultOfTheChannel", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraFirstSnapSetsTheDefaultOfTheChannelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.CreateCamera();
    const FMovieSceneDoubleChannel* LocationX = TestShot.GetCameraTransformChannel( ToolsCameraTestLocationXChannel );
    if( !LocationX )
    {
        AddError( ToolsCameraTestNoChannelMessage );
        return false;
    }

    TestShot.SnapCamera( 10, FVector( -50., 60., 70. ) );

    const TOptional<double> DefaultX = LocationX->GetDefault();
    if( TestTrue( TEXT( "The X location of a camera snapped once has a default value" ), DefaultX.IsSet() ) )
    {
        TestEqual( TEXT( "The default X location of a camera snapped once is the X location of the view" ), DefaultX.GetValue(), -50., 0.01 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSnapPilotsTheCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SnapPilotsTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSnapPilotsTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    UnlockToolsCameraTestViewport( TestShot.Viewport.Client.Get() );

    TestShot.SnapCamera( 10, FVector( -50., 60., 70. ) );

    TestTrue( TEXT( "The current viewport is locked to the camera once the camera is snapped to it" ), TestShot.Viewport.Client->IsActorLocked( TestShot.GetCamera() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSnapDoesNothingInReadOnlyShotTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SnapDoesNothingInReadOnlyShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSnapDoesNothingInReadOnlyShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.CreateCamera();
    const FMovieSceneDoubleChannel* LocationX = TestShot.GetCameraTransformChannel( ToolsCameraTestLocationXChannel );
    if( !LocationX )
    {
        AddError( ToolsCameraTestNoChannelMessage );
        return false;
    }
    TestShot.Shot->GetMovieScene()->SetReadOnly( true );

    TestShot.SnapCamera( 10, FVector( -50., 60., 70. ) );

    TestEqual( TEXT( "The X location of the camera of a read-only shot has no key once snapped" ), LocationX->GetNumKeys(), 0 );

    TestShot.Shot->GetMovieScene()->SetReadOnly( false );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSnapDoesNothingWithoutCurrentViewportTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SnapDoesNothingWithoutCurrentViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSnapDoesNothingWithoutCurrentViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.CreateCamera();
    const FMovieSceneDoubleChannel* LocationX = TestShot.GetCameraTransformChannel( ToolsCameraTestLocationXChannel );
    if( !LocationX )
    {
        AddError( ToolsCameraTestNoChannelMessage );
        return false;
    }

    {
        const TGuardValue<FLevelEditorViewportClient*> NoCurrentViewport( GCurrentLevelEditingViewportClient, nullptr );
        ShotSequenceTools::SnapCameraToViewport( TestShot.GetSequencer(), FrameToTick( 10 ) );
    }

    TestEqual( TEXT( "The X location of the camera has no key once snapped without current viewport" ), LocationX->GetNumKeys(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraDeleteCameraKeyRemovesTheGivenKeysTest, "Odyssey.Epos.TracksEditor.ToolsCamera.DeleteCameraKeyRemovesTheGivenKeys", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraDeleteCameraKeyRemovesTheGivenKeysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.CreateCamera();
    TestShot.SnapCamera( 10, FVector( -50., 60., 70. ) );
    UMovieSceneSection* TransformSection = TestShot.GetCameraTransformSection();
    FMovieSceneDoubleChannel* LocationX = TestShot.GetCameraTransformChannel( ToolsCameraTestLocationXChannel );
    FMovieSceneDoubleChannel* LocationZ = TestShot.GetCameraTransformChannel( ToolsCameraTestLocationZChannel );
    if( !TransformSection || !LocationX || !LocationZ || LocationX->GetNumKeys() != 1 || LocationZ->GetNumKeys() != 1 )
    {
        AddError( TEXT( "The X and Z locations of the camera of the test do not have 1 key each" ) );
        return false;
    }
    const FName DoubleChannelTypeName = FMovieSceneDoubleChannel::StaticStruct()->GetFName();
    TArray<TWeakObjectPtr<UMovieSceneSection>> Sections;
    Sections.Add( TransformSection );
    Sections.Add( TransformSection );
    TArray<FMovieSceneChannelHandle> ChannelHandles;
    ChannelHandles.Add( TransformSection->GetChannelProxy().MakeHandle( DoubleChannelTypeName, ToolsCameraTestLocationXChannel ) );
    ChannelHandles.Add( TransformSection->GetChannelProxy().MakeHandle( DoubleChannelTypeName, ToolsCameraTestLocationZChannel ) );
    TArray<FKeyHandle> KeyHandles;
    KeyHandles.Add( LocationX->GetData().GetHandle( 0 ) );
    KeyHandles.Add( LocationZ->GetData().GetHandle( 0 ) );

    ShotSequenceTools::DeleteCameraKey( TestShot.GetSequencer(), Sections, ChannelHandles, KeyHandles );

    TestEqual( TEXT( "The X location of the camera has no key once its key is deleted" ), LocationX->GetNumKeys(), 0 );
    TestEqual( TEXT( "The Z location of the camera has no key once its key is deleted" ), LocationZ->GetNumKeys(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraDeleteCameraKeyKeepsTheOtherKeysTest, "Odyssey.Epos.TracksEditor.ToolsCamera.DeleteCameraKeyKeepsTheOtherKeys", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraDeleteCameraKeyKeepsTheOtherKeysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.CreateCamera();
    TestShot.SnapCamera( 10, FVector( -50., 60., 70. ) );
    UMovieSceneSection* TransformSection = TestShot.GetCameraTransformSection();
    FMovieSceneDoubleChannel* LocationX = TestShot.GetCameraTransformChannel( ToolsCameraTestLocationXChannel );
    const FMovieSceneDoubleChannel* LocationY = TestShot.GetCameraTransformChannel( ToolsCameraTestLocationYChannel );
    if( !TransformSection || !LocationX || !LocationY || LocationX->GetNumKeys() != 1 || LocationY->GetNumKeys() != 1 )
    {
        AddError( TEXT( "The X and Y locations of the camera of the test do not have 1 key each" ) );
        return false;
    }
    TArray<TWeakObjectPtr<UMovieSceneSection>> Sections;
    Sections.Add( TransformSection );
    TArray<FMovieSceneChannelHandle> ChannelHandles;
    ChannelHandles.Add( TransformSection->GetChannelProxy().MakeHandle( FMovieSceneDoubleChannel::StaticStruct()->GetFName(), ToolsCameraTestLocationXChannel ) );
    TArray<FKeyHandle> KeyHandles;
    KeyHandles.Add( LocationX->GetData().GetHandle( 0 ) );

    ShotSequenceTools::DeleteCameraKey( TestShot.GetSequencer(), Sections, ChannelHandles, KeyHandles );

    TestEqual( TEXT( "The Y location of the camera keeps its key once the key of the X location is deleted" ), LocationY->GetNumKeys(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotCanPilotCameraIsFalseWithoutCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotCanPilotCameraIsFalseWithoutCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotCanPilotCameraIsFalseWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    TestFalse( TEXT( "No camera can be piloted in a shot without camera" ), ShotSequenceTools::CanPilotCamera( TestShot.GetSequencer(), FrameToTick( 0 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotCanPilotCameraIsTrueWithSpawnedCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotCanPilotCameraIsTrueWithSpawnedCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotCanPilotCameraIsTrueWithSpawnedCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    TestTrue( TEXT( "The spawned camera of a shot can be piloted" ), ShotSequenceTools::CanPilotCamera( TestShot.GetSequencer(), FrameToTick( 0 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotCanEjectCameraIsFalseWithoutCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotCanEjectCameraIsFalseWithoutCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotCanEjectCameraIsFalseWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    TestFalse( TEXT( "No camera can be ejected in a shot without camera" ), ShotSequenceTools::CanEjectCamera( TestShot.GetSequencer(), FrameToTick( 0 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotCanEjectCameraIsTrueWithSpawnedCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotCanEjectCameraIsTrueWithSpawnedCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotCanEjectCameraIsTrueWithSpawnedCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    TestTrue( TEXT( "The spawned camera of a shot can be ejected" ), ShotSequenceTools::CanEjectCamera( TestShot.GetSequencer(), FrameToTick( 0 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraIsPilotingCameraIsFalseWithoutCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.IsPilotingCameraIsFalseWithoutCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraIsPilotingCameraIsFalseWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    TestFalse( TEXT( "No camera is piloted in a shot without camera" ), ShotSequenceTools::IsPilotingCamera( TestShot.GetSequencer() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraIsPilotingCameraIsTrueOnceTheViewportIsLockedToTheCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.IsPilotingCameraIsTrueOnceTheViewportIsLockedToTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraIsPilotingCameraIsTrueOnceTheViewportIsLockedToTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    ACineCameraActor* Camera = TestShot.CreateCamera();
    if( !Camera )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    UnlockToolsCameraTestViewport( TestShot.Viewport.Client.Get() );

    LockToolsCameraTestViewport( TestShot.Viewport.Client.Get(), Camera );

    TestTrue( TEXT( "The camera of the shot is piloted once the current viewport is locked to it" ), ShotSequenceTools::IsPilotingCamera( TestShot.GetSequencer() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraIsPilotingCameraIsFalseOnceTheViewportIsUnlockedTest, "Odyssey.Epos.TracksEditor.ToolsCamera.IsPilotingCameraIsFalseOnceTheViewportIsUnlocked", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraIsPilotingCameraIsFalseOnceTheViewportIsUnlockedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    UnlockToolsCameraTestViewport( TestShot.Viewport.Client.Get() );

    TestFalse( TEXT( "The camera of the shot is not piloted once the current viewport is locked to no actor" ), ShotSequenceTools::IsPilotingCamera( TestShot.GetSequencer() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraIsPilotingCameraIsFalseWithoutCurrentViewportTest, "Odyssey.Epos.TracksEditor.ToolsCamera.IsPilotingCameraIsFalseWithoutCurrentViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraIsPilotingCameraIsFalseWithoutCurrentViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    ACineCameraActor* Camera = TestShot.CreateCamera();
    if( !Camera )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    LockToolsCameraTestViewport( TestShot.Viewport.Client.Get(), Camera );

    bool bIsPiloting = true;
    {
        const TGuardValue<FLevelEditorViewportClient*> NoCurrentViewport( GCurrentLevelEditingViewportClient, nullptr );
        bIsPiloting = ShotSequenceTools::IsPilotingCamera( TestShot.GetSequencer() );
    }

    TestFalse( TEXT( "The camera of the shot is not piloted without current viewport" ), bIsPiloting );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraPilotCameraLocksTheViewportToTheCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.PilotCameraLocksTheViewportToTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraPilotCameraLocksTheViewportToTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    UnlockToolsCameraTestViewport( TestShot.Viewport.Client.Get() );

    ShotSequenceTools::PilotCamera( TestShot.GetSequencer(), FrameToTick( 0 ) );

    TestTrue( TEXT( "The current viewport is locked to the camera of the shot once the camera is piloted" ), TestShot.Viewport.Client->IsActorLocked( TestShot.GetCamera() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraPilotCameraDoesNothingWithoutCinematicControlTest, "Odyssey.Epos.TracksEditor.ToolsCamera.PilotCameraDoesNothingWithoutCinematicControl", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraPilotCameraDoesNothingWithoutCinematicControlTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    UnlockToolsCameraTestViewport( TestShot.Viewport.Client.Get() );
    TestShot.Viewport.Client->SetAllowCinematicControl( false );

    ShotSequenceTools::PilotCamera( TestShot.GetSequencer(), FrameToTick( 0 ) );

    TestFalse( TEXT( "A viewport which does not allow the cinematic control is not locked to the camera once the camera is piloted" ), TestShot.Viewport.Client->IsActorLocked( TestShot.GetCamera() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraEjectCameraUnlocksTheViewportTest, "Odyssey.Epos.TracksEditor.ToolsCamera.EjectCameraUnlocksTheViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraEjectCameraUnlocksTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    ACineCameraActor* Camera = TestShot.CreateCamera();
    if( !Camera )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    LockToolsCameraTestViewport( TestShot.Viewport.Client.Get(), Camera );

    ShotSequenceTools::EjectCamera( TestShot.GetSequencer(), FrameToTick( 0 ) );

    TestFalse( TEXT( "The current viewport is locked to no actor once the camera of the shot is ejected" ), TestShot.Viewport.Client->IsAnyActorLocked() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraEjectCameraDoesNothingWithoutCinematicControlTest, "Odyssey.Epos.TracksEditor.ToolsCamera.EjectCameraDoesNothingWithoutCinematicControl", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraEjectCameraDoesNothingWithoutCinematicControlTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    ACineCameraActor* Camera = TestShot.CreateCamera();
    if( !Camera )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    LockToolsCameraTestViewport( TestShot.Viewport.Client.Get(), Camera );
    TestShot.Viewport.Client->SetAllowCinematicControl( false );

    ShotSequenceTools::EjectCamera( TestShot.GetSequencer(), FrameToTick( 0 ) );

    TestTrue( TEXT( "A viewport which does not allow the cinematic control stays locked to the camera once the camera is ejected" ), TestShot.Viewport.Client->IsActorLocked( TestShot.GetCamera() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotHasPreviousCameraPositionIsTrueAfterAKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotHasPreviousCameraPositionIsTrueAfterAKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotHasPreviousCameraPositionIsTrueAfterAKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestShot.SnapCamera( 10, FVector( -50., 60., 70. ) );
    TestShot.SnapCamera( 20, FVector( 400., 60., 70. ) );

    TestTrue( TEXT( "The frame 15 of a shot whose camera is keyed on the frames 10 and 20 has a previous camera position" ), ShotSequenceTools::HasPreviousCameraPosition( TestShot.GetSequencer(), FrameToTick( 15 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotHasPreviousCameraPositionIsFalseOnTheFirstKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotHasPreviousCameraPositionIsFalseOnTheFirstKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotHasPreviousCameraPositionIsFalseOnTheFirstKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestShot.SnapCamera( 10, FVector( -50., 60., 70. ) );
    TestShot.SnapCamera( 20, FVector( 400., 60., 70. ) );
    if( !TestShot.HasCameraKeys( 2 ) )
    {
        AddError( ToolsCameraTestNotKeyedTwiceMessage );
        return false;
    }

    TestFalse( TEXT( "The frame 10 of a shot whose camera is keyed on the frames 10 and 20 has no previous camera position" ), ShotSequenceTools::HasPreviousCameraPosition( TestShot.GetSequencer(), FrameToTick( 10 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotHasNextCameraPositionIsTrueBeforeAKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotHasNextCameraPositionIsTrueBeforeAKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotHasNextCameraPositionIsTrueBeforeAKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestShot.SnapCamera( 10, FVector( -50., 60., 70. ) );
    TestShot.SnapCamera( 20, FVector( 400., 60., 70. ) );

    TestTrue( TEXT( "The frame 15 of a shot whose camera is keyed on the frames 10 and 20 has a next camera position" ), ShotSequenceTools::HasNextCameraPosition( TestShot.GetSequencer(), FrameToTick( 15 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotHasNextCameraPositionIsFalseOnTheLastKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotHasNextCameraPositionIsFalseOnTheLastKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotHasNextCameraPositionIsFalseOnTheLastKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestShot.SnapCamera( 10, FVector( -50., 60., 70. ) );
    TestShot.SnapCamera( 20, FVector( 400., 60., 70. ) );
    if( !TestShot.HasCameraKeys( 2 ) )
    {
        AddError( ToolsCameraTestNotKeyedTwiceMessage );
        return false;
    }

    TestFalse( TEXT( "The frame 20 of a shot whose camera is keyed on the frames 10 and 20 has no next camera position" ), ShotSequenceTools::HasNextCameraPosition( TestShot.GetSequencer(), FrameToTick( 20 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotHasPreviousCameraPositionIsFalseWithoutCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotHasPreviousCameraPositionIsFalseWithoutCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotHasPreviousCameraPositionIsFalseWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    TestFalse( TEXT( "A shot without camera has no previous camera position" ), ShotSequenceTools::HasPreviousCameraPosition( TestShot.GetSequencer(), FrameToTick( 15 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotHasNextCameraPositionIsFalseWithoutCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotHasNextCameraPositionIsFalseWithoutCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotHasNextCameraPositionIsFalseWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    TestFalse( TEXT( "A shot without camera has no next camera position" ), ShotSequenceTools::HasNextCameraPosition( TestShot.GetSequencer(), FrameToTick( 15 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanCreateCameraIsTrueInShotWithoutCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanCreateCameraIsTrueInShotWithoutCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanCreateCameraIsTrueInShotWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }

    // The frame 60 of the board is in SecondShot
    TestTrue( TEXT( "A camera can be created at a frame of the board playing a shot without camera" ), BoardSequenceTools::CanCreateCamera( TestBoard.GetSequencer(), FrameToTick( 60 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanCreateCameraIsFalseWithoutSectionAtTheFrameTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanCreateCameraIsFalseWithoutSectionAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanCreateCameraIsFalseWithoutSectionAtTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }

    // The sections of the board end at the frame 96
    TestFalse( TEXT( "No camera can be created at a frame of the board after its last section" ), BoardSequenceTools::CanCreateCamera( TestBoard.GetSequencer(), FrameToTick( 200 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanCreateCameraIsFalseInShotWithCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanCreateCameraIsFalseInShotWithCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanCreateCameraIsFalseInShotWithCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    TestFalse( TEXT( "No camera can be created at a frame of the board playing a shot which has its camera" ), BoardSequenceTools::CanCreateCamera( TestBoard.GetSequencer(), FrameToTick( 60 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanCreateCameraIsFalseInNestedBoardTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanCreateCameraIsFalseInNestedBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanCreateCameraIsFalseInNestedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestNestedBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }

    TestFalse( TEXT( "No camera can be created at a frame of the board playing a nested board" ), BoardSequenceTools::CanCreateCamera( TestBoard.GetSequencer(), FrameToTick( 10 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCreateCameraInSectionCreatesTheCameraOfItsShotTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCreateCameraInSectionCreatesTheCameraOfItsShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCreateCameraInSectionCreatesTheCameraOfItsShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }

    const ACineCameraActor* Camera = TestBoard.CreateSecondCamera();

    if( TestNotNull( TEXT( "The camera created in the shot of a section of the board is spawned" ), Camera ) )
    {
        TestEqual( TEXT( "The camera created in the shot of a section of the board is at the location of the view of the viewport" ), Camera->GetActorLocation(), FVector( 100., 200., 300. ), 0.01f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCreateCameraInSectionDoesNothingOutsideTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCreateCameraInSectionDoesNothingOutsideTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCreateCameraInSectionDoesNothingOutsideTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }

    // The frame 10 of the board is in FirstShot, not in the section of SecondShot
    BoardSequenceTools::CreateCameraWithAnimation( TestBoard.GetSequencer(), *TestBoard.SecondShotSection, FrameToTick( 10 ), MakeToolsCameraTestCameraArgs( true ), MakeToolsCameraTestAnimationArgs( TestBoard.Animations.CreateWithoutCell(), true ) );

    TestFalse( TEXT( "The shot of a section has no camera once a camera is asked at a frame outside the section" ), TestBoard.GetCameraBinding( *TestBoard.SecondShotSection ).IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCreateCameraInSectionDoesNothingInNestedBoardTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCreateCameraInSectionDoesNothingInNestedBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCreateCameraInSectionDoesNothingInNestedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestNestedBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }

    BoardSequenceTools::CreateCameraWithAnimation( TestBoard.GetSequencer(), *TestBoard.NestedBoardSection, FrameToTick( 10 ), MakeToolsCameraTestCameraArgs( true ), MakeToolsCameraTestAnimationArgs( TestBoard.Animations.CreateWithoutCell(), true ) );

    TestEqual( TEXT( "The world holds no new camera once a camera is asked in a section playing a nested board" ), TestBoard.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCreateCameraAtFrameCreatesTheCameraOfTheShotAtTheFrameTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCreateCameraAtFrameCreatesTheCameraOfTheShotAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCreateCameraAtFrameCreatesTheCameraOfTheShotAtTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    TestBoard.TestSequencer.GoToFrame( 50 );

    // The frame 50 of the board is in SecondShot
    BoardSequenceTools::CreateCameraWithAnimation( TestBoard.GetSequencer(), FrameToTick( 50 ), MakeToolsCameraTestCameraArgs( true ), MakeToolsCameraTestAnimationArgs( TestBoard.Animations.CreateWithoutCell(), true ) );

    TestTrue( TEXT( "The shot played at the frame of the board has a camera once a camera is asked at this frame" ), TestBoard.GetCameraBinding( *TestBoard.SecondShotSection ).IsValid() );
    TestFalse( TEXT( "The other shot of the board has no camera once a camera is asked at a frame of the board" ), TestBoard.GetCameraBinding( *TestBoard.FirstShotSection ).IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCreateCameraMovesTheTimeToTheStartOfTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCreateCameraMovesTheTimeToTheStartOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCreateCameraMovesTheTimeToTheStartOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }

    // The camera is asked while the time is at the frame 50 of the board
    TestBoard.CreateSecondCamera();

    // The section of SecondShot starts at the frame 48 of the board: the tick 48000
    TestEqual( TEXT( "The time of the board is at the start of the section of the shot once its camera is created" ), TestBoard.GetSequencer()->GetGlobalTime().Time.GetFrame().Value, 48000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanSnapCameraInSectionIsTrueWithCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanSnapCameraInSectionIsTrueWithCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanSnapCameraInSectionIsTrueWithCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    TestTrue( TEXT( "The camera of the shot of a section can be snapped to the viewport at a frame of the section" ), BoardSequenceTools::CanSnapCameraToViewport( TestBoard.GetSequencer(), *TestBoard.SecondShotSection, FrameToTick( 60 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanSnapCameraInSectionIsFalseOutsideTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanSnapCameraInSectionIsFalseOutsideTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanSnapCameraInSectionIsFalseOutsideTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    // The frame 10 of the board is in FirstShot, not in the section of SecondShot
    TestFalse( TEXT( "The camera of the shot of a section cannot be snapped to the viewport at a frame outside the section" ), BoardSequenceTools::CanSnapCameraToViewport( TestBoard.GetSequencer(), *TestBoard.SecondShotSection, FrameToTick( 10 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanSnapCameraInSectionIsFalseWithoutCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanSnapCameraInSectionIsFalseWithoutCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanSnapCameraInSectionIsFalseWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    // Only SecondShot has a camera
    TestFalse( TEXT( "No camera can be snapped to the viewport in a section whose shot has no camera" ), BoardSequenceTools::CanSnapCameraToViewport( TestBoard.GetSequencer(), *TestBoard.FirstShotSection, FrameToTick( 10 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanSnapCameraInSectionIsFalseInNestedBoardTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanSnapCameraInSectionIsFalseInNestedBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanSnapCameraInSectionIsFalseInNestedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestNestedBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }

    TestFalse( TEXT( "No camera can be snapped to the viewport in a section playing a nested board" ), BoardSequenceTools::CanSnapCameraToViewport( TestBoard.GetSequencer(), *TestBoard.NestedBoardSection, FrameToTick( 10 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanSnapCameraAtFrameIsTrueWithCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanSnapCameraAtFrameIsTrueWithCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanSnapCameraAtFrameIsTrueWithCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    TestTrue( TEXT( "A camera can be snapped to the viewport at a frame of the board playing a shot which has its camera" ), BoardSequenceTools::CanSnapCameraToViewport( TestBoard.GetSequencer(), FrameToTick( 60 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanSnapCameraAtFrameIsFalseWithoutSectionAtTheFrameTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanSnapCameraAtFrameIsFalseWithoutSectionAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanSnapCameraAtFrameIsFalseWithoutSectionAtTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    // The sections of the board end at the frame 96
    TestFalse( TEXT( "No camera can be snapped to the viewport at a frame of the board after its last section" ), BoardSequenceTools::CanSnapCameraToViewport( TestBoard.GetSequencer(), FrameToTick( 200 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardSnapCameraInSectionKeysTheFrameOfTheShotTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardSnapCameraInSectionKeysTheFrameOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardSnapCameraInSectionKeysTheFrameOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    TestBoard.CreateSecondCamera();
    const FMovieSceneDoubleChannel* LocationX = TestBoard.GetSecondCameraTransformChannel( ToolsCameraTestLocationXChannel );
    if( !LocationX )
    {
        AddError( ToolsCameraTestNoChannelMessage );
        return false;
    }

    TestBoard.SnapSecondCamera( 58, FVector( -50., 60., 70. ) );

    // The frame 58 of the board is the frame 10 of SecondShot: the tick 10000
    if( TestEqual( TEXT( "The X location of the camera of a shot snapped once from the board has 1 key" ), LocationX->GetNumKeys(), 1 ) )
    {
        TestEqual( TEXT( "The key of the camera snapped from the board is at the frame of the shot played at the frame of the snap" ), LocationX->GetTimes()[0].Value, 10000 );
        TestEqual( TEXT( "The key of the X location of the camera snapped from the board is the X location of the view" ), LocationX->GetValues()[0].Value, -50., 0.01 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardSnapCameraInSectionDoesNothingOutsideTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardSnapCameraInSectionDoesNothingOutsideTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardSnapCameraInSectionDoesNothingOutsideTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    TestBoard.CreateSecondCamera();
    const FMovieSceneDoubleChannel* LocationX = TestBoard.GetSecondCameraTransformChannel( ToolsCameraTestLocationXChannel );
    if( !LocationX )
    {
        AddError( ToolsCameraTestNoChannelMessage );
        return false;
    }

    // The frame 10 of the board is in FirstShot, not in the section of SecondShot
    TestBoard.SnapSecondCamera( 10, FVector( -50., 60., 70. ) );

    TestEqual( TEXT( "The X location of the camera of a shot has no key once snapped at a frame outside its section" ), LocationX->GetNumKeys(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardSnapCameraAtFrameKeysTheFrameOfTheShotTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardSnapCameraAtFrameKeysTheFrameOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardSnapCameraAtFrameKeysTheFrameOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    TestBoard.CreateSecondCamera();
    const FMovieSceneDoubleChannel* LocationX = TestBoard.GetSecondCameraTransformChannel( ToolsCameraTestLocationXChannel );
    if( !LocationX )
    {
        AddError( ToolsCameraTestNoChannelMessage );
        return false;
    }

    TestBoard.Viewport.Client->SetViewLocation( FVector( -50., 60., 70. ) );
    BoardSequenceTools::SnapCameraToViewport( TestBoard.GetSequencer(), FrameToTick( 58 ) );

    // The frame 58 of the board is the frame 10 of SecondShot: the tick 10000
    if( TestEqual( TEXT( "The X location of the camera of the shot played at the frame of the snap has 1 key" ), LocationX->GetNumKeys(), 1 ) )
    {
        TestEqual( TEXT( "The key of the camera snapped at a frame of the board is at the frame of the shot played at this frame" ), LocationX->GetTimes()[0].Value, 10000 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardDeleteCameraKeyRemovesTheKeyOfTheShotTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardDeleteCameraKeyRemovesTheKeyOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardDeleteCameraKeyRemovesTheKeyOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    TestBoard.CreateSecondCamera();
    TestBoard.SnapSecondCamera( 58, FVector( -50., 60., 70. ) );
    UMovieSceneSection* TransformSection = TestBoard.GetSecondCameraTransformSection();
    FMovieSceneDoubleChannel* LocationX = TestBoard.GetSecondCameraTransformChannel( ToolsCameraTestLocationXChannel );
    if( !TransformSection || !LocationX || LocationX->GetNumKeys() != 1 )
    {
        AddError( TEXT( "The X location of the camera of the test does not have 1 key" ) );
        return false;
    }
    TArray<TWeakObjectPtr<UMovieSceneSection>> Sections;
    Sections.Add( TransformSection );
    TArray<FMovieSceneChannelHandle> ChannelHandles;
    ChannelHandles.Add( TransformSection->GetChannelProxy().MakeHandle( FMovieSceneDoubleChannel::StaticStruct()->GetFName(), ToolsCameraTestLocationXChannel ) );
    TArray<FKeyHandle> KeyHandles;
    KeyHandles.Add( LocationX->GetData().GetHandle( 0 ) );

    BoardSequenceTools::DeleteCameraKey( TestBoard.GetSequencer(), *TestBoard.SecondShotSection, Sections, ChannelHandles, KeyHandles );

    TestEqual( TEXT( "The X location of the camera of the shot has no key once its key is deleted from the board" ), LocationX->GetNumKeys(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanPilotCameraInSectionIsTrueWithSpawnedCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanPilotCameraInSectionIsTrueWithSpawnedCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanPilotCameraInSectionIsTrueWithSpawnedCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    TestTrue( TEXT( "The spawned camera of the shot of a section can be piloted at a frame of the section" ), BoardSequenceTools::CanPilotCamera( TestBoard.GetSequencer(), *TestBoard.SecondShotSection, FrameToTick( 60 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanPilotCameraInSectionIsFalseOutsideTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanPilotCameraInSectionIsFalseOutsideTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanPilotCameraInSectionIsFalseOutsideTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    // The frame 10 of the board is in FirstShot, not in the section of SecondShot
    TestFalse( TEXT( "The camera of the shot of a section cannot be piloted at a frame outside the section" ), BoardSequenceTools::CanPilotCamera( TestBoard.GetSequencer(), *TestBoard.SecondShotSection, FrameToTick( 10 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanPilotCameraInSectionIsFalseInNestedBoardTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanPilotCameraInSectionIsFalseInNestedBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanPilotCameraInSectionIsFalseInNestedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestNestedBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }

    TestFalse( TEXT( "No camera can be piloted in a section playing a nested board" ), BoardSequenceTools::CanPilotCamera( TestBoard.GetSequencer(), *TestBoard.NestedBoardSection, FrameToTick( 10 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanPilotCameraInSectionIsFalseWhileTheCameraIsNotSpawnedTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanPilotCameraInSectionIsFalseWhileTheCameraIsNotSpawned", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanPilotCameraInSectionIsFalseWhileTheCameraIsNotSpawnedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    // The time is in FirstShot: the spawnable camera of SecondShot is not in the world
    TestBoard.TestSequencer.GoToFrame( 10 );

    TestFalse( TEXT( "The camera of the shot of a section cannot be piloted while the time of the board is in another shot" ), BoardSequenceTools::CanPilotCamera( TestBoard.GetSequencer(), *TestBoard.SecondShotSection, FrameToTick( 60 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanPilotCameraAtFrameIsTrueWithSpawnedCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanPilotCameraAtFrameIsTrueWithSpawnedCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanPilotCameraAtFrameIsTrueWithSpawnedCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    TestTrue( TEXT( "A camera can be piloted at a frame of the board playing a shot whose camera is spawned" ), BoardSequenceTools::CanPilotCamera( TestBoard.GetSequencer(), FrameToTick( 60 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanPilotCameraAtFrameIsFalseWithoutSectionAtTheFrameTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanPilotCameraAtFrameIsFalseWithoutSectionAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanPilotCameraAtFrameIsFalseWithoutSectionAtTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    // The sections of the board end at the frame 96
    TestFalse( TEXT( "No camera can be piloted at a frame of the board after its last section" ), BoardSequenceTools::CanPilotCamera( TestBoard.GetSequencer(), FrameToTick( 200 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanEjectCameraInSectionIsTrueWithSpawnedCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanEjectCameraInSectionIsTrueWithSpawnedCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanEjectCameraInSectionIsTrueWithSpawnedCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    TestTrue( TEXT( "The spawned camera of the shot of a section can be ejected at a frame of the section" ), BoardSequenceTools::CanEjectCamera( TestBoard.GetSequencer(), *TestBoard.SecondShotSection, FrameToTick( 60 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardCanEjectCameraInSectionIsFalseOutsideTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardCanEjectCameraInSectionIsFalseOutsideTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardCanEjectCameraInSectionIsFalseOutsideTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    // The frame 10 of the board is in FirstShot, not in the section of SecondShot
    TestFalse( TEXT( "The camera of the shot of a section cannot be ejected at a frame outside the section" ), BoardSequenceTools::CanEjectCamera( TestBoard.GetSequencer(), *TestBoard.SecondShotSection, FrameToTick( 10 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardPilotCameraInSectionLocksTheViewportTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardPilotCameraInSectionLocksTheViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardPilotCameraInSectionLocksTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    UnlockToolsCameraTestViewport( TestBoard.Viewport.Client.Get() );

    BoardSequenceTools::PilotCamera( TestBoard.GetSequencer(), *TestBoard.SecondShotSection, FrameToTick( 60 ) );

    TestTrue( TEXT( "The current viewport is locked to the camera of the shot of the section once the camera is piloted at a frame of the section" ), TestBoard.Viewport.Client->IsActorLocked( TestBoard.GetCamera( *TestBoard.SecondShotSection ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardPilotCameraInSectionDoesNothingOutsideTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardPilotCameraInSectionDoesNothingOutsideTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardPilotCameraInSectionDoesNothingOutsideTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    UnlockToolsCameraTestViewport( TestBoard.Viewport.Client.Get() );

    // The frame 10 of the board is in FirstShot, not in the section of SecondShot
    BoardSequenceTools::PilotCamera( TestBoard.GetSequencer(), *TestBoard.SecondShotSection, FrameToTick( 10 ) );

    TestFalse( TEXT( "The current viewport is locked to no actor once the camera of a section is piloted at a frame outside the section" ), TestBoard.Viewport.Client->IsAnyActorLocked() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardPilotCameraAtFrameLocksTheViewportTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardPilotCameraAtFrameLocksTheViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardPilotCameraAtFrameLocksTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    UnlockToolsCameraTestViewport( TestBoard.Viewport.Client.Get() );

    BoardSequenceTools::PilotCamera( TestBoard.GetSequencer(), FrameToTick( 60 ) );

    TestTrue( TEXT( "The current viewport is locked to the camera of the shot played at the frame of the board where the camera is piloted" ), TestBoard.Viewport.Client->IsActorLocked( TestBoard.GetCamera( *TestBoard.SecondShotSection ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardEjectCameraInSectionUnlocksTheViewportTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardEjectCameraInSectionUnlocksTheViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardEjectCameraInSectionUnlocksTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    ACineCameraActor* Camera = TestBoard.CreateSecondCamera();
    if( !Camera )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    LockToolsCameraTestViewport( TestBoard.Viewport.Client.Get(), Camera );

    BoardSequenceTools::EjectCamera( TestBoard.GetSequencer(), *TestBoard.SecondShotSection, FrameToTick( 60 ) );

    TestFalse( TEXT( "The current viewport is locked to no actor once the camera of the section is ejected at a frame of the section" ), TestBoard.Viewport.Client->IsAnyActorLocked() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardEjectCameraInSectionDoesNothingOutsideTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardEjectCameraInSectionDoesNothingOutsideTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardEjectCameraInSectionDoesNothingOutsideTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    ACineCameraActor* Camera = TestBoard.CreateSecondCamera();
    if( !Camera )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    LockToolsCameraTestViewport( TestBoard.Viewport.Client.Get(), Camera );

    // The frame 10 of the board is in FirstShot, not in the section of SecondShot
    BoardSequenceTools::EjectCamera( TestBoard.GetSequencer(), *TestBoard.SecondShotSection, FrameToTick( 10 ) );

    TestTrue( TEXT( "The current viewport stays locked to the camera of a section once the camera is ejected at a frame outside the section" ), TestBoard.Viewport.Client->IsActorLocked( TestBoard.GetCamera( *TestBoard.SecondShotSection ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardEjectCameraAtFrameUnlocksTheViewportTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardEjectCameraAtFrameUnlocksTheViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardEjectCameraAtFrameUnlocksTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    ACineCameraActor* Camera = TestBoard.CreateSecondCamera();
    if( !Camera )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    LockToolsCameraTestViewport( TestBoard.Viewport.Client.Get(), Camera );

    BoardSequenceTools::EjectCamera( TestBoard.GetSequencer(), FrameToTick( 60 ) );

    TestFalse( TEXT( "The current viewport is locked to no actor once the camera is ejected at a frame of the board playing its shot" ), TestBoard.Viewport.Client->IsAnyActorLocked() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardIsPilotingCameraInSectionIsTrueOnceTheViewportIsLockedTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardIsPilotingCameraInSectionIsTrueOnceTheViewportIsLocked", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardIsPilotingCameraInSectionIsTrueOnceTheViewportIsLockedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    ACineCameraActor* Camera = TestBoard.CreateSecondCamera();
    if( !Camera )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    UnlockToolsCameraTestViewport( TestBoard.Viewport.Client.Get() );

    LockToolsCameraTestViewport( TestBoard.Viewport.Client.Get(), Camera );

    TestTrue( TEXT( "The camera of the shot of a section is piloted once the current viewport is locked to it" ), BoardSequenceTools::IsPilotingCamera( TestBoard.GetSequencer(), *TestBoard.SecondShotSection ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardIsPilotingCameraAtFrameIsTrueOnceTheViewportIsLockedTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardIsPilotingCameraAtFrameIsTrueOnceTheViewportIsLocked", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardIsPilotingCameraAtFrameIsTrueOnceTheViewportIsLockedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    ACineCameraActor* Camera = TestBoard.CreateSecondCamera();
    if( !Camera )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    UnlockToolsCameraTestViewport( TestBoard.Viewport.Client.Get() );

    LockToolsCameraTestViewport( TestBoard.Viewport.Client.Get(), Camera );

    TestTrue( TEXT( "The camera of the shot played at a frame of the board is piloted once the current viewport is locked to it" ), BoardSequenceTools::IsPilotingCamera( TestBoard.GetSequencer(), FrameToTick( 60 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardIsPilotingCameraAtFrameIsFalseWithoutSectionAtTheFrameTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardIsPilotingCameraAtFrameIsFalseWithoutSectionAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardIsPilotingCameraAtFrameIsFalseWithoutSectionAtTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    ACineCameraActor* Camera = TestBoard.CreateSecondCamera();
    if( !Camera )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    LockToolsCameraTestViewport( TestBoard.Viewport.Client.Get(), Camera );

    // The sections of the board end at the frame 96
    TestFalse( TEXT( "No camera is piloted at a frame of the board after its last section" ), BoardSequenceTools::IsPilotingCamera( TestBoard.GetSequencer(), FrameToTick( 200 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardStopPilotingCameraSetsTheDefaultOfAChannelWithoutKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardStopPilotingCameraSetsTheDefaultOfAChannelWithoutKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardStopPilotingCameraSetsTheDefaultOfAChannelWithoutKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    ACineCameraActor* Camera = TestBoard.CreateSecondCamera();
    const FMovieSceneDoubleChannel* LocationX = TestBoard.GetSecondCameraTransformChannel( ToolsCameraTestLocationXChannel );
    if( !Camera || !LocationX )
    {
        AddError( ToolsCameraTestNoChannelMessage );
        return false;
    }

    // The Sequencer of the test keys automatically, and only the channels which already have a key
    BoardSequenceTools::StopPilotingCamera( TestBoard.GetSequencer(), FrameToTick( 68 ), Camera, TOptional<FTransformData>(), FTransformData( FVector( 7., 8., 9. ), FRotator::ZeroRotator, FVector::OneVector ) );

    if( !TestEqual( TEXT( "The X location of a camera without key has no key once the camera is not piloted anymore" ), LocationX->GetNumKeys(), 0 ) )
    {
        return true;
    }

    const TOptional<double> DefaultX = LocationX->GetDefault();
    if( TestTrue( TEXT( "The X location of a camera which is not piloted anymore has a default value" ), DefaultX.IsSet() ) )
    {
        TestEqual( TEXT( "The default X location of a camera without key is the X location where the camera was left by the pilot" ), DefaultX.GetValue(), 7., 0.01 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardStopPilotingCameraKeysTheFrameOfTheShotTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardStopPilotingCameraKeysTheFrameOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardStopPilotingCameraKeysTheFrameOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    TestBoard.CreateSecondCamera();
    TestBoard.SnapSecondCamera( 58, FVector( -50., 60., 70. ) );
    ACineCameraActor* Camera = TestBoard.GetCamera( *TestBoard.SecondShotSection );
    const FMovieSceneDoubleChannel* LocationX = TestBoard.GetSecondCameraTransformChannel( ToolsCameraTestLocationXChannel );
    if( !Camera || !LocationX || LocationX->GetNumKeys() != 1 )
    {
        AddError( TEXT( "The X location of the camera of the test does not have 1 key" ) );
        return false;
    }

    BoardSequenceTools::StopPilotingCamera( TestBoard.GetSequencer(), FrameToTick( 68 ), Camera, TOptional<FTransformData>(), FTransformData( FVector( 7., 8., 9. ), FRotator::ZeroRotator, FVector::OneVector ) );

    // The frame 68 of the board is the frame 20 of SecondShot: the tick 20000, after the key of the snap at the tick 10000
    if( TestEqual( TEXT( "The X location of a camera with 1 key has 2 keys once the camera is not piloted anymore on another frame" ), LocationX->GetNumKeys(), 2 ) )
    {
        TestEqual( TEXT( "The new key of the camera is at the frame of the shot played at the frame of the board where the pilot stops" ), LocationX->GetTimes()[1].Value, 20000 );
        TestEqual( TEXT( "The new key of the X location of the camera is the X location where the camera was left by the pilot" ), LocationX->GetValues()[1].Value, 7., 0.01 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardHasPreviousCameraPositionIsTrueAfterAKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardHasPreviousCameraPositionIsTrueAfterAKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardHasPreviousCameraPositionIsTrueAfterAKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestBoard.SnapSecondCamera( 58, FVector( -50., 60., 70. ) );
    TestBoard.SnapSecondCamera( 68, FVector( 400., 60., 70. ) );

    TestTrue( TEXT( "The frame 60 of a board whose camera is keyed on the frames 58 and 68 has a previous camera position" ), BoardSequenceTools::HasPreviousCameraPosition( TestBoard.GetSequencer(), FrameToTick( 60 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardHasPreviousCameraPositionIsFalseOnTheFirstKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardHasPreviousCameraPositionIsFalseOnTheFirstKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardHasPreviousCameraPositionIsFalseOnTheFirstKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestBoard.SnapSecondCamera( 58, FVector( -50., 60., 70. ) );
    TestBoard.SnapSecondCamera( 68, FVector( 400., 60., 70. ) );
    if( !TestBoard.HasSecondCameraKeys( 2 ) )
    {
        AddError( ToolsCameraTestNotKeyedTwiceMessage );
        return false;
    }

    TestFalse( TEXT( "The frame 58 of a board whose camera is keyed on the frames 58 and 68 has no previous camera position" ), BoardSequenceTools::HasPreviousCameraPosition( TestBoard.GetSequencer(), FrameToTick( 58 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardHasNextCameraPositionIsTrueBeforeAKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardHasNextCameraPositionIsTrueBeforeAKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardHasNextCameraPositionIsTrueBeforeAKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestBoard.SnapSecondCamera( 58, FVector( -50., 60., 70. ) );
    TestBoard.SnapSecondCamera( 68, FVector( 400., 60., 70. ) );

    TestTrue( TEXT( "The frame 60 of a board whose camera is keyed on the frames 58 and 68 has a next camera position" ), BoardSequenceTools::HasNextCameraPosition( TestBoard.GetSequencer(), FrameToTick( 60 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardHasNextCameraPositionIsFalseOnTheLastKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardHasNextCameraPositionIsFalseOnTheLastKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardHasNextCameraPositionIsFalseOnTheLastKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestBoard.SnapSecondCamera( 58, FVector( -50., 60., 70. ) );
    TestBoard.SnapSecondCamera( 68, FVector( 400., 60., 70. ) );
    if( !TestBoard.HasSecondCameraKeys( 2 ) )
    {
        AddError( ToolsCameraTestNotKeyedTwiceMessage );
        return false;
    }

    TestFalse( TEXT( "The frame 68 of a board whose camera is keyed on the frames 58 and 68 has no next camera position" ), BoardSequenceTools::HasNextCameraPosition( TestBoard.GetSequencer(), FrameToTick( 68 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardHasPreviousCameraPositionIsFalseWithoutSectionAtTheFrameTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardHasPreviousCameraPositionIsFalseWithoutSectionAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardHasPreviousCameraPositionIsFalseWithoutSectionAtTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestBoard.SnapSecondCamera( 58, FVector( -50., 60., 70. ) );

    // The sections of the board end at the frame 96
    TestFalse( TEXT( "A frame of the board after its last section has no previous camera position" ), BoardSequenceTools::HasPreviousCameraPosition( TestBoard.GetSequencer(), FrameToTick( 200 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardHasNextCameraPositionIsFalseWithoutSectionAtTheFrameTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardHasNextCameraPositionIsFalseWithoutSectionAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardHasNextCameraPositionIsFalseWithoutSectionAtTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestBoard.SnapSecondCamera( 58, FVector( -50., 60., 70. ) );

    // The frame -10 of the board is before its first section, and before the key of the camera
    TestFalse( TEXT( "A frame of the board before its first section has no next camera position" ), BoardSequenceTools::HasNextCameraPosition( TestBoard.GetSequencer(), FrameToTick( -10 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardGotoNextCameraPositionGoesToTheNextKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardGotoNextCameraPositionGoesToTheNextKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardGotoNextCameraPositionGoesToTheNextKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestBoard.SnapSecondCamera( 58, FVector( -50., 60., 70. ) );
    TestBoard.SnapSecondCamera( 68, FVector( 400., 60., 70. ) );

    BoardSequenceTools::GotoNextCameraPosition( TestBoard.GetSequencer(), FrameToTick( 60 ) );

    // The next key is on the frame 20 of SecondShot, played at the frame 68 of the board: the tick 68000
    TestEqual( TEXT( "The time of the board is on the next key of the camera once sent to the next camera position from the frame 60" ), TestBoard.GetSequencer()->GetGlobalTime().Time.GetFrame().Value, 68000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardGotoPreviousCameraPositionGoesToThePreviousKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardGotoPreviousCameraPositionGoesToThePreviousKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardGotoPreviousCameraPositionGoesToThePreviousKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestBoard.SnapSecondCamera( 58, FVector( -50., 60., 70. ) );
    TestBoard.SnapSecondCamera( 68, FVector( 400., 60., 70. ) );

    BoardSequenceTools::GotoPreviousCameraPosition( TestBoard.GetSequencer(), FrameToTick( 60 ) );

    // The previous key is on the frame 10 of SecondShot, played at the frame 58 of the board: the tick 58000
    TestEqual( TEXT( "The time of the board is on the previous key of the camera once sent to the previous camera position from the frame 60" ), TestBoard.GetSequencer()->GetGlobalTime().Time.GetFrame().Value, 58000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardGotoNextCameraPositionKeepsTheTimeOnTheLastKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardGotoNextCameraPositionKeepsTheTimeOnTheLastKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardGotoNextCameraPositionKeepsTheTimeOnTheLastKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestBoard.SnapSecondCamera( 58, FVector( -50., 60., 70. ) );
    TestBoard.SnapSecondCamera( 68, FVector( 400., 60., 70. ) );
    if( !TestBoard.HasSecondCameraKeys( 2 ) )
    {
        AddError( ToolsCameraTestNotKeyedTwiceMessage );
        return false;
    }
    TestBoard.TestSequencer.GoToFrame( 52 );

    BoardSequenceTools::GotoNextCameraPosition( TestBoard.GetSequencer(), FrameToTick( 68 ) );

    // No key follows the frame 68: the time stays at the frame 52, the tick 52000
    TestEqual( TEXT( "The time of the board does not move once sent to the next camera position from the last key of the camera" ), TestBoard.GetSequencer()->GetGlobalTime().Time.GetFrame().Value, 52000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraBoardGotoPreviousCameraPositionKeepsTheTimeOnTheFirstKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.BoardGotoPreviousCameraPositionKeepsTheTimeOnTheFirstKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraBoardGotoPreviousCameraPositionKeepsTheTimeOnTheFirstKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestBoard.SnapSecondCamera( 58, FVector( -50., 60., 70. ) );
    TestBoard.SnapSecondCamera( 68, FVector( 400., 60., 70. ) );
    if( !TestBoard.HasSecondCameraKeys( 2 ) )
    {
        AddError( ToolsCameraTestNotKeyedTwiceMessage );
        return false;
    }
    TestBoard.TestSequencer.GoToFrame( 52 );

    BoardSequenceTools::GotoPreviousCameraPosition( TestBoard.GetSequencer(), FrameToTick( 58 ) );

    // No key precedes the frame 58: the time stays at the frame 52, the tick 52000
    TestEqual( TEXT( "The time of the board does not move once sent to the previous camera position from the first key of the camera" ), TestBoard.GetSequencer()->GetGlobalTime().Time.GetFrame().Value, 52000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotGotoNextCameraPositionGoesToTheNextKeyOfTheFocusedShotTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotGotoNextCameraPositionGoesToTheNextKeyOfTheFocusedShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotGotoNextCameraPositionGoesToTheNextKeyOfTheFocusedShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestBoard.SnapSecondCamera( 58, FVector( -50., 60., 70. ) );
    TestBoard.SnapSecondCamera( 68, FVector( 400., 60., 70. ) );
    if( !TestBoard.TestSequencer.Focus( *TestBoard.SecondShotSection ) )
    {
        AddError( TEXT( "The shot of the test is not the focused sequence" ) );
        return false;
    }

    // The frame 12 of SecondShot is between its keys of the frames 10 and 20
    ShotSequenceTools::GotoNextCameraPosition( TestBoard.GetSequencer(), FrameToTick( 12 ) );

    // The frame 20 of SecondShot is played at the frame 68 of the board: the tick 68000
    TestEqual( TEXT( "The time of the root board is on the next key of the camera of the focused shot once sent to its next camera position" ), TestBoard.GetSequencer()->GetGlobalTime().Time.GetFrame().Value, 68000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotGotoPreviousCameraPositionGoesToThePreviousKeyOfTheFocusedShotTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotGotoPreviousCameraPositionGoesToThePreviousKeyOfTheFocusedShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotGotoPreviousCameraPositionGoesToThePreviousKeyOfTheFocusedShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }
    if( !TestBoard.CreateSecondCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestBoard.SnapSecondCamera( 58, FVector( -50., 60., 70. ) );
    TestBoard.SnapSecondCamera( 68, FVector( 400., 60., 70. ) );
    if( !TestBoard.TestSequencer.Focus( *TestBoard.SecondShotSection ) )
    {
        AddError( TEXT( "The shot of the test is not the focused sequence" ) );
        return false;
    }

    // The frame 12 of SecondShot is between its keys of the frames 10 and 20
    ShotSequenceTools::GotoPreviousCameraPosition( TestBoard.GetSequencer(), FrameToTick( 12 ) );

    // The frame 10 of SecondShot is played at the frame 58 of the board: the tick 58000
    TestEqual( TEXT( "The time of the root board is on the previous key of the camera of the focused shot once sent to its previous camera position" ), TestBoard.GetSequencer()->GetGlobalTime().Time.GetFrame().Value, 58000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSetCameraFocalLengthSetsTheFocalLengthOfTheCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SetCameraFocalLengthSetsTheFocalLengthOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSetCameraFocalLengthSetsTheFocalLengthOfTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    ShotSequenceTools::SetCameraFocalLengthAndScaleActor( TArray<TWeakObjectPtr<AActor>>(), Camera, 36.f, EScaleActor::kNo, nullptr );

    TestEqual( TEXT( "The focal length of the camera is the one given to the tool" ), Camera->GetCineCameraComponent()->CurrentFocalLength, 36.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSetCameraFocalLengthWithRelativeScaleScalesTheActorWithTheViewTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SetCameraFocalLengthWithRelativeScaleScalesTheActorWithTheView", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSetCameraFocalLengthWithRelativeScaleScalesTheActorWithTheViewTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !Camera || !Actor )
    {
        AddError( TEXT( "The camera and the actor of the test are not spawned" ) );
        return false;
    }
    // The actor is 100 units in front of the camera, its up vector along the view direction of the camera
    Actor->SetMobility( EComponentMobility::Movable );
    Actor->SetActorLocationAndRotation( FVector( 100., 0., 0. ), FRotator( -90., 0., 0. ) );
    Actor->SetActorScale3D( FVector( 2., 3., 1. ) );
    TArray<TWeakObjectPtr<AActor>> ActorsToScale;
    ActorsToScale.Add( Actor );

    ShotSequenceTools::SetCameraFocalLengthAndScaleActor( ActorsToScale, Camera, 36.f, EScaleActor::kRelativeScale, nullptr );

    // Sensor of 36 mm: from the focal length 18 to 36, the half width of the view at 100 units goes from 100 * 18 / 18 = 100 to 100 * 18 / 36 = 50.
    // The width and the height of the view are halved, its depth stays 1: the scale (2, 3, 1) becomes (1, 1.5, 1)
    TestEqual( TEXT( "The scale of the actor facing the camera follows the size of the view of the camera at its distance" ), Actor->GetActorScale3D(), FVector( 1., 1.5, 1. ), 0.01f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSetCameraFocalLengthWithoutScaleKeepsTheScaleOfTheActorTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SetCameraFocalLengthWithoutScaleKeepsTheScaleOfTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSetCameraFocalLengthWithoutScaleKeepsTheScaleOfTheActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !Camera || !Actor )
    {
        AddError( TEXT( "The camera and the actor of the test are not spawned" ) );
        return false;
    }
    // The actor is 100 units in front of the camera, its up vector along the view direction of the camera
    Actor->SetMobility( EComponentMobility::Movable );
    Actor->SetActorLocationAndRotation( FVector( 100., 0., 0. ), FRotator( -90., 0., 0. ) );
    Actor->SetActorScale3D( FVector( 2., 3., 1. ) );
    TArray<TWeakObjectPtr<AActor>> ActorsToScale;
    ActorsToScale.Add( Actor );

    ShotSequenceTools::SetCameraFocalLengthAndScaleActor( ActorsToScale, Camera, 36.f, EScaleActor::kNo, nullptr );

    TestEqual( TEXT( "The scale of the actor facing the camera does not change when the tool is asked not to scale" ), Actor->GetActorScale3D(), FVector( 2., 3., 1. ), 0.01f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSetCameraFocalLengthKeepsTheScaleOfAnActorNotFacingTheCameraTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SetCameraFocalLengthKeepsTheScaleOfAnActorNotFacingTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSetCameraFocalLengthKeepsTheScaleOfAnActorNotFacingTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !Camera || !Actor )
    {
        AddError( TEXT( "The camera and the actor of the test are not spawned" ) );
        return false;
    }
    // The actor is 100 units in front of the camera, its up vector along the Z axis: orthogonal to the view direction of the camera
    Actor->SetMobility( EComponentMobility::Movable );
    Actor->SetActorLocationAndRotation( FVector( 100., 0., 0. ), FRotator::ZeroRotator );
    Actor->SetActorScale3D( FVector( 2., 3., 1. ) );
    TArray<TWeakObjectPtr<AActor>> ActorsToScale;
    ActorsToScale.Add( Actor );

    ShotSequenceTools::SetCameraFocalLengthAndScaleActor( ActorsToScale, Camera, 36.f, EScaleActor::kRelativeScale, nullptr );

    TestEqual( TEXT( "The scale of an actor which does not face the camera does not change with the focal length" ), Actor->GetActorScale3D(), FVector( 2., 3., 1. ), 0.01f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSpawnCameraPlacesTheCameraAtTheGivenTransformTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SpawnCameraPlacesTheCameraAtTheGivenTransform", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSpawnCameraPlacesTheCameraAtTheGivenTransformTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestEditorWorldScope WorldScope;

    const ACineCameraActor* Camera = ShotSequenceTools::FTest::SpawnCamera( WorldScope.World, FTransform( FRotator( 0., 45., 0. ), FVector( 10., 20., 30. ) ) );

    if( TestNotNull( TEXT( "A camera is spawned in the world" ), Camera ) )
    {
        TestEqual( TEXT( "The spawned camera is at the location of the given transform" ), Camera->GetActorLocation(), FVector( 10., 20., 30. ), 0.01f );
        TestEqual( TEXT( "The spawned camera has the rotation of the given transform" ), Camera->GetActorRotation(), FRotator( 0., 45., 0. ), 0.01f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSpawnCameraTakesTheLensOfTheSettingsTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SpawnCameraTakesTheLensOfTheSettings", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSpawnCameraTakesTheLensOfTheSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    TracksEditorSettings.Settings->CameraSettings.LensSettings.MaxFStop = 16.f;
    FTestEditorWorldScope WorldScope;

    const ACineCameraActor* Camera = ShotSequenceTools::FTest::SpawnCamera( WorldScope.World, FTransform::Identity );

    if( TestNotNull( TEXT( "A camera is spawned in the world" ), Camera ) )
    {
        TestEqual( TEXT( "The maximum f-stop of the lens of the spawned camera is the one of the settings" ), Camera->GetCineCameraComponent()->LensSettings.MaxFStop, 16.f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSpawnCameraTakesTheFocusOfTheSettingsTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SpawnCameraTakesTheFocusOfTheSettings", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSpawnCameraTakesTheFocusOfTheSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    TracksEditorSettings.Settings->CameraSettings.FocusSettings.ManualFocusDistance = 1234.f;
    FTestEditorWorldScope WorldScope;

    const ACineCameraActor* Camera = ShotSequenceTools::FTest::SpawnCamera( WorldScope.World, FTransform::Identity );

    if( TestNotNull( TEXT( "A camera is spawned in the world" ), Camera ) )
    {
        TestEqual( TEXT( "The manual focus distance of the spawned camera is the one of the settings" ), Camera->GetCineCameraComponent()->FocusSettings.ManualFocusDistance, 1234.f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreateCameraWithoutAnimationCreatesNoAnimationActorTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreateCameraWithoutAnimationCreatesNoAnimationActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreateCameraWithoutAnimationCreatesNoAnimationActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    ShotSequenceTools::FTest::CreateCamera( *TestShot.GetSequencer(), TestShot.Shot, MovieSceneSequenceID::Root, MakeToolsCameraTestCameraArgs( true ), nullptr );

    if( !TestShot.GetCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    TestEqual( TEXT( "The world holds no new animation actor once a camera is created without animation" ), TestShot.WorldScope.GetNewActorsOfClass<AOdysseyAnimationActor>().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreateCameraDoesNothingWithoutSequenceTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreateCameraDoesNothingWithoutSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreateCameraDoesNothingWithoutSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    ShotSequenceTools::FTest::CreateCamera( *TestShot.GetSequencer(), nullptr, MovieSceneSequenceID::Root, MakeToolsCameraTestCameraArgs( true ), nullptr );

    TestEqual( TEXT( "The world holds no new camera once a camera is asked without sequence" ), TestShot.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreateCameraCutAddsNoCutToASequenceWithABoardTrackTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreateCameraCutAddsNoCutToASequenceWithABoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreateCameraCutAddsNoCutToASequenceWithABoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardHierarchy Hierarchy;
    if( !Hierarchy.IsBuilt() )
    {
        AddError( ToolsCameraTestBoardNotBuiltMessage );
        return false;
    }

    ShotSequenceTools::FTest::CreateCameraCut( Hierarchy.GetPlayer(), Hierarchy.RootBoard, FGuid( 1, 2, 3, 4 ), FrameToTick( 0 ) );

    TestNull( TEXT( "A sequence holding a board track gets no camera cut track once a camera cut is asked for it" ), Hierarchy.RootBoard->GetMovieScene()->GetCameraCutTrack() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreateCameraCutStartsTheNewCutAtTheStartOfTheShotTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreateCameraCutStartsTheNewCutAtTheStartOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreateCameraCutStartsTheNewCutAtTheStartOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateToolsCameraTestShot( Sequences, ETestSequenceKind::Transient );
    FTestBareSequencer BareSequencer( Shot );

    // The cut is asked at the frame 10 of the shot
    ShotSequenceTools::FTest::CreateCameraCut( *BareSequencer.Sequencer, Shot, FGuid( 1, 2, 3, 4 ), FrameToTick( 10 ) );

    const UMovieSceneSingleCameraCutSection* CameraCut = FindToolsCameraTestOnlyCameraCut( Shot );
    if( TestNotNull( TEXT( "A shot without camera cut has 1 camera cut once a camera cut is asked for it" ), CameraCut ) && TestTrue( TEXT( "The new camera cut of the shot has a start" ), CameraCut->HasStartFrame() ) )
    {
        TestEqual( TEXT( "The new camera cut starts at the frame 0 of the shot, whatever the frame it is asked at" ), CameraCut->GetInclusiveStartFrame().Value, 0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraCreateCameraCutRetargetsTheExistingCutTest, "Odyssey.Epos.TracksEditor.ToolsCamera.CreateCameraCutRetargetsTheExistingCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraCreateCameraCutRetargetsTheExistingCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateToolsCameraTestShot( Sequences, ETestSequenceKind::Transient );
    FTestBareSequencer BareSequencer( Shot );
    ShotSequenceTools::FTest::CreateCameraCut( *BareSequencer.Sequencer, Shot, FGuid( 1, 2, 3, 4 ), FrameToTick( 0 ) );
    if( !FindToolsCameraTestOnlyCameraCut( Shot ) )
    {
        AddError( TEXT( "The shot of the test does not have 1 camera cut" ) );
        return false;
    }

    ShotSequenceTools::FTest::CreateCameraCut( *BareSequencer.Sequencer, Shot, FGuid( 5, 6, 7, 8 ), FrameToTick( 0 ) );

    const UMovieSceneSingleCameraCutSection* CameraCut = FindToolsCameraTestOnlyCameraCut( Shot );
    if( TestNotNull( TEXT( "A shot with 1 camera cut still has 1 camera cut once a camera cut is asked for another camera" ), CameraCut ) )
    {
        TestTrue( TEXT( "The existing camera cut of the shot is bound to the last camera given" ), CameraCut->GetCameraBindingID().GetGuid() == FGuid( 5, 6, 7, 8 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSnapToTransformReturnsTrueOnceTheCameraIsKeyedTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SnapToTransformReturnsTrueOnceTheCameraIsKeyed", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSnapToTransformReturnsTrueOnceTheCameraIsKeyedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }

    const bool bSnapped = SnapToolsCameraTestShotCameraToLocation( TestShot, 10, FVector( -50., 60., 70. ), EMovieSceneKeyInterpolation::Linear );

    TestTrue( TEXT( "The snap of the camera of a shot to a transform says that the camera is snapped" ), bSnapped );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSnapToTransformReturnsFalseInReadOnlyShotTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SnapToTransformReturnsFalseInReadOnlyShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSnapToTransformReturnsFalseInReadOnlyShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( ToolsCameraTestCameraNotCreatedMessage );
        return false;
    }
    TestShot.Shot->GetMovieScene()->SetReadOnly( true );

    const bool bSnapped = SnapToolsCameraTestShotCameraToLocation( TestShot, 10, FVector( -50., 60., 70. ), EMovieSceneKeyInterpolation::Linear );

    TestFalse( TEXT( "The snap of the camera of a read-only shot to a transform says that the camera is not snapped" ), bSnapped );

    TestShot.Shot->GetMovieScene()->SetReadOnly( false );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSnapToTransformReturnsFalseWithoutTransformSectionAtTheFrameTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SnapToTransformReturnsFalseWithoutTransformSectionAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSnapToTransformReturnsFalseWithoutTransformSectionAtTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.CreateCamera();
    UMovieSceneSection* TransformSection = TestShot.GetCameraTransformSection();
    if( !TransformSection )
    {
        AddError( ToolsCameraTestNoChannelMessage );
        return false;
    }
    // The transform section of the camera now covers the frames 0 to 10 only
    TransformSection->SetRange( FramesToRange( 0, 10 ) );

    const bool bSnapped = SnapToolsCameraTestShotCameraToLocation( TestShot, 20, FVector( -50., 60., 70. ), EMovieSceneKeyInterpolation::Linear );

    TestFalse( TEXT( "The snap of a camera at a frame outside its transform section says that the camera is not snapped" ), bSnapped );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSnapToTransformReturnsFalseWithoutSequenceTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SnapToTransformReturnsFalseWithoutSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSnapToTransformReturnsFalseWithoutSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;

    const bool bSnapped = ShotSequenceTools::FTest::SnapCameraToViewport( TestShot.TestSequencer.GetPlayer(), nullptr, MovieSceneSequenceID::Root, FGuid(), FrameToTick( 10 ), FTransform::Identity, EMovieSceneKeyInterpolation::Linear );

    TestFalse( TEXT( "The snap of a camera to a transform without sequence says that no camera is snapped" ), bSnapped );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSnapToTransformKeysWithConstantInterpolationTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SnapToTransformKeysWithConstantInterpolation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSnapToTransformKeysWithConstantInterpolationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.CreateCamera();
    const FMovieSceneDoubleChannel* LocationX = TestShot.GetCameraTransformChannel( ToolsCameraTestLocationXChannel );
    if( !LocationX )
    {
        AddError( ToolsCameraTestNoChannelMessage );
        return false;
    }

    SnapToolsCameraTestShotCameraToLocation( TestShot, 10, FVector( -50., 60., 70. ), EMovieSceneKeyInterpolation::Constant );

    if( TestEqual( TEXT( "The X location of a camera snapped once has 1 key" ), LocationX->GetNumKeys(), 1 ) )
    {
        TestEqual( TEXT( "The key of a camera snapped with the constant interpolation is a constant key" ), static_cast<int32>( LocationX->GetValues()[0].InterpMode.GetValue() ), static_cast<int32>( RCIM_Constant ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraSnapToTransformKeysWithLinearInterpolationTest, "Odyssey.Epos.TracksEditor.ToolsCamera.SnapToTransformKeysWithLinearInterpolation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraSnapToTransformKeysWithLinearInterpolationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.CreateCamera();
    const FMovieSceneDoubleChannel* LocationX = TestShot.GetCameraTransformChannel( ToolsCameraTestLocationXChannel );
    if( !LocationX )
    {
        AddError( ToolsCameraTestNoChannelMessage );
        return false;
    }

    SnapToolsCameraTestShotCameraToLocation( TestShot, 10, FVector( -50., 60., 70. ), EMovieSceneKeyInterpolation::Linear );

    if( TestEqual( TEXT( "The X location of a camera snapped once has 1 key" ), LocationX->GetNumKeys(), 1 ) )
    {
        TestEqual( TEXT( "The key of a camera snapped with the linear interpolation is a linear key" ), static_cast<int32>( LocationX->GetValues()[0].InterpMode.GetValue() ), static_cast<int32>( RCIM_Linear ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotStopPilotingCameraDoesNothingInReadOnlyShotTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotStopPilotingCameraDoesNothingInReadOnlyShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotStopPilotingCameraDoesNothingInReadOnlyShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.CreateCamera();
    TestShot.SnapCamera( 10, FVector( -50., 60., 70. ) );
    ACineCameraActor* Camera = TestShot.GetCamera();
    const FMovieSceneDoubleChannel* LocationX = TestShot.GetCameraTransformChannel( ToolsCameraTestLocationXChannel );
    if( !Camera || !LocationX || LocationX->GetNumKeys() != 1 )
    {
        AddError( TEXT( "The X location of the camera of the test does not have 1 key" ) );
        return false;
    }
    TestShot.Shot->GetMovieScene()->SetReadOnly( true );

    StopPilotingToolsCameraTestShotCamera( TestShot, Camera, 20, FVector( 7., 8., 9. ) );

    TestEqual( TEXT( "The X location of the camera of a read-only shot keeps its only key once the camera is not piloted anymore on another frame" ), LocationX->GetNumKeys(), 1 );

    TestShot.Shot->GetMovieScene()->SetReadOnly( false );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraShotStopPilotingCameraDoesNothingWithoutTransformSectionAtTheFrameTest, "Odyssey.Epos.TracksEditor.ToolsCamera.ShotStopPilotingCameraDoesNothingWithoutTransformSectionAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraShotStopPilotingCameraDoesNothingWithoutTransformSectionAtTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraTestShot TestShot;
    TestShot.CreateCamera();
    TestShot.SnapCamera( 5, FVector( -50., 60., 70. ) );
    ACineCameraActor* Camera = TestShot.GetCamera();
    UMovieSceneSection* TransformSection = TestShot.GetCameraTransformSection();
    const FMovieSceneDoubleChannel* LocationX = TestShot.GetCameraTransformChannel( ToolsCameraTestLocationXChannel );
    if( !Camera || !TransformSection || !LocationX || LocationX->GetNumKeys() != 1 )
    {
        AddError( TEXT( "The X location of the camera of the test does not have 1 key" ) );
        return false;
    }
    // The transform section of the camera now covers the frames 0 to 10 only
    TransformSection->SetRange( FramesToRange( 0, 10 ) );

    StopPilotingToolsCameraTestShotCamera( TestShot, Camera, 20, FVector( 7., 8., 9. ) );

    TestEqual( TEXT( "The X location of the camera keeps its only key once the camera is not piloted anymore at a frame outside its transform section" ), LocationX->GetNumKeys(), 1 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
