// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Animation/SkeletalMeshActor.h"
#include "CineCameraActor.h"
#include "Containers/Array.h"
#include "Containers/Map.h"
#include "Delegates/IDelegateInstance.h"
#include "Editor.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "ISequencer.h"
#include "LevelEditorSequencerIntegration.h"
#include "LevelEditorViewport.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "Misc/QualifiedFrameTime.h"
#include "Misc/ScopeExit.h"
#include "Modules/ModuleManager.h"
#include "MovieScene.h"
#include "MovieSceneBinding.h"
#include "MovieSceneObjectBindingID.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "Tracks/MovieSceneSkeletalAnimationTrack.h"
#include "UObject/NameTypes.h"
#include "UObject/Package.h"

#include "Board/BoardSequence.h"
#include "EposMovieSceneSequence.h"
#include "EposSequenceEditorToolkit.h"
#include "EposSequenceModule.h"
#include "Misc/EposSequenceEditorPlaybackContext.h"
#include "OdysseyAnimation.h"
#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "ToolkitHelpers.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-055: two Sequencers opened on boards (or on shots) at the same time, so the stop of the iteration of the open editors is not tested either;
// - EPOS-BUG-072: the listeners of the new actor tracks are not told about a camera;
// - EPOS-BUG-073: a track of a material created for an actor;
// - EPOS-BUG-074: the editor opened without any level viewport;
// - EPOS-BUG-075: a sequence activated which is not the focused one, or whose playback range is open;
// - EPOS-BUG-076: an editor destroyed without having been initialized or closed;
// - EPOS-BUG-077: a path of sequences going through a board track holding a section which is not a board section;
// - EPOS-BUG-078: the extension of the toolbar of the level viewports removed with the one of the level sequence editor;
// - EPOS-BUG-081: a selected actor taken as playback client by the playback context, the playback context without world of the editor;
// - EPOS-BUG-257: the transform given as default values to the transform section of a new actor, which depends on a setting of the Sequencer.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Boards and shots for the editor of the Epos sequences, two boards deep, without any Sequencer:
 *
 *   RootBoard:   [0, 24) InnerBoard    [24, 48) SideShot
 *   InnerBoard:  [0, 24) LeafShot
 *
 * OtherShot is played by no board. Every sequence is transient.
 * Declare it before FTestSequenceEditorToolkit, which is opened on RootBoard.
 */
struct FTestToolkitNestedBoards
{
    FTestToolkitNestedBoards()
    {
        LeafShot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
        SideShot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
        OtherShot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
        InnerBoard = Sequences.CreateBoard();
        RootBoard = Sequences.CreateBoard();

        // The inner board is complete before a section plays it
        LeafShotSection = FTestSequences::AddSection( InnerBoard, LeafShot, 0, 24 );
        InnerBoard->Resize( FramesToTicks( 24 ) );

        InnerBoardSection = FTestSequences::AddSection( RootBoard, InnerBoard, 0, 24 );
        SideShotSection = FTestSequences::AddSection( RootBoard, SideShot, 24, 24 );
        RootBoard->Resize( FramesToTicks( 48 ) );
    }

    FTestToolkitNestedBoards( const FTestToolkitNestedBoards& ) = delete;
    FTestToolkitNestedBoards& operator=( const FTestToolkitNestedBoards& ) = delete;

    /** Return whether the three sections are created. */
    bool IsBuilt() const
    {
        return LeafShotSection && InnerBoardSection && SideShotSection;
    }

    FTestSequences Sequences;

    UBoardSequence* RootBoard = nullptr;
    UBoardSequence* InnerBoard = nullptr;
    UShotSequence* LeafShot = nullptr;
    UShotSequence* SideShot = nullptr;

    /** A shot no board plays. */
    UShotSequence* OtherShot = nullptr;

    /** The section of RootBoard playing InnerBoard: [0, 24), or null if it is not created. */
    UMovieSceneSubSection* InnerBoardSection = nullptr;

    /** The section of RootBoard playing SideShot: [24, 48), or null if it is not created. */
    UMovieSceneSubSection* SideShotSection = nullptr;

    /** The section of InnerBoard playing LeafShot: [0, 24), or null if it is not created. */
    UMovieSceneSubSection* LeafShotSection = nullptr;
};

/**
 * Gives a modified state to a package, and gives its previous state back on destruction.
 *
 * Declare it after the fixture owning the package (FTestSequences) and after the editor reading the state.
 */
struct FTestToolkitPackageDirtyFlag
{
    /**
     * @param InPackage     The package.
     * @param bDirty        Whether the package is modified while the fixture exists.
     */
    FTestToolkitPackageDirtyFlag( UPackage* InPackage, bool bDirty )
        : Package( InPackage )
        , bWasDirty( InPackage->IsDirty() )
    {
        Package->SetDirtyFlag( bDirty );
    }

    ~FTestToolkitPackageDirtyFlag()
    {
        Package->SetDirtyFlag( bWasDirty );
    }

    FTestToolkitPackageDirtyFlag( const FTestToolkitPackageDirtyFlag& ) = delete;
    FTestToolkitPackageDirtyFlag& operator=( const FTestToolkitPackageDirtyFlag& ) = delete;

private:
    /** The package: alive as long as the fixture owning it. */
    UPackage* Package;

    /** Whether the package was modified when the fixture was created. */
    bool bWasDirty;
};

/**
 * A board played by a Sequencer of the kind FTestSpawningSequencer, whose second shot holds a spawnable camera and a spawnable animation actor
 * created by BoardSequenceTools::CreateCameraWithAnimation:
 *
 *   Board: [0, 24) EmptyShot    [24, 72) Shot
 *
 * The board stays the focused sequence, and the time is on its frame 24, the start of Shot: the camera of Shot is spawned.
 * The tool pilots the new camera in the test viewport (Viewport), and stops the camera cuts in the perspective viewports.
 * The board and its shots are in-memory assets, like the tools of BoardSequenceTools need.
 */
struct FTestToolkitCameraBoard
{
    FTestToolkitCameraBoard()
    {
        Animation = Animations.Create();
        if( !Animation )
        {
            // Without animation, the tool would create an animation asset
            return;
        }

        Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
        FTestSequences::AddSection( Board, Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 24 ), 0, 24 );
        Shot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 48 );
        ShotSection = FTestSequences::AddSection( Board, Shot, 24, 48 );
        if( !ShotSection )
        {
            return;
        }

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Board );
        TestSequencer->GoToFrame( 24 );

        FCameraArgs CameraArgs;
        CameraArgs.mSpawnable = true;
        FAnimationArgs AnimationArgs;
        AnimationArgs.mAnimation = Animation;
        AnimationArgs.mSpawnable = true;
        BoardSequenceTools::CreateCameraWithAnimation( TestSequencer->Sequencer.Get(), *ShotSection, FrameToTick( 24 ), CameraArgs, AnimationArgs );
        TestSequencer->Refresh();
    }

    FTestToolkitCameraBoard( const FTestToolkitCameraBoard& ) = delete;
    FTestToolkitCameraBoard& operator=( const FTestToolkitCameraBoard& ) = delete;

    /** Return whether the Sequencer is opened, with the board still focused. */
    bool IsBuilt() const
    {
        return TestSequencer.IsValid() && TestSequencer->Sequencer->GetFocusedMovieSceneSequence() == Board;
    }

    /** Return the number of cameras spawned in the world of the editor since the fixture was created. */
    int32 GetSpawnedCameraCount() const
    {
        return WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num();
    }

    /** Return the camera spawned in the world of the editor since the fixture was created, or null when there is not exactly one. */
    ACineCameraActor* GetOnlySpawnedCamera() const
    {
        const TArray<ACineCameraActor*> Cameras = WorldScope.GetNewActorsOfClass<ACineCameraActor>();

        return Cameras.Num() == 1 ? Cameras[0] : nullptr;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSequences Sequences;
    FTestAnimations Animations;
    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;

    UOdysseyAnimation* Animation = nullptr;
    UBoardSequence* Board = nullptr;
    UShotSequence* Shot = nullptr;

    /** The section of the board playing Shot: [24, 72), or null if it is not created. */
    UMovieSceneSubSection* ShotSection = nullptr;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

/**
 * A transient shot of 48 frames and actors of the world of the editor bound to it, for the helpers of ToolkitHelpers.
 *
 * No actor is selected while the fixture exists: the playback context of the Sequencer takes a selected actor as playback client (EPOS-BUG-081).
 *
 * How to use it: spawn and bind the actors, add the tracks, then call OpenSequencer() and give the Sequencer to the helper under test.
 */
struct FTestToolkitHelpersShot
{
    FTestToolkitHelpersShot()
    {
        GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );
        Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
    }

    FTestToolkitHelpersShot( const FTestToolkitHelpersShot& ) = delete;
    FTestToolkitHelpersShot& operator=( const FTestToolkitHelpersShot& ) = delete;

    /**
     * Spawn a transient actor of a class in the world of the editor, and bind it to the shot.
     *
     * @param OutGuid   The binding of the actor in the shot; not valid when the actor is not spawned.
     * @return          The actor, or null if it is not spawned.
     */
    template<typename ActorType>
    ActorType* SpawnBoundActor( FGuid& OutGuid )
    {
        OutGuid = FGuid();

        ActorType* Actor = Actors.Spawn<ActorType>();
        if( Actor )
        {
            OutGuid = PossessTestActor( *Shot, *Actor );
        }

        return Actor;
    }

    /** Open a Sequencer on the shot, and return it. */
    ISequencer* OpenSequencer()
    {
        TestSequencer = MakeUnique<FTestSpawningSequencer>( Shot );

        return TestSequencer->Sequencer.Get();
    }

    /** Return the movie scene of the shot. */
    UMovieScene* GetMovieScene() const
    {
        return Shot->GetMovieScene();
    }

    /** Return the number of tracks of a binding of the shot, or -1 when the shot does not hold the binding. */
    int32 GetBindingTrackCount( const FGuid& Guid ) const
    {
        const FMovieSceneBinding* Binding = GetMovieScene()->FindBinding( Guid );

        return Binding ? Binding->GetTracks().Num() : -1;
    }

    FTestSequences Sequences;
    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;

    UShotSequence* Shot = nullptr;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

/** Return the tick of the time of a Sequencer, in its focused sequence. */
static int32
GetToolkitTestLocalTick( const ISequencer& Sequencer )
{
    return Sequencer.GetLocalTime().Time.GetFrame().Value;
}

/** Return whether an editor of the Epos sequences is given by the iteration of the open ones. The editor is only compared, never dereferenced. */
static bool
IsToolkitTestEditorListedAsOpen( const FEposSequenceEditorToolkit* Toolkit )
{
    bool bListed = false;
    FEposSequenceEditorToolkit::IterateOpenToolkits(
        [&bListed, Toolkit]( FEposSequenceEditorToolkit& OpenToolkit )
        {
            bListed |= &OpenToolkit == Toolkit;
            return true;
        } );

    return bListed;
}

/** Return whether the level editor integration of the Sequencers holds a Sequencer. */
static bool
IsToolkitTestSequencerIntegratedToLevelEditor( const TSharedPtr<ISequencer>& Sequencer )
{
    const TArray<TWeakPtr<ISequencer>> IntegratedSequencers = FLevelEditorSequencerIntegration::Get().GetSequencers();
    for( const TWeakPtr<ISequencer>& IntegratedSequencer : IntegratedSequencers )
    {
        if( IntegratedSequencer.Pin() == Sequencer )
        {
            return true;
        }
    }

    return false;
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Editor of the Epos sequences: opening

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitOpenedOnABoardPlaysTheBoardAsRootSequenceTest, "Odyssey.Epos.SequenceEditor.Toolkit.OpenedOnABoardPlaysTheBoardAsRootSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitOpenedOnABoardPlaysTheBoardAsRootSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();

    FTestSequenceEditorToolkit Editor( Board );
    if( !Editor.IsOpened() )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test board: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The root sequence of the Sequencer of the editor is the board the editor is opened on" ), Editor.GetSequencer()->GetRootMovieSceneSequence() == Board );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitOpenedOnAShotPlaysTheShotAsRootSequenceTest, "Odyssey.Epos.SequenceEditor.Toolkit.OpenedOnAShotPlaysTheShotAsRootSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitOpenedOnAShotPlaysTheShotAsRootSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );

    FTestSequenceEditorToolkit Editor( Shot );
    if( !Editor.IsOpened() )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test shot: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The root sequence of the Sequencer of the editor is the shot the editor is opened on" ), Editor.GetSequencer()->GetRootMovieSceneSequence() == Shot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitOpenedEditorIsTheEditorOfItsRootSequenceTest, "Odyssey.Epos.SequenceEditor.Toolkit.OpenedEditorIsTheEditorOfItsRootSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitOpenedEditorIsTheEditorOfItsRootSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();

    FTestSequenceEditorToolkit Editor( Board );
    if( !Editor.IsOpened() )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test board: the test cannot run" ) );
        return true;
    }

    const IAssetEditorInstance* ExpectedEditor = Editor.Toolkit.Get();
    const IAssetEditorInstance* FoundEditor = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->FindEditorForAsset( Board, /* bFocusIfOpen */ false );

    TestTrue( TEXT( "The asset editor subsystem gives the opened editor as the editor of the board it is opened on" ), FoundEditor == ExpectedEditor );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitOpenedEditorIsListedAmongTheOpenEditorsTest, "Odyssey.Epos.SequenceEditor.Toolkit.OpenedEditorIsListedAmongTheOpenEditors", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitOpenedEditorIsListedAmongTheOpenEditorsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();

    FTestSequenceEditorToolkit Editor( Board );
    if( !Editor.IsOpened() )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test board: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The iteration of the open editors of the Epos sequences gives the opened editor" ), IsToolkitTestEditorListedAsOpen( Editor.Toolkit.Get() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitOpeningBroadcastsTheOpenedEventOnceTest, "Odyssey.Epos.SequenceEditor.Toolkit.OpeningBroadcastsTheOpenedEventOnce", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitOpeningBroadcastsTheOpenedEventOnceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();

    int32 OpenedCount = 0;
    const FEposSequenceEditorToolkit* OpenedToolkit = nullptr;
    const FDelegateHandle OpenedHandle = FEposSequenceEditorToolkit::OnOpened().AddLambda(
        [&OpenedCount, &OpenedToolkit]( FEposSequenceEditorToolkit& Toolkit )
        {
            ++OpenedCount;
            OpenedToolkit = &Toolkit;
        } );
    ON_SCOPE_EXIT
    {
        FEposSequenceEditorToolkit::OnOpened().Remove( OpenedHandle );
    };

    FTestSequenceEditorToolkit Editor( Board );
    if( !Editor.IsOpened() )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test board: the test cannot run" ) );
        return true;
    }

    TestEqual( TEXT( "The opened event of the editors of the Epos sequences is broadcast 1 time when an editor is opened" ), OpenedCount, 1 );
    TestTrue( TEXT( "The opened event gives the editor which was opened" ), OpenedToolkit == Editor.Toolkit.Get() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitOpenedEditorGivesItsSequencerToTheLevelEditorIntegrationTest, "Odyssey.Epos.SequenceEditor.Toolkit.OpenedEditorGivesItsSequencerToTheLevelEditorIntegration", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitOpenedEditorGivesItsSequencerToTheLevelEditorIntegrationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();

    FTestSequenceEditorToolkit Editor( Board );
    if( !Editor.IsOpened() )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test board: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The level editor integration of the Sequencers holds the Sequencer of the opened editor" ), IsToolkitTestSequencerIntegratedToLevelEditor( Editor.GetSequencer() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitOpenedEditorSwitchesOneLevelViewportToTheStoryboardTypeTest, "Odyssey.Epos.SequenceEditor.Toolkit.OpenedEditorSwitchesOneLevelViewportToTheStoryboardType", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitOpenedEditorSwitchesOneLevelViewportToTheStoryboardTypeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The host project may start with a viewport already of the storyboard type
    FTestLevelViewportTypes LevelViewportTypes;
    if( FTestLevelViewportTypes::GetTypes().Num() == 0 || !FTestLevelViewportTypes::SetTypes( TEXT( "Default" ) ) )
    {
        AddError( TEXT( "The level editor has no level viewport, or they do not take the default type: the test cannot run" ) );
        return true;
    }

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();

    FTestSequenceEditorToolkit Editor( Board );
    if( !Editor.IsOpened() )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test board: the test cannot run" ) );
        return true;
    }

    int32 StoryboardViewportCount = 0;
    const TMap<FName, FName> ViewportTypes = FTestLevelViewportTypes::GetTypes();
    for( const TPair<FName, FName>& ViewportType : ViewportTypes )
    {
        if( ViewportType.Value == FName( TEXT( "Storyboard" ) ) )
        {
            ++StoryboardViewportCount;
        }
    }

    TestEqual( TEXT( "One level viewport is of the storyboard type once the editor is opened, while all were of the default type" ), StoryboardViewportCount, 1 );

    return true;
}

//---
// Editor of the Epos sequences: playback context

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitOpenedEditorLooksForItsPlaybackContextWithItsRootSequenceTest, "Odyssey.Epos.SequenceEditor.Toolkit.OpenedEditorLooksForItsPlaybackContextWithItsRootSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitOpenedEditorLooksForItsPlaybackContextWithItsRootSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();

    FTestSequenceEditorToolkit Editor( Board );
    if( !Editor.IsOpened() )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test board: the test cannot run" ) );
        return true;
    }

    const TSharedPtr<FEposSequenceEditorPlaybackContext> PlaybackContext = Editor.Toolkit->GetPlaybackContext();
    if( !TestTrue( TEXT( "The opened editor has a playback context" ), PlaybackContext.IsValid() ) )
    {
        return true;
    }

    TestTrue( TEXT( "The playback context of the editor looks for the playback clients of the board the editor is opened on" ), PlaybackContext->GetEposSequence() == Board );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitOpenedEditorPlaysInTheWorldOfTheEditorTest, "Odyssey.Epos.SequenceEditor.Toolkit.OpenedEditorPlaysInTheWorldOfTheEditor", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitOpenedEditorPlaysInTheWorldOfTheEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();

    // No actor selected: a selected playback client would be the playback context (EPOS-BUG-081)
    FTestEditorWorldScope WorldScope;
    GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );

    FTestSequenceEditorToolkit Editor( Board );
    if( !Editor.IsOpened() )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test board: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The playback context of the Sequencer of the editor is the world of the editor, while no game is played" ), Editor.GetSequencer()->GetPlaybackContext() == GEditor->GetEditorWorldContext().World() );

    return true;
}

//---
// Editor of the Epos sequences: focused sequence

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitGoToFocusedSequenceFocusesTheLastSequenceOfThePathTest, "Odyssey.Epos.SequenceEditor.Toolkit.GoToFocusedSequenceFocusesTheLastSequenceOfThePath", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitGoToFocusedSequenceFocusesTheLastSequenceOfThePathTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitNestedBoards Boards;
    FTestSequenceEditorToolkit Editor( Boards.RootBoard );
    if( !Boards.IsBuilt() || !Editor.IsOpened() )
    {
        AddError( TEXT( "The boards are not built, or the editor of the Epos sequences is not opened on the root board: the test cannot run" ) );
        return true;
    }

    Editor.Toolkit->GoToFocusedSequence( { Boards.RootBoard, Boards.InnerBoard, Boards.LeafShot } );

    TestTrue( TEXT( "The shot played by the inner board is the focused sequence after going to the path root board, inner board, shot" ), Editor.GetSequencer()->GetFocusedMovieSceneSequence() == Boards.LeafShot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitGoToFocusedSequenceEntersTheSectionPlayingTheNextSequenceTest, "Odyssey.Epos.SequenceEditor.Toolkit.GoToFocusedSequenceEntersTheSectionPlayingTheNextSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitGoToFocusedSequenceEntersTheSectionPlayingTheNextSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitNestedBoards Boards;
    FTestSequenceEditorToolkit Editor( Boards.RootBoard );
    if( !Boards.IsBuilt() || !Editor.IsOpened() )
    {
        AddError( TEXT( "The boards are not built, or the editor of the Epos sequences is not opened on the root board: the test cannot run" ) );
        return true;
    }

    // The side shot is played by the second section of the root board
    Editor.Toolkit->GoToFocusedSequence( { Boards.RootBoard, Boards.SideShot } );

    TestTrue( TEXT( "The shot played by the second section of the root board is the focused sequence after going to the path root board, this shot" ), Editor.GetSequencer()->GetFocusedMovieSceneSequence() == Boards.SideShot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitGoToFocusedSequenceKeepsTheFocusWhenTheBoardDoesNotPlayTheNextSequenceTest, "Odyssey.Epos.SequenceEditor.Toolkit.GoToFocusedSequenceKeepsTheFocusWhenTheBoardDoesNotPlayTheNextSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitGoToFocusedSequenceKeepsTheFocusWhenTheBoardDoesNotPlayTheNextSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitNestedBoards Boards;
    FTestSequenceEditorToolkit Editor( Boards.RootBoard );
    if( !Boards.IsBuilt() || !Editor.IsOpened() )
    {
        AddError( TEXT( "The boards are not built, or the editor of the Epos sequences is not opened on the root board: the test cannot run" ) );
        return true;
    }

    Editor.Toolkit->GoToFocusedSequence( { Boards.RootBoard, Boards.OtherShot } );

    TestTrue( TEXT( "The root board is still the focused sequence after going to a path whose shot is played by no section of the root board" ), Editor.GetSequencer()->GetFocusedMovieSceneSequence() == Boards.RootBoard );

    return true;
}

//---
// Editor of the Epos sequences: suffix of the tab

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitTabSuffixIsAStarWhenThePackageOfTheFocusedSequenceIsModifiedTest, "Odyssey.Epos.SequenceEditor.Toolkit.TabSuffixIsAStarWhenThePackageOfTheFocusedSequenceIsModified", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitTabSuffixIsAStarWhenThePackageOfTheFocusedSequenceIsModifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();

    FTestSequenceEditorToolkit Editor( Board );
    if( !Editor.IsOpened() )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test board: the test cannot run" ) );
        return true;
    }

    FTestToolkitPackageDirtyFlag BoardDirtyFlag( Board->GetPackage(), true );

    TestEqual( TEXT( "The suffix of the tab of the editor is a star while the package of the focused board is modified" ), Editor.Toolkit->GetTabSuffix().ToString(), FString( TEXT( "*" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitTabSuffixIsEmptyWhenThePackageOfTheFocusedSequenceIsNotModifiedTest, "Odyssey.Epos.SequenceEditor.Toolkit.TabSuffixIsEmptyWhenThePackageOfTheFocusedSequenceIsNotModified", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitTabSuffixIsEmptyWhenThePackageOfTheFocusedSequenceIsNotModifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();

    FTestSequenceEditorToolkit Editor( Board );
    if( !Editor.IsOpened() )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test board: the test cannot run" ) );
        return true;
    }

    FTestToolkitPackageDirtyFlag BoardDirtyFlag( Board->GetPackage(), false );

    TestEqual( TEXT( "The suffix of the tab of the editor is empty while the package of the focused board is not modified" ), Editor.Toolkit->GetTabSuffix().ToString(), FString() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitTabSuffixFollowsTheFocusedSequenceTest, "Odyssey.Epos.SequenceEditor.Toolkit.TabSuffixFollowsTheFocusedSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitTabSuffixFollowsTheFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitNestedBoards Boards;
    FTestSequenceEditorToolkit Editor( Boards.RootBoard );
    if( !Boards.IsBuilt() || !Editor.IsOpened() )
    {
        AddError( TEXT( "The boards are not built, or the editor of the Epos sequences is not opened on the root board: the test cannot run" ) );
        return true;
    }

    const TSharedPtr<ISequencer> Sequencer = Editor.GetSequencer();
    Sequencer->FocusSequenceInstance( *Boards.SideShotSection );
    if( Sequencer->GetFocusedMovieSceneSequence() != Boards.SideShot )
    {
        AddError( TEXT( "The shot played by the root board is not focused: the test cannot run" ) );
        return true;
    }

    // Only the package of the focused shot is modified: the one of the root board is not
    FTestToolkitPackageDirtyFlag RootBoardDirtyFlag( Boards.RootBoard->GetPackage(), false );
    FTestToolkitPackageDirtyFlag SideShotDirtyFlag( Boards.SideShot->GetPackage(), true );

    TestEqual( TEXT( "The suffix of the tab of the editor is a star while the package of the focused shot is modified and the one of the root board is not" ), Editor.Toolkit->GetTabSuffix().ToString(), FString( TEXT( "*" ) ) );

    return true;
}

//---
// Editor of the Epos sequences: closing

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitClosingBroadcastsTheClosedEventOnceTest, "Odyssey.Epos.SequenceEditor.Toolkit.ClosingBroadcastsTheClosedEventOnce", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitClosingBroadcastsTheClosedEventOnceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();

    FTestSequenceEditorToolkit Editor( Board );
    if( !Editor.IsOpened() )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test board: the test cannot run" ) );
        return true;
    }

    // The event belongs to the editor: it is destroyed with it
    int32 ClosedCount = 0;
    Editor.Toolkit->OnClosed().AddLambda( [&ClosedCount]() { ++ClosedCount; } );

    Editor.Close();

    TestEqual( TEXT( "The closed event of the editor is broadcast 1 time when the editor is closed" ), ClosedCount, 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitClosedEditorIsNotListedAmongTheOpenEditorsTest, "Odyssey.Epos.SequenceEditor.Toolkit.ClosedEditorIsNotListedAmongTheOpenEditors", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitClosedEditorIsNotListedAmongTheOpenEditorsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();

    FTestSequenceEditorToolkit Editor( Board );

    // Kept to be compared only: the editor is destroyed when it is closed
    const FEposSequenceEditorToolkit* Toolkit = Editor.Toolkit.Get();

    // Without it, the test would pass with an editor which was never listed
    if( !Editor.IsOpened() || !IsToolkitTestEditorListedAsOpen( Toolkit ) )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test board, or is not listed among the open editors: the test cannot run" ) );
        return true;
    }

    Editor.Close();

    TestFalse( TEXT( "The iteration of the open editors of the Epos sequences does not give an editor which was closed" ), IsToolkitTestEditorListedAsOpen( Toolkit ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitClosedEditorWithdrawsItsSequencerFromTheLevelEditorIntegrationTest, "Odyssey.Epos.SequenceEditor.Toolkit.ClosedEditorWithdrawsItsSequencerFromTheLevelEditorIntegration", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitClosedEditorWithdrawsItsSequencerFromTheLevelEditorIntegrationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const int32 PreviousSequencerCount = FLevelEditorSequencerIntegration::Get().GetSequencers().Num();

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();

    FTestSequenceEditorToolkit Editor( Board );

    // Without it, the test would pass with an editor which never gave its Sequencer to the level editor
    if( !Editor.IsOpened() || !IsToolkitTestSequencerIntegratedToLevelEditor( Editor.GetSequencer() ) )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test board, or its Sequencer is not integrated to the level editor: the test cannot run" ) );
        return true;
    }

    Editor.Close();

    TestEqual( TEXT( "The level editor integration of the Sequencers holds as many Sequencers as before the editor was opened, once it is closed" ), FLevelEditorSequencerIntegration::Get().GetSequencers().Num(), PreviousSequencerCount );

    return true;
}

//---
// Playback context

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorPlaybackContextIsTheWorldOfTheEditorWithoutPlaybackClientTest, "Odyssey.Epos.SequenceEditor.PlaybackContext.IsTheWorldOfTheEditorWithoutPlaybackClient", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorPlaybackContextIsTheWorldOfTheEditorWithoutPlaybackClientTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();

    // No actor selected: a selected playback client would be the playback context (EPOS-BUG-081).
    // No actor of the world previews the new board: none is its playback client.
    FTestEditorWorldScope WorldScope;
    GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );

    const TSharedRef<FEposSequenceEditorPlaybackContext> PlaybackContext = MakeShared<FEposSequenceEditorPlaybackContext>( Board );

    TestTrue( TEXT( "The playback context of a board no actor previews is the world of the editor, while no game is played" ), PlaybackContext->GetPlaybackContext() == GEditor->GetEditorWorldContext().World() );

    return true;
}

//---
// Spawn register

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSpawnRegisterDestroysTheCameraWhenTheTimeLeavesItsShotTest, "Odyssey.Epos.SequenceEditor.SpawnRegister.DestroysTheCameraWhenTheTimeLeavesItsShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSpawnRegisterDestroysTheCameraWhenTheTimeLeavesItsShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitCameraBoard TestBoard;

    // Without the spawned camera, the test would pass with a spawn register which spawns nothing
    if( !TestBoard.IsBuilt() || TestBoard.GetSpawnedCameraCount() != 1 )
    {
        AddError( TEXT( "The board holding a shot with a camera is not built, or its camera is not spawned on the frame 24 of the board: the test cannot run" ) );
        return true;
    }

    TestBoard.TestSequencer->GoToFrame( 0 );

    TestEqual( TEXT( "The world holds no camera while the time is on the frame 0 of the board, inside the section of the empty shot" ), TestBoard.GetSpawnedCameraCount(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSpawnRegisterSpawnsTheCameraAgainWhenTheTimeComesBackInsideItsShotTest, "Odyssey.Epos.SequenceEditor.SpawnRegister.SpawnsTheCameraAgainWhenTheTimeComesBackInsideItsShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSpawnRegisterSpawnsTheCameraAgainWhenTheTimeComesBackInsideItsShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( TEXT( "The board holding a shot with a camera is not built: the test cannot run" ) );
        return true;
    }

    TestBoard.TestSequencer->GoToFrame( 0 );

    // Without the destruction, the camera counted below would be the first one
    if( TestBoard.GetSpawnedCameraCount() != 0 )
    {
        AddError( TEXT( "The camera is not destroyed when the time leaves its shot: the test cannot run" ) );
        return true;
    }

    TestBoard.TestSequencer->GoToFrame( 30 );

    TestEqual( TEXT( "The world holds 1 camera while the time is on the frame 30 of the board, inside the section [24, 72) of the shot" ), TestBoard.GetSpawnedCameraCount(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSpawnRegisterPilotsTheCameraSpawnedAfterThePilotedOneTest, "Odyssey.Epos.SequenceEditor.SpawnRegister.PilotsTheCameraSpawnedAfterThePilotedOne", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSpawnRegisterPilotsTheCameraSpawnedAfterThePilotedOneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitCameraBoard TestBoard;
    ACineCameraActor* FirstCamera = TestBoard.IsBuilt() ? TestBoard.GetOnlySpawnedCamera() : nullptr;
    if( !FirstCamera )
    {
        AddError( TEXT( "The board holding a shot with a camera is not built, or its camera is not spawned: the test cannot run" ) );
        return true;
    }

    // The user pilots the camera in the viewport, then leaves the shot (the camera is destroyed) and comes back (another camera is spawned)
    TestBoard.Viewport.Client->SetActorLock( FirstCamera );
    TestBoard.TestSequencer->GoToFrame( 0 );

    // Without the destruction, the viewport would still pilot the first camera, whatever the spawn register does
    if( TestBoard.GetSpawnedCameraCount() != 0 )
    {
        AddError( TEXT( "The piloted camera is not destroyed when the time leaves its shot: the test cannot run" ) );
        return true;
    }

    TestBoard.TestSequencer->GoToFrame( 24 );

    ACineCameraActor* SecondCamera = TestBoard.GetOnlySpawnedCamera();
    if( !SecondCamera )
    {
        AddError( TEXT( "The camera of the shot is not spawned again when the time comes back inside the shot: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The viewport which piloted the destroyed camera pilots the camera spawned after it" ), TestBoard.Viewport.Client->IsActorLocked( SecondCamera ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSpawnRegisterDoesNotPilotTheCameraSpawnedAfterACameraWhichWasNotPilotedTest, "Odyssey.Epos.SequenceEditor.SpawnRegister.DoesNotPilotTheCameraSpawnedAfterACameraWhichWasNotPiloted", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSpawnRegisterDoesNotPilotTheCameraSpawnedAfterACameraWhichWasNotPilotedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() || !TestBoard.GetOnlySpawnedCamera() )
    {
        AddError( TEXT( "The board holding a shot with a camera is not built, or its camera is not spawned: the test cannot run" ) );
        return true;
    }

    // The user ejects from the camera the creation tool piloted, then leaves the shot (the camera is destroyed) and comes back (another camera is spawned)
    TestBoard.Viewport.Client->SetActorLock( nullptr );
    TestBoard.TestSequencer->GoToFrame( 0 );

    // Without the destruction, no camera would be spawned after
    if( TestBoard.GetSpawnedCameraCount() != 0 )
    {
        AddError( TEXT( "The camera is not destroyed when the time leaves its shot: the test cannot run" ) );
        return true;
    }

    TestBoard.TestSequencer->GoToFrame( 24 );

    if( !TestBoard.GetOnlySpawnedCamera() )
    {
        AddError( TEXT( "The camera of the shot is not spawned again when the time comes back inside the shot: the test cannot run" ) );
        return true;
    }

    TestFalse( TEXT( "The viewport which did not pilot the destroyed camera pilots no actor once the next camera is spawned" ), TestBoard.Viewport.Client->GetActorLock().HasValidLockedActor() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSpawnRegisterDoesNotPilotTheNextCameraOnceTheUserEjectedTest, "Odyssey.Epos.SequenceEditor.SpawnRegister.DoesNotPilotTheNextCameraOnceTheUserEjected", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSpawnRegisterDoesNotPilotTheNextCameraOnceTheUserEjectedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitCameraBoard TestBoard;
    ACineCameraActor* FirstCamera = TestBoard.IsBuilt() ? TestBoard.GetOnlySpawnedCamera() : nullptr;
    if( !FirstCamera )
    {
        AddError( TEXT( "The board holding a shot with a camera is not built, or its camera is not spawned: the test cannot run" ) );
        return true;
    }

    // The user pilots the camera in the viewport and leaves the shot (the camera is destroyed): the viewport waits for the next camera
    TestBoard.Viewport.Client->SetActorLock( FirstCamera );
    TestBoard.TestSequencer->GoToFrame( 0 );

    // Without the destruction, no camera would be spawned after
    if( TestBoard.GetSpawnedCameraCount() != 0 )
    {
        AddError( TEXT( "The piloted camera is not destroyed when the time leaves its shot: the test cannot run" ) );
        return true;
    }

    // The user ejects while no camera exists, then comes back inside the shot (another camera is spawned)
    TestBoard.Viewport.Client->SetActorLock( nullptr );
    TestBoard.TestSequencer->GoToFrame( 24 );

    if( !TestBoard.GetOnlySpawnedCamera() )
    {
        AddError( TEXT( "The camera of the shot is not spawned again when the time comes back inside the shot: the test cannot run" ) );
        return true;
    }

    TestFalse( TEXT( "The viewport the user ejected after its piloted camera was destroyed pilots no actor once the next camera is spawned" ), TestBoard.Viewport.Client->GetActorLock().HasValidLockedActor() );

    return true;
}

//---
// ToolkitHelpers: time of the Sequencer

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersSelectedSectionOutsideTheTimeMovesTheTimeToItsStartTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.SelectedSectionOutsideTheTimeMovesTheTimeToItsStart", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersSelectedSectionOutsideTheTimeMovesTheTimeToItsStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The time moved on a board deselects the actors of the editor: the selection is restored after the Sequencer is closed
    FTestEditorWorldScope WorldScope;

    // Root board: [0, 24) leaf shot, [24, 48) side shot
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    Hierarchy.TestSequencer->GoToFrame( 5 );
    if( GetToolkitTestLocalTick( *Hierarchy.GetSequencer() ) != 5000 )
    {
        AddError( TEXT( "The time of the Sequencer is not on the frame 5 of the root board: the test cannot run" ) );
        return true;
    }

    TArray<UMovieSceneSection*> SelectedSections;
    SelectedSections.Add( Hierarchy.SideShotSection );
    ToolkitHelpers::HandleOnSelectionChangedSections( SelectedSections, Hierarchy.GetSequencer() );

    TestEqual( TEXT( "The time is on the tick 24000, the start of the selected section [24, 48), while it was on the frame 5" ), GetToolkitTestLocalTick( *Hierarchy.GetSequencer() ), 24000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersSelectedSectionHoldingTheTimeKeepsTheTimeTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.SelectedSectionHoldingTheTimeKeepsTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersSelectedSectionHoldingTheTimeKeepsTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The time moved on a board deselects the actors of the editor: the selection is restored after the Sequencer is closed
    FTestEditorWorldScope WorldScope;

    // Root board: [0, 24) leaf shot, [24, 48) side shot
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    Hierarchy.TestSequencer->GoToFrame( 30 );
    if( GetToolkitTestLocalTick( *Hierarchy.GetSequencer() ) != 30000 )
    {
        AddError( TEXT( "The time of the Sequencer is not on the frame 30 of the root board: the test cannot run" ) );
        return true;
    }

    TArray<UMovieSceneSection*> SelectedSections;
    SelectedSections.Add( Hierarchy.SideShotSection );
    ToolkitHelpers::HandleOnSelectionChangedSections( SelectedSections, Hierarchy.GetSequencer() );

    TestEqual( TEXT( "The time is still on the tick 30000, inside the selected section [24, 48)" ), GetToolkitTestLocalTick( *Hierarchy.GetSequencer() ), 30000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersSeveralSelectedSectionsMoveTheTimeToTheLastOneTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.SeveralSelectedSectionsMoveTheTimeToTheLastOne", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersSeveralSelectedSectionsMoveTheTimeToTheLastOneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The time moved on a board deselects the actors of the editor: the selection is restored after the Sequencer is closed
    FTestEditorWorldScope WorldScope;

    // Root board: [0, 24) leaf shot, [24, 48) side shot
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    Hierarchy.TestSequencer->GoToFrame( 5 );
    if( GetToolkitTestLocalTick( *Hierarchy.GetSequencer() ) != 5000 )
    {
        AddError( TEXT( "The time of the Sequencer is not on the frame 5 of the root board: the test cannot run" ) );
        return true;
    }

    // The time is inside the first selected section, and outside the last one
    TArray<UMovieSceneSection*> SelectedSections;
    SelectedSections.Add( Hierarchy.Sections[0] );
    SelectedSections.Add( Hierarchy.SideShotSection );
    ToolkitHelpers::HandleOnSelectionChangedSections( SelectedSections, Hierarchy.GetSequencer() );

    TestEqual( TEXT( "The time is on the tick 24000, the start of the last selected section [24, 48), while it was inside the first selected section [0, 24)" ), GetToolkitTestLocalTick( *Hierarchy.GetSequencer() ), 24000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersSelectedSectionOfAnotherSequenceKeepsTheTimeTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.SelectedSectionOfAnotherSequenceKeepsTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersSelectedSectionOfAnotherSequenceKeepsTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The time moved on a board deselects the actors of the editor: the selection is restored after the Sequencer is closed
    FTestEditorWorldScope WorldScope;

    // Root board: [0, 24) inner board, [24, 48) side shot; inner board: [0, 24) leaf shot
    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    if( !Hierarchy.FocusSection( 0 ) )
    {
        AddError( TEXT( "The inner board of the hierarchy of 2 boards is not focused: the test cannot run" ) );
        return true;
    }

    Hierarchy.TestSequencer->GoToFrame( 5 );
    if( GetToolkitTestLocalTick( *Hierarchy.GetSequencer() ) != 5000 )
    {
        AddError( TEXT( "The time of the Sequencer is not on the frame 5 of the inner board: the test cannot run" ) );
        return true;
    }

    // The section [24, 48) of the root board, which is not the focused sequence, does not hold the frame 5
    TArray<UMovieSceneSection*> SelectedSections;
    SelectedSections.Add( Hierarchy.SideShotSection );
    ToolkitHelpers::HandleOnSelectionChangedSections( SelectedSections, Hierarchy.GetSequencer() );

    TestEqual( TEXT( "The time is still on the tick 5000 of the focused inner board, while the selected section belongs to the root board" ), GetToolkitTestLocalTick( *Hierarchy.GetSequencer() ), 5000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersActivatedSequenceOutsideTheTimeMovesTheTimeToItsStartTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.ActivatedSequenceOutsideTheTimeMovesTheTimeToItsStart", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersActivatedSequenceOutsideTheTimeMovesTheTimeToItsStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The time moved on a board deselects the actors of the editor: the selection is restored after the Sequencer is closed
    FTestEditorWorldScope WorldScope;

    // The playback range of the root board is [0, 48)
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    Hierarchy.TestSequencer->GoToFrame( 60 );
    if( GetToolkitTestLocalTick( *Hierarchy.GetSequencer() ) != 60000 )
    {
        AddError( TEXT( "The time of the Sequencer is not on the frame 60 of the root board: the test cannot run" ) );
        return true;
    }

    ToolkitHelpers::HandleOnActivateSequence( Hierarchy.GetSequencer()->GetFocusedTemplateID(), Hierarchy.GetSequencer() );

    TestEqual( TEXT( "The time is on the tick 0, the start of the playback range [0, 48) of the activated board, while it was on the frame 60" ), GetToolkitTestLocalTick( *Hierarchy.GetSequencer() ), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersActivatedSequenceHoldingTheTimeKeepsTheTimeTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.ActivatedSequenceHoldingTheTimeKeepsTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersActivatedSequenceHoldingTheTimeKeepsTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The time moved on a board deselects the actors of the editor: the selection is restored after the Sequencer is closed
    FTestEditorWorldScope WorldScope;

    // The playback range of the root board is [0, 48)
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    Hierarchy.TestSequencer->GoToFrame( 30 );
    if( GetToolkitTestLocalTick( *Hierarchy.GetSequencer() ) != 30000 )
    {
        AddError( TEXT( "The time of the Sequencer is not on the frame 30 of the root board: the test cannot run" ) );
        return true;
    }

    ToolkitHelpers::HandleOnActivateSequence( Hierarchy.GetSequencer()->GetFocusedTemplateID(), Hierarchy.GetSequencer() );

    TestEqual( TEXT( "The time is still on the tick 30000, inside the playback range [0, 48) of the activated board" ), GetToolkitTestLocalTick( *Hierarchy.GetSequencer() ), 30000 );

    return true;
}

//---
// ToolkitHelpers: default tracks of a new actor

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersNewCameraGetsATransformTrackTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.NewCameraGetsATransformTrack", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersNewCameraGetsATransformTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitHelpersShot TestShot;
    FGuid CameraGuid;
    ACineCameraActor* Camera = TestShot.SpawnBoundActor<ACineCameraActor>( CameraGuid );
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned: the test cannot run" ) );
        return true;
    }

    ToolkitHelpers::CreateDefaultTracksForActor( TestShot.OpenSequencer(), Camera, CameraGuid );

    TestNotNull( TEXT( "The binding of a camera has a transform track once its default tracks are created" ), TestShot.GetMovieScene()->FindTrack<UMovieScene3DTransformTrack>( CameraGuid ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersNewSkeletalMeshActorGetsItsTwoDefaultTracksTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.NewSkeletalMeshActorGetsItsTwoDefaultTracks", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersNewSkeletalMeshActorGetsItsTwoDefaultTracksTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitHelpersShot TestShot;
    FGuid ActorGuid;
    ASkeletalMeshActor* Actor = TestShot.SpawnBoundActor<ASkeletalMeshActor>( ActorGuid );
    if( !Actor )
    {
        AddError( TEXT( "The skeletal mesh actor of the test is not spawned: the test cannot run" ) );
        return true;
    }

    ToolkitHelpers::CreateDefaultTracksForActor( TestShot.OpenSequencer(), Actor, ActorGuid );

    TestNotNull( TEXT( "The binding of a skeletal mesh actor has a transform track once its default tracks are created" ), TestShot.GetMovieScene()->FindTrack<UMovieScene3DTransformTrack>( ActorGuid ) );
    TestNotNull( TEXT( "The binding of a skeletal mesh actor has a skeletal animation track once its default tracks are created" ), TestShot.GetMovieScene()->FindTrack<UMovieSceneSkeletalAnimationTrack>( ActorGuid ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersNewActorOfNoKnownClassGetsNoTrackTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.NewActorOfNoKnownClassGetsNoTrack", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersNewActorOfNoKnownClassGetsNoTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitHelpersShot TestShot;
    FGuid ActorGuid;
    AActor* Actor = TestShot.SpawnBoundActor<AActor>( ActorGuid );
    if( !Actor )
    {
        AddError( TEXT( "The actor of the test is not spawned: the test cannot run" ) );
        return true;
    }

    ToolkitHelpers::CreateDefaultTracksForActor( TestShot.OpenSequencer(), Actor, ActorGuid );

    TestEqual( TEXT( "The binding of an actor of the base class has 0 track once its default tracks are created" ), TestShot.GetBindingTrackCount( ActorGuid ), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersDefaultTracksCreatedTwiceKeepOneTransformTrackTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.DefaultTracksCreatedTwiceKeepOneTransformTrack", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersDefaultTracksCreatedTwiceKeepOneTransformTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitHelpersShot TestShot;
    FGuid ActorGuid;
    AStaticMeshActor* Actor = TestShot.SpawnBoundActor<AStaticMeshActor>( ActorGuid );
    if( !Actor )
    {
        AddError( TEXT( "The static mesh actor of the test is not spawned: the test cannot run" ) );
        return true;
    }

    ISequencer* Sequencer = TestShot.OpenSequencer();
    ToolkitHelpers::CreateDefaultTracksForActor( Sequencer, Actor, ActorGuid );
    ToolkitHelpers::CreateDefaultTracksForActor( Sequencer, Actor, ActorGuid );

    TestEqual( TEXT( "The binding of a static mesh actor has 1 track once its default tracks are created 2 times" ), TestShot.GetBindingTrackCount( ActorGuid ), 1 );

    const UMovieSceneTrack* TransformTrack = TestShot.GetMovieScene()->FindTrack<UMovieScene3DTransformTrack>( ActorGuid );
    if( TestNotNull( TEXT( "The track of the binding of the static mesh actor is a transform track" ), TransformTrack ) )
    {
        TestEqual( TEXT( "The transform track has 1 section once the default tracks are created 2 times" ), TransformTrack->GetAllSections().Num(), 1 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersDefaultTransformSectionIsInfiniteWithInfiniteKeyAreasTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.DefaultTransformSectionIsInfiniteWithInfiniteKeyAreas", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersDefaultTransformSectionIsInfiniteWithInfiniteKeyAreasTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitHelpersShot TestShot;
    FGuid ActorGuid;
    AStaticMeshActor* Actor = TestShot.SpawnBoundActor<AStaticMeshActor>( ActorGuid );
    if( !Actor )
    {
        AddError( TEXT( "The static mesh actor of the test is not spawned: the test cannot run" ) );
        return true;
    }

    // The settings of the test Sequencers ask for infinite key areas, like the ones the plugin gives to the editor of the Epos sequences
    ISequencer* Sequencer = TestShot.OpenSequencer();
    if( !Sequencer->GetInfiniteKeyAreas() )
    {
        AddError( TEXT( "The Sequencer of the test does not ask for infinite key areas: the test cannot run" ) );
        return true;
    }

    ToolkitHelpers::CreateDefaultTracksForActor( Sequencer, Actor, ActorGuid );

    const UMovieSceneTrack* TransformTrack = TestShot.GetMovieScene()->FindTrack<UMovieScene3DTransformTrack>( ActorGuid );
    if( !TransformTrack || TransformTrack->GetAllSections().Num() != 1 )
    {
        AddError( TEXT( "The transform track of the static mesh actor is not created with one section: the test cannot run" ) );
        return true;
    }

    const TRange<FFrameNumber> SectionRange = TransformTrack->GetAllSections()[0]->GetRange();
    TestTrue( TEXT( "The default transform section has no start when the Sequencer asks for infinite key areas" ), SectionRange.GetLowerBound().IsOpen() );
    TestTrue( TEXT( "The default transform section has no end when the Sequencer asks for infinite key areas" ), SectionRange.GetUpperBound().IsOpen() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersNewStaticMeshActorIsAnnouncedToTheListenersOfTheNewActorTracksTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.NewStaticMeshActorIsAnnouncedToTheListenersOfTheNewActorTracks", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersNewStaticMeshActorIsAnnouncedToTheListenersOfTheNewActorTracksTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitHelpersShot TestShot;
    FGuid ActorGuid;
    AStaticMeshActor* Actor = TestShot.SpawnBoundActor<AStaticMeshActor>( ActorGuid );
    if( !Actor )
    {
        AddError( TEXT( "The static mesh actor of the test is not spawned: the test cannot run" ) );
        return true;
    }

    int32 AnnouncedCount = 0;
    const AActor* AnnouncedActor = nullptr;
    FGuid AnnouncedGuid;
    TSharedPtr<ISequencer> AnnouncedSequencer;
    FEposSequenceModule& EposSequenceModule = FModuleManager::LoadModuleChecked<FEposSequenceModule>( TEXT( "EposSequence" ) );
    const FDelegateHandle AnnouncedHandle = EposSequenceModule.OnNewActorTrackAdded().AddLambda(
        [&AnnouncedCount, &AnnouncedActor, &AnnouncedGuid, &AnnouncedSequencer]( const AActor& SourceActor, const FGuid& Binding, TSharedPtr<ISequencer> Sequencer )
        {
            ++AnnouncedCount;
            AnnouncedActor = &SourceActor;
            AnnouncedGuid = Binding;
            AnnouncedSequencer = Sequencer;
        } );
    ON_SCOPE_EXIT
    {
        EposSequenceModule.OnNewActorTrackAdded().Remove( AnnouncedHandle );
    };

    ISequencer* Sequencer = TestShot.OpenSequencer();
    ToolkitHelpers::CreateDefaultTracksForActor( Sequencer, Actor, ActorGuid );

    TestEqual( TEXT( "The listeners of the new actor tracks are told 1 time about a new static mesh actor" ), AnnouncedCount, 1 );
    TestTrue( TEXT( "The listeners of the new actor tracks get the new static mesh actor" ), AnnouncedActor == Actor );
    TestTrue( TEXT( "The listeners of the new actor tracks get the binding of the new static mesh actor" ), AnnouncedGuid == ActorGuid );
    TestTrue( TEXT( "The listeners of the new actor tracks get the Sequencer the actor was added to" ), AnnouncedSequencer.Get() == Sequencer );

    // The Sequencer is released before it is closed by its fixture
    AnnouncedSequencer.Reset();

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersActorWhoseBindingIsNotInTheSequenceIsNotAnnouncedTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.ActorWhoseBindingIsNotInTheSequenceIsNotAnnounced", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersActorWhoseBindingIsNotInTheSequenceIsNotAnnouncedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitHelpersShot TestShot;
    AStaticMeshActor* Actor = TestShot.Actors.Spawn<AStaticMeshActor>();
    if( !Actor )
    {
        AddError( TEXT( "The static mesh actor of the test is not spawned: the test cannot run" ) );
        return true;
    }

    int32 AnnouncedCount = 0;
    FEposSequenceModule& EposSequenceModule = FModuleManager::LoadModuleChecked<FEposSequenceModule>( TEXT( "EposSequence" ) );
    const FDelegateHandle AnnouncedHandle = EposSequenceModule.OnNewActorTrackAdded().AddLambda(
        [&AnnouncedCount]( const AActor&, const FGuid&, TSharedPtr<ISequencer> )
        {
            ++AnnouncedCount;
        } );
    ON_SCOPE_EXIT
    {
        EposSequenceModule.OnNewActorTrackAdded().Remove( AnnouncedHandle );
    };

    // The binding of an actor the sequence does not accept is removed before its default tracks are asked: the shot does not hold this one
    ToolkitHelpers::CreateDefaultTracksForActor( TestShot.OpenSequencer(), Actor, FGuid( 1, 2, 3, 4 ) );

    TestEqual( TEXT( "The listeners of the new actor tracks are told 0 time about an actor whose binding is not in the focused sequence" ), AnnouncedCount, 0 );

    return true;
}

//---
// ToolkitHelpers: camera cut of a new camera

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersNewCameraBecomesTheCameraOfTheCameraCutTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.NewCameraBecomesTheCameraOfTheCameraCut", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersNewCameraBecomesTheCameraOfTheCameraCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitHelpersShot TestShot;
    FGuid FirstGuid;
    FGuid SecondGuid;
    ACineCameraActor* FirstCamera = TestShot.SpawnBoundActor<ACineCameraActor>( FirstGuid );
    ACineCameraActor* SecondCamera = TestShot.SpawnBoundActor<ACineCameraActor>( SecondGuid );
    const UMovieSceneSingleCameraCutSection* CameraCut = FirstCamera && SecondCamera ? AddTestSingleCameraCut( *TestShot.Shot, FirstGuid ) : nullptr;
    if( !CameraCut )
    {
        AddError( TEXT( "The two cameras of the test are not spawned, or the camera cut of the test shot is not created: the test cannot run" ) );
        return true;
    }

    ToolkitHelpers::FixCameraBindingOnCameraCut( TestShot.OpenSequencer(), SecondCamera, SecondGuid );

    TestTrue( TEXT( "The camera cut of the shot shows the second camera once the binding of the camera cut is fixed for it" ), CameraCut->GetCameraBindingID().GetGuid() == SecondGuid );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersNewActorWhichIsNotACameraKeepsTheCameraOfTheCameraCutTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.NewActorWhichIsNotACameraKeepsTheCameraOfTheCameraCut", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersNewActorWhichIsNotACameraKeepsTheCameraOfTheCameraCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitHelpersShot TestShot;
    FGuid CameraGuid;
    FGuid ActorGuid;
    ACineCameraActor* Camera = TestShot.SpawnBoundActor<ACineCameraActor>( CameraGuid );
    AStaticMeshActor* Actor = TestShot.SpawnBoundActor<AStaticMeshActor>( ActorGuid );
    const UMovieSceneSingleCameraCutSection* CameraCut = Camera && Actor ? AddTestSingleCameraCut( *TestShot.Shot, CameraGuid ) : nullptr;
    if( !CameraCut )
    {
        AddError( TEXT( "The camera or the static mesh actor of the test is not spawned, or the camera cut of the test shot is not created: the test cannot run" ) );
        return true;
    }

    ToolkitHelpers::FixCameraBindingOnCameraCut( TestShot.OpenSequencer(), Actor, ActorGuid );

    TestTrue( TEXT( "The camera cut of the shot still shows the camera once the binding of the camera cut is fixed for a static mesh actor" ), CameraCut->GetCameraBindingID().GetGuid() == CameraGuid );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersSingleCameraCutTrackIsKeptByThePatchTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.SingleCameraCutTrackIsKeptByThePatch", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersSingleCameraCutTrackIsKeptByThePatchTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitHelpersShot TestShot;
    FGuid CameraGuid;
    ACineCameraActor* Camera = TestShot.SpawnBoundActor<ACineCameraActor>( CameraGuid );
    const UMovieSceneSingleCameraCutSection* CameraCut = Camera ? AddTestSingleCameraCut( *TestShot.Shot, CameraGuid ) : nullptr;
    if( !CameraCut )
    {
        AddError( TEXT( "The camera of the test is not spawned, or the camera cut of the test shot is not created: the test cannot run" ) );
        return true;
    }

    const UMovieSceneTrack* PreviousTrack = TestShot.GetMovieScene()->GetCameraCutTrack();

    ToolkitHelpers::PatchStandardCameraCutTrack( TestShot.OpenSequencer(), Camera, CameraGuid );

    TestTrue( TEXT( "The camera cut track of the shot is the same single camera cut track once it is patched" ), TestShot.GetMovieScene()->GetCameraCutTrack() == PreviousTrack );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersShotWithoutCameraCutTrackGetsNoneFromThePatchTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.ShotWithoutCameraCutTrackGetsNoneFromThePatch", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersShotWithoutCameraCutTrackGetsNoneFromThePatchTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestToolkitHelpersShot TestShot;
    FGuid CameraGuid;
    ACineCameraActor* Camera = TestShot.SpawnBoundActor<ACineCameraActor>( CameraGuid );
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned: the test cannot run" ) );
        return true;
    }

    ToolkitHelpers::PatchStandardCameraCutTrack( TestShot.OpenSequencer(), Camera, CameraGuid );

    TestNull( TEXT( "The shot which had no camera cut track still has none once it is patched" ), TestShot.GetMovieScene()->GetCameraCutTrack() );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
