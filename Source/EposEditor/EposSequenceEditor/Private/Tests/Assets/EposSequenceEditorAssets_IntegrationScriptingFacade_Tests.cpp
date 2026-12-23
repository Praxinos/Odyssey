// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Integration tests of the scenario "scripting facade": a Python or Blueprint user chains the calls of the Epos libraries and of the Epos subsystem
// on an opened storyboard: insert a board, focus it, insert a shot, create a camera, go to a frame, read back, copy and paste.
// Each test asserts that a call sees the effect of the call before it, not the value of one call alone.
//
// Modules crossed: EposSequenceEditor (UEposSequenceEditorBlueprintLibrary, UBoardSequenceEditorBlueprintLibrary, UShotSequenceEditorBlueprintLibrary,
// UEposSequenceEditorSubsystem, Board and Shot customizations, spawn register), EposTracksEditor (tools inserting the sequences, creating the camera,
// stepping to the next shot), EposTracks (board sections playing the sequences), EposSequence (helpers reading the camera of a shot) and EposNamingConvention.
//
// Links guarded:
// - insertion: the focus moved by the Epos library is the sequence the tool of the board library inserts into;
// - camera and time: the camera the tools create for the board library is a spawnable of the spawn register of the editor, which follows the time
//   the Epos library sets in displayed frames of the storyboard, through the two levels of sections inserted by the tools;
// - shot library: the tool of the shot library works on the shot focused by the Epos library, and the board above it then reads this camera;
// - read back: the frame the Epos library sets from the root is read back from the start of the section the tools inserted for the focused shot;
// - subsystem: the subsystem works on the Sequencer of the libraries, and follows the focus moved by the libraries between a copy and a paste.
//
// Tests of the kind Assets: the storyboard and every sequence, animation and camera the libraries create are real assets, created through the asset
// tools and the naming convention in the sandbox folder of the module (Saved/Automation/Tmp/EposSequenceEditorTests), emptied at the start and
// deleted at the end of each test. No lighter kind fits: the insertion and the camera creation of the libraries always create assets.

#include "CineCameraActor.h"
#include "Containers/Array.h"
#include "Containers/ArrayView.h"
#include "Containers/UnrealString.h"
#include "Editor.h"
#include "GenericPlatform/GenericPlatformApplicationMisc.h"
#include "HAL/IConsoleManager.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameTime.h"
#include "MovieScene.h"
#include "MovieSceneFolder.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneSequencePlayer.h"
#include "MovieSceneTimeUnit.h"
#include "Sections/MovieSceneSubSection.h"
#include "SequencerUtilities.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "UObject/NameTypes.h"
#include "UObject/UObjectGlobals.h"

#include "Board/BoardSequence.h"
#include "EposSequenceEditorBlueprintLibrary.h"
#include "EposSequenceEditorSubsystem.h"
#include "EposSequenceHelpers.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorIntegrationTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-055: two Sequencers opened on boards at the same time;
// - EPOS-BUG-065: an insertion with an end frame before its start frame;
// - EPOS-BUG-080: the list of the created Sequencers kept by the subsystem, which is never pruned;
// - EPOS-BUG-257: the transform given to the created camera, which depends on a setting of the Sequencer;
// - EPOS-BUG-261: a step to the next shot when the next section plays a board, or no sequence;
// - EPOS-BUG-262: an insertion while the focused sequence is a shot;
// - EPOS-BUG-351, EPOS-BUG-356: the functions of the board library taking a section while the focused sequence is not the board owning it;
// - EPOS-BUG-364, EPOS-BUG-369: the time code of the positions read back;
// - EPOS-BUG-365, EPOS-BUG-370, EPOS-BUG-374, EPOS-BUG-381: the positions given in ticks with another type than a frame;
// - EPOS-BUG-368, EPOS-BUG-373: the Sequencer kept by an editor closed by the library;
// - EPOS-BUG-397: the texts of the objects and of the tracks returned by the copy of folders;
// - EPOS-BUG-404: a paste called with an empty text, which pastes the clipboard.
// Not tested either:
// - UEposSequenceEditorBlueprintLibrary::OpenEposSequence and UBoardSequenceEditorBlueprintLibrary::ImportImageSequence: they open the editor through
//   UAssetEditorSubsystem::OpenEditorForAsset, which writes the recent assets of the user. The storyboard is opened by the fixture;
// - the copy and paste of sections, tracks and bindings of the subsystem between two shots: what the engine pastes for a board section or a spawnable
//   binding is not known without running it;
// - the view of the level viewport driven by the created camera: nothing is rendered (the tests run with -nullrhi).

// Every frame below is a displayed frame: 1 displayed frame = 1000 ticks. The storyboard built by the fixture:
//
//   Root:        [0, 48) Boards[0]                      [48, 96) Boards[1]
//   Boards[0]:   [0, 24) Shots[0]    [24, 48) Shots[1]
//   Boards[1]:   [0, 24) Shots[2]    [24, 48) Shots[3]
//
// so Shots[1] is played over the frames [24, 48) of the storyboard, Shots[2] over [48, 72) and Shots[3] over [72, 96).

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Create the storyboard of a test, open it in a Sequencer and fill it with 2 boards of 2 shots of 24 frames.
 *
 * @return  Whether the storyboard is built, and its Sequencer is the one the Epos libraries work on.
 */
static bool
BuildIntegrationScriptingFacadeStoryboard( FTestIntegrationStoryboard& Storyboard )
{
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        return false;
    }

    return Storyboard.Boards.Num() == 2 && Storyboard.Shots.Num() == 4 && UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().Get() == Storyboard.GetSequencer();
}

/**
 * Focus Shots[ShotIndex] like a script does: its board is focused, then the Epos library focuses the section of the shot.
 *
 * @return  Whether the shot is now the focused shot of the shot library.
 */
static bool
FocusIntegrationScriptingFacadeShot( FTestIntegrationStoryboard& Storyboard, int32 ShotIndex )
{
    if( !Storyboard.FocusBoard( Storyboard.GetBoardIndexOfShot( ShotIndex ) ) )
    {
        return false;
    }

    UEposSequenceEditorBlueprintLibrary::FocusEposSequence( Storyboard.ShotSections[ShotIndex] );
    Storyboard.GetSequencer()->ForceEvaluate();

    return UShotSequenceEditorBlueprintLibrary::GetFocusedShotSequence() == Storyboard.Shots[ShotIndex];
}

/** Move the time to a displayed frame of the storyboard, counted from its start, with the Epos library. */
static void
SetIntegrationScriptingFacadeStoryboardFrame( int32 Frame )
{
    FMovieSceneSequencePlaybackParams Position;
    Position.PositionType = EMovieScenePositionType::Frame;
    Position.Frame = FFrameTime( FFrameNumber( Frame ) );

    UEposSequenceEditorBlueprintLibrary::SetGlobalPosition( Position, EMovieSceneTimeUnit::DisplayRate );
}

/** Return whether the shot played by ShotSections[ShotIndex] has a camera, read from its board, which must be the focused sequence. */
static bool
HasIntegrationScriptingFacadeCamera( const FTestIntegrationStoryboard& Storyboard, int32 ShotIndex )
{
    ISequencer* Sequencer = Storyboard.GetSequencer();

    return BoardSequenceHelpers::GetCameraBinding( *Sequencer, *Storyboard.ShotSections[ShotIndex], Sequencer->GetFocusedTemplateID() ).IsValid();
}

/**
 * Create a spawnable camera with its animation in Shots[ShotIndex] with the board library, from the board playing the shot.
 * The cameras are created at the view of the test level viewport client of the fixture. The root board is focused when it returns.
 *
 * @return  Whether the shot now has a camera.
 */
static bool
CreateIntegrationScriptingFacadeCamera( FTestIntegrationStoryboard& Storyboard, int32 ShotIndex )
{
    if( !Storyboard.FocusBoard( Storyboard.GetBoardIndexOfShot( ShotIndex ) ) )
    {
        return false;
    }

    if( !Storyboard.Viewport.IsValid() )
    {
        Storyboard.Viewport = MakeUnique<FTestLevelViewportClient>();
    }

    UBoardSequenceEditorBlueprintLibrary::CreateCameraWithAnimation( Storyboard.ShotSections[ShotIndex], /* iSpawnable */ true );
    Storyboard.Refresh();

    const bool bHasCamera = HasIntegrationScriptingFacadeCamera( Storyboard, ShotIndex );
    Storyboard.FocusRoot();

    return bHasCamera;
}

/** Return the number of cameras spawned in the world of the editor since the storyboard of the test was created. */
static int32
CountIntegrationScriptingFacadeSpawnedCameras( const FTestIntegrationStoryboard& Storyboard )
{
    return Storyboard.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num();
}

/**
 * Add a folder to the root folders of a sequence.
 *
 * @param Sequence      The sequence receiving the folder.
 * @param FolderName    The name of the folder.
 */
static UMovieSceneFolder*
AddIntegrationScriptingFacadeRootFolder( UMovieSceneSequence* Sequence, FName FolderName )
{
    UMovieScene* MovieScene = Sequence->GetMovieScene();
    UMovieSceneFolder* Folder = NewObject<UMovieSceneFolder>( MovieScene, NAME_None, RF_Transactional );
    Folder->SetFolderName( FolderName );
    MovieScene->AddRootFolder( Folder );

    return Folder;
}

/**
 * Makes the clipboard functions of the engine work on the clipboard kept inside the process (console variable Platform.UseInProcessClipboard)
 * while it exists, and empties that clipboard: the clipboard of the system is neither read nor written by the copy functions of the subsystem.
 *
 * The console variable and the text of the in-process clipboard are given back on destruction.
 * It is the copy, for this file, of the fixture of Tests/Core/EposSequenceEditorCore_Subsystem_Tests.cpp.
 * Limits: a test which really copies must check IsIsolated() first.
 */
struct FTestIntegrationScriptingFacadeClipboard
{
    FTestIntegrationScriptingFacadeClipboard()
    {
        bWasInProcess = FGenericPlatformApplicationMisc::IsUsingInProcessClipboard();
        ConsoleVariable = IConsoleManager::Get().FindConsoleVariable( TEXT( "Platform.UseInProcessClipboard" ) );
        if( !bWasInProcess && ConsoleVariable )
        {
            ConsoleVariable->Set( true, ECVF_SetByCode );
        }

        FGenericPlatformApplicationMisc::InProcessClipboardPaste( PreviousText );
        FGenericPlatformApplicationMisc::InProcessClipboardCopy( TEXT( "" ) );
    }

    ~FTestIntegrationScriptingFacadeClipboard()
    {
        FGenericPlatformApplicationMisc::InProcessClipboardCopy( *PreviousText );

        if( !bWasInProcess && ConsoleVariable )
        {
            ConsoleVariable->Set( false, ECVF_SetByCode );
        }
    }

    FTestIntegrationScriptingFacadeClipboard( const FTestIntegrationScriptingFacadeClipboard& ) = delete;
    FTestIntegrationScriptingFacadeClipboard& operator=( const FTestIntegrationScriptingFacadeClipboard& ) = delete;

    /** Return whether the clipboard functions of the engine work on the in-process clipboard, so not on the one of the system. */
    bool IsIsolated() const
    {
        return FGenericPlatformApplicationMisc::IsUsingInProcessClipboard();
    }

private:
    /** The console variable choosing the in-process clipboard; null when the engine has none. */
    IConsoleVariable* ConsoleVariable = nullptr;

    /** Whether the in-process clipboard was already used when the fixture was created. */
    bool bWasInProcess = false;

    /** The text of the in-process clipboard when the fixture was created. */
    FString PreviousText;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Insertion
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationScriptingFacadeAssetsShotInsertedAfterTheFocusOfAnInsertedBoardIsPlayedByThatBoardTest, "Odyssey.Epos.Integration.ScriptingFacade.Assets.ShotInsertedAfterTheFocusOfAnInsertedBoardIsPlayedByThatBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationScriptingFacadeAssetsShotInsertedAfterTheFocusOfAnInsertedBoardIsPlayedByThatBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The chain of a script, with the refresh and the evaluation the fixture does between the same steps made with the tools
    UMovieSceneSubSection* BoardSection = UBoardSequenceEditorBlueprintLibrary::InsertBoardSequence( 0, 48 );
    if( !BoardSection )
    {
        AddError( TEXT( "No board is inserted in the opened storyboard by the board library: the test cannot run" ) );
        return true;
    }
    Storyboard.Refresh();

    UEposSequenceEditorBlueprintLibrary::FocusEposSequence( BoardSection );
    Storyboard.GetSequencer()->ForceEvaluate();
    if( UBoardSequenceEditorBlueprintLibrary::GetFocusedBoardSequence() != BoardSection->GetSequence() )
    {
        AddError( TEXT( "The inserted board is not the focused board of the board library once the Epos library focused its section: the test cannot run" ) );
        return true;
    }

    const UMovieSceneSubSection* ShotSection = UBoardSequenceEditorBlueprintLibrary::InsertShotSequence( 0, 24 );

    if( TestNotNull( TEXT( "A section is inserted by the board library while the inserted board is focused" ), ShotSection ) )
    {
        TestTrue( TEXT( "The shot inserted once the Epos library focused the inserted board is played by a section of that board, not of the storyboard" ), ShotSection->GetTypedOuter<UMovieSceneSequence>() == BoardSection->GetSequence() );
    }

    return true;
}

//---
// Camera and time
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationScriptingFacadeAssetsCameraCreatedInAShotLeavesTheWorldWhenTheTimeGoesToAnotherShotTest, "Odyssey.Epos.Integration.ScriptingFacade.Assets.CameraCreatedInAShotLeavesTheWorldWhenTheTimeGoesToAnotherShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationScriptingFacadeAssetsCameraCreatedInAShotLeavesTheWorldWhenTheTimeGoesToAnotherShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !BuildIntegrationScriptingFacadeStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The second shot of the first board, played over the frames [24, 48) of the storyboard, is the only shot with a camera
    if( !CreateIntegrationScriptingFacadeCamera( Storyboard, 1 ) )
    {
        AddError( TEXT( "No camera is created in the second shot of the storyboard by the board library: the test cannot run" ) );
        return true;
    }
    SetIntegrationScriptingFacadeStoryboardFrame( 30 );
    if( CountIntegrationScriptingFacadeSpawnedCameras( Storyboard ) != 1 )
    {
        AddError( TEXT( "The world does not hold exactly 1 spawned camera while the time is inside the shot of the created camera: the test cannot run" ) );
        return true;
    }

    // The frame 60 of the storyboard is inside the first shot of the second board, which has no camera
    SetIntegrationScriptingFacadeStoryboardFrame( 60 );

    TestEqual( TEXT( "The world holds no spawned camera once the Epos library moved the time to the frame 60 of the storyboard, inside a shot without camera" ), CountIntegrationScriptingFacadeSpawnedCameras( Storyboard ), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationScriptingFacadeAssetsCameraCreatedInAShotIsSpawnedWhenTheTimeGoesBackToItsShotTest, "Odyssey.Epos.Integration.ScriptingFacade.Assets.CameraCreatedInAShotIsSpawnedWhenTheTimeGoesBackToItsShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationScriptingFacadeAssetsCameraCreatedInAShotIsSpawnedWhenTheTimeGoesBackToItsShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !BuildIntegrationScriptingFacadeStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The second shot of the first board, played over the frames [24, 48) of the storyboard, is the only shot with a camera
    if( !CreateIntegrationScriptingFacadeCamera( Storyboard, 1 ) )
    {
        AddError( TEXT( "No camera is created in the second shot of the storyboard by the board library: the test cannot run" ) );
        return true;
    }
    SetIntegrationScriptingFacadeStoryboardFrame( 60 );
    if( CountIntegrationScriptingFacadeSpawnedCameras( Storyboard ) != 0 )
    {
        AddError( TEXT( "The world still holds a spawned camera while the time is inside a shot without camera: the test cannot run" ) );
        return true;
    }

    // The frame 30 of the storyboard is the frame 6 of the shot of the camera. Taken as 30 ticks, it would be the frame 0, inside the first shot
    SetIntegrationScriptingFacadeStoryboardFrame( 30 );

    TestEqual( TEXT( "The world holds 1 spawned camera once the Epos library moved the time back to the frame 30 of the storyboard, inside the shot of the created camera" ), CountIntegrationScriptingFacadeSpawnedCameras( Storyboard ), 1 );

    return true;
}

//---
// Shot library
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationScriptingFacadeAssetsCameraCreatedByTheShotLibraryIsTheCameraOfTheFocusedShotTest, "Odyssey.Epos.Integration.ScriptingFacade.Assets.CameraCreatedByTheShotLibraryIsTheCameraOfTheFocusedShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationScriptingFacadeAssetsCameraCreatedByTheShotLibraryIsTheCameraOfTheFocusedShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !BuildIntegrationScriptingFacadeStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The tools create the camera at the view of the current level viewport client
    Storyboard.Viewport = MakeUnique<FTestLevelViewportClient>();

    // The last shot: the second one of the second board
    if( !FocusIntegrationScriptingFacadeShot( Storyboard, 3 ) )
    {
        AddError( TEXT( "The last shot of the storyboard is not the focused shot of the shot library once the Epos library focused its section: the test cannot run" ) );
        return true;
    }

    UShotSequenceEditorBlueprintLibrary::CreateCameraWithAnimation( /* iSpawnable */ true );
    Storyboard.Refresh();

    // Read from the board playing the shot, like the board library and the board sections do
    if( !Storyboard.FocusBoard( 1 ) )
    {
        AddError( TEXT( "The second board of the storyboard is not focused again: the camera of its shots cannot be read" ) );
        return true;
    }
    TestTrue( TEXT( "The shot focused by the Epos library has a camera, for its board, once the shot library created a camera" ), HasIntegrationScriptingFacadeCamera( Storyboard, 3 ) );
    TestFalse( TEXT( "The other shot of the same board, which was not focused, has no camera once the shot library created a camera" ), HasIntegrationScriptingFacadeCamera( Storyboard, 2 ) );

    return true;
}

//---
// Read back
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationScriptingFacadeAssetsFrameOfTheStoryboardIsReadBackAsTheFrameOfTheFocusedShotTest, "Odyssey.Epos.Integration.ScriptingFacade.Assets.FrameOfTheStoryboardIsReadBackAsTheFrameOfTheFocusedShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationScriptingFacadeAssetsFrameOfTheStoryboardIsReadBackAsTheFrameOfTheFocusedShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !BuildIntegrationScriptingFacadeStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The last shot: the second one of the second board, played over the frames [72, 96) of the storyboard
    if( !FocusIntegrationScriptingFacadeShot( Storyboard, 3 ) )
    {
        AddError( TEXT( "The last shot of the storyboard is not the focused shot of the shot library once the Epos library focused its section: the test cannot run" ) );
        return true;
    }

    SetIntegrationScriptingFacadeStoryboardFrame( 80 );
    const FMovieSceneSequencePlaybackParams LocalPosition = UEposSequenceEditorBlueprintLibrary::GetLocalPosition( EMovieSceneTimeUnit::DisplayRate );

    // The second board starts at the frame 48 of the storyboard, and the shot at the frame 24 of its board: 80 - 48 - 24 = 8
    TestEqual( TEXT( "The frame 80 of the storyboard is read back as the frame 8 of the focused shot, whose section starts at the frame 72 of the storyboard" ), LocalPosition.Frame.FrameNumber.Value, 8 );

    return true;
}

//---
// Subsystem
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationScriptingFacadeAssetsFolderCopiedInAShotIsPastedInTheShotReachedByAStepTest, "Odyssey.Epos.Integration.ScriptingFacade.Assets.FolderCopiedInAShotIsPastedInTheShotReachedByAStep", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationScriptingFacadeAssetsFolderCopiedInAShotIsPastedInTheShotReachedByAStepTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    FTestIntegrationScriptingFacadeClipboard Clipboard;
    if( !BuildIntegrationScriptingFacadeStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( !Clipboard.IsIsolated() )
    {
        AddError( TEXT( "The in-process clipboard of the engine is not in use: the test, which would write the clipboard of the system, cannot run" ) );
        return true;
    }
    UEposSequenceEditorSubsystem* Subsystem = GEditor->GetEditorSubsystem<UEposSequenceEditorSubsystem>();
    if( !Subsystem || Storyboard.Shots[1]->GetMovieScene()->GetRootFolders().Num() != 0 )
    {
        AddError( TEXT( "The editor has no Epos subsystem, or the second shot of the storyboard already has a folder: the test cannot run" ) );
        return true;
    }

    // The first shot of the first board holds the folder to copy, and is focused: the subsystem only copies the folders of the focused sequence
    TArray<UMovieSceneFolder*> CopiedFolders;
    CopiedFolders.Add( AddIntegrationScriptingFacadeRootFolder( Storyboard.Shots[0], TEXT( "Storyboard" ) ) );
    if( !FocusIntegrationScriptingFacadeShot( Storyboard, 0 ) )
    {
        AddError( TEXT( "The first shot of the storyboard is not the focused shot of the shot library once the Epos library focused its section: the test cannot run" ) );
        return true;
    }
    FString FoldersText;
    FString ObjectsText;
    FString TracksText;
    Subsystem->CopyFolders( CopiedFolders, FoldersText, ObjectsText, TracksText );
    if( FoldersText.IsEmpty() )
    {
        AddError( TEXT( "The copy of the folder of the focused shot gave no text: nothing can be pasted" ) );
        return true;
    }

    // The chain of a script: step to the next shot, then paste in the shot the shot library now gives as the focused one
    UShotSequenceEditorBlueprintLibrary::StepToNextShot();
    TArray<UMovieSceneFolder*> PastedFolders;
    Subsystem->PasteFolders( FoldersText, FMovieScenePasteFoldersParams( UShotSequenceEditorBlueprintLibrary::GetFocusedShotSequence() ), PastedFolders );

    const TArrayView<UMovieSceneFolder* const> NextShotRootFolders = Storyboard.Shots[1]->GetMovieScene()->GetRootFolders();
    if( TestEqual( TEXT( "The second shot of the first board, which had no folder, has 1 root folder once the folder copied in the first shot is pasted after a step to the next shot" ), NextShotRootFolders.Num(), 1 ) )
    {
        TestEqual( TEXT( "The folder pasted in the shot reached by the step has the name of the folder copied in the first shot" ), NextShotRootFolders[0]->GetFolderName(), FName( TEXT( "Storyboard" ) ) );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
