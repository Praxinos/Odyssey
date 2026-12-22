// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the Sequencer customizations of the boards and of the shots (Board/BoardSequenceCustomization, Shot/ShotSequenceCustomization)
// and of the commands of the Epos sequence editor (EposSequenceEditorCommands).
//
// The customizations are private classes created by the Sequencer: they are tested through what they give to a Sequencer opened on a board or on a shot,
// that is the commands they map on the command list of the Sequencer (found, asked whether they can execute, and executed through this list),
// and the handlers they register on the Sequencer and on the level editor (time changed, actor selected).
// The tools called by the commands are tested in the module EposTracksEditor: here, only the command which calls them, with the time of the Sequencer.

#include "CineCameraActor.h"
#include "Containers/Array.h"
#include "Editor.h"
#include "Engine/Selection.h"
#include "Framework/Commands/UIAction.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Commands/UICommandList.h"
#include "ILevelEditor.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Layout/Visibility.h"
#include "LevelEditor.h"
#include "LevelEditorViewport.h"
#include "Math/Vector.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Modules/ModuleManager.h"
#include "MovieScene.h"
#include "MovieSceneSequenceID.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "Tracks/MovieScene3DAttachTrack.h"
#include "UObject/NameTypes.h"

#include "Board/BoardSequence.h"
#include "EposSequenceEditorCommands.h"
#include "EposSequenceHelpers.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationActor.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"
#include "Tools/LighttableTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-054: the handler of the end of a scrub left on the Sequencer once the customization of the boards is unregistered;
// - EPOS-BUG-055: two Sequencers opened on boards (or on shots) at the same time;
// - EPOS-BUG-056: a time change on a focused board without board track, while a section is selected;
// - EPOS-BUG-057: a property about to change announced with an empty chain of properties;
// - EPOS-BUG-058: the notification of an actor which cannot be dropped in a board or in a shot;
// - EPOS-BUG-059: the commands detaching an animation and creating an animation cut of a BOARD asked whether they can execute while the shot under the time
//   has several animations and none is selected (only their visibility is asked then; the commands of a shot have no such notification);
// - EPOS-BUG-060: the text of the info bar of a board;
// - EPOS-BUG-061: the commands stepping to the next or previous shot once their Sequencer is closed (they are executed while it is opened);
// - EPOS-BUG-062: the two files of the customizations merged in one unity file;
// - EPOS-BUG-071: the names of the commands setting the zoom of the storyboard viewport;
// - EPOS-BUG-139 (module EposTracksEditor): the commands going to the previous or next camera position on a shot opened as the root sequence;
// - EPOS-BUG-295 (module EposTracksEditor): the command deactivating all the lighttables on a shot opened as the root sequence, which has no compiled
//   hierarchy (the command of a board is executed: a board playing a shot has one).

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** Error of a test whose board holding a shot with a camera and an animation actor is not built. */
static const TCHAR* const CustomizationsCoreBoardNotBuiltMessage = TEXT( "The board holding a shot with a camera and an animation actor is not built: the test cannot run" );

/** Error of a test whose root shot holding a camera and an animation actor is not built. */
static const TCHAR* const CustomizationsCoreShotNotBuiltMessage = TEXT( "The root shot holding a camera and an animation actor is not built: the test cannot run" );

/** Error of a test whose command is not mapped on the command list of the Sequencer. */
static const TCHAR* const CustomizationsCoreCommandNotMappedMessage = TEXT( "The command is not mapped on the command list of the Sequencer: the test cannot run" );

/**
 * Empties the history of the actors selected by the user, which the tools of the shots keep for the whole session, and gives it back on destruction.
 *
 * The tools select the actors they create, and the customizations under test add each camera and animation actor selected in the editor to this history,
 * which then chooses the actor selected when the time changes: without this fixture, a test would depend on the actors selected by the tests run before it,
 * and would leave its own actors in the history read by the next ones.
 *
 * The history is a protected static member of ShotSequenceTools (module EposTracksEditor), whose test access (ShotSequenceTools::FTest) is defined in a
 * private folder of that module: this fixture reaches it as a class derived from the tools. It only empties the history and gives it back: no test reads it.
 *
 * Declare it before the Sequencer of the test.
 */
class FTestCustomizationsCoreSelectionHistory : private ShotSequenceTools
{
public:
    FTestCustomizationsCoreSelectionHistory()
        : PreviousHistory( mDirectBindingsSelectedHistory )
    {
        mDirectBindingsSelectedHistory.Reset();
    }

    ~FTestCustomizationsCoreSelectionHistory()
    {
        mDirectBindingsSelectedHistory = PreviousHistory;
    }

    FTestCustomizationsCoreSelectionHistory( const FTestCustomizationsCoreSelectionHistory& ) = delete;
    FTestCustomizationsCoreSelectionHistory& operator=( const FTestCustomizationsCoreSelectionHistory& ) = delete;

private:
    /** The history when the fixture was created. */
    TArray<FBindingAndActorClass> PreviousHistory;
};

/**
 * Keeps the selection of the editor and the history of the selected actors around a test whose Sequencer has no fixture of the world of the editor.
 *
 * Each time the time of a Sequencer opened on a board or on a shot changes, the customizations under test select an actor in the editor, or none:
 * a test using FTestBoardHierarchy alone would leave the editor without its selection.
 *
 * Declare it before FTestBoardHierarchy.
 */
struct FTestCustomizationsCoreEditorState
{
    FTestCustomizationsCoreSelectionHistory SelectionHistory;
    FTestEditorWorldScope WorldScope;
};

/**
 * Return the action mapped for a command on the command list of a Sequencer, or on a list appended to it, or null when the command is not mapped.
 *
 * The customizations append their own command list to the one of the Sequencer.
 * FUICommandList::CanExecuteAction() answers true for a command which is not mapped: the tests ask the action itself.
 */
static const FUIAction*
FindCustomizationsCoreAction( const ISequencer* Sequencer, const TSharedPtr<FUICommandInfo>& Command )
{
    const TSharedPtr<FUICommandList> CommandBindings = Sequencer ? Sequencer->GetCommandBindings() : nullptr;

    return CommandBindings.IsValid() ? CommandBindings->GetActionForCommand( Command ) : nullptr;
}

/**
 * Execute a command through the command list of a Sequencer, like its button or its shortcut does.
 *
 * @return  Whether the command is mapped, could execute, and was executed.
 */
static bool
ExecuteCustomizationsCoreCommand( const ISequencer* Sequencer, const TSharedPtr<FUICommandInfo>& Command )
{
    const FUIAction* Action = FindCustomizationsCoreAction( Sequencer, Command );

    return Action && Action->CanExecute() && Action->Execute();
}

/** Return the action mapped for a command on the command list of the first level editor, or on a list appended to it, or null when the command is not mapped. */
static const FUIAction*
FindCustomizationsCoreLevelEditorAction( const TSharedPtr<FUICommandInfo>& Command )
{
    const TSharedPtr<ILevelEditor> LevelEditor = FModuleManager::GetModuleChecked<FLevelEditorModule>( TEXT( "LevelEditor" ) ).GetFirstLevelEditor();
    const TSharedPtr<FUICommandList> LevelEditorActions = LevelEditor.IsValid() ? LevelEditor->GetLevelEditorActions() : nullptr;

    return LevelEditorActions.IsValid() ? LevelEditorActions->GetActionForCommand( Command ) : nullptr;
}

/** Lock a viewport to an actor, like a piloted actor, without the tools. */
static void
LockCustomizationsCoreViewport( FLevelEditorViewportClient& ViewportClient, AActor* Actor )
{
    ViewportClient.SetCinematicActorLock( nullptr );
    ViewportClient.SetActorLock( Actor );
}

/** Unlock a viewport from any actor, without the tools. */
static void
UnlockCustomizationsCoreViewport( FLevelEditorViewportClient& ViewportClient )
{
    ViewportClient.SetCinematicActorLock( nullptr );
    ViewportClient.SetActorLock( nullptr );
}

/** Select one actor in the editor, and no other, without telling anyone: only the selection of the editor changes. */
static void
SelectOnlyCustomizationsCoreActor( AActor* Actor )
{
    GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );
    GEditor->SelectActor( Actor, /* bInSelected */ true, /* bNotify */ false, /* bSelectEvenIfHidden */ true );
}

/** Select one actor in the editor, and no other, like the user does in the viewport: the level editor tells its listeners. */
static void
SelectCustomizationsCoreActorLikeTheUser( AActor* Actor )
{
    GEditor->SelectNone( /* bNoteSelectionChange */ true, /* bDeselectBSPSurfs */ true );
    GEditor->SelectActor( Actor, /* bInSelected */ true, /* bNotify */ true, /* bSelectEvenIfHidden */ true );
}

/** Return whether an actor is selected in the editor. */
static bool
IsCustomizationsCoreActorSelected( const AActor* Actor )
{
    return GEditor->GetSelectedActors()->IsSelected( Actor );
}

/**
 * A board played by a Sequencer of the kind FTestSpawningSequencer, whose second shot holds a spawnable camera and a spawnable animation actor
 * created by BoardSequenceTools::CreateCameraWithAnimation:
 *
 *   Board: [0, 24) EmptyShot    [24, 72) Shot
 *
 * The board stays the focused sequence: the customization of the boards is the active one. The time is on its frame 24, the first frame of Shot:
 * the camera and the animation actor of Shot are spawned. The frame F of the board, from 24, is the frame F - 24 of Shot.
 * The board and its shots are in-memory assets, like the tools of BoardSequenceTools need.
 * The view of the current viewport is at (100, 200, 300), looking along the Y axis; the created camera is piloted by it.
 */
struct FTestCustomizationsCoreCameraBoard
{
    FTestCustomizationsCoreCameraBoard()
    {
        UOdysseyAnimation* Animation = Animations.Create();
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

    FTestCustomizationsCoreCameraBoard( const FTestCustomizationsCoreCameraBoard& ) = delete;
    FTestCustomizationsCoreCameraBoard& operator=( const FTestCustomizationsCoreCameraBoard& ) = delete;

    /** Return whether the Sequencer is opened with the board still focused, and the camera and one animation actor of Shot are spawned. */
    bool IsBuilt() const
    {
        return TestSequencer.IsValid() && TestSequencer->Sequencer->GetFocusedMovieSceneSequence() == Board && GetCamera() && GetAnimationBindings().Num() == 1;
    }

    /** Return the Sequencer playing the board. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer->Sequencer.Get();
    }

    /** Return the camera of Shot in the world, or null while the time is outside Shot. */
    ACineCameraActor* GetCamera() const
    {
        IMovieScenePlayer& Player = TestSequencer->GetPlayer();
        const FGuid CameraBinding = BoardSequenceHelpers::GetCameraBinding( Player, *ShotSection, MovieSceneSequenceID::Root );

        return BoardSequenceHelpers::GetCameraSpawned( Player, *ShotSection, MovieSceneSequenceID::Root, CameraBinding );
    }

    /** Return the bindings of the animation actors of Shot. */
    TArray<FGuid> GetAnimationBindings() const
    {
        return BoardSequenceHelpers::GetAnimationBindings( TestSequencer->GetPlayer(), *ShotSection, MovieSceneSequenceID::Root );
    }

    /** Return the actor spawned for an animation binding of Shot, or null while the binding has not exactly one actor. */
    AOdysseyAnimationActor* GetAnimationActor( const FGuid& Binding ) const
    {
        const TArray<AOdysseyAnimationActor*> AnimationActors = BoardSequenceHelpers::GetAnimationSpawned( TestSequencer->GetPlayer(), *ShotSection, MovieSceneSequenceID::Root, Binding );

        return AnimationActors.Num() == 1 ? AnimationActors[0] : nullptr;
    }

    /**
     * Create a second spawnable animation actor in Shot, with BoardSequenceTools::CreateAnimation, at the frame 24 of the board.
     *
     * @return  Whether Shot now has 2 animation actors.
     */
    bool AddSecondAnimation()
    {
        UOdysseyAnimation* Animation = Animations.Create();
        if( !Animation )
        {
            return false;
        }

        FAnimationArgs AnimationArgs;
        AnimationArgs.mAnimation = Animation;
        AnimationArgs.mSpawnable = true;
        BoardSequenceTools::CreateAnimation( GetSequencer(), *ShotSection, FrameToTick( 24 ), AnimationArgs );
        TestSequencer->Refresh();

        return GetAnimationBindings().Num() == 2;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestCustomizationsCoreSelectionHistory SelectionHistory;
    FTestSequences Sequences;
    FTestAnimations Animations;
    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;

    UBoardSequence* Board = nullptr;
    UShotSequence* Shot = nullptr;

    /** The section of the board playing Shot: [24, 72), or null if it is not created. */
    UMovieSceneSubSection* ShotSection = nullptr;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

/**
 * A shot of 48 frames opened as the root sequence of a Sequencer of the kind FTestSpawningSequencer: the customization of the shots is the active one.
 *
 * CreateCamera() gives it a spawnable camera and a spawnable animation actor, with ShotSequenceTools::CreateCameraWithAnimation.
 * The view of the current viewport is at (100, 200, 300), looking along the Y axis; the created camera is piloted by it.
 */
struct FTestCustomizationsCoreShot
{
    FTestCustomizationsCoreShot()
        : Shot( Sequences.CreateShot( ETestSequenceKind::Transient, 48 ) )
        , TestSequencer( Shot )
    {
    }

    FTestCustomizationsCoreShot( const FTestCustomizationsCoreShot& ) = delete;
    FTestCustomizationsCoreShot& operator=( const FTestCustomizationsCoreShot& ) = delete;

    /** Return the Sequencer playing the shot. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer.Sequencer.Get();
    }

    /** Return the camera of the shot in the world, or null without camera. */
    ACineCameraActor* GetCamera() const
    {
        IMovieScenePlayer& Player = TestSequencer.GetPlayer();
        const FGuid CameraBinding = ShotSequenceHelpers::GetCameraBinding( Player, Shot, MovieSceneSequenceID::Root );

        return ShotSequenceHelpers::GetCameraSpawned( Player, Shot, MovieSceneSequenceID::Root, CameraBinding );
    }

    /** Return the bindings of the animation actors of the shot. */
    TArray<FGuid> GetAnimationBindings() const
    {
        return ShotSequenceHelpers::GetAnimationBindings( TestSequencer.GetPlayer(), Shot, MovieSceneSequenceID::Root );
    }

    /** Return the actor spawned for an animation binding of the shot, or null while the binding has not exactly one actor. */
    AOdysseyAnimationActor* GetAnimationActor( const FGuid& Binding ) const
    {
        const TArray<AOdysseyAnimationActor*> AnimationActors = ShotSequenceHelpers::GetAnimationSpawned( TestSequencer.GetPlayer(), Shot, MovieSceneSequenceID::Root, Binding );

        return AnimationActors.Num() == 1 ? AnimationActors[0] : nullptr;
    }

    /**
     * Create the spawnable camera of the shot and its spawnable animation actor with the tool.
     *
     * @return  Whether the shot now has a camera in the world and one animation actor.
     */
    bool CreateCamera()
    {
        UOdysseyAnimation* Animation = Animations.Create();
        if( !Animation )
        {
            // Without animation, the tool would create an animation asset
            return false;
        }

        FCameraArgs CameraArgs;
        CameraArgs.mSpawnable = true;
        FAnimationArgs AnimationArgs;
        AnimationArgs.mAnimation = Animation;
        AnimationArgs.mSpawnable = true;
        ShotSequenceTools::CreateCameraWithAnimation( GetSequencer(), CameraArgs, AnimationArgs );
        TestSequencer.Refresh();

        return GetCamera() && GetAnimationBindings().Num() == 1;
    }

    /**
     * Create a second spawnable animation actor in the shot, with ShotSequenceTools::CreateAnimation, at the frame 0.
     *
     * @return  Whether the shot now has 2 animation actors.
     */
    bool AddSecondAnimation()
    {
        UOdysseyAnimation* Animation = Animations.Create();
        if( !Animation )
        {
            return false;
        }

        FAnimationArgs AnimationArgs;
        AnimationArgs.mAnimation = Animation;
        AnimationArgs.mSpawnable = true;
        ShotSequenceTools::CreateAnimation( GetSequencer(), FrameToTick( 0 ), AnimationArgs );
        TestSequencer.Refresh();

        return GetAnimationBindings().Num() == 2;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestCustomizationsCoreSelectionHistory SelectionHistory;
    FTestSequences Sequences;
    FTestAnimations Animations;

    /** The shot: the root sequence of the Sequencer. */
    UShotSequence* Shot;

    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;
    FTestSpawningSequencer TestSequencer;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// FEposSequenceEditorCommands, FEposSequenceEditorActionCallbacks
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorCommandsMapActionsMapsTheThreeSettingsCommandsTest, "Odyssey.Epos.SequenceEditor.Commands.MapActionsMapsTheThreeSettingsCommands", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorCommandsMapActionsMapsTheThreeSettingsCommandsTest::RunTest( const FString& Parameters )
{
    const FEposSequenceEditorCommands& Commands = FEposSequenceEditorCommands::Get();
    const TSharedPtr<FUICommandList> CommandList = MakeShared<FUICommandList>();

    FEposSequenceEditorActionCallbacks::MapActions( CommandList );

    TestTrue( TEXT( "The command opening the settings of the sequence editor is mapped on the given list" ), CommandList->IsActionMapped( Commands.OpenSequenceEditorSettings ) );
    TestTrue( TEXT( "The command opening the settings of the tracks editor is mapped on the given list" ), CommandList->IsActionMapped( Commands.OpenTrackEditorSettings ) );
    TestTrue( TEXT( "The command opening the settings of the naming convention is mapped on the given list" ), CommandList->IsActionMapped( Commands.OpenNamingConventionEditorSettings ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorCommandsRotationCommandsAreNamedAfterTheirAngleTest, "Odyssey.Epos.SequenceEditor.Commands.RotationCommandsAreNamedAfterTheirAngle", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorCommandsRotationCommandsAreNamedAfterTheirAngleTest::RunTest( const FString& Parameters )
{
    // The key bindings saved by the users refer to the commands by these names
    const FEposSequenceEditorCommands& Commands = FEposSequenceEditorCommands::Get();
    const TSharedPtr<FUICommandInfo>* Rotation45 = Commands.StoryboardViewportSetRotationX.Find( 45 );
    const TSharedPtr<FUICommandInfo>* RotationMinus135 = Commands.StoryboardViewportSetRotationX.Find( -135 );
    if( !Rotation45 || !Rotation45->IsValid() || !RotationMinus135 || !RotationMinus135->IsValid() )
    {
        AddError( TEXT( "The commands setting the rotation of the storyboard viewport to 45 and to -135 degrees are not registered: the test cannot run" ) );
        return true;
    }

    TestEqual( TEXT( "The command setting the rotation of the storyboard viewport to 45 degrees is named after its angle" ), ( *Rotation45 )->GetCommandName(), FName( TEXT( "OdysseyViewportRotate-45" ) ) );
    TestEqual( TEXT( "The command setting the rotation of the storyboard viewport to -135 degrees is named after its angle, with its sign" ), ( *RotationMinus135 )->GetCommandName(), FName( TEXT( "OdysseyViewportRotate--135" ) ) );

    return true;
}

//---
// FBoardSequenceCustomization: the command list given to the Sequencer and to the level editor
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationFocusedBoardDoesNotMapTheShotStepCommandsTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.FocusedBoardDoesNotMapTheShotStepCommands", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationFocusedBoardDoesNotMapTheShotStepCommandsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreEditorState EditorState;
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    const FEposSequenceEditorCommands& Commands = FEposSequenceEditorCommands::Get();

    // Without it, the test would pass with a Sequencer which has no command of the Epos sequences at all
    if( !FindCustomizationsCoreAction( Hierarchy.GetSequencer(), Commands.CreateCameraAtCurrentTime ) )
    {
        AddError( TEXT( "The command creating a camera is not mapped on the Sequencer opened on a board: the test cannot run" ) );
        return true;
    }

    TestNull( TEXT( "The command stepping to the next shot is not mapped while a board is the focused sequence" ), FindCustomizationsCoreAction( Hierarchy.GetSequencer(), Commands.StepToNextShot ) );
    TestNull( TEXT( "The command stepping to the previous shot is not mapped while a board is the focused sequence" ), FindCustomizationsCoreAction( Hierarchy.GetSequencer(), Commands.StepToPreviousShot ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationOpenedBoardSequencerGivesItsCommandsToTheLevelEditorTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.OpenedBoardSequencerGivesItsCommandsToTheLevelEditor", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationOpenedBoardSequencerGivesItsCommandsToTheLevelEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreEditorState EditorState;
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // The shortcuts of the commands then also work while the keyboard focus is in the level editor
    TestNotNull( TEXT( "The command piloting the camera is found from the command list of the level editor while a Sequencer is opened on a board" ), FindCustomizationsCoreLevelEditorAction( FEposSequenceEditorCommands::Get().PilotCameraAtCurrentTime ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationClosedBoardSequencerTakesItsCommandsBackFromTheLevelEditorTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.ClosedBoardSequencerTakesItsCommandsBackFromTheLevelEditor", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationClosedBoardSequencerTakesItsCommandsBackFromTheLevelEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreEditorState EditorState;
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    const TSharedPtr<FUICommandInfo> PilotCommand = FEposSequenceEditorCommands::Get().PilotCameraAtCurrentTime;

    // Without it, the test would pass with a customization which never gave its commands to the level editor
    if( !FindCustomizationsCoreLevelEditorAction( PilotCommand ) )
    {
        AddError( TEXT( "The command piloting the camera is not found from the command list of the level editor while the Sequencer is opened: the test cannot run" ) );
        return true;
    }

    Hierarchy.TestSequencer->Close();

    // The actions of the commands call the customization, which is destroyed with its Sequencer
    TestNull( TEXT( "The command piloting the camera is not found anymore from the command list of the level editor once the Sequencer is closed" ), FindCustomizationsCoreLevelEditorAction( PilotCommand ) );

    return true;
}

//---
// FBoardSequenceCustomization: the commands of the camera
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationCreateCameraCommandCanExecuteOnAShotWithoutCameraTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.CreateCameraCommandCanExecuteOnAShotWithoutCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationCreateCameraCommandCanExecuteOnAShotWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().CreateCameraAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    // The frame 0 of the board plays the shot without camera
    TestBoard.TestSequencer->GoToFrame( 0 );

    TestTrue( TEXT( "The command creating a camera can execute while the time of the board is on a shot without camera" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationCreateCameraCommandCannotExecuteOnAShotWithACameraTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.CreateCameraCommandCannotExecuteOnAShotWithACamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationCreateCameraCommandCannotExecuteOnAShotWithACameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().CreateCameraAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    // The time is on the frame 24 of the board, which plays the shot with the camera
    TestFalse( TEXT( "The command creating a camera cannot execute while the time of the board is on a shot which already has a camera" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationSnapCameraCommandCannotExecuteOnAShotWithoutCameraTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.SnapCameraCommandCannotExecuteOnAShotWithoutCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationSnapCameraCommandCannotExecuteOnAShotWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().SnapCameraToViewportAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    // The frame 0 of the board plays the shot without camera
    TestBoard.TestSequencer->GoToFrame( 0 );

    TestFalse( TEXT( "The command snapping the camera to the viewport cannot execute while the time of the board is on a shot without camera" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationPilotCameraCommandCannotExecuteOnAShotWithoutCameraTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.PilotCameraCommandCannotExecuteOnAShotWithoutCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationPilotCameraCommandCannotExecuteOnAShotWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().PilotCameraAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    // The frame 0 of the board plays the shot without camera
    TestBoard.TestSequencer->GoToFrame( 0 );

    TestFalse( TEXT( "The command piloting the camera cannot execute while the time of the board is on a shot without camera" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationEjectCameraCommandCannotExecuteOnAShotWithoutCameraTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.EjectCameraCommandCannotExecuteOnAShotWithoutCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationEjectCameraCommandCannotExecuteOnAShotWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().EjectCameraAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    // The frame 0 of the board plays the shot without camera
    TestBoard.TestSequencer->GoToFrame( 0 );

    TestFalse( TEXT( "The command ejecting the camera cannot execute while the time of the board is on a shot without camera" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationPilotCameraCommandLocksTheViewportToTheCameraOfTheShotUnderTheTimeTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.PilotCameraCommandLocksTheViewportToTheCameraOfTheShotUnderTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationPilotCameraCommandLocksTheViewportToTheCameraOfTheShotUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    // The camera is piloted since its creation
    UnlockCustomizationsCoreViewport( TestBoard.Viewport.Client.Get() );
    // Without it, the test would pass with a command which does nothing
    if( TestBoard.Viewport.Client->IsAnyActorLocked() )
    {
        AddError( TEXT( "The viewport is still locked to an actor before the command: the test cannot run" ) );
        return true;
    }

    if( !ExecuteCustomizationsCoreCommand( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().PilotCameraAtCurrentTime ) )
    {
        AddError( TEXT( "The command piloting the camera is not executed while the time of the board is on a shot with a camera: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The current viewport is locked to the camera of the shot played at the time of the board once the command piloting the camera is executed" ), TestBoard.Viewport.Client->IsActorLocked( TestBoard.GetCamera() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationEjectCameraCommandUnlocksTheViewportTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.EjectCameraCommandUnlocksTheViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationEjectCameraCommandUnlocksTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    LockCustomizationsCoreViewport( TestBoard.Viewport.Client.Get(), TestBoard.GetCamera() );
    // Without it, the test would pass with a command which does nothing
    if( !TestBoard.Viewport.Client->IsActorLocked( TestBoard.GetCamera() ) )
    {
        AddError( TEXT( "The viewport is not locked to the camera before the command: the test cannot run" ) );
        return true;
    }

    if( !ExecuteCustomizationsCoreCommand( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().EjectCameraAtCurrentTime ) )
    {
        AddError( TEXT( "The command ejecting the camera is not executed while the time of the board is on a shot with a camera: the test cannot run" ) );
        return true;
    }

    TestFalse( TEXT( "The current viewport is locked to no actor once the command ejecting the camera is executed" ), TestBoard.Viewport.Client->IsAnyActorLocked() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationSnapCameraCommandMovesTheCameraToTheViewTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.SnapCameraCommandMovesTheCameraToTheView", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationSnapCameraCommandMovesTheCameraToTheViewTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    TestBoard.Viewport.Client->SetViewLocation( FVector( -50., 60., 70. ) );

    if( !ExecuteCustomizationsCoreCommand( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().SnapCameraToViewportAtCurrentTime ) )
    {
        AddError( TEXT( "The command snapping the camera to the viewport is not executed while the time of the board is on a shot with a camera: the test cannot run" ) );
        return true;
    }

    const ACineCameraActor* Camera = TestBoard.GetCamera();
    if( TestNotNull( TEXT( "The camera of the shot played at the time of the board is spawned once snapped" ), Camera ) )
    {
        TestEqual( TEXT( "The camera of the shot played at the time of the board is at the new location of the view of the viewport once the command snapping it is executed" ), Camera->GetActorLocation(), FVector( -50., 60., 70. ), 0.01f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationGotoNextCameraPositionCommandMovesTheTimeToTheNextKeyOfTheCameraTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.GotoNextCameraPositionCommandMovesTheTimeToTheNextKeyOfTheCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationGotoNextCameraPositionCommandMovesTheTimeToTheNextKeyOfTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FEposSequenceEditorCommands& Commands = FEposSequenceEditorCommands::Get();

    // The camera is keyed on the frames 30 and 40 of the board, by a snap to two views
    TestBoard.TestSequencer->GoToFrame( 30 );
    TestBoard.Viewport.Client->SetViewLocation( FVector( -50., 60., 70. ) );
    const bool bFirstSnapExecuted = ExecuteCustomizationsCoreCommand( TestBoard.GetSequencer(), Commands.SnapCameraToViewportAtCurrentTime );
    TestBoard.TestSequencer->GoToFrame( 40 );
    TestBoard.Viewport.Client->SetViewLocation( FVector( 400., 60., 70. ) );
    const bool bSecondSnapExecuted = ExecuteCustomizationsCoreCommand( TestBoard.GetSequencer(), Commands.SnapCameraToViewportAtCurrentTime );
    if( !bFirstSnapExecuted || !bSecondSnapExecuted )
    {
        AddError( TEXT( "The camera is not snapped on the frames 30 and 40 of the board: the test cannot run" ) );
        return true;
    }
    TestBoard.TestSequencer->GoToFrame( 34 );

    if( !ExecuteCustomizationsCoreCommand( TestBoard.GetSequencer(), Commands.GotoNextCameraPosition ) )
    {
        AddError( TEXT( "The command going to the next camera position is not executed on the frame 34 of the board, before a key of the camera: the test cannot run" ) );
        return true;
    }

    // The next key is on the frame 40 of the board: the tick 40000
    TestEqual( TEXT( "The time of the board is on the next key of the camera once the command going to the next camera position is executed on the frame 34" ), TestBoard.GetSequencer()->GetGlobalTime().Time.GetFrame().Value, 40000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationGotoPreviousCameraPositionCommandMovesTheTimeToThePreviousKeyOfTheCameraTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.GotoPreviousCameraPositionCommandMovesTheTimeToThePreviousKeyOfTheCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationGotoPreviousCameraPositionCommandMovesTheTimeToThePreviousKeyOfTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FEposSequenceEditorCommands& Commands = FEposSequenceEditorCommands::Get();

    // The camera is keyed on the frames 30 and 40 of the board, by a snap to two views
    TestBoard.TestSequencer->GoToFrame( 30 );
    TestBoard.Viewport.Client->SetViewLocation( FVector( -50., 60., 70. ) );
    const bool bFirstSnapExecuted = ExecuteCustomizationsCoreCommand( TestBoard.GetSequencer(), Commands.SnapCameraToViewportAtCurrentTime );
    TestBoard.TestSequencer->GoToFrame( 40 );
    TestBoard.Viewport.Client->SetViewLocation( FVector( 400., 60., 70. ) );
    const bool bSecondSnapExecuted = ExecuteCustomizationsCoreCommand( TestBoard.GetSequencer(), Commands.SnapCameraToViewportAtCurrentTime );
    if( !bFirstSnapExecuted || !bSecondSnapExecuted )
    {
        AddError( TEXT( "The camera is not snapped on the frames 30 and 40 of the board: the test cannot run" ) );
        return true;
    }
    TestBoard.TestSequencer->GoToFrame( 34 );

    if( !ExecuteCustomizationsCoreCommand( TestBoard.GetSequencer(), Commands.GotoPreviousCameraPosition ) )
    {
        AddError( TEXT( "The command going to the previous camera position is not executed on the frame 34 of the board, after a key of the camera: the test cannot run" ) );
        return true;
    }

    // The previous key is on the frame 30 of the board: the tick 30000
    TestEqual( TEXT( "The time of the board is on the previous key of the camera once the command going to the previous camera position is executed on the frame 34" ), TestBoard.GetSequencer()->GetGlobalTime().Time.GetFrame().Value, 30000 );

    return true;
}

//---
// FBoardSequenceCustomization: the commands of the animations
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationCreateAnimationCommandCannotExecuteOnAShotWithoutCameraTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.CreateAnimationCommandCannotExecuteOnAShotWithoutCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationCreateAnimationCommandCannotExecuteOnAShotWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().CreateAnimationAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    // The frame 0 of the board plays the shot without camera
    TestBoard.TestSequencer->GoToFrame( 0 );

    TestFalse( TEXT( "The command creating an animation cannot execute while the time of the board is on a shot without camera" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationCreateAnimationCommandCanExecuteOnAShotWithACameraTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.CreateAnimationCommandCanExecuteOnAShotWithACamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationCreateAnimationCommandCanExecuteOnAShotWithACameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().CreateAnimationAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    // The time is on the frame 24 of the board, which plays the shot with the camera
    TestTrue( TEXT( "The command creating an animation can execute while the time of the board is on a shot with a camera" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationDetachAnimationCommandCannotExecuteOnAShotWithoutAnimationTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.DetachAnimationCommandCannotExecuteOnAShotWithoutAnimation", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationDetachAnimationCommandCannotExecuteOnAShotWithoutAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().DetachAnimationAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    // The frame 0 of the board plays the shot without animation
    TestBoard.TestSequencer->GoToFrame( 0 );

    TestFalse( TEXT( "The command detaching an animation cannot execute while the time of the board is on a shot without animation" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationDetachAnimationCommandDetachesTheOnlyAnimationOfTheShotUnderTheTimeTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.DetachAnimationCommandDetachesTheOnlyAnimationOfTheShotUnderTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationDetachAnimationCommandDetachesTheOnlyAnimationOfTheShotUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FGuid AnimationBinding = TestBoard.GetAnimationBindings()[0];
    const UMovieScene* ShotMovieScene = TestBoard.Shot->GetMovieScene();

    // Without it, the test would pass with an animation actor which was never attached
    if( !ShotMovieScene->FindTrack<UMovieScene3DAttachTrack>( AnimationBinding ) )
    {
        AddError( TEXT( "The spawnable animation actor of the shot has no attach track before it is detached: the test cannot run" ) );
        return true;
    }

    if( !ExecuteCustomizationsCoreCommand( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().DetachAnimationAtCurrentTime ) )
    {
        AddError( TEXT( "The command detaching an animation is not executed while the time of the board is on a shot with one attached animation: the test cannot run" ) );
        return true;
    }

    TestNull( TEXT( "The only animation actor of the shot played at the time of the board has no attach track anymore once the command detaching an animation is executed" ), ShotMovieScene->FindTrack<UMovieScene3DAttachTrack>( AnimationBinding ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationDetachAnimationCommandIsHiddenWhenNoneOfSeveralAnimationsIsSelectedTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.DetachAnimationCommandIsHiddenWhenNoneOfSeveralAnimationsIsSelected", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationDetachAnimationCommandIsHiddenWhenNoneOfSeveralAnimationsIsSelectedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() || !TestBoard.AddSecondAnimation() )
    {
        AddError( TEXT( "The board holding a shot with a camera and two animation actors is not built: the test cannot run" ) );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().DetachAnimationAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }
    // The tools select the actors they create
    GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );

    // The toolbar then shows the menu listing the animations instead of the button of the command
    TestTrue( TEXT( "The command detaching an animation is hidden while the shot under the time has two attached animations and none is selected" ), Action->IsVisible() == EVisibility::Collapsed );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationDetachAnimationCommandIsShownWhenOneOfSeveralAnimationsIsSelectedTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.DetachAnimationCommandIsShownWhenOneOfSeveralAnimationsIsSelected", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationDetachAnimationCommandIsShownWhenOneOfSeveralAnimationsIsSelectedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() || !TestBoard.AddSecondAnimation() )
    {
        AddError( TEXT( "The board holding a shot with a camera and two animation actors is not built: the test cannot run" ) );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().DetachAnimationAtCurrentTime );
    AOdysseyAnimationActor* AnimationActor = TestBoard.GetAnimationActor( TestBoard.GetAnimationBindings()[0] );
    if( !Action || !AnimationActor )
    {
        AddError( TEXT( "The command detaching an animation is not mapped, or the first animation actor of the shot is not spawned: the test cannot run" ) );
        return true;
    }
    SelectOnlyCustomizationsCoreActor( AnimationActor );

    TestTrue( TEXT( "The command detaching an animation is shown while one of the two attached animations of the shot under the time is selected" ), Action->IsVisible() == EVisibility::Visible );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationCreateAnimationCutCommandCannotExecuteOnAShotWithoutAnimationTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.CreateAnimationCutCommandCannotExecuteOnAShotWithoutAnimation", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationCreateAnimationCutCommandCannotExecuteOnAShotWithoutAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().CreateAnimationCutAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    // The frame 0 of the board plays the shot without animation
    TestBoard.TestSequencer->GoToFrame( 0 );

    TestFalse( TEXT( "The command creating an animation cut cannot execute while the time of the board is on a shot without animation" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationCreateAnimationCutCommandCanExecuteOnAShotWithOneAnimationTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.CreateAnimationCutCommandCanExecuteOnAShotWithOneAnimation", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationCreateAnimationCutCommandCanExecuteOnAShotWithOneAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().CreateAnimationCutAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    // The time is on the frame 24 of the board, which plays the shot with one animation
    TestTrue( TEXT( "The command creating an animation cut can execute while the time of the board is on a shot with one animation" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationCreateAnimationCutCommandIsHiddenWhenNoneOfSeveralAnimationsIsSelectedTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.CreateAnimationCutCommandIsHiddenWhenNoneOfSeveralAnimationsIsSelected", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationCreateAnimationCutCommandIsHiddenWhenNoneOfSeveralAnimationsIsSelectedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() || !TestBoard.AddSecondAnimation() )
    {
        AddError( TEXT( "The board holding a shot with a camera and two animation actors is not built: the test cannot run" ) );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().CreateAnimationCutAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }
    // The tools select the actors they create
    GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );

    // The toolbar then shows the menu listing the animations instead of the button of the command
    TestTrue( TEXT( "The command creating an animation cut is hidden while the shot under the time has two animations and none is selected" ), Action->IsVisible() == EVisibility::Collapsed );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationCreateAnimationCutCommandIsShownWhenOneOfSeveralAnimationsIsSelectedTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.CreateAnimationCutCommandIsShownWhenOneOfSeveralAnimationsIsSelected", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationCreateAnimationCutCommandIsShownWhenOneOfSeveralAnimationsIsSelectedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() || !TestBoard.AddSecondAnimation() )
    {
        AddError( TEXT( "The board holding a shot with a camera and two animation actors is not built: the test cannot run" ) );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().CreateAnimationCutAtCurrentTime );
    AOdysseyAnimationActor* AnimationActor = TestBoard.GetAnimationActor( TestBoard.GetAnimationBindings()[0] );
    if( !Action || !AnimationActor )
    {
        AddError( TEXT( "The command creating an animation cut is not mapped, or the first animation actor of the shot is not spawned: the test cannot run" ) );
        return true;
    }
    SelectOnlyCustomizationsCoreActor( AnimationActor );

    TestTrue( TEXT( "The command creating an animation cut is shown while one of the two animations of the shot under the time is selected" ), Action->IsVisible() == EVisibility::Visible );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationDeactivateAllLighttablesCommandTurnsOffTheLighttableOfTheAnimationTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.DeactivateAllLighttablesCommandTurnsOffTheLighttableOfTheAnimation", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationDeactivateAllLighttablesCommandTurnsOffTheLighttableOfTheAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FGuid AnimationBinding = TestBoard.GetAnimationBindings()[0];
    LighttableTools::Activate( TestBoard.GetSequencer(), *TestBoard.ShotSection, AnimationBinding );

    // Without it, the test would pass with a lighttable which was never on
    if( LighttableTools::GetState( TestBoard.GetSequencer(), *TestBoard.ShotSection, AnimationBinding ) != 1 )
    {
        AddError( TEXT( "The lighttable of the animation of the shot is not on once activated: the test cannot run" ) );
        return true;
    }

    if( !ExecuteCustomizationsCoreCommand( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().DeactivateAllLighttables ) )
    {
        AddError( TEXT( "The command deactivating all the lighttables is not executed: the test cannot run" ) );
        return true;
    }

    TestEqual( TEXT( "The lighttable of the animation of the shot of the board is off (state 0) once the command deactivating all the lighttables is executed" ), static_cast<int32>( LighttableTools::GetState( TestBoard.GetSequencer(), *TestBoard.ShotSection, AnimationBinding ) ), 0 );

    return true;
}

//---
// FBoardSequenceCustomization: the time changed, an actor selected
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationTimeMovedToAShotWithoutActorDeselectsTheActorsOfTheEditorTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.TimeMovedToAShotWithoutActorDeselectsTheActorsOfTheEditor", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationTimeMovedToAShotWithoutActorDeselectsTheActorsOfTheEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreEditorState EditorState;
    FTestEditorActors Actors;
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // An actor of the level which no sequence binds
    ACineCameraActor* LevelActor = SpawnTestCineCamera( Actors );
    if( !LevelActor )
    {
        AddError( TEXT( "The actor of the level is not spawned: the test cannot run" ) );
        return true;
    }
    SelectOnlyCustomizationsCoreActor( LevelActor );
    if( !IsCustomizationsCoreActorSelected( LevelActor ) )
    {
        AddError( TEXT( "The actor of the level is not selected: the test cannot run" ) );
        return true;
    }

    // Nothing is selected in the Sequencer, and the frame 24 of the board plays a shot without any actor
    Hierarchy.TestSequencer->GoToFrame( 24 );

    TestFalse( TEXT( "The actor of the level is not selected anymore once the time of the board moved to a shot without camera nor animation, while nothing is selected in the Sequencer" ), IsCustomizationsCoreActorSelected( LevelActor ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationTimeBackOnAShotSelectsItsCameraWhenTheCameraWasSelectedLastTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.TimeBackOnAShotSelectsItsCameraWhenTheCameraWasSelectedLast", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationTimeBackOnAShotSelectsItsCameraWhenTheCameraWasSelectedLastTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    AOdysseyAnimationActor* AnimationActor = TestBoard.GetAnimationActor( TestBoard.GetAnimationBindings()[0] );
    if( !AnimationActor )
    {
        AddError( TEXT( "The animation actor of the shot is not spawned: the test cannot run" ) );
        return true;
    }

    // The user selects the animation actor, then the camera, in the viewport
    SelectCustomizationsCoreActorLikeTheUser( AnimationActor );
    SelectCustomizationsCoreActorLikeTheUser( TestBoard.GetCamera() );

    // The time leaves the shot, whose spawned actors are destroyed, then comes back: other actors are spawned
    TestBoard.TestSequencer->GoToFrame( 0 );
    TestBoard.TestSequencer->GoToFrame( 24 );

    const ACineCameraActor* Camera = TestBoard.GetCamera();
    if( !TestNotNull( TEXT( "The camera of the shot is spawned again when the time comes back inside the shot" ), Camera ) )
    {
        return true;
    }

    TestTrue( TEXT( "The camera of the shot is selected once the time is back on the shot, when the camera was the last actor selected by the user" ), IsCustomizationsCoreActorSelected( Camera ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationTimeBackOnAShotSelectsItsAnimationWhenTheAnimationWasSelectedLastTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.TimeBackOnAShotSelectsItsAnimationWhenTheAnimationWasSelectedLast", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationTimeBackOnAShotSelectsItsAnimationWhenTheAnimationWasSelectedLastTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FGuid AnimationBinding = TestBoard.GetAnimationBindings()[0];
    AOdysseyAnimationActor* PreviousAnimationActor = TestBoard.GetAnimationActor( AnimationBinding );
    if( !PreviousAnimationActor )
    {
        AddError( TEXT( "The animation actor of the shot is not spawned: the test cannot run" ) );
        return true;
    }

    // The user selects the camera, then the animation actor, in the viewport
    SelectCustomizationsCoreActorLikeTheUser( TestBoard.GetCamera() );
    SelectCustomizationsCoreActorLikeTheUser( PreviousAnimationActor );

    // The time leaves the shot, whose spawned actors are destroyed, then comes back: other actors are spawned
    TestBoard.TestSequencer->GoToFrame( 0 );
    TestBoard.TestSequencer->GoToFrame( 24 );

    const AOdysseyAnimationActor* AnimationActor = TestBoard.GetAnimationActor( AnimationBinding );
    if( !TestNotNull( TEXT( "The animation actor of the shot is spawned again when the time comes back inside the shot" ), AnimationActor ) )
    {
        return true;
    }

    TestTrue( TEXT( "The animation actor of the shot is selected once the time is back on the shot, when it was the last actor selected by the user" ), IsCustomizationsCoreActorSelected( AnimationActor ) );

    return true;
}

//---
// FShotSequenceCustomization: the command list given to the Sequencer
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationStepToNextShotCommandFocusesTheNextShotTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.StepToNextShotCommandFocusesTheNextShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationStepToNextShotCommandFocusesTheNextShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The root board plays LeafShot over [0, 24) and SideShot over [24, 48)
    FTestCustomizationsCoreEditorState EditorState;
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    if( !Hierarchy.FocusSection( 0 ) )
    {
        AddError( TEXT( "The first shot of the root board is not focused: the test cannot run" ) );
        return true;
    }

    if( !ExecuteCustomizationsCoreCommand( Hierarchy.GetSequencer(), FEposSequenceEditorCommands::Get().StepToNextShot ) )
    {
        AddError( TEXT( "The command stepping to the next shot is not executed while a shot is the focused sequence: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The second shot of the board is the focused sequence once the command stepping to the next shot is executed in the first shot" ), Hierarchy.GetSequencer()->GetFocusedMovieSceneSequence() == Hierarchy.SideShot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationStepToPreviousShotCommandFocusesThePreviousShotTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.StepToPreviousShotCommandFocusesThePreviousShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationStepToPreviousShotCommandFocusesThePreviousShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The root board plays LeafShot over [0, 24) and SideShot over [24, 48)
    FTestCustomizationsCoreEditorState EditorState;
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    if( !Hierarchy.TestSequencer->Focus( *Hierarchy.SideShotSection ) )
    {
        AddError( TEXT( "The second shot of the root board is not focused: the test cannot run" ) );
        return true;
    }

    if( !ExecuteCustomizationsCoreCommand( Hierarchy.GetSequencer(), FEposSequenceEditorCommands::Get().StepToPreviousShot ) )
    {
        AddError( TEXT( "The command stepping to the previous shot is not executed while a shot is the focused sequence: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The first shot of the board is the focused sequence once the command stepping to the previous shot is executed in the second shot" ), Hierarchy.GetSequencer()->GetFocusedMovieSceneSequence() == Hierarchy.LeafShot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationBoardFocusedAgainUnmapsTheShotStepCommandsTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.BoardFocusedAgainUnmapsTheShotStepCommands", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationBoardFocusedAgainUnmapsTheShotStepCommandsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreEditorState EditorState;
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    const TSharedPtr<FUICommandInfo> StepCommand = FEposSequenceEditorCommands::Get().StepToNextShot;

    // Without it, the test would pass with a customization of the shots which never mapped the command
    if( !Hierarchy.FocusSection( 0 ) || !FindCustomizationsCoreAction( Hierarchy.GetSequencer(), StepCommand ) )
    {
        AddError( TEXT( "The first shot of the root board is not focused, or the command stepping to the next shot is not mapped while it is: the test cannot run" ) );
        return true;
    }

    Hierarchy.TestSequencer->FocusRoot();

    TestNull( TEXT( "The command stepping to the next shot is not mapped anymore once the board is the focused sequence again" ), FindCustomizationsCoreAction( Hierarchy.GetSequencer(), StepCommand ) );

    return true;
}

//---
// FShotSequenceCustomization: the commands of the camera
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationCreateCameraCommandCanExecuteOnAShotWithoutCameraTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.CreateCameraCommandCanExecuteOnAShotWithoutCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationCreateCameraCommandCanExecuteOnAShotWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    const FUIAction* Action = FindCustomizationsCoreAction( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().CreateCameraAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    TestTrue( TEXT( "The command creating a camera can execute in a focused shot without camera" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationCreateCameraCommandCannotExecuteOnAShotWithACameraTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.CreateCameraCommandCannotExecuteOnAShotWithACamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationCreateCameraCommandCannotExecuteOnAShotWithACameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( CustomizationsCoreShotNotBuiltMessage );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().CreateCameraAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    TestFalse( TEXT( "The command creating a camera cannot execute in a focused shot which already has a camera" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationSnapCameraCommandCannotExecuteOnAShotWithoutCameraTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.SnapCameraCommandCannotExecuteOnAShotWithoutCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationSnapCameraCommandCannotExecuteOnAShotWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    const FUIAction* Action = FindCustomizationsCoreAction( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().SnapCameraToViewportAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    TestFalse( TEXT( "The command snapping the camera to the viewport cannot execute in a focused shot without camera" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationPilotCameraCommandCannotExecuteOnAShotWithoutCameraTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.PilotCameraCommandCannotExecuteOnAShotWithoutCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationPilotCameraCommandCannotExecuteOnAShotWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    const FUIAction* Action = FindCustomizationsCoreAction( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().PilotCameraAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    TestFalse( TEXT( "The command piloting the camera cannot execute in a focused shot without camera" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationEjectCameraCommandCannotExecuteOnAShotWithoutCameraTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.EjectCameraCommandCannotExecuteOnAShotWithoutCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationEjectCameraCommandCannotExecuteOnAShotWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    const FUIAction* Action = FindCustomizationsCoreAction( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().EjectCameraAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    TestFalse( TEXT( "The command ejecting the camera cannot execute in a focused shot without camera" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationPilotCameraCommandLocksTheViewportToTheCameraTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.PilotCameraCommandLocksTheViewportToTheCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationPilotCameraCommandLocksTheViewportToTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( CustomizationsCoreShotNotBuiltMessage );
        return true;
    }
    // The camera is piloted since its creation
    UnlockCustomizationsCoreViewport( TestShot.Viewport.Client.Get() );
    // Without it, the test would pass with a command which does nothing
    if( TestShot.Viewport.Client->IsAnyActorLocked() )
    {
        AddError( TEXT( "The viewport is still locked to an actor before the command: the test cannot run" ) );
        return true;
    }

    if( !ExecuteCustomizationsCoreCommand( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().PilotCameraAtCurrentTime ) )
    {
        AddError( TEXT( "The command piloting the camera is not executed in a focused shot with a camera: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The current viewport is locked to the camera of the focused shot once the command piloting the camera is executed" ), TestShot.Viewport.Client->IsActorLocked( TestShot.GetCamera() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationEjectCameraCommandUnlocksTheViewportTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.EjectCameraCommandUnlocksTheViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationEjectCameraCommandUnlocksTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( CustomizationsCoreShotNotBuiltMessage );
        return true;
    }
    LockCustomizationsCoreViewport( TestShot.Viewport.Client.Get(), TestShot.GetCamera() );
    // Without it, the test would pass with a command which does nothing
    if( !TestShot.Viewport.Client->IsActorLocked( TestShot.GetCamera() ) )
    {
        AddError( TEXT( "The viewport is not locked to the camera before the command: the test cannot run" ) );
        return true;
    }

    if( !ExecuteCustomizationsCoreCommand( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().EjectCameraAtCurrentTime ) )
    {
        AddError( TEXT( "The command ejecting the camera is not executed in a focused shot with a camera: the test cannot run" ) );
        return true;
    }

    TestFalse( TEXT( "The current viewport is locked to no actor once the command ejecting the camera is executed in the focused shot" ), TestShot.Viewport.Client->IsAnyActorLocked() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationSnapCameraCommandMovesTheCameraToTheViewTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.SnapCameraCommandMovesTheCameraToTheView", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationSnapCameraCommandMovesTheCameraToTheViewTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( CustomizationsCoreShotNotBuiltMessage );
        return true;
    }
    TestShot.Viewport.Client->SetViewLocation( FVector( -50., 60., 70. ) );

    if( !ExecuteCustomizationsCoreCommand( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().SnapCameraToViewportAtCurrentTime ) )
    {
        AddError( TEXT( "The command snapping the camera to the viewport is not executed in a focused shot with a camera: the test cannot run" ) );
        return true;
    }

    const ACineCameraActor* Camera = TestShot.GetCamera();
    if( TestNotNull( TEXT( "The camera of the focused shot is spawned once snapped" ), Camera ) )
    {
        TestEqual( TEXT( "The camera of the focused shot is at the new location of the view of the viewport once the command snapping it is executed" ), Camera->GetActorLocation(), FVector( -50., 60., 70. ), 0.01f );
    }

    return true;
}

//---
// FShotSequenceCustomization: the commands of the animations
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationCreateAnimationCommandCannotExecuteOnAShotWithoutCameraTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.CreateAnimationCommandCannotExecuteOnAShotWithoutCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationCreateAnimationCommandCannotExecuteOnAShotWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    const FUIAction* Action = FindCustomizationsCoreAction( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().CreateAnimationAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    TestFalse( TEXT( "The command creating an animation cannot execute in a focused shot without camera" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationDetachAnimationCommandCannotExecuteOnAShotWithoutAnimationTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.DetachAnimationCommandCannotExecuteOnAShotWithoutAnimation", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationDetachAnimationCommandCannotExecuteOnAShotWithoutAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    const FUIAction* Action = FindCustomizationsCoreAction( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().DetachAnimationAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    TestFalse( TEXT( "The command detaching an animation cannot execute in a focused shot without animation" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationDetachAnimationCommandDetachesTheOnlyAnimationOfTheShotTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.DetachAnimationCommandDetachesTheOnlyAnimationOfTheShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationDetachAnimationCommandDetachesTheOnlyAnimationOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( CustomizationsCoreShotNotBuiltMessage );
        return true;
    }
    const FGuid AnimationBinding = TestShot.GetAnimationBindings()[0];
    const UMovieScene* ShotMovieScene = TestShot.Shot->GetMovieScene();

    // Without it, the test would pass with an animation actor which was never attached
    if( !ShotMovieScene->FindTrack<UMovieScene3DAttachTrack>( AnimationBinding ) )
    {
        AddError( TEXT( "The spawnable animation actor of the shot has no attach track before it is detached: the test cannot run" ) );
        return true;
    }

    if( !ExecuteCustomizationsCoreCommand( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().DetachAnimationAtCurrentTime ) )
    {
        AddError( TEXT( "The command detaching an animation is not executed in a focused shot with one attached animation: the test cannot run" ) );
        return true;
    }

    TestNull( TEXT( "The only animation actor of the focused shot has no attach track anymore once the command detaching an animation is executed" ), ShotMovieScene->FindTrack<UMovieScene3DAttachTrack>( AnimationBinding ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationDetachAnimationCommandIsHiddenWhenNoneOfSeveralAnimationsIsSelectedTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.DetachAnimationCommandIsHiddenWhenNoneOfSeveralAnimationsIsSelected", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationDetachAnimationCommandIsHiddenWhenNoneOfSeveralAnimationsIsSelectedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    if( !TestShot.CreateCamera() || !TestShot.AddSecondAnimation() )
    {
        AddError( TEXT( "The root shot holding a camera and two animation actors is not built: the test cannot run" ) );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().DetachAnimationAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }
    // The tools select the actors they create
    GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );

    // The toolbar then shows the menu listing the animations instead of the button of the command
    TestTrue( TEXT( "The command detaching an animation is hidden while the focused shot has two attached animations and none is selected" ), Action->IsVisible() == EVisibility::Collapsed );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationDetachAnimationCommandIsShownWhenOneOfSeveralAnimationsIsSelectedTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.DetachAnimationCommandIsShownWhenOneOfSeveralAnimationsIsSelected", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationDetachAnimationCommandIsShownWhenOneOfSeveralAnimationsIsSelectedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    if( !TestShot.CreateCamera() || !TestShot.AddSecondAnimation() )
    {
        AddError( TEXT( "The root shot holding a camera and two animation actors is not built: the test cannot run" ) );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().DetachAnimationAtCurrentTime );
    AOdysseyAnimationActor* AnimationActor = TestShot.GetAnimationActor( TestShot.GetAnimationBindings()[0] );
    if( !Action || !AnimationActor )
    {
        AddError( TEXT( "The command detaching an animation is not mapped, or the first animation actor of the shot is not spawned: the test cannot run" ) );
        return true;
    }
    SelectOnlyCustomizationsCoreActor( AnimationActor );

    TestTrue( TEXT( "The command detaching an animation is shown while one of the two attached animations of the focused shot is selected" ), Action->IsVisible() == EVisibility::Visible );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationCreateAnimationCutCommandCannotExecuteOnAShotWithoutAnimationTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.CreateAnimationCutCommandCannotExecuteOnAShotWithoutAnimation", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationCreateAnimationCutCommandCannotExecuteOnAShotWithoutAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    const FUIAction* Action = FindCustomizationsCoreAction( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().CreateAnimationCutAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }

    TestFalse( TEXT( "The command creating an animation cut cannot execute in a focused shot without animation" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationCreateAnimationCutCommandCannotExecuteWhenNoneOfSeveralAnimationsIsSelectedTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.CreateAnimationCutCommandCannotExecuteWhenNoneOfSeveralAnimationsIsSelected", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationCreateAnimationCutCommandCannotExecuteWhenNoneOfSeveralAnimationsIsSelectedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    if( !TestShot.CreateCamera() || !TestShot.AddSecondAnimation() )
    {
        AddError( TEXT( "The root shot holding a camera and two animation actors is not built: the test cannot run" ) );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().CreateAnimationCutAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }
    // The tools select the actors they create
    GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );

    TestFalse( TEXT( "The command creating an animation cut cannot execute while the focused shot has two animations and none is selected" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationCreateAnimationCutCommandCanExecuteWhenOneOfSeveralAnimationsIsSelectedTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.CreateAnimationCutCommandCanExecuteWhenOneOfSeveralAnimationsIsSelected", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationCreateAnimationCutCommandCanExecuteWhenOneOfSeveralAnimationsIsSelectedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    if( !TestShot.CreateCamera() || !TestShot.AddSecondAnimation() )
    {
        AddError( TEXT( "The root shot holding a camera and two animation actors is not built: the test cannot run" ) );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().CreateAnimationCutAtCurrentTime );
    AOdysseyAnimationActor* AnimationActor = TestShot.GetAnimationActor( TestShot.GetAnimationBindings()[0] );
    if( !Action || !AnimationActor )
    {
        AddError( TEXT( "The command creating an animation cut is not mapped, or the first animation actor of the shot is not spawned: the test cannot run" ) );
        return true;
    }
    SelectOnlyCustomizationsCoreActor( AnimationActor );

    TestTrue( TEXT( "The command creating an animation cut can execute while one of the two animations of the focused shot is selected" ), Action->CanExecute() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationCreateAnimationCutCommandIsHiddenWhenNoneOfSeveralAnimationsIsSelectedTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.CreateAnimationCutCommandIsHiddenWhenNoneOfSeveralAnimationsIsSelected", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationCreateAnimationCutCommandIsHiddenWhenNoneOfSeveralAnimationsIsSelectedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    if( !TestShot.CreateCamera() || !TestShot.AddSecondAnimation() )
    {
        AddError( TEXT( "The root shot holding a camera and two animation actors is not built: the test cannot run" ) );
        return true;
    }
    const FUIAction* Action = FindCustomizationsCoreAction( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().CreateAnimationCutAtCurrentTime );
    if( !Action )
    {
        AddError( CustomizationsCoreCommandNotMappedMessage );
        return true;
    }
    // The tools select the actors they create
    GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );

    // The toolbar then shows the menu listing the animations instead of the button of the command
    TestTrue( TEXT( "The command creating an animation cut is hidden while the focused shot has two animations and none is selected" ), Action->IsVisible() == EVisibility::Collapsed );

    return true;
}

//---
// FShotSequenceCustomization: the time changed
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationTimeMovedInAShotWithoutActorDeselectsTheActorsOfTheEditorTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.TimeMovedInAShotWithoutActorDeselectsTheActorsOfTheEditor", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationTimeMovedInAShotWithoutActorDeselectsTheActorsOfTheEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEditorActors Actors;
    FTestCustomizationsCoreShot TestShot;

    // An actor of the level which no sequence binds
    ACineCameraActor* LevelActor = SpawnTestCineCamera( Actors );
    if( !LevelActor )
    {
        AddError( TEXT( "The actor of the level is not spawned: the test cannot run" ) );
        return true;
    }
    SelectOnlyCustomizationsCoreActor( LevelActor );
    if( !IsCustomizationsCoreActorSelected( LevelActor ) )
    {
        AddError( TEXT( "The actor of the level is not selected: the test cannot run" ) );
        return true;
    }

    // Nothing is selected in the Sequencer, and the shot has no actor
    TestShot.TestSequencer.GoToFrame( 10 );

    TestFalse( TEXT( "The actor of the level is not selected anymore once the time of a shot without camera nor animation moved, while nothing is selected in the Sequencer" ), IsCustomizationsCoreActorSelected( LevelActor ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
