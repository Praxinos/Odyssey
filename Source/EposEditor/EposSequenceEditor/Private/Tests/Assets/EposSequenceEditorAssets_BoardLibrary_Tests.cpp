// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the functions of the Blueprint library of the boards (UBoardSequenceEditorBlueprintLibrary, Private/EposSequenceEditorBlueprintLibrary.h)
// which create assets: CreateRootBoardSequence, InsertBoardSequence, InsertShotSequence, CloneSection, CreateTake, CreateCameraWithAnimation,
// CreateAnimation and ImportImageSequence.
//
// Tests of the kind Assets: these functions create real assets (boards, shots, animations) through the asset tools and the naming convention,
// in the folder they are given or next to the root sequence. The root sequence is then a real board asset of the sandbox folder of the module
// (Saved/Automation/Tmp/EposSequenceEditorTests), emptied at the start and deleted at the end of each test, so that the created assets land in it
// and are deleted with it. The import refused for options without folder creates no asset, but is tested here too:
// if the refusal is lost, the board the library then creates lands in the sandbox folder.
//
// Only what the library adds to the tools is tested: the displayed frames converted to ticks, the take returned by value, the arguments given
// to the tools. The tools themselves are tested in the module EposTracksEditor (Tests/Assets/EposTracksEditorAssets_Tools*_Tests.cpp).
// The refusals of these functions without Sequencer or without section are tested in Tests/Core/EposSequenceEditorCore_BoardLibrary_Tests.cpp.
//
// The tests cloning a section or creating a take are skipped when revision control is enabled in the editor (run them with -SCCProvider=None):
// the asset tools then save the duplicated asset by themselves and ask the provider to add its file,
// a pending change in the workspace of the user which the sandbox does not revert.

#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "Editor.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "ISourceControlModule.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "Sections/MovieSceneSubSection.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Templates/Casts.h"
#include "Templates/UniquePtr.h"
#include "UObject/Package.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "EposSequenceEditorBlueprintLibrary.h"
#include "EposSequenceHelpers.h"
#include "Import/ImportImageSequenceSettings.h"
#include "OdysseyAnimation.h"
#include "SequenceNameElements.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorAssetTestUtils.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-029, EPOS-BUG-065: InsertBoardSequence / InsertShotSequence with an end frame equal to or before the start frame;
// - EPOS-BUG-038: the take index of a take created when the section already holds several takes;
// - EPOS-BUG-055: two Sequencers opened on boards (or on shots) at the same time;
// - EPOS-BUG-066: ImportImageSequence when the editor of the created board is not opened, which leaves the created board behind;
// - EPOS-BUG-109: ImportImageSequence with a folder where no file matches the pattern;
// - EPOS-BUG-259: the clone of a section which does not belong to the focused board;
// - EPOS-BUG-262: an insertion while the focused sequence is a shot.
// Not tested either:
// - ImportImageSequence with valid options: it opens the real editor of the created board through the asset editor subsystem,
//   then the converter creates animation assets from the images, which needs the rendering (the tests run with -nullrhi);
// - the start frame of InsertBoardSequence / InsertShotSequence other than 0: where the tool puts a section asked inside or after
//   the sections of the board belongs to the tool; the conversion of the frames is shown by the end frame;
// - the shot duplicated by CloneSection in a new asset: it is what the tool does, tested in the module EposTracksEditor
//   (Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionDuplicatesTheShotInANewAsset);
// - CreateCameraWithAnimation and CreateAnimation with actors which are not spawnable: the possessable actors created under a board
//   are not proven to work without a window;
// - the history of the actors selected by the user (ShotSequenceTools, protected): the tools creating a camera and an animation add their actors to it,
//   and this module has no access to give it back.

// Every frame below is a displayed frame of the root board of the test: 1 displayed frame = 1000 ticks.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Skip a test cloning a section or creating a take when revision control is enabled in the editor, with a warning saying so.
 *
 * IAssetTools::DuplicateAsset, called by the tools, then saves the created asset by itself and asks the revision control provider
 * to add its file: a pending change in the workspace of the user, which the sandbox does not revert.
 * Call it before anything is created.
 *
 * @param Test  The running test, which receives the warning.
 * @return      true if the test must return at once.
 */
static bool
SkipBoardLibraryAssetsTestUnderRevisionControl( FAutomationTestBase& Test )
{
    if( !ISourceControlModule::Get().IsEnabled() )
    {
        return false;
    }

    Test.AddWarning( TEXT( "SKIPPED: revision control is enabled in this editor: IAssetTools::DuplicateAsset would save the duplicated shot and add it to revision control. Run the tests with -SCCProvider=None" ) );

    return true;
}

/** What the storyboard of a test of the kind Assets of the library of the boards holds. */
enum class ETestBoardLibraryAssetsContent
{
    /** The root board holds no section. */
    EmptyRoot,
    /** The root board holds one section, over the frames 0 to 48, playing a shot asset of 48 frames without any track. */
    RootWithShot,
    /** Like RootWithShot, with a test level viewport client: the tools creating a camera read its view. */
    RootWithShotAndViewport,
};

/**
 * The storyboard of the tests of the kind Assets of the library of the boards: the root board of the sandbox, saved,
 * opened in a Sequencer (the one of the Epos libraries), with the time on its frame 0.
 *
 * The settings read by the tools get known values: new sequences of 24000 ticks per second displayed at 24 frames per second, like the root board,
 * and the naming convention of the tests. The name elements of the shot are the ones of a first shot named by this naming convention:
 * shot index 8, take index 3.
 */
struct FTestBoardLibraryAssetsStoryboard
{
    explicit FTestBoardLibraryAssetsStoryboard( ETestBoardLibraryAssetsContent Content )
        : bHasShot( Content != ETestBoardLibraryAssetsContent::EmptyRoot )
    {
        Storyboard.CreateRoot();

        if( bHasShot )
        {
            Shot = Storyboard.CreateShot( TEXT( "Shot" ), 48 );
            Shot->NameElements.Index = 8;
            Shot->NameElements.TakeIndex = 3;

            ShotSection = Cast<UMovieSceneCinematicBoardSection>( FTestStoryboardSandbox::AddSection( Storyboard.Root, Shot, 0, 48 ) );
            if( !ShotSection )
            {
                return;
            }
        }

        if( Content == ETestBoardLibraryAssetsContent::RootWithShotAndViewport )
        {
            Viewport = MakeUnique<FTestLevelViewportClient>();
        }

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Storyboard.Root );
        TestSequencer->GoToFrame( 0 );
    }

    FTestBoardLibraryAssetsStoryboard( const FTestBoardLibraryAssetsStoryboard& ) = delete;
    FTestBoardLibraryAssetsStoryboard& operator=( const FTestBoardLibraryAssetsStoryboard& ) = delete;

    /** Return the message of the error raised when the storyboard of a test is not built. */
    static const TCHAR* GetNotBuiltMessage()
    {
        return TEXT( "The root board of the test storyboard, with its section when it has one, is not opened in the Sequencer of the Epos libraries: the test cannot run" );
    }

    /** Return whether the section is created when one is asked, and the Sequencer of the Epos libraries is opened with the root board focused. */
    bool IsBuilt() const
    {
        if( bHasShot && !ShotSection )
        {
            return false;
        }

        if( !TestSequencer.IsValid() || !TestSequencer->Sequencer.IsValid() )
        {
            return false;
        }

        return TestSequencer->Sequencer->GetFocusedMovieSceneSequence() == Storyboard.Root
            && UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer() == TestSequencer->Sequencer;
    }

    /** Return the Sequencer playing the root board, as the tools take it. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer->Sequencer.Get();
    }

    /** Return the Sequencer as the player the helpers of the sequences take. */
    IMovieScenePlayer& GetPlayer() const
    {
        return TestSequencer->GetPlayer();
    }

    /** Return the number of animation assets known by the asset registry in the folder of the test. */
    int32 CountAnimationAssets() const
    {
        return Storyboard.FindAssets( UOdysseyAnimation::StaticClass() ).Num();
    }

    /** Return the number of animation bindings of the shot of the section. */
    int32 CountAnimationBindings() const
    {
        return BoardSequenceHelpers::GetAnimationBindings( GetPlayer(), *ShotSection, MovieSceneSequenceID::Root ).Num();
    }

    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FTestEditorWorldScope WorldScope;

    /** The test level viewport client, or null when the content of the storyboard asks for none. */
    TUniquePtr<FTestLevelViewportClient> Viewport;

    /** The shot asset of 48 frames the section plays, or null when the root board is empty. */
    UShotSequence* Shot = nullptr;

    /** The section of the root board playing Shot: [0, 48), or null when the root board is empty or the section is not created. */
    UMovieSceneCinematicBoardSection* ShotSection = nullptr;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;

private:
    /** Whether the root board is asked with a section playing a shot. */
    bool bHasShot;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// CreateRootBoardSequence
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryAssetsCreateRootBoardSequenceCreatesTheBoardAtTheGivenPathTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.Assets.CreateRootBoardSequenceCreatesTheBoardAtTheGivenPath", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryAssetsCreateRootBoardSequenceCreatesTheBoardAtTheGivenPathTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;

    const UBoardSequence* Board = UBoardSequenceEditorBlueprintLibrary::CreateRootBoardSequence( Storyboard.GetFolder(), TEXT( "TestRootBoard" ) );

    if( TestNotNull( TEXT( "A root board is created in the folder of the test" ), Board ) )
    {
        TestEqual( TEXT( "The package of the new root board has the given name in the given folder" ), Board->GetPackage()->GetName(), FString( TEXT( "/Automation/EposSequenceEditorTests/TestRootBoard" ) ) );
        TestTrue( TEXT( "The new root board is known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( Board ) );
    }

    return true;
}

//---
// InsertShotSequence, InsertBoardSequence
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryAssetsInsertShotSequenceCoversTheDisplayedFramesTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.Assets.InsertShotSequenceInsertsSectionOverTheGivenDisplayedFrames", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryAssetsInsertShotSequenceCoversTheDisplayedFramesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryAssetsStoryboard TestStoryboard( ETestBoardLibraryAssetsContent::EmptyRoot );
    if( !TestStoryboard.IsBuilt() )
    {
        AddError( FTestBoardLibraryAssetsStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The frames are displayed frames: the end frame 48 is 48000 ticks, and the duration given to the tool is the 48 frames between them
    const UMovieSceneSubSection* ShotSection = UBoardSequenceEditorBlueprintLibrary::InsertShotSequence( 0, 48 );

    if( TestNotNull( TEXT( "A section is inserted in the empty root board" ), ShotSection ) )
    {
        TestTrue( TEXT( "The section inserted from the displayed frame 0 to the displayed frame 48 covers the frames [0, 48)" ), ShotSection->GetTrueRange() == FramesToRange( 0, 48 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryAssetsInsertShotSequenceInsertsAShotTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.Assets.InsertShotSequenceInsertsSectionPlayingNewShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryAssetsInsertShotSequenceInsertsAShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryAssetsStoryboard TestStoryboard( ETestBoardLibraryAssetsContent::EmptyRoot );
    if( !TestStoryboard.IsBuilt() )
    {
        AddError( FTestBoardLibraryAssetsStoryboard::GetNotBuiltMessage() );
        return true;
    }

    const UMovieSceneSubSection* ShotSection = UBoardSequenceEditorBlueprintLibrary::InsertShotSequence( 0, 48 );

    if( TestNotNull( TEXT( "A section is inserted in the empty root board" ), ShotSection ) )
    {
        const UMovieSceneSequence* InsertedSequence = ShotSection->GetSequence();
        TestNotNull( TEXT( "The section inserted by the insertion of a shot plays a shot" ), Cast<UShotSequence>( InsertedSequence ) );
        TestTrue( TEXT( "The asset of the inserted shot is in the folder of the test" ), TestStoryboard.Storyboard.IsInFolder( InsertedSequence ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryAssetsInsertBoardSequenceInsertsABoardTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.Assets.InsertBoardSequenceInsertsSectionPlayingNewBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryAssetsInsertBoardSequenceInsertsABoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryAssetsStoryboard TestStoryboard( ETestBoardLibraryAssetsContent::EmptyRoot );
    if( !TestStoryboard.IsBuilt() )
    {
        AddError( FTestBoardLibraryAssetsStoryboard::GetNotBuiltMessage() );
        return true;
    }

    const UMovieSceneSubSection* BoardSection = UBoardSequenceEditorBlueprintLibrary::InsertBoardSequence( 0, 48 );

    if( TestNotNull( TEXT( "A section is inserted in the empty root board" ), BoardSection ) )
    {
        const UMovieSceneSequence* InsertedSequence = BoardSection->GetSequence();
        TestNotNull( TEXT( "The section inserted by the insertion of a board plays a board" ), Cast<UBoardSequence>( InsertedSequence ) );
        TestTrue( TEXT( "The inserted board is not the root board" ), InsertedSequence != TestStoryboard.Storyboard.Root );
        TestTrue( TEXT( "The asset of the inserted board is in the folder of the test" ), TestStoryboard.Storyboard.IsInFolder( InsertedSequence ) );
    }

    return true;
}

//---
// CloneSection
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryAssetsCloneSectionClonesAtTheDisplayedFrameTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.Assets.CloneSectionPutsTheCloneAtTheGivenDisplayedFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryAssetsCloneSectionClonesAtTheDisplayedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipBoardLibraryAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestBoardLibraryAssetsStoryboard TestStoryboard( ETestBoardLibraryAssetsContent::EmptyRoot );
    if( !TestStoryboard.IsBuilt() )
    {
        AddError( FTestBoardLibraryAssetsStoryboard::GetNotBuiltMessage() );
        return true;
    }
    // The section to clone is inserted by the tool, like the tests of the tool do: an empty shot over the frames [0, 48)
    UMovieSceneSubSection* ShotSection = CinematicBoardTrackTools::InsertShot( TestStoryboard.GetSequencer(), FrameToTick( 0 ), FramesToTicks( 48 ) );
    if( !ShotSection || ShotSection->GetTrueRange() != FramesToRange( 0, 48 ) )
    {
        AddError( TEXT( "The section to clone is not inserted over the frames [0, 48) of the root board: the test cannot run" ) );
        return true;
    }
    TestStoryboard.TestSequencer->Refresh();

    // The frame is a displayed frame: 60, which is 60000 ticks, after the section to clone: the clone follows it, from the frame 48.
    // Taken as 60 ticks, it would be at the start of the section to clone
    const UMovieSceneSubSection* ClonedSection = UBoardSequenceEditorBlueprintLibrary::CloneSection( ShotSection, 60 );

    if( TestNotNull( TEXT( "A section is returned by the clone of a section playing a shot" ), ClonedSection ) )
    {
        TestTrue( TEXT( "The clone of a section of 48 frames, asked at the displayed frame 60 after it, covers the frames [48, 96)" ), ClonedSection->GetTrueRange() == FramesToRange( 48, 96 ) );
        TestTrue( TEXT( "The section to clone still covers the frames [0, 48)" ), ShotSection->GetTrueRange() == FramesToRange( 0, 48 ) );
    }

    return true;
}

//---
// CreateTake
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryAssetsCreateTakeReturnsTheTakeTheSectionPlaysTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.Assets.CreateTakeReturnsTheTakeOfTheNewShotTheSectionPlays", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryAssetsCreateTakeReturnsTheTakeTheSectionPlaysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipBoardLibraryAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestBoardLibraryAssetsStoryboard TestStoryboard( ETestBoardLibraryAssetsContent::RootWithShot );
    if( !TestStoryboard.IsBuilt() )
    {
        AddError( FTestBoardLibraryAssetsStoryboard::GetNotBuiltMessage() );
        return true;
    }

    const FBoardSectionTake CreatedTake = UBoardSequenceEditorBlueprintLibrary::CreateTake( TestStoryboard.ShotSection );

    const UMovieSceneSequence* TakeSequence = CreatedTake.GetSequence();
    if( TestNotNull( TEXT( "The take returned for a section playing a shot plays a shot" ), Cast<UShotSequence>( TakeSequence ) ) )
    {
        TestTrue( TEXT( "The shot of the returned take is not the shot the section played" ), TakeSequence != TestStoryboard.Shot );
        TestTrue( TEXT( "The section plays the shot of the returned take" ), TestStoryboard.ShotSection->GetSequence() == TakeSequence );
        TestTrue( TEXT( "The asset of the shot of the returned take is in the folder of the test" ), TestStoryboard.Storyboard.IsInFolder( TakeSequence ) );
    }

    return true;
}

//---
// CreateCameraWithAnimation, CreateAnimation
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryAssetsCreateCameraWithAnimationCreatesTheCameraTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.Assets.CreateCameraWithAnimationCreatesTheCameraOfTheShotOfTheSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryAssetsCreateCameraWithAnimationCreatesTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryAssetsStoryboard TestStoryboard( ETestBoardLibraryAssetsContent::RootWithShotAndViewport );
    if( !TestStoryboard.IsBuilt() )
    {
        AddError( FTestBoardLibraryAssetsStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( BoardSequenceHelpers::GetCameraBinding( TestStoryboard.GetPlayer(), *TestStoryboard.ShotSection, MovieSceneSequenceID::Root ).IsValid() )
    {
        AddError( TEXT( "The shot of the test storyboard already has a camera: the test cannot run" ) );
        return true;
    }

    UBoardSequenceEditorBlueprintLibrary::CreateCameraWithAnimation( TestStoryboard.ShotSection, true );
    TestStoryboard.TestSequencer->Refresh();

    const FGuid CameraBinding = BoardSequenceHelpers::GetCameraBinding( TestStoryboard.GetPlayer(), *TestStoryboard.ShotSection, MovieSceneSequenceID::Root );
    TestTrue( TEXT( "The shot of the section has a camera once a camera with an animation is created in the section" ), CameraBinding.IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryAssetsCreateCameraWithAnimationCreatesAnAnimationAssetTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.Assets.CreateCameraWithAnimationCreatesAnimationAssetForTheShotOfTheSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryAssetsCreateCameraWithAnimationCreatesAnAnimationAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryAssetsStoryboard TestStoryboard( ETestBoardLibraryAssetsContent::RootWithShotAndViewport );
    if( !TestStoryboard.IsBuilt() )
    {
        AddError( FTestBoardLibraryAssetsStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( TestStoryboard.CountAnimationAssets() != 0 || TestStoryboard.CountAnimationBindings() != 0 )
    {
        AddError( TEXT( "The folder of the test already holds an animation asset, or the shot of the test storyboard already has an animation: the test cannot run" ) );
        return true;
    }

    // The library gives no animation to the tool, which then creates the asset of the animation
    UBoardSequenceEditorBlueprintLibrary::CreateCameraWithAnimation( TestStoryboard.ShotSection, true );
    TestStoryboard.TestSequencer->Refresh();

    TestEqual( TEXT( "The shot of the section has 1 animation once a camera with an animation is created in the section" ), TestStoryboard.CountAnimationBindings(), 1 );
    TestEqual( TEXT( "The folder of the test holds 1 animation asset once a camera with an animation is created in the section" ), TestStoryboard.CountAnimationAssets(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryAssetsCreateAnimationAddsAnAnimationToTheShotTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.Assets.CreateAnimationAddsAnimationToTheShotOfTheSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryAssetsCreateAnimationAddsAnAnimationToTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryAssetsStoryboard TestStoryboard( ETestBoardLibraryAssetsContent::RootWithShotAndViewport );
    if( !TestStoryboard.IsBuilt() )
    {
        AddError( FTestBoardLibraryAssetsStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The camera and the first animation of the shot are created by the tool, like the tests of the tool do: an animation needs a camera
    FCameraArgs CameraArgs;
    CameraArgs.mSpawnable = true;
    FAnimationArgs AnimationArgs;
    AnimationArgs.mSpawnable = true;
    BoardSequenceTools::CreateCameraWithAnimation( TestStoryboard.GetSequencer(), *TestStoryboard.ShotSection, FrameToTick( 0 ), CameraArgs, AnimationArgs );
    TestStoryboard.TestSequencer->Refresh();
    if( TestStoryboard.CountAnimationBindings() != 1 || TestStoryboard.CountAnimationAssets() != 1 || TestStoryboard.GetSequencer()->GetFocusedMovieSceneSequence() != TestStoryboard.Storyboard.Root )
    {
        AddError( TEXT( "The camera of the shot of the test storyboard and its first animation, with its animation asset, are not created: the test cannot run" ) );
        return true;
    }

    UBoardSequenceEditorBlueprintLibrary::CreateAnimation( TestStoryboard.ShotSection, true );
    TestStoryboard.TestSequencer->Refresh();

    TestEqual( TEXT( "The shot of the section has 2 animations once an animation is created in the section" ), TestStoryboard.CountAnimationBindings(), 2 );
    TestEqual( TEXT( "The folder of the test holds 2 animation assets once an animation is created in the section" ), TestStoryboard.CountAnimationAssets(), 2 );

    return true;
}

//---
// ImportImageSequence
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryAssetsImportImageSequenceWithoutFolderCreatesNoBoardTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.Assets.ImportImageSequenceWithoutImageFolderCreatesNoBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryAssetsImportImageSequenceWithoutFolderCreatesNoBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;

    // The importer raises an error for options without folder of images: the library then creates nothing
    FImportImageSequenceOptions Options;
    Options.ImageSequencePath.Path = FString();
    Options.FilePattern = TEXT( "{shot}-{panel}-{duration}.png" );

    UBoardSequence* Board = UBoardSequenceEditorBlueprintLibrary::ImportImageSequence( Storyboard.GetFolder(), TEXT( "TestImportedBoard" ), Options );

    TestNull( TEXT( "No board is returned by the import of an image sequence without folder of images" ), Board );
    TestEqual( TEXT( "The folder of the test holds no board once an image sequence without folder of images is imported" ), Storyboard.FindAssets( UBoardSequence::StaticClass() ).Num(), 0 );

    // If the refusal is lost, the library opens the editor of the board it created: it is closed before the board is deleted
    if( Board )
    {
        GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->CloseAllEditorsForAsset( Board );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
