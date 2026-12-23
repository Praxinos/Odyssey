// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the Sequencer customizations of the boards and of the shots (Board/BoardSequenceCustomization, Shot/ShotSequenceCustomization)
// of the commands of the Epos sequence editor (EposSequenceEditorCommands), and of the entries of the menus of their tool bars (EposSequenceToolbarHelpers).
//
// The customizations are private classes created by the Sequencer: they are tested through what they give to a Sequencer opened on a board or on a shot,
// that is the commands they map on the command list of the Sequencer (found, asked whether they can execute, and executed through this list),
// and the handlers they register on the Sequencer and on the level editor (time changed, actor selected).
// The tools called by the commands are tested in the module EposTracksEditor: here, only the command which calls them, with the time of the Sequencer.
//
// Their private handlers (drop, transform and property changes, time changed, text of the info bar) are called through their nested class FTest
// (Tests/Access/EposSequenceEditorTestAccess_BoardSequenceCustomization.h and ..._ShotSequenceCustomization.h), on a customization built by the test,
// never registered, which is given the Sequencer of the test. The functions which exist only in the two .cpp files (the animations the commands work on,
// the warning of the lighttable) are called through the wrappers of Tests/Access/EposSequenceEditorTestAccess_CppOnly.h.

#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneDoubleChannel.h"
#include "CineCameraActor.h"
#include "Components/SceneComponent.h"
#include "Containers/Array.h"
#include "Containers/ArrayView.h"
#include "Containers/UnrealString.h"
#include "DragAndDrop/ActorDragDropOp.h"
#include "DragAndDrop/AssetDragDropOp.h"
#include "DragAndDrop/ClassDragDropOp.h"
#include "Editor.h"
#include "EditorModeManager.h"
#include "Engine/Selection.h"
#include "Engine/StaticMeshActor.h"
#include "Framework/Commands/UIAction.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Commands/UICommandList.h"
#include "Framework/MultiBox/MultiBox.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "GameFramework/Actor.h"
#include "ILevelEditor.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Layout/Visibility.h"
#include "LevelEditor.h"
#include "LevelEditorViewport.h"
#include "Math/Vector.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "Modules/ModuleManager.h"
#include "MovieScene.h"
#include "MovieSceneBinding.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequenceID.h"
#include "Sections/MovieSceneSubSection.h"
#include "SequencerCustomizationManager.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "Tracks/MovieScene3DAttachTrack.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "UObject/NameTypes.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "UObject/WeakObjectPtr.h"

#include "Board/BoardSequence.h"
#include "Board/BoardSequenceCustomization.h"
#include "EposSequenceEditorCommands.h"
#include "EposSequenceHelpers.h"
#include "EposSequenceToolbarHelpers.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationActor.h"
#include "OdysseyViewportDrawingEditorEdMode.h"
#include "Settings/EposSequenceEditorSettings.h"
#include "Shot/ShotSequence.h"
#include "Shot/ShotSequenceCustomization.h"
#include "Tests/Access/EposSequenceEditorTestAccess_BoardSequenceCustomization.h"
#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"
#include "Tests/Access/EposSequenceEditorTestAccess_ShotSequenceCustomization.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"
#include "Tools/LighttableTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-054: the handler of the end of a scrub left on the Sequencer once the customization of the boards is unregistered;
// - EPOS-BUG-055: two Sequencers opened on boards (or on shots) at the same time;
// - EPOS-BUG-056: a time change on a focused board without board track, while a section is selected;
// - EPOS-BUG-057: a property about to change announced with an empty chain of properties;
// - EPOS-BUG-058: the notification of an actor which cannot be dropped in a board or in a shot (only actors the sequence can bind are dropped);
// - EPOS-BUG-059: the commands detaching an animation and creating an animation cut of a BOARD asked whether they can execute while the shot under the time
//   has several animations and none is selected (only their visibility is asked then; the commands of a shot have no such notification);
// - EPOS-BUG-060: in the text of the info bar of a board, the current frame in the subsequence, and the stop frames of the subsequence
//   while no section is under the time (the other keywords are tested);
// - EPOS-BUG-061: the commands stepping to the next or previous shot once their Sequencer is closed (they are executed while it is opened);
// - EPOS-BUG-062: the two files of the customizations merged in one unity file;
// - EPOS-BUG-071: the names of the commands setting the zoom of the storyboard viewport;
// - EPOS-BUG-139 (module EposTracksEditor): the commands going to the previous or next camera position on a shot opened as the root sequence;
// - EPOS-BUG-295 (module EposTracksEditor): the command deactivating all the lighttables on a shot opened as the root sequence, which has no compiled
//   hierarchy (the command of a board is executed: a board playing a shot has one).

// Not tested:
// - the handlers of the transform and of the property changes of the customization of the SHOTS (OnPreTransformChanged, OnTransformChanged,
//   OnPrePropertyChanged, OnPostPropertyChanged): they have no observable effect while ShotSequenceTools::StopPilotingCamera( ISequencer*, ... ),
//   the only reader of the transform they keep, is empty. The ones of the customization of the boards are tested through the keys of the camera.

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
 * Keeps the selection of the editor and the history of the selected actors around a test whose Sequencer has no fixture of the world of the editor.
 *
 * Each time the time of a Sequencer opened on a board or on a shot changes, the customizations under test select an actor in the editor, or none:
 * a test using FTestBoardHierarchy alone would leave the editor without its selection.
 *
 * Declare it before FTestBoardHierarchy.
 */
struct FTestCustomizationsCoreEditorState
{
    FTestSelectionHistory SelectionHistory;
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
    FTestSelectionHistory SelectionHistory;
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
    FTestSelectionHistory SelectionHistory;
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
// EposSequenceToolbarHelpers
//---

// The 'Settings' buttons of the tool bars of the boards and of the shots open this menu: see Tests/Driven/EposSequenceEditorDriven_SequencerToolbar_Tests.cpp.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolbarHelpersSettingsEntriesAreTheLighttableCommandThenTheThreeSettingsCommandsTest, "Odyssey.Epos.SequenceEditor.ToolbarHelpers.SettingsEntriesAreTheLighttableCommandThenTheThreeSettingsCommands", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolbarHelpersSettingsEntriesAreTheLighttableCommandThenTheThreeSettingsCommandsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreEditorState EditorState;
    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
    FTestSpawningSequencer TestSequencer( Shot );
    FMenuBuilder MenuBuilder( /* bInShouldCloseWindowAfterMenuSelection */ true, TestSequencer.Sequencer->GetCommandBindings() );

    EposSequenceToolbarHelpers::MakeSettingsEntries( MenuBuilder, TestSequencer.Sequencer.Get() );

    // The titles of the sections and the separators are blocks without command
    TArray<FString> CommandNames;
    for( const TSharedRef<const FMultiBlock>& Block : MenuBuilder.GetMultiBox()->GetBlocks() )
    {
        if( Block->GetAction().IsValid() )
        {
            CommandNames.Add( Block->GetAction()->GetCommandName().ToString() );
        }
    }

    TestEqual( TEXT( "The commands of the entries of the menu of the settings, from its top" ), FString::Join( CommandNames, TEXT( ", " ) ), FString( TEXT( "DeactivateAllLighttables, OpenSequenceEditorSettings, OpenTrackEditorSettings, OpenNamingConventionEditorSettings" ) ) );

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

//---
// The handlers and the file functions of the customizations, called through the test access (Tests/Access)
//---

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** Error of a test whose camera of the level is not spawned. */
static const TCHAR* const CustomizationsCoreLevelCameraNotSpawnedMessage = TEXT( "A camera of the level is not spawned: the test cannot run" );

/** Error of a test whose property is not found, or is not announced to the customization. */
static const TCHAR* const CustomizationsCorePropertyNotAnnouncedMessage = TEXT( "A property is not found, or is not announced to the customization: the test cannot run" );

/** Error of a test whose camera of the shot is not keyed by a snap. */
static const TCHAR* const CustomizationsCoreCameraNotKeyedMessage = TEXT( "The camera of the shot is not snapped on the frame 30 of the board, or its X location and its roll do not have keys only before the frame 16 of the shot: the test cannot run" );

/** Error of a test whose Sequencer does not key by group of channels. */
static const TCHAR* const CustomizationsCoreNotKeyedByGroupMessage = TEXT( "The Sequencer of the test does not key the group of the channel which changed: the test cannot run" );

/** Error of a test whose shot does not have two animation actors. */
static const TCHAR* const CustomizationsCoreTwoAnimationsNotBuiltMessage = TEXT( "The shot with a camera and two animation actors is not built: the test cannot run" );

/**
 * Give a Sequencer to a customization built by a test.
 *
 * Such a customization is never registered: the one the Sequencer registered for itself cannot be reached, and stays the only registered one (EPOS-BUG-055).
 */
template<typename CustomizationType>
static void
SetCustomizationsCoreSequencer( CustomizationType& Customization, const TSharedPtr<ISequencer>& Sequencer )
{
    CustomizationType::FTest::GetWeakSequencer( Customization ) = Sequencer;
}

/**
 * Announce to a customization that a member property of an object is about to change, like the editor does before an edition.
 *
 * The chain of properties holds the property alone, as its active member property (a chain without active member property is EPOS-BUG-057).
 *
 * @return  Whether the property exists and is announced.
 */
template<typename CustomizationType>
static bool
AnnounceCustomizationsCorePropertyAboutToChange( CustomizationType& Customization, UObject* Object, FProperty* Property )
{
    if( !Property )
    {
        return false;
    }

    FEditPropertyChain PropertyChain;
    PropertyChain.AddHead( Property );
    if( !PropertyChain.SetActiveMemberPropertyNode( Property ) )
    {
        return false;
    }

    CustomizationType::FTest::OnPrePropertyChanged( Customization, Object, PropertyChain );

    return true;
}

/**
 * Announce to a customization that a member property of an object changed, like the editor does after an edition.
 *
 * @return  Whether the property exists and is announced.
 */
template<typename CustomizationType>
static bool
AnnounceCustomizationsCorePropertyChanged( CustomizationType& Customization, UObject* Object, FProperty* Property )
{
    if( !Property )
    {
        return false;
    }

    FPropertyChangedEvent PropertyChangedEvent( Property );
    CustomizationType::FTest::OnPostPropertyChanged( Customization, Object, PropertyChangedEvent );

    return true;
}

/** Return the property of the scene components holding their relative location. */
static FProperty*
FindCustomizationsCoreLocationProperty()
{
    return USceneComponent::StaticClass()->FindPropertyByName( USceneComponent::GetRelativeLocationPropertyName() );
}

/** Return the property of the scene components holding their relative rotation. */
static FProperty*
FindCustomizationsCoreRotationProperty()
{
    return USceneComponent::StaticClass()->FindPropertyByName( USceneComponent::GetRelativeRotationPropertyName() );
}

/** Return the property of the scene components holding their relative scale. */
static FProperty*
FindCustomizationsCoreScaleProperty()
{
    return USceneComponent::StaticClass()->FindPropertyByName( USceneComponent::GetRelativeScale3DPropertyName() );
}

/** Return a property of the actors which is no part of a transform: their tags. */
static FProperty*
FindCustomizationsCoreTagsProperty()
{
    return AActor::StaticClass()->FindPropertyByName( TEXT( "Tags" ) );
}

/**
 * Return the text of the info bar a customization of the boards gives for a Sequencer, with the pattern of the settings of the Epos sequence editor.
 *
 * The Sequencer must be focused on a board: the customization of the boards asserts otherwise.
 */
static FString
GetCustomizationsCoreBoardInfoText( const TSharedPtr<ISequencer>& Sequencer )
{
    FBoardSequenceCustomization Customization;
    SetCustomizationsCoreSequencer( Customization, Sequencer );

    return FBoardSequenceCustomization::FTest::CreateInfoText( Customization ).ToString();
}

/** Return a channel of the transform section of a binding of Shot, or null when the binding has not exactly one transform section holding this channel. */
static FMovieSceneDoubleChannel*
FindCustomizationsCoreTransformChannel( const FTestCustomizationsCoreCameraBoard& TestBoard, const FGuid& Binding, int32 ChannelIndex )
{
    const UMovieScene* ShotMovieScene = TestBoard.Shot->GetMovieScene();
    const UMovieScene3DTransformTrack* TransformTrack = ShotMovieScene->FindTrack<UMovieScene3DTransformTrack>( Binding );
    if( !TransformTrack )
    {
        return nullptr;
    }

    const TArray<UMovieSceneSection*>& TransformSections = TransformTrack->GetAllSections();
    if( TransformSections.Num() != 1 )
    {
        return nullptr;
    }

    // The channels of a transform section are the location (X, Y, Z), then the rotation (roll, pitch, yaw), then the scale (X, Y, Z)
    const TArrayView<FMovieSceneDoubleChannel*> Channels = TransformSections[0]->GetChannelProxy().GetChannels<FMovieSceneDoubleChannel>();

    return Channels.IsValidIndex( ChannelIndex ) ? Channels[ChannelIndex] : nullptr;
}

/** Return the binding of the camera of Shot. */
static FGuid
GetCustomizationsCoreCameraBinding( const FTestCustomizationsCoreCameraBoard& TestBoard )
{
    return BoardSequenceHelpers::GetCameraBinding( TestBoard.TestSequencer->GetPlayer(), *TestBoard.ShotSection, MovieSceneSequenceID::Root );
}

/** Return the channel of the X location of the camera of Shot, or null when the camera has not exactly one transform section. */
static const FMovieSceneDoubleChannel*
FindCustomizationsCoreCameraLocationXChannel( const FTestCustomizationsCoreCameraBoard& TestBoard )
{
    return FindCustomizationsCoreTransformChannel( TestBoard, GetCustomizationsCoreCameraBinding( TestBoard ), 0 );
}

/** Return the channel of the roll of the camera of Shot, or null when the camera has not exactly one transform section. */
static const FMovieSceneDoubleChannel*
FindCustomizationsCoreCameraRollChannel( const FTestCustomizationsCoreCameraBoard& TestBoard )
{
    return FindCustomizationsCoreTransformChannel( TestBoard, GetCustomizationsCoreCameraBinding( TestBoard ), 3 );
}

/** Return whether a channel has a key on a tick. */
static bool
HasCustomizationsCoreKeyOnTick( const FMovieSceneDoubleChannel& Channel, int32 Tick )
{
    return Channel.GetTimes().Contains( FFrameNumber( Tick ) );
}

/**
 * The camera of Shot once its location and its rotation have keys, given by a snap on the frame 30 of the board, and the time is on the frame 40 of the board.
 *
 * The Sequencer of the test keys automatically, and only the channels which already have a key.
 * The frames 40, 41 and 42 of the board are the frames 16, 17 and 18 of Shot: the ticks 16000, 17000 and 18000.
 * The camera is at (-50, 60, 70), the location of the view it was snapped to.
 */
struct FTestCustomizationsCoreKeyedCamera
{
    explicit FTestCustomizationsCoreKeyedCamera( FTestCustomizationsCoreCameraBoard& TestBoard )
    {
        TestBoard.TestSequencer->GoToFrame( 30 );
        TestBoard.Viewport.Client->SetViewLocation( FVector( -50., 60., 70. ) );
        if( !ExecuteCustomizationsCoreCommand( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().SnapCameraToViewportAtCurrentTime ) )
        {
            return;
        }

        TestBoard.TestSequencer->GoToFrame( 40 );
        Camera = TestBoard.GetCamera();
        LocationX = FindCustomizationsCoreCameraLocationXChannel( TestBoard );
        Roll = FindCustomizationsCoreCameraRollChannel( TestBoard );
    }

    /** Return whether the camera is spawned, and its X location and its roll have keys, all of them before the tick 16000. */
    bool IsKeyed() const
    {
        return Camera && HasKeysOnlyBeforeTheTime( LocationX ) && HasKeysOnlyBeforeTheTime( Roll );
    }

    /** The camera of Shot, or null if it is not snapped. */
    ACineCameraActor* Camera = nullptr;

    /** The channel of the X location of the camera, or null if it is not found. */
    const FMovieSceneDoubleChannel* LocationX = nullptr;

    /** The channel of the roll of the camera, or null if it is not found. */
    const FMovieSceneDoubleChannel* Roll = nullptr;

private:
    /** Return whether a channel has keys, all of them before the tick 16000 (the times of a channel are sorted). */
    static bool HasKeysOnlyBeforeTheTime( const FMovieSceneDoubleChannel* Channel )
    {
        return Channel && Channel->GetNumKeys() > 0 && Channel->GetTimes().Last() < FFrameNumber( 16000 );
    }
};

/**
 * Make the Sequencers of the fixture FTestSpawningSequencer key, when a channel changed, the group of this channel (location, rotation or scale).
 *
 * Only this mode shows the transform a customization compares the new transform of a camera with: with "key all", the mode of the fixture,
 * every channel is keyed whatever changed, and with "key changed" the engine itself leaves out the channels whose value did not change.
 * The fixture gives the mode of the plugin back the next time it is created.
 *
 * @return  Whether the Sequencer now keys by group.
 */
static bool
KeyCustomizationsCoreChannelsByGroup( const ISequencer& Sequencer )
{
    return FTestSpawningSequencer::SetSetting( TEXT( "KeyGroupMode" ), TEXT( "KeyGroup" ) ) && Sequencer.GetKeyGroupMode() == EKeyGroupMode::KeyGroup;
}

/** Move an actor along the X axis only, without telling anyone: its Y and Z locations, its rotation and its scale stay the same. */
static void
SetCustomizationsCoreActorLocationX( AActor& Actor, double X )
{
    const FVector Location = Actor.GetActorLocation();
    Actor.SetActorLocation( FVector( X, Location.Y, Location.Z ) );
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// FBoardSequenceCustomization: what is dropped on the Sequencer
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationAssetsDropIsLeftToTheSequencerTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.AssetsDropIsLeftToTheSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationAssetsDropIsLeftToTheSequencerTest::RunTest( const FString& Parameters )
{
    FBoardSequenceCustomization Customization;
    TArray<UObject*> Assets;
    Assets.Add( GetTransientPackage() );
    FAssetDragDropOp DragDropOp;

    // The Sequencer then handles the assets itself
    TestTrue( TEXT( "The customization of the boards does not handle the assets dropped on the Sequencer" ), FBoardSequenceCustomization::FTest::OnSequencerAssetsDrop( Customization, Assets, DragDropOp ) == ESequencerDropResult::Unhandled );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationClassesDropIsDeniedTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.ClassesDropIsDenied", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationClassesDropIsDeniedTest::RunTest( const FString& Parameters )
{
    FBoardSequenceCustomization Customization;
    TArray<TWeakObjectPtr<UClass>> Classes;
    Classes.Add( AActor::StaticClass() );
    FClassDragDropOp DragDropOp;

    TestTrue( TEXT( "The customization of the boards denies the classes dropped on the Sequencer" ), FBoardSequenceCustomization::FTest::OnSequencerClassesDrop( Customization, Classes, DragDropOp ) == ESequencerDropResult::DropDenied );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationActorsDropOfAnActorTheBoardCanBindIsLeftToTheSequencerTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.ActorsDropOfAnActorTheBoardCanBindIsLeftToTheSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationActorsDropOfAnActorTheBoardCanBindIsLeftToTheSequencerTest::RunTest( const FString& Parameters )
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

    // A board can bind a static mesh actor: no notification of a refused actor is shown (EPOS-BUG-058)
    AStaticMeshActor* MeshActor = Actors.Spawn<AStaticMeshActor>();
    if( !MeshActor )
    {
        AddError( TEXT( "The static mesh actor of the level is not spawned: the test cannot run" ) );
        return true;
    }
    TArray<TWeakObjectPtr<AActor>> DroppedActors;
    DroppedActors.Add( MeshActor );
    FActorDragDropOp DragDropOp;
    FBoardSequenceCustomization Customization;
    SetCustomizationsCoreSequencer( Customization, Hierarchy.TestSequencer->Sequencer );

    // The Sequencer then binds the actor itself
    TestTrue( TEXT( "The customization of the boards does not handle an actor a board can bind, dropped on the Sequencer" ), FBoardSequenceCustomization::FTest::OnSequencerActorsDrop( Customization, DroppedActors, DragDropOp ) == ESequencerDropResult::Unhandled );

    return true;
}

//---
// FBoardSequenceCustomization: the transform of a camera changed
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationTransformChangedKeysTheCameraOfTheShotUnderTheTimeTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.TransformChangedKeysTheCameraOfTheShotUnderTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationTransformChangedKeysTheCameraOfTheShotUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }

    // The Sequencer of the test keys automatically, and only the channels which already have a key: the camera gets one on the frame 30 of the board, by a snap
    TestBoard.TestSequencer->GoToFrame( 30 );
    TestBoard.Viewport.Client->SetViewLocation( FVector( -50., 60., 70. ) );
    const bool bSnapExecuted = ExecuteCustomizationsCoreCommand( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().SnapCameraToViewportAtCurrentTime );

    // The frame 40 of the board is the frame 16 of Shot: the tick 16000
    TestBoard.TestSequencer->GoToFrame( 40 );
    ACineCameraActor* Camera = TestBoard.GetCamera();
    const FMovieSceneDoubleChannel* LocationX = FindCustomizationsCoreCameraLocationXChannel( TestBoard );
    if( !bSnapExecuted || !Camera || !LocationX || LocationX->GetNumKeys() == 0 || LocationX->GetTimes().Contains( FFrameNumber( 16000 ) ) )
    {
        AddError( TEXT( "The X location of the camera of the shot does not have keys only outside the frame 16 of the shot once snapped on the frame 30 of the board: the test cannot run" ) );
        return true;
    }
    FBoardSequenceCustomization Customization;
    SetCustomizationsCoreSequencer( Customization, TestBoard.TestSequencer->Sequencer );

    // The camera is moved like the user moves it in the viewport: the transform is announced before and after the move
    FBoardSequenceCustomization::FTest::OnPreTransformChanged( Customization, *Camera );
    Camera->SetActorLocation( FVector( 7., 8., 9. ) );
    FBoardSequenceCustomization::FTest::OnTransformChanged( Customization, *Camera );

    const int32 KeyIndex = LocationX->GetTimes().IndexOfByKey( FFrameNumber( 16000 ) );
    if( TestTrue( TEXT( "The X location of the camera has a key on the frame of the shot played at the time of the board (tick 16000) once the transform of the camera changed" ), KeyIndex != INDEX_NONE ) )
    {
        TestEqual( TEXT( "The key added once the transform of the camera changed holds the new X location of the camera" ), LocationX->GetValues()[KeyIndex].Value, 7., 0.01 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationAnnouncedTransformChangeKeysOnlyTheChangedChannelGroupOfTheCameraTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.AnnouncedTransformChangeKeysOnlyTheChangedChannelGroupOfTheCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationAnnouncedTransformChangeKeysOnlyTheChangedChannelGroupOfTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FTestCustomizationsCoreKeyedCamera KeyedCamera( TestBoard );
    if( !KeyedCamera.IsKeyed() )
    {
        AddError( CustomizationsCoreCameraNotKeyedMessage );
        return true;
    }
    if( !KeyCustomizationsCoreChannelsByGroup( *TestBoard.GetSequencer() ) )
    {
        AddError( CustomizationsCoreNotKeyedByGroupMessage );
        return true;
    }
    FBoardSequenceCustomization Customization;
    SetCustomizationsCoreSequencer( Customization, TestBoard.TestSequencer->Sequencer );

    // The camera is moved like the user moves it in the viewport: the transform is announced before and after the move, which changes the location only
    FBoardSequenceCustomization::FTest::OnPreTransformChanged( Customization, *KeyedCamera.Camera );
    SetCustomizationsCoreActorLocationX( *KeyedCamera.Camera, 7. );
    FBoardSequenceCustomization::FTest::OnTransformChanged( Customization, *KeyedCamera.Camera );

    TestTrue( TEXT( "The X location of the camera has a key on the frame of the shot played at the time of the board (tick 16000) once the announced move of the camera ended" ), HasCustomizationsCoreKeyOnTick( *KeyedCamera.LocationX, 16000 ) );
    // Compared with the transform the camera had when the move was announced, the rotation did not change
    TestFalse( TEXT( "The roll of the camera, which the announced move did not change, has no key on the frame of the shot played at the time of the board (tick 16000)" ), HasCustomizationsCoreKeyOnTick( *KeyedCamera.Roll, 16000 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationTransformChangedKeysNothingForAnActorWhichIsNotACameraTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.TransformChangedKeysNothingForAnActorWhichIsNotACamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationTransformChangedKeysNothingForAnActorWhichIsNotACameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FTestCustomizationsCoreKeyedCamera KeyedCamera( TestBoard );
    if( !KeyedCamera.IsKeyed() )
    {
        AddError( CustomizationsCoreCameraNotKeyedMessage );
        return true;
    }
    const FGuid AnimationBinding = TestBoard.GetAnimationBindings()[0];
    AOdysseyAnimationActor* AnimationActor = TestBoard.GetAnimationActor( AnimationBinding );
    FMovieSceneDoubleChannel* AnimationLocationX = FindCustomizationsCoreTransformChannel( TestBoard, AnimationBinding, 0 );
    if( !AnimationActor || !AnimationLocationX )
    {
        AddError( TEXT( "The animation actor of the shot is not spawned, or has not exactly one transform section: the test cannot run" ) );
        return true;
    }

    // Only the channels which already have a key are keyed: the X location of the animation actor gets one, on the first frame of the shot
    AnimationLocationX->AddLinearKey( FFrameNumber( 0 ), 0. );
    FBoardSequenceCustomization Customization;
    SetCustomizationsCoreSequencer( Customization, TestBoard.TestSequencer->Sequencer );

    FBoardSequenceCustomization::FTest::OnPreTransformChanged( Customization, *AnimationActor );
    SetCustomizationsCoreActorLocationX( *AnimationActor, 7. );
    FBoardSequenceCustomization::FTest::OnTransformChanged( Customization, *AnimationActor );

    TestFalse( TEXT( "The X location of an animation actor, which is not a camera, has no key on the frame of the shot played at the time of the board (tick 16000) once its transform changed" ), HasCustomizationsCoreKeyOnTick( *AnimationLocationX, 16000 ) );
    TestFalse( TEXT( "The X location of the camera has no key on the frame of the shot played at the time of the board (tick 16000) once the transform of an animation actor changed" ), HasCustomizationsCoreKeyOnTick( *KeyedCamera.LocationX, 16000 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationTransformChangedKeysNothingForAnEditorOnlyCameraTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.TransformChangedKeysNothingForAnEditorOnlyCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationTransformChangedKeysNothingForAnEditorOnlyCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FTestCustomizationsCoreKeyedCamera KeyedCamera( TestBoard );
    if( !KeyedCamera.IsKeyed() )
    {
        AddError( CustomizationsCoreCameraNotKeyedMessage );
        return true;
    }

    // The camera of the shot now only exists in the editor: it is destroyed with the Sequencer of the test
    KeyedCamera.Camera->bIsEditorOnlyActor = true;
    FBoardSequenceCustomization Customization;
    SetCustomizationsCoreSequencer( Customization, TestBoard.TestSequencer->Sequencer );

    FBoardSequenceCustomization::FTest::OnPreTransformChanged( Customization, *KeyedCamera.Camera );
    SetCustomizationsCoreActorLocationX( *KeyedCamera.Camera, 7. );
    FBoardSequenceCustomization::FTest::OnTransformChanged( Customization, *KeyedCamera.Camera );

    TestFalse( TEXT( "The X location of a camera which only exists in the editor has no key on the frame of the shot played at the time of the board (tick 16000) once its transform changed" ), HasCustomizationsCoreKeyOnTick( *KeyedCamera.LocationX, 16000 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationTransformChangedAgainWithoutAnnouncementKeysEveryChannelGroupOfTheCameraTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.TransformChangedAgainWithoutAnnouncementKeysEveryChannelGroupOfTheCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationTransformChangedAgainWithoutAnnouncementKeysEveryChannelGroupOfTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FTestCustomizationsCoreKeyedCamera KeyedCamera( TestBoard );
    if( !KeyedCamera.IsKeyed() )
    {
        AddError( CustomizationsCoreCameraNotKeyedMessage );
        return true;
    }
    if( !KeyCustomizationsCoreChannelsByGroup( *TestBoard.GetSequencer() ) )
    {
        AddError( CustomizationsCoreNotKeyedByGroupMessage );
        return true;
    }
    FBoardSequenceCustomization Customization;
    SetCustomizationsCoreSequencer( Customization, TestBoard.TestSequencer->Sequencer );

    // A first move, announced, changes the location only: the rotation is not keyed
    FBoardSequenceCustomization::FTest::OnPreTransformChanged( Customization, *KeyedCamera.Camera );
    SetCustomizationsCoreActorLocationX( *KeyedCamera.Camera, 7. );
    FBoardSequenceCustomization::FTest::OnTransformChanged( Customization, *KeyedCamera.Camera );
    if( HasCustomizationsCoreKeyOnTick( *KeyedCamera.Roll, 16000 ) )
    {
        AddError( TEXT( "The roll of the camera is keyed by an announced move which changes the location only: the test cannot run" ) );
        return true;
    }

    // A second move of the location ends without having been announced
    SetCustomizationsCoreActorLocationX( *KeyedCamera.Camera, 11. );
    FBoardSequenceCustomization::FTest::OnTransformChanged( Customization, *KeyedCamera.Camera );

    // The transform kept for the first move is forgotten: there is nothing to compare the new transform with, so every group which has keys is keyed
    TestTrue( TEXT( "The roll of the camera has a key on the frame of the shot played at the time of the board (tick 16000) once a move which was not announced ended, after an announced one" ), HasCustomizationsCoreKeyOnTick( *KeyedCamera.Roll, 16000 ) );

    return true;
}

//---
// FBoardSequenceCustomization: a property of an object changed
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationAnnouncedTransformPropertyChangeKeysOnlyTheChangedChannelGroupOfTheCameraTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.AnnouncedTransformPropertyChangeKeysOnlyTheChangedChannelGroupOfTheCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationAnnouncedTransformPropertyChangeKeysOnlyTheChangedChannelGroupOfTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FTestCustomizationsCoreKeyedCamera KeyedCamera( TestBoard );
    if( !KeyedCamera.IsKeyed() )
    {
        AddError( CustomizationsCoreCameraNotKeyedMessage );
        return true;
    }
    if( !KeyCustomizationsCoreChannelsByGroup( *TestBoard.GetSequencer() ) )
    {
        AddError( CustomizationsCoreNotKeyedByGroupMessage );
        return true;
    }
    FBoardSequenceCustomization Customization;
    SetCustomizationsCoreSequencer( Customization, TestBoard.TestSequencer->Sequencer );

    // One edition for each property of a transform, each on its own frame of the board: 40, 41 and 42 (ticks 16000, 17000 and 18000 of the shot).
    // Each edition announces its property before the camera moves, and the move, which changes the location only, ends like a move in the viewport.
    const bool bLocationAnnounced = AnnounceCustomizationsCorePropertyAboutToChange( Customization, KeyedCamera.Camera, FindCustomizationsCoreLocationProperty() );
    SetCustomizationsCoreActorLocationX( *KeyedCamera.Camera, 7. );
    FBoardSequenceCustomization::FTest::OnTransformChanged( Customization, *KeyedCamera.Camera );

    TestBoard.TestSequencer->GoToFrame( 41 );
    const bool bRotationAnnounced = AnnounceCustomizationsCorePropertyAboutToChange( Customization, KeyedCamera.Camera, FindCustomizationsCoreRotationProperty() );
    SetCustomizationsCoreActorLocationX( *KeyedCamera.Camera, 8. );
    FBoardSequenceCustomization::FTest::OnTransformChanged( Customization, *KeyedCamera.Camera );

    TestBoard.TestSequencer->GoToFrame( 42 );
    const bool bScaleAnnounced = AnnounceCustomizationsCorePropertyAboutToChange( Customization, KeyedCamera.Camera, FindCustomizationsCoreScaleProperty() );
    SetCustomizationsCoreActorLocationX( *KeyedCamera.Camera, 9. );
    FBoardSequenceCustomization::FTest::OnTransformChanged( Customization, *KeyedCamera.Camera );

    if( !bLocationAnnounced || !bRotationAnnounced || !bScaleAnnounced )
    {
        AddError( CustomizationsCorePropertyNotAnnouncedMessage );
        return true;
    }

    // Without it, the test would pass with a customization keying nothing at all
    if( !HasCustomizationsCoreKeyOnTick( *KeyedCamera.LocationX, 16000 ) || !HasCustomizationsCoreKeyOnTick( *KeyedCamera.LocationX, 17000 ) || !HasCustomizationsCoreKeyOnTick( *KeyedCamera.LocationX, 18000 ) )
    {
        AddError( TEXT( "The X location of the camera is not keyed on the three frames where the camera moved: the test cannot run" ) );
        return true;
    }

    // Compared with the transform the camera had when the property was announced, the rotation did not change
    TestFalse( TEXT( "The roll of the camera has no key on the tick 16000 once a move changing the location only ended, after the relative location was announced as about to change" ), HasCustomizationsCoreKeyOnTick( *KeyedCamera.Roll, 16000 ) );
    TestFalse( TEXT( "The roll of the camera has no key on the tick 17000 once a move changing the location only ended, after the relative rotation was announced as about to change" ), HasCustomizationsCoreKeyOnTick( *KeyedCamera.Roll, 17000 ) );
    TestFalse( TEXT( "The roll of the camera has no key on the tick 18000 once a move changing the location only ended, after the relative scale was announced as about to change" ), HasCustomizationsCoreKeyOnTick( *KeyedCamera.Roll, 18000 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationOtherPropertyAboutToChangeGivesNoTransformToCompareTheMovedCameraWithTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.OtherPropertyAboutToChangeGivesNoTransformToCompareTheMovedCameraWith", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationOtherPropertyAboutToChangeGivesNoTransformToCompareTheMovedCameraWithTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FTestCustomizationsCoreKeyedCamera KeyedCamera( TestBoard );
    if( !KeyedCamera.IsKeyed() )
    {
        AddError( CustomizationsCoreCameraNotKeyedMessage );
        return true;
    }
    if( !KeyCustomizationsCoreChannelsByGroup( *TestBoard.GetSequencer() ) )
    {
        AddError( CustomizationsCoreNotKeyedByGroupMessage );
        return true;
    }
    FBoardSequenceCustomization Customization;
    SetCustomizationsCoreSequencer( Customization, TestBoard.TestSequencer->Sequencer );

    // The tags, which are no part of a transform, are announced before the camera moves; the move changes the location only
    if( !AnnounceCustomizationsCorePropertyAboutToChange( Customization, KeyedCamera.Camera, FindCustomizationsCoreTagsProperty() ) )
    {
        AddError( CustomizationsCorePropertyNotAnnouncedMessage );
        return true;
    }
    SetCustomizationsCoreActorLocationX( *KeyedCamera.Camera, 7. );
    FBoardSequenceCustomization::FTest::OnTransformChanged( Customization, *KeyedCamera.Camera );

    // No transform was kept: there is nothing to compare the new transform with, so every group which has keys is keyed
    // (the roll is not keyed when the relative location is the announced property: AnnouncedTransformPropertyChangeKeysOnlyTheChangedChannelGroupOfTheCamera)
    TestTrue( TEXT( "The roll of the camera has a key on the frame of the shot played at the time of the board (tick 16000) once a move ended, after the tags of the camera were announced as about to change" ), HasCustomizationsCoreKeyOnTick( *KeyedCamera.Roll, 16000 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationChangedTransformPropertyKeysTheCameraOfTheShotUnderTheTimeTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.ChangedTransformPropertyKeysTheCameraOfTheShotUnderTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationChangedTransformPropertyKeysTheCameraOfTheShotUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FTestCustomizationsCoreKeyedCamera KeyedCamera( TestBoard );
    if( !KeyedCamera.IsKeyed() )
    {
        AddError( CustomizationsCoreCameraNotKeyedMessage );
        return true;
    }
    FBoardSequenceCustomization Customization;
    SetCustomizationsCoreSequencer( Customization, TestBoard.TestSequencer->Sequencer );

    // One edition for each property of a transform, each on its own frame of the board: 40, 41 and 42 (ticks 16000, 17000 and 18000 of the shot)
    SetCustomizationsCoreActorLocationX( *KeyedCamera.Camera, 7. );
    const bool bLocationAnnounced = AnnounceCustomizationsCorePropertyChanged( Customization, KeyedCamera.Camera, FindCustomizationsCoreLocationProperty() );

    TestBoard.TestSequencer->GoToFrame( 41 );
    SetCustomizationsCoreActorLocationX( *KeyedCamera.Camera, 8. );
    const bool bRotationAnnounced = AnnounceCustomizationsCorePropertyChanged( Customization, KeyedCamera.Camera, FindCustomizationsCoreRotationProperty() );

    TestBoard.TestSequencer->GoToFrame( 42 );
    SetCustomizationsCoreActorLocationX( *KeyedCamera.Camera, 9. );
    const bool bScaleAnnounced = AnnounceCustomizationsCorePropertyChanged( Customization, KeyedCamera.Camera, FindCustomizationsCoreScaleProperty() );

    if( !bLocationAnnounced || !bRotationAnnounced || !bScaleAnnounced )
    {
        AddError( CustomizationsCorePropertyNotAnnouncedMessage );
        return true;
    }

    TestTrue( TEXT( "The X location of the camera has a key on the tick 16000 of the shot once the relative location of the camera changed at the frame 40 of the board" ), HasCustomizationsCoreKeyOnTick( *KeyedCamera.LocationX, 16000 ) );
    TestTrue( TEXT( "The X location of the camera has a key on the tick 17000 of the shot once the relative rotation of the camera changed at the frame 41 of the board" ), HasCustomizationsCoreKeyOnTick( *KeyedCamera.LocationX, 17000 ) );
    TestTrue( TEXT( "The X location of the camera has a key on the tick 18000 of the shot once the relative scale of the camera changed at the frame 42 of the board" ), HasCustomizationsCoreKeyOnTick( *KeyedCamera.LocationX, 18000 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationOtherChangedPropertyKeysNothingTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.OtherChangedPropertyKeysNothing", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationOtherChangedPropertyKeysNothingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FTestCustomizationsCoreKeyedCamera KeyedCamera( TestBoard );
    if( !KeyedCamera.IsKeyed() )
    {
        AddError( CustomizationsCoreCameraNotKeyedMessage );
        return true;
    }
    FBoardSequenceCustomization Customization;
    SetCustomizationsCoreSequencer( Customization, TestBoard.TestSequencer->Sequencer );

    // The positive control is ChangedTransformPropertyKeysTheCameraOfTheShotUnderTheTime
    SetCustomizationsCoreActorLocationX( *KeyedCamera.Camera, 7. );
    if( !AnnounceCustomizationsCorePropertyChanged( Customization, KeyedCamera.Camera, FindCustomizationsCoreTagsProperty() ) )
    {
        AddError( CustomizationsCorePropertyNotAnnouncedMessage );
        return true;
    }

    TestFalse( TEXT( "The X location of the camera has no key on the frame of the shot played at the time of the board (tick 16000) once the tags of the camera, which are no part of its transform, changed" ), HasCustomizationsCoreKeyOnTick( *KeyedCamera.LocationX, 16000 ) );

    return true;
}

//---
// FBoardSequenceCustomization: the time changed while an actor is piloted
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationTimeChangedWhileAnotherActorIsPilotedPilotsTheCameraOfTheShotUnderTheTimeTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.TimeChangedWhileAnotherActorIsPilotedPilotsTheCameraOfTheShotUnderTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationTimeChangedWhileAnotherActorIsPilotedPilotsTheCameraOfTheShotUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEditorActors Actors;
    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    ACineCameraActor* LevelCamera = SpawnTestCineCamera( Actors );
    if( !LevelCamera )
    {
        AddError( CustomizationsCoreLevelCameraNotSpawnedMessage );
        return true;
    }

    // The viewport pilots a camera of the level, which is not the one of the shot played at the time of the board
    LockCustomizationsCoreViewport( TestBoard.Viewport.Client.Get(), LevelCamera );
    if( !TestBoard.Viewport.Client->IsActorLocked( LevelCamera ) || TestBoard.Viewport.Client->IsActorLocked( TestBoard.GetCamera() ) )
    {
        AddError( TEXT( "The viewport is not locked to the camera of the level before the time changes: the test cannot run" ) );
        return true;
    }
    FBoardSequenceCustomization Customization;
    SetCustomizationsCoreSequencer( Customization, TestBoard.TestSequencer->Sequencer );

    // The handler is called alone: the time of the Sequencer does not move, so the spawn register of the Sequencer, which also pilots the cameras, does nothing
    FBoardSequenceCustomization::FTest::OnGlobalTimeChanged( Customization );

    TestTrue( TEXT( "The current viewport is locked to the camera of the shot played at the time of the board once the time changed while another actor was piloted" ), TestBoard.Viewport.Client->IsActorLocked( TestBoard.GetCamera() ) );

    return true;
}

//---
// FBoardSequenceCustomization: the text of the info bar
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationInfoTextGivesTheNumberOfSectionsOfTheFocusedBoardTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.InfoTextGivesTheNumberOfSectionsOfTheFocusedBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationInfoTextGivesTheNumberOfSectionsOfTheFocusedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The root board has 2 sections (a board and a shot), and plays 3 sequences with the shot of its inner board
    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestCustomizationsCoreEditorState EditorState;
    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    SequenceEditorSettings.Settings->InfoBarSettings.Pattern = TEXT( "{sequence.number-of-subsequence}" );

    TestEqual( TEXT( "The info bar of a board gives the number of sections of the board track of the focused board" ), GetCustomizationsCoreBoardInfoText( Hierarchy.TestSequencer->Sequencer ), FString( TEXT( "2" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationInfoTextGivesTheTotalOfSequencesPlayedByTheStoryboardTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.InfoTextGivesTheTotalOfSequencesPlayedByTheStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationInfoTextGivesTheTotalOfSequencesPlayedByTheStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The root board has 2 sections (a board and a shot), and plays 3 sequences with the shot of its inner board
    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestCustomizationsCoreEditorState EditorState;
    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    SequenceEditorSettings.Settings->InfoBarSettings.Pattern = TEXT( "{storyboard.total-of-sequences}" );

    TestEqual( TEXT( "The info bar of a board gives the number of boards and shots played by the root board, at any depth" ), GetCustomizationsCoreBoardInfoText( Hierarchy.TestSequencer->Sequencer ), FString( TEXT( "3" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationInfoTextGivesTheIndexOfTheFocusedBoardTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.InfoTextGivesTheIndexOfTheFocusedBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationInfoTextGivesTheIndexOfTheFocusedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestCustomizationsCoreEditorState EditorState;
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    Hierarchy.GetRootBoard()->NameElements.Index = 12;
    SequenceEditorSettings.Settings->InfoBarSettings.Pattern = TEXT( "{sequence.index}" );

    TestEqual( TEXT( "The info bar of a board gives the index of the naming convention of the focused board" ), GetCustomizationsCoreBoardInfoText( Hierarchy.TestSequencer->Sequencer ), FString( TEXT( "12" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationInfoTextGivesTheIndexOfTheShotUnderTheTimeTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.InfoTextGivesTheIndexOfTheShotUnderTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationInfoTextGivesTheIndexOfTheShotUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The root board plays LeafShot over [0, 24) and SideShot over [24, 48)
    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestCustomizationsCoreEditorState EditorState;
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    Hierarchy.LeafShot->NameElements.Index = 34;
    Hierarchy.SideShot->NameElements.Index = 78;
    SequenceEditorSettings.Settings->InfoBarSettings.Pattern = TEXT( "{subsequence.index}" );
    Hierarchy.TestSequencer->GoToFrame( 10 );

    TestEqual( TEXT( "The info bar of a board gives the index of the naming convention of the shot played at the time of the focused board" ), GetCustomizationsCoreBoardInfoText( Hierarchy.TestSequencer->Sequencer ), FString( TEXT( "34" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationInfoTextGivesTheIndexOfTheBoardUnderTheTimeTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.InfoTextGivesTheIndexOfTheBoardUnderTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationInfoTextGivesTheIndexOfTheBoardUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The root board plays its inner board over [0, 24) and SideShot over [24, 48)
    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestCustomizationsCoreEditorState EditorState;
    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    Hierarchy.Boards[1]->NameElements.Index = 56;
    Hierarchy.SideShot->NameElements.Index = 78;
    SequenceEditorSettings.Settings->InfoBarSettings.Pattern = TEXT( "{subsequence.index}" );
    Hierarchy.TestSequencer->GoToFrame( 10 );

    TestEqual( TEXT( "The info bar of a board gives the index of the naming convention of the board played at the time of the focused board" ), GetCustomizationsCoreBoardInfoText( Hierarchy.TestSequencer->Sequencer ), FString( TEXT( "56" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationInfoTextGivesTheCurrentFrameOfTheFocusedBoardTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.InfoTextGivesTheCurrentFrameOfTheFocusedBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationInfoTextGivesTheCurrentFrameOfTheFocusedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestCustomizationsCoreEditorState EditorState;
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    SequenceEditorSettings.Settings->InfoBarSettings.Pattern = TEXT( "{current-frame.in-sequence}" );
    Hierarchy.TestSequencer->GoToFrame( 30 );

    // The Sequencer of the test displays the frames on 4 digits
    TestEqual( TEXT( "The info bar of a board gives the frame of the time of the focused board, displayed like the Sequencer displays the frames" ), GetCustomizationsCoreBoardInfoText( Hierarchy.TestSequencer->Sequencer ), FString( TEXT( "0030" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationInfoTextGivesTheFirstFrameOfTheSectionUnderTheTimeTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.InfoTextGivesTheFirstFrameOfTheSectionUnderTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationInfoTextGivesTheFirstFrameOfTheSectionUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The root board plays LeafShot over [0, 24) and SideShot over [24, 48)
    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestCustomizationsCoreEditorState EditorState;
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    SequenceEditorSettings.Settings->InfoBarSettings.Pattern = TEXT( "{start-frame-of-subsequence.in-sequence}" );
    Hierarchy.TestSequencer->GoToFrame( 30 );

    TestEqual( TEXT( "The info bar of a board gives the first frame of the section played at the time of the focused board, as a frame of this board" ), GetCustomizationsCoreBoardInfoText( Hierarchy.TestSequencer->Sequencer ), FString( TEXT( "0024" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationInfoTextGivesTheLastFrameOfTheSectionUnderTheTimeTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.InfoTextGivesTheLastFrameOfTheSectionUnderTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationInfoTextGivesTheLastFrameOfTheSectionUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The root board plays LeafShot over [0, 24) and SideShot over [24, 48)
    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestCustomizationsCoreEditorState EditorState;
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    SequenceEditorSettings.Settings->InfoBarSettings.Pattern = TEXT( "{stop-frame-of-subsequence.in-sequence}" );
    Hierarchy.TestSequencer->GoToFrame( 10 );

    // The section under the frame 10 ends before the frame 24: its last frame is 23
    TestEqual( TEXT( "The info bar of a board gives the last frame of the section played at the time of the focused board, as a frame of this board" ), GetCustomizationsCoreBoardInfoText( Hierarchy.TestSequencer->Sequencer ), FString( TEXT( "0023" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationInfoTextGivesTheLastFrameOfTheStoryboardTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.InfoTextGivesTheLastFrameOfTheStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationInfoTextGivesTheLastFrameOfTheStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestCustomizationsCoreEditorState EditorState;
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    SequenceEditorSettings.Settings->InfoBarSettings.Pattern = TEXT( "{stop-frame-of-storyboard.in-storyboard}" );

    // The playback range of the root board is [0, 48): its last frame is 47
    TestEqual( TEXT( "The info bar of a board gives the last frame of the playback range of the root board" ), GetCustomizationsCoreBoardInfoText( Hierarchy.TestSequencer->Sequencer ), FString( TEXT( "0047" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationInfoTextJoinsTheLinesOfThePatternWithTheSeparatorTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.InfoTextJoinsTheLinesOfThePatternWithTheSeparator", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationInfoTextJoinsTheLinesOfThePatternWithTheSeparatorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestCustomizationsCoreEditorState EditorState;
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    SequenceEditorSettings.Settings->InfoBarSettings.Pattern = TEXT( "first\nsecond" );
    SequenceEditorSettings.Settings->InfoBarSettings.Separator = TEXT( " | " );

    TestEqual( TEXT( "The info bar of a board shows the lines of its pattern on one line, with the separator of the settings between them" ), GetCustomizationsCoreBoardInfoText( Hierarchy.TestSequencer->Sequencer ), FString( TEXT( "first | second" ) ) );

    return true;
}

//---
// BoardSequenceCustomization.cpp: the warning of the lighttable, the animations the commands work on
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationLighttableWarningTellsThatTheOdysseyModeIsNotActiveTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.LighttableWarningTellsThatTheOdysseyModeIsNotActive", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationLighttableWarningTellsThatTheOdysseyModeIsNotActiveTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The mode of the level editor belongs to the session of the user: the test does not change it
    if( GLevelEditorModeTools().IsModeActive( FOdysseyViewportDrawingEditorEdMode::EM_OdysseyViewportDrawingEditorEdModeId ) )
    {
        AddWarning( TEXT( "SKIPPED: the Odyssey drawing mode is active in the level editor, so the lighttable has no warning to give" ) );
        return true;
    }

    TestEqual( TEXT( "The tooltips of the lighttable end with a warning while the Odyssey drawing mode is not active" ), CallBoardGetLighttableWarning().ToString(), FString( TEXT( "\n\nWarning: Lighttable is only visible when Odyssey Mode is active" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationAnimationBindingsAreOnlyTheSelectedAnimationOfTheShotUnderTheTimeTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.AnimationBindingsAreOnlyTheSelectedAnimationOfTheShotUnderTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationAnimationBindingsAreOnlyTheSelectedAnimationOfTheShotUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() || !TestBoard.AddSecondAnimation() )
    {
        AddError( CustomizationsCoreTwoAnimationsNotBuiltMessage );
        return true;
    }
    const TArray<FGuid> AnimationBindings = TestBoard.GetAnimationBindings();
    AOdysseyAnimationActor* SecondAnimationActor = TestBoard.GetAnimationActor( AnimationBindings[1] );
    if( !SecondAnimationActor )
    {
        AddError( TEXT( "The second animation actor of the shot is not spawned: the test cannot run" ) );
        return true;
    }
    SelectOnlyCustomizationsCoreActor( SecondAnimationActor );

    const TArray<FGuid> CommandBindings = CallBoardGetSelectedOrAllAnimationBindings( TestBoard.TestSequencer->Sequencer );

    if( TestEqual( TEXT( "The commands of a board work on 1 animation while one of the two animations of the shot under the time is selected" ), CommandBindings.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation the commands of a board work on is the selected one, not the first one of the shot under the time" ), CommandBindings[0] == AnimationBindings[1] );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationAnimationBindingsFollowTheSortingOrderOfTheShotUnderTheTimeTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.AnimationBindingsFollowTheSortingOrderOfTheShotUnderTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationAnimationBindingsFollowTheSortingOrderOfTheShotUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() || !TestBoard.AddSecondAnimation() )
    {
        AddError( CustomizationsCoreTwoAnimationsNotBuiltMessage );
        return true;
    }
    const TArray<FGuid> AnimationBindings = TestBoard.GetAnimationBindings();
    UMovieScene* ShotMovieScene = TestBoard.Shot->GetMovieScene();
    FMovieSceneBinding* FirstBinding = ShotMovieScene->FindBinding( AnimationBindings[0] );
    FMovieSceneBinding* SecondBinding = ShotMovieScene->FindBinding( AnimationBindings[1] );
    if( !FirstBinding || !SecondBinding )
    {
        AddError( TEXT( "The bindings of the two animations are not found in the shot: the test cannot run" ) );
        return true;
    }

    // The user dragged the second animation above the first one in the shot
    FirstBinding->SetSortingOrder( 2 );
    SecondBinding->SetSortingOrder( 1 );
    // The tools select the actors they create
    GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );

    const TArray<FGuid> CommandBindings = CallBoardGetSelectedOrAllAnimationBindings( TestBoard.TestSequencer->Sequencer );

    if( TestEqual( TEXT( "The commands of a board work on the 2 animations of the shot under the time while none is selected" ), CommandBindings.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first animation the commands of a board work on is the one sorted first in the shot under the time" ), CommandBindings[0] == AnimationBindings[1] );
        TestTrue( TEXT( "The second animation the commands of a board work on is the one sorted second in the shot under the time" ), CommandBindings[1] == AnimationBindings[0] );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationAttachedAnimationBindingsLeaveOutTheDetachedAnimationTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.AttachedAnimationBindingsLeaveOutTheDetachedAnimation", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationAttachedAnimationBindingsLeaveOutTheDetachedAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsCoreBoardNotBuiltMessage );
        return true;
    }
    const FGuid AnimationBinding = TestBoard.GetAnimationBindings()[0];

    // Without it, the test would pass with an animation which was never attached
    if( CallBoardGetSelectedOrAllAttachedAnimationBindings( TestBoard.TestSequencer->Sequencer ).Num() != 1 )
    {
        AddError( TEXT( "The only animation of the shot is not an attached animation before it is detached: the test cannot run" ) );
        return true;
    }

    BoardSequenceTools::DetachAnimation( TestBoard.GetSequencer(), *TestBoard.ShotSection, AnimationBinding );

    TestEqual( TEXT( "The command detaching an animation of a board has no animation to work on once the only animation of the shot under the time is detached" ), CallBoardGetSelectedOrAllAttachedAnimationBindings( TestBoard.TestSequencer->Sequencer ).Num(), 0 );

    return true;
}

//---
// FShotSequenceCustomization: what is dropped on the Sequencer
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationAssetsDropIsLeftToTheSequencerTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.AssetsDropIsLeftToTheSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationAssetsDropIsLeftToTheSequencerTest::RunTest( const FString& Parameters )
{
    FShotSequenceCustomization Customization;
    TArray<UObject*> Assets;
    Assets.Add( GetTransientPackage() );
    FAssetDragDropOp DragDropOp;

    // The Sequencer then handles the assets itself
    TestTrue( TEXT( "The customization of the shots does not handle the assets dropped on the Sequencer" ), FShotSequenceCustomization::FTest::OnSequencerAssetsDrop( Customization, Assets, DragDropOp ) == ESequencerDropResult::Unhandled );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationClassesDropIsDeniedTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.ClassesDropIsDenied", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationClassesDropIsDeniedTest::RunTest( const FString& Parameters )
{
    FShotSequenceCustomization Customization;
    TArray<TWeakObjectPtr<UClass>> Classes;
    Classes.Add( AActor::StaticClass() );
    FClassDragDropOp DragDropOp;

    TestTrue( TEXT( "The customization of the shots denies the classes dropped on the Sequencer" ), FShotSequenceCustomization::FTest::OnSequencerClassesDrop( Customization, Classes, DragDropOp ) == ESequencerDropResult::DropDenied );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationActorsDropOfAnActorTheShotCanBindIsLeftToTheSequencerTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.ActorsDropOfAnActorTheShotCanBindIsLeftToTheSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationActorsDropOfAnActorTheShotCanBindIsLeftToTheSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEditorActors Actors;
    FTestCustomizationsCoreShot TestShot;

    // A shot can bind a camera: no notification of a refused actor is shown (EPOS-BUG-058)
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( CustomizationsCoreLevelCameraNotSpawnedMessage );
        return true;
    }
    TArray<TWeakObjectPtr<AActor>> DroppedActors;
    DroppedActors.Add( Camera );
    FActorDragDropOp DragDropOp;
    FShotSequenceCustomization Customization;
    SetCustomizationsCoreSequencer( Customization, TestShot.TestSequencer.Sequencer );

    // The Sequencer then binds the actor itself
    TestTrue( TEXT( "The customization of the shots does not handle an actor a shot can bind, dropped on the Sequencer" ), FShotSequenceCustomization::FTest::OnSequencerActorsDrop( Customization, DroppedActors, DragDropOp ) == ESequencerDropResult::Unhandled );

    return true;
}

//---
// ShotSequenceCustomization.cpp: the animations the commands work on
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationAnimationBindingsAreOnlyTheSelectedAnimationOfTheShotTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.AnimationBindingsAreOnlyTheSelectedAnimationOfTheShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationAnimationBindingsAreOnlyTheSelectedAnimationOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    if( !TestShot.CreateCamera() || !TestShot.AddSecondAnimation() )
    {
        AddError( CustomizationsCoreTwoAnimationsNotBuiltMessage );
        return true;
    }
    const TArray<FGuid> AnimationBindings = TestShot.GetAnimationBindings();
    AOdysseyAnimationActor* SecondAnimationActor = TestShot.GetAnimationActor( AnimationBindings[1] );
    if( !SecondAnimationActor )
    {
        AddError( TEXT( "The second animation actor of the shot is not spawned: the test cannot run" ) );
        return true;
    }
    SelectOnlyCustomizationsCoreActor( SecondAnimationActor );

    const TArray<FGuid> CommandBindings = CallShotGetSelectedOrAllAnimationBindings( TestShot.TestSequencer.Sequencer );

    if( TestEqual( TEXT( "The commands of a shot work on 1 animation while one of the two animations of the shot is selected" ), CommandBindings.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation the commands of a shot work on is the selected one, not the first one of the shot" ), CommandBindings[0] == AnimationBindings[1] );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationAnimationBindingsFollowTheSortingOrderOfTheShotTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.AnimationBindingsFollowTheSortingOrderOfTheShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationAnimationBindingsFollowTheSortingOrderOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    if( !TestShot.CreateCamera() || !TestShot.AddSecondAnimation() )
    {
        AddError( CustomizationsCoreTwoAnimationsNotBuiltMessage );
        return true;
    }
    const TArray<FGuid> AnimationBindings = TestShot.GetAnimationBindings();
    UMovieScene* ShotMovieScene = TestShot.Shot->GetMovieScene();
    FMovieSceneBinding* FirstBinding = ShotMovieScene->FindBinding( AnimationBindings[0] );
    FMovieSceneBinding* SecondBinding = ShotMovieScene->FindBinding( AnimationBindings[1] );
    if( !FirstBinding || !SecondBinding )
    {
        AddError( TEXT( "The bindings of the two animations are not found in the shot: the test cannot run" ) );
        return true;
    }

    // The user dragged the second animation above the first one in the shot
    FirstBinding->SetSortingOrder( 2 );
    SecondBinding->SetSortingOrder( 1 );
    // The tools select the actors they create
    GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );

    const TArray<FGuid> CommandBindings = CallShotGetSelectedOrAllAnimationBindings( TestShot.TestSequencer.Sequencer );

    if( TestEqual( TEXT( "The commands of a shot work on the 2 animations of the shot while none is selected" ), CommandBindings.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first animation the commands of a shot work on is the one sorted first in the shot" ), CommandBindings[0] == AnimationBindings[1] );
        TestTrue( TEXT( "The second animation the commands of a shot work on is the one sorted second in the shot" ), CommandBindings[1] == AnimationBindings[0] );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationAttachedAnimationBindingsLeaveOutTheDetachedAnimationTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.AttachedAnimationBindingsLeaveOutTheDetachedAnimation", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationAttachedAnimationBindingsLeaveOutTheDetachedAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsCoreShot TestShot;
    if( !TestShot.CreateCamera() )
    {
        AddError( CustomizationsCoreShotNotBuiltMessage );
        return true;
    }
    const FGuid AnimationBinding = TestShot.GetAnimationBindings()[0];

    // Without it, the test would pass with an animation which was never attached
    if( CallShotGetSelectedOrAllAttachedAnimationBindings( TestShot.TestSequencer.Sequencer ).Num() != 1 )
    {
        AddError( TEXT( "The only animation of the shot is not an attached animation before it is detached: the test cannot run" ) );
        return true;
    }

    ShotSequenceTools::DetachAnimation( TestShot.GetSequencer(), AnimationBinding );

    TestEqual( TEXT( "The command detaching an animation of a shot has no animation to work on once the only animation of the shot is detached" ), CallShotGetSelectedOrAllAttachedAnimationBindings( TestShot.TestSequencer.Sequencer ).Num(), 0 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
