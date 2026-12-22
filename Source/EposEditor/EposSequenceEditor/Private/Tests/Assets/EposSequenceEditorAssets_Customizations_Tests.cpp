// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the commands creating a camera and creating an animation, mapped by the Sequencer customizations of the boards and of the shots
// (Board/BoardSequenceCustomization, Shot/ShotSequenceCustomization).
//
// Tests of the kind Assets: these two commands give no animation to the tools they call, which then create a real animation asset
// through the asset tools and the naming convention, next to the root sequence. The root sequence is a real shot asset, or a real board asset
// playing a real shot asset, of the sandbox folder of the module (Saved/Automation/Tmp/EposSequenceEditorTests), emptied at the start and
// deleted at the end of each test, so that the created assets land in it and are deleted with it.
// The other commands of the customizations create no asset: they are tested in Tests/Core/EposSequenceEditorCore_Customizations_Tests.cpp.

#include "CineCameraActor.h"
#include "Containers/Array.h"
#include "Framework/Commands/UIAction.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Commands/UICommandList.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "MovieSceneSequenceID.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"

#include "Board/BoardSequence.h"
#include "EposSequenceEditorCommands.h"
#include "EposSequenceHelpers.h"
#include "OdysseyAnimation.h"
#include "Settings/EposTracksEditorSettings.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorAssetTestUtils.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-055: two Sequencers opened on boards (or on shots) at the same time.
// Not tested either:
// - the folder, the name, the size and the frame rate of the created animation asset, the place and the lens of the created camera:
//   they belong to the tools called by the commands, tested in the module EposTracksEditor.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** Error of a test whose board asset playing a shot asset is not built. */
static const TCHAR* const CustomizationsAssetsBoardNotBuiltMessage = TEXT( "The board asset playing a shot asset is not built, or its shot already has a camera: the test cannot run" );

/** Error of a test whose command creating a camera is not executed. */
static const TCHAR* const CustomizationsAssetsCameraNotCreatedMessage = TEXT( "The command creating a camera is not executed, or creates no camera: the test cannot run" );

/**
 * Empties the history of the actors selected by the user, which the tools of the shots keep for the whole session, and gives it back on destruction.
 *
 * The tools select the actors they create, and the customizations under test add each camera and animation actor selected in the editor to this history:
 * without this fixture, a test would leave its actors in the history read by the next tests.
 *
 * The history is a protected static member of ShotSequenceTools (module EposTracksEditor), whose test access (ShotSequenceTools::FTest) is defined in a
 * private folder of that module: this fixture reaches it as a class derived from the tools. It only empties the history and gives it back: no test reads it.
 *
 * Declare it before the Sequencer of the test.
 */
class FTestCustomizationsAssetsSelectionHistory : private ShotSequenceTools
{
public:
    FTestCustomizationsAssetsSelectionHistory()
        : PreviousHistory( mDirectBindingsSelectedHistory )
    {
        mDirectBindingsSelectedHistory.Reset();
    }

    ~FTestCustomizationsAssetsSelectionHistory()
    {
        mDirectBindingsSelectedHistory = PreviousHistory;
    }

    FTestCustomizationsAssetsSelectionHistory( const FTestCustomizationsAssetsSelectionHistory& ) = delete;
    FTestCustomizationsAssetsSelectionHistory& operator=( const FTestCustomizationsAssetsSelectionHistory& ) = delete;

private:
    /** The history when the fixture was created. */
    TArray<FBindingAndActorClass> PreviousHistory;
};

/**
 * Execute a command through the command list of a Sequencer, like its button or its shortcut does.
 *
 * The customizations append their own command list to the one of the Sequencer.
 *
 * @return  Whether the command is mapped, could execute, and was executed.
 */
static bool
ExecuteCustomizationsAssetsCommand( const ISequencer* Sequencer, const TSharedPtr<FUICommandInfo>& Command )
{
    const TSharedPtr<FUICommandList> CommandBindings = Sequencer ? Sequencer->GetCommandBindings() : nullptr;
    const FUIAction* Action = CommandBindings.IsValid() ? CommandBindings->GetActionForCommand( Command ) : nullptr;

    return Action && Action->CanExecute() && Action->Execute();
}

/**
 * A board asset of the folder of the test, opened as the root sequence of a Sequencer of the kind FTestSpawningSequencer,
 * whose only section plays a shot asset of 48 frames without any track:
 *
 *   Board: [0, 48) Shot
 *
 * The board stays the focused sequence: the customization of the boards is the active one. The time is on its frame 10, inside the section of the shot.
 * The view of the current viewport is at (100, 200, 300), looking along the Y axis.
 * The settings ask for spawnable cameras and animation actors: change TracksEditorSettings.Settings->bSpawnable before the command for actors of the level.
 */
struct FTestCustomizationsAssetsBoard
{
    FTestCustomizationsAssetsBoard()
    {
        Storyboard.CreateRoot();
        Board = Storyboard.Root;
        Shot = Storyboard.CreateShot( TEXT( "Shot" ), 48 );
        ShotSection = FTestStoryboardSandbox::AddSection( Board, Shot, 0, 48 );
        if( !ShotSection )
        {
            return;
        }

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Board );
        TestSequencer->GoToFrame( 10 );
    }

    FTestCustomizationsAssetsBoard( const FTestCustomizationsAssetsBoard& ) = delete;
    FTestCustomizationsAssetsBoard& operator=( const FTestCustomizationsAssetsBoard& ) = delete;

    /** Return whether the Sequencer is opened with the board focused, and the shot has no camera yet. */
    bool IsBuilt() const
    {
        return TestSequencer.IsValid() && TestSequencer->Sequencer->GetFocusedMovieSceneSequence() == Board && !GetCameraBinding().IsValid();
    }

    /** Return the Sequencer playing the board. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer->Sequencer.Get();
    }

    /** Return the binding of the camera of the shot, invalid without camera. */
    FGuid GetCameraBinding() const
    {
        return BoardSequenceHelpers::GetCameraBinding( TestSequencer->GetPlayer(), *ShotSection, MovieSceneSequenceID::Root );
    }

    /** Return the bindings of the animation actors of the shot. */
    TArray<FGuid> GetAnimationBindings() const
    {
        return BoardSequenceHelpers::GetAnimationBindings( TestSequencer->GetPlayer(), *ShotSection, MovieSceneSequenceID::Root );
    }

    /**
     * Execute the command creating a camera, at the time of the Sequencer.
     *
     * @return  Whether the command is executed and the shot now has a camera.
     */
    bool ExecuteCreateCamera()
    {
        const bool bExecuted = ExecuteCustomizationsAssetsCommand( GetSequencer(), FEposSequenceEditorCommands::Get().CreateCameraAtCurrentTime );
        TestSequencer->Refresh();

        return bExecuted && GetCameraBinding().IsValid();
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;

    /** The board asset, root sequence of the Sequencer. */
    UBoardSequence* Board = nullptr;

    /** The shot asset played by the section of the board. */
    UShotSequence* Shot = nullptr;

    /** The section of the board playing the shot over the frames 0 to 48; null if it is not created. */
    UMovieSceneSubSection* ShotSection = nullptr;

    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;
    FTestCustomizationsAssetsSelectionHistory SelectionHistory;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

/**
 * A shot asset of 48 frames of the folder of the test, without any track, opened as the root sequence of a Sequencer of the kind FTestSpawningSequencer:
 * the customization of the shots is the active one.
 *
 * The view of the current viewport is at (100, 200, 300), looking along the Y axis.
 * The settings ask for spawnable cameras and animation actors: change TracksEditorSettings.Settings->bSpawnable before the command for actors of the level.
 */
struct FTestCustomizationsAssetsShot
{
    FTestCustomizationsAssetsShot()
        : Shot( Storyboard.CreateShot( TEXT( "Shot" ), 48 ) )
        , TestSequencer( Shot )
    {
    }

    FTestCustomizationsAssetsShot( const FTestCustomizationsAssetsShot& ) = delete;
    FTestCustomizationsAssetsShot& operator=( const FTestCustomizationsAssetsShot& ) = delete;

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

    /** Return the bindings of the animation actors of the shot. */
    TArray<FGuid> GetAnimationBindings() const
    {
        return ShotSequenceHelpers::GetAnimationBindings( TestSequencer.GetPlayer(), Shot, MovieSceneSequenceID::Root );
    }

    /**
     * Execute the command creating a camera.
     *
     * @return  Whether the command is executed and the shot now has a camera.
     */
    bool ExecuteCreateCamera()
    {
        const bool bExecuted = ExecuteCustomizationsAssetsCommand( GetSequencer(), FEposSequenceEditorCommands::Get().CreateCameraAtCurrentTime );
        TestSequencer.Refresh();

        return bExecuted && GetCameraBinding().IsValid();
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;

    /** The shot asset, root sequence of the Sequencer. */
    UShotSequence* Shot;

    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;
    FTestCustomizationsAssetsSelectionHistory SelectionHistory;
    FTestSpawningSequencer TestSequencer;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// FBoardSequenceCustomization: the commands creating a camera and an animation
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationAssetsCreateCameraCommandCreatesTheCameraOfTheShotUnderTheTimeTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.Assets.CreateCameraCommandCreatesTheCameraOfTheShotUnderTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationAssetsCreateCameraCommandCreatesTheCameraOfTheShotUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsAssetsBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsAssetsBoardNotBuiltMessage );
        return true;
    }

    const bool bExecuted = ExecuteCustomizationsAssetsCommand( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().CreateCameraAtCurrentTime );
    TestBoard.TestSequencer->Refresh();

    TestTrue( TEXT( "The command creating a camera is executed while the time of the board is on a shot without camera" ), bExecuted );
    TestTrue( TEXT( "The shot played at the time of the board has a camera once the command creating a camera is executed" ), TestBoard.GetCameraBinding().IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationAssetsCreateCameraCommandCreatesTheAnimationAssetOfTheNewCameraTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.Assets.CreateCameraCommandCreatesTheAnimationAssetOfTheNewCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationAssetsCreateCameraCommandCreatesTheAnimationAssetOfTheNewCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsAssetsBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsAssetsBoardNotBuiltMessage );
        return true;
    }
    if( !TestEqual( TEXT( "The folder of the test holds no animation asset before the command" ), TestBoard.Storyboard.FindAssets( UOdysseyAnimation::StaticClass() ).Num(), 0 ) )
    {
        return true;
    }

    if( !TestBoard.ExecuteCreateCamera() )
    {
        AddError( CustomizationsAssetsCameraNotCreatedMessage );
        return true;
    }

    // The camera is created with an animation actor in front of it, which displays a new animation
    TestEqual( TEXT( "The folder of the test holds 1 animation asset once the command creating a camera is executed" ), TestBoard.Storyboard.FindAssets( UOdysseyAnimation::StaticClass() ).Num(), 1 );
    TestEqual( TEXT( "The shot played at the time of the board has 1 animation actor once the command creating a camera is executed" ), TestBoard.GetAnimationBindings().Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationAssetsCreateCameraCommandCreatesASpawnableCameraWhenTheSettingsAskForSpawnablesTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.Assets.CreateCameraCommandCreatesASpawnableCameraWhenTheSettingsAskForSpawnables", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationAssetsCreateCameraCommandCreatesASpawnableCameraWhenTheSettingsAskForSpawnablesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsAssetsBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsAssetsBoardNotBuiltMessage );
        return true;
    }
    TestBoard.TracksEditorSettings.Settings->bSpawnable = true;

    // Without the camera in the world, the test would pass with a command which creates nothing
    if( !TestBoard.ExecuteCreateCamera() || TestBoard.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num() != 1 )
    {
        AddError( CustomizationsAssetsCameraNotCreatedMessage );
        return true;
    }

    TestBoard.TestSequencer->Close();

    // A spawnable camera only exists while its Sequencer plays its shot
    TestEqual( TEXT( "The world holds no camera once the Sequencer is closed, when the camera was created while the settings ask for spawnable actors" ), TestBoard.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationAssetsCreateCameraCommandCreatesACameraOfTheLevelWhenTheSettingsAskForNoSpawnableTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.Assets.CreateCameraCommandCreatesACameraOfTheLevelWhenTheSettingsAskForNoSpawnable", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationAssetsCreateCameraCommandCreatesACameraOfTheLevelWhenTheSettingsAskForNoSpawnableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsAssetsBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsAssetsBoardNotBuiltMessage );
        return true;
    }
    TestBoard.TracksEditorSettings.Settings->bSpawnable = false;

    if( !TestBoard.ExecuteCreateCamera() )
    {
        AddError( CustomizationsAssetsCameraNotCreatedMessage );
        return true;
    }

    TestBoard.TestSequencer->Close();

    // A camera of the level stays in the world without the Sequencer, unlike a spawnable one
    TestEqual( TEXT( "The world still holds the camera once the Sequencer is closed, when the camera was created while the settings ask for no spawnable actor" ), TestBoard.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardCustomizationAssetsCreateAnimationCommandAddsAnAnimationToTheShotUnderTheTimeTest, "Odyssey.Epos.SequenceEditor.BoardCustomization.Assets.CreateAnimationCommandAddsAnAnimationToTheShotUnderTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardCustomizationAssetsCreateAnimationCommandAddsAnAnimationToTheShotUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsAssetsBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( CustomizationsAssetsBoardNotBuiltMessage );
        return true;
    }
    // The camera comes with its first animation actor
    if( !TestBoard.ExecuteCreateCamera() || TestBoard.GetAnimationBindings().Num() != 1 )
    {
        AddError( CustomizationsAssetsCameraNotCreatedMessage );
        return true;
    }

    const bool bExecuted = ExecuteCustomizationsAssetsCommand( TestBoard.GetSequencer(), FEposSequenceEditorCommands::Get().CreateAnimationAtCurrentTime );
    TestBoard.TestSequencer->Refresh();

    TestTrue( TEXT( "The command creating an animation is executed while the time of the board is on a shot with a camera" ), bExecuted );
    TestEqual( TEXT( "The shot played at the time of the board has 2 animation actors once the command creating an animation is executed" ), TestBoard.GetAnimationBindings().Num(), 2 );

    return true;
}

//---
// FShotSequenceCustomization: the commands creating a camera and an animation
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationAssetsCreateCameraCommandCreatesTheCameraOfTheShotTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.Assets.CreateCameraCommandCreatesTheCameraOfTheShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationAssetsCreateCameraCommandCreatesTheCameraOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsAssetsShot TestShot;

    const bool bExecuted = ExecuteCustomizationsAssetsCommand( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().CreateCameraAtCurrentTime );
    TestShot.TestSequencer.Refresh();

    TestTrue( TEXT( "The command creating a camera is executed in a focused shot without camera" ), bExecuted );
    TestTrue( TEXT( "The focused shot has a camera once the command creating a camera is executed" ), TestShot.GetCameraBinding().IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationAssetsCreateCameraCommandCreatesASpawnableCameraWhenTheSettingsAskForSpawnablesTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.Assets.CreateCameraCommandCreatesASpawnableCameraWhenTheSettingsAskForSpawnables", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationAssetsCreateCameraCommandCreatesASpawnableCameraWhenTheSettingsAskForSpawnablesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsAssetsShot TestShot;
    TestShot.TracksEditorSettings.Settings->bSpawnable = true;

    // Without the camera in the world, the test would pass with a command which creates nothing
    if( !TestShot.ExecuteCreateCamera() || TestShot.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num() != 1 )
    {
        AddError( CustomizationsAssetsCameraNotCreatedMessage );
        return true;
    }

    TestShot.TestSequencer.Close();

    // A spawnable camera only exists while its Sequencer plays its shot
    TestEqual( TEXT( "The world holds no camera once the Sequencer is closed, when the camera of the shot was created while the settings ask for spawnable actors" ), TestShot.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationAssetsCreateCameraCommandCreatesACameraOfTheLevelWhenTheSettingsAskForNoSpawnableTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.Assets.CreateCameraCommandCreatesACameraOfTheLevelWhenTheSettingsAskForNoSpawnable", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationAssetsCreateCameraCommandCreatesACameraOfTheLevelWhenTheSettingsAskForNoSpawnableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsAssetsShot TestShot;
    TestShot.TracksEditorSettings.Settings->bSpawnable = false;

    if( !TestShot.ExecuteCreateCamera() )
    {
        AddError( CustomizationsAssetsCameraNotCreatedMessage );
        return true;
    }

    TestShot.TestSequencer.Close();

    // A camera of the level stays in the world without the Sequencer, unlike a spawnable one
    TestEqual( TEXT( "The world still holds the camera once the Sequencer is closed, when the camera of the shot was created while the settings ask for no spawnable actor" ), TestShot.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotCustomizationAssetsCreateAnimationCommandAddsAnAnimationToTheShotTest, "Odyssey.Epos.SequenceEditor.ShotCustomization.Assets.CreateAnimationCommandAddsAnAnimationToTheShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotCustomizationAssetsCreateAnimationCommandAddsAnAnimationToTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestCustomizationsAssetsShot TestShot;
    // The camera comes with its first animation actor
    if( !TestShot.ExecuteCreateCamera() || TestShot.GetAnimationBindings().Num() != 1 )
    {
        AddError( CustomizationsAssetsCameraNotCreatedMessage );
        return true;
    }

    const bool bExecuted = ExecuteCustomizationsAssetsCommand( TestShot.GetSequencer(), FEposSequenceEditorCommands::Get().CreateAnimationAtCurrentTime );
    TestShot.TestSequencer.Refresh();

    TestTrue( TEXT( "The command creating an animation is executed in a focused shot with a camera" ), bExecuted );
    TestEqual( TEXT( "The focused shot has 2 animation actors once the command creating an animation is executed" ), TestShot.GetAnimationBindings().Num(), 2 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
