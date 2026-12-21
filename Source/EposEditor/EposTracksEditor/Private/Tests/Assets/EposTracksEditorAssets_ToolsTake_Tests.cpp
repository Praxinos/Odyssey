// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "Editor.h"
#include "Engine/Level.h"
#include "ISequencer.h"
#include "ISourceControlModule.h"
#include "LevelEditorSubsystem.h"
#include "Math/Range.h"
#include "Misc/FrameNumber.h"
#include "MovieScene.h"
#include "MovieSceneSequence.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "UObject/Package.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "SequenceNameElements.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorAssetTestUtils.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Tests of the take created for a section of a board (BoardSequenceTools::CreateTake, Private/Tools/EposSequenceTools_Take.cpp).
//
// Tests of the kind Assets: the tool duplicates the shot of the section as a real asset, through the asset tools, in the folder of the shot.
// The board and the shot are then real assets of the sandbox folder of the module (Saved/Automation/Tmp/EposTracksEditorTests),
// so that the asset of the take lands in it, can be saved, and is deleted with it.
// The refusal in a locked level creates no asset, but is tested here too: if the refusal is lost, the asset the tool then creates lands in the sandbox.
// The take switched without any asset (BoardSequenceTools::SwitchTake) is tested in Tests/Core/EposTracksEditorCore_ToolsTake_Tests.cpp.
//
// The tests creating a take are skipped when revision control is enabled in the editor (run them with -SCCProvider=None):
// the asset tools then save the duplicated asset by themselves and ask the provider to add its file,
// a pending change in the workspace of the user which the sandbox does not revert.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-038: the take index of a take created when the section already holds several takes (only the first created take is tested here);
// - EPOS-BUG-039, EPOS-BUG-146: a section which is not a board section, and the duplication of the shot which fails;
// - EPOS-BUG-138: the animations cloned for the take (the shot of these tests holds no camera, so nothing is cloned);
// - EPOS-BUG-193: a Sequencer opened on a board whose shot holds a timeline section without animation.
// Not tested either:
// - the camera, the animations and the notes cloned for the take: under a board, an animation holding a cell crashes the editor
//   run without rendering (see FTestSpawningSequencer), and the clone of an animation is such an animation;
// - the refusal while an animation of the shot is opened in an editor: telling the editor that an asset is opened
//   (UAssetEditorSubsystem::NotifyAssetOpened) changes the list of the recent assets of the user;
// - the section selected in the Sequencer once the take is created: the selection of a Sequencer without window is not verified.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * The storyboard of the tests of the created takes: the root board of the sandbox, saved, whose board track holds one section
 * over the frames 0 to 30, playing a shot asset of 30 frames without any track.
 *
 * The name elements of the shot are the ones of a first shot named by the naming convention of the tests
 * (see FTestNamingConventionSettings): shot index 8, take index 3.
 */
struct FAssetsToolsTakeTestStoryboard
{
    explicit FAssetsToolsTakeTestStoryboard( FTestStoryboardSandbox& Storyboard )
    {
        Storyboard.CreateRoot();

        Shot = Storyboard.CreateShot( TEXT( "Shot" ) );
        Shot->Resize( FramesToTicks( 30 ) );
        Shot->NameElements.Index = 8;
        Shot->NameElements.TakeIndex = 3;

        Section = Cast<UMovieSceneCinematicBoardSection>( FTestStoryboardSandbox::AddSection( Storyboard.Root, Shot, 0, 30 ) );
    }

    /** Return the message of the error raised when the storyboard of a test is not created. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "The section playing the shot of the test storyboard is not created: the test cannot run" );
    }

    /** Return true if the section playing the shot is created. */
    bool IsValid() const
    {
        return Section != nullptr;
    }

    /** The shot asset of 30 frames the section plays. */
    UShotSequence* Shot = nullptr;

    /** The section of the root board playing the shot, or null if it is not created. */
    UMovieSceneCinematicBoardSection* Section = nullptr;
};

/**
 * Skip a test creating a take when revision control is enabled in the editor, with a warning saying so.
 *
 * IAssetTools::DuplicateAsset, called by BoardSequenceTools::CreateTake, then saves the created asset by itself
 * and asks the revision control provider to add its file: a pending change in the workspace of the user, which the sandbox does not revert.
 * Call it before anything is created.
 *
 * @param Test The running test, which receives the warning.
 * @return true if the test must return at once.
 */
inline bool SkipAssetsToolsTakeTestUnderRevisionControl( FAutomationTestBase& Test )
{
    if( !ISourceControlModule::Get().IsEnabled() )
    {
        return false;
    }

    Test.AddWarning( TEXT( "SKIPPED: revision control is enabled in this editor: IAssetTools::DuplicateAsset would save the created take and add it to revision control. Run the tests with -SCCProvider=None" ) );

    return true;
}

/** Locks the current level of the editor, and gives it back its state on destruction. */
struct FAssetsToolsTakeLockedLevel
{
    FAssetsToolsTakeLockedLevel()
        : Level( GEditor->GetEditorSubsystem<ULevelEditorSubsystem>()->GetCurrentLevel() )
        , bWasLocked( Level && Level->bLocked )
    {
        if( Level )
        {
            Level->bLocked = true;
        }
    }

    ~FAssetsToolsTakeLockedLevel()
    {
        if( Level )
        {
            Level->bLocked = bWasLocked;
        }
    }

    FAssetsToolsTakeLockedLevel( const FAssetsToolsTakeLockedLevel& ) = delete;
    FAssetsToolsTakeLockedLevel& operator=( const FAssetsToolsTakeLockedLevel& ) = delete;

    /** The current level of the editor, or null if there is none. */
    ULevel* Level;

private:
    /** Whether the level was locked when the fixture was created. */
    bool bWasLocked;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreateTakeReturnsTakeOfNewShotTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.CreateTakeReturnsTakePlayingNewShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreateTakeReturnsTakeOfNewShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipAssetsToolsTakeTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FAssetsToolsTakeTestStoryboard TestStoryboard( Storyboard );
    if( !TestStoryboard.IsValid() )
    {
        AddError( FAssetsToolsTakeTestStoryboard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const FBoardSectionTake* Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *TestStoryboard.Section );

    if( TestNotNull( TEXT( "A take is returned for a section playing a shot" ), Take ) )
    {
        TestNotNull( TEXT( "The sequence of the created take is a shot" ), Cast<UShotSequence>( Take->GetSequence() ) );
        TestTrue( TEXT( "The sequence of the created take is not the shot the section played" ), Take->GetSequence() != TestStoryboard.Shot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreateTakeCreatesAssetNextToTheShotTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.CreateTakeCreatesItsAssetInTheFolderOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreateTakeCreatesAssetNextToTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipAssetsToolsTakeTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FAssetsToolsTakeTestStoryboard TestStoryboard( Storyboard );
    if( !TestStoryboard.IsValid() )
    {
        AddError( FAssetsToolsTakeTestStoryboard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const FBoardSectionTake* Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *TestStoryboard.Section );

    if( TestNotNull( TEXT( "A take is returned for a section playing a shot" ), Take ) )
    {
        const UMovieSceneSequence* TakeSequence = Take->GetSequence();
        TestEqual( TEXT( "The asset of the created take is in the folder of the shot" ), FTestStoryboardSandbox::GetFolderOf( TakeSequence ), FString( TEXT( "/Automation/EposTracksEditorTests" ) ) );
        TestTrue( TEXT( "The asset of the created take is known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( TakeSequence ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreateTakeAddsTheTakeToTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.CreateTakeAddsTheTakeAfterTheTakesOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreateTakeAddsTheTakeToTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipAssetsToolsTakeTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FAssetsToolsTakeTestStoryboard TestStoryboard( Storyboard );
    if( !TestStoryboard.IsValid() )
    {
        AddError( FAssetsToolsTakeTestStoryboard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const FBoardSectionTake* Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *TestStoryboard.Section );

    // The section had 1 take: the shot it was created with
    const TArray<FBoardSectionTake> Takes = TestStoryboard.Section->GetTakes();
    if( TestNotNull( TEXT( "A take is returned for a section playing a shot" ), Take ) && TestEqual( TEXT( "The section has 2 takes once a take is created" ), Takes.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first take of the section is still the shot it played" ), Takes[0].GetSequence() == TestStoryboard.Shot );
        TestTrue( TEXT( "The second take of the section is the created take" ), Takes[1].GetSequence() == Take->GetSequence() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreateTakeMakesTheSectionPlayTheTakeTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.CreateTakeMakesTheSectionPlayTheCreatedTake", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreateTakeMakesTheSectionPlayTheTakeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipAssetsToolsTakeTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FAssetsToolsTakeTestStoryboard TestStoryboard( Storyboard );
    if( !TestStoryboard.IsValid() )
    {
        AddError( FAssetsToolsTakeTestStoryboard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const FBoardSectionTake* Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *TestStoryboard.Section );

    if( TestNotNull( TEXT( "A take is returned for a section playing a shot" ), Take ) )
    {
        TestTrue( TEXT( "The section plays the sequence of the created take" ), TestStoryboard.Section->GetSequence() == Take->GetSequence() );
        TestTrue( TEXT( "The section does not play its first shot anymore" ), TestStoryboard.Section->GetSequence() != TestStoryboard.Shot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreatedTakeHasThePlaybackRangeOfTheShotTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.CreatedTakeHasThePlaybackRangeOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreatedTakeHasThePlaybackRangeOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipAssetsToolsTakeTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FAssetsToolsTakeTestStoryboard TestStoryboard( Storyboard );
    if( !TestStoryboard.IsValid() )
    {
        AddError( FAssetsToolsTakeTestStoryboard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const FBoardSectionTake* Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *TestStoryboard.Section );

    // The take is a duplicate of the shot, which plays the frames 0 to 30
    if( TestNotNull( TEXT( "A take is returned for a section playing a shot" ), Take ) )
    {
        const UMovieSceneSequence* TakeSequence = Take->GetSequence();
        const UMovieScene* TakeMovieScene = TakeSequence ? TakeSequence->GetMovieScene() : nullptr;
        if( TestNotNull( TEXT( "The sequence of the created take has a movie scene" ), TakeMovieScene ) )
        {
            TestTrue( TEXT( "The created take plays the frames 0 to 30, like the shot it is created from" ), TakeMovieScene->GetPlaybackRange() == FramesToRange( 0, 30 ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreatedTakeGetsTheNextTakeIndexTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.FirstCreatedTakeGetsTheTakeIndexFollowingTheOneOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreatedTakeGetsTheNextTakeIndexTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipAssetsToolsTakeTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FAssetsToolsTakeTestStoryboard TestStoryboard( Storyboard );
    if( !TestStoryboard.IsValid() )
    {
        AddError( FAssetsToolsTakeTestStoryboard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const FBoardSectionTake* Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *TestStoryboard.Section );

    // The only take of the section, the shot, has the take index 3; the take indexes of the naming convention go by steps of 2
    const UShotSequence* TakeShot = Take ? Cast<UShotSequence>( Take->GetSequence() ) : nullptr;
    if( TestNotNull( TEXT( "A take playing a shot is returned for a section playing a shot" ), TakeShot ) )
    {
        TestEqual( TEXT( "The take index of the first created take is the one of the shot plus the step of the naming convention" ), TakeShot->NameElements.TakeIndex, 5 );
        TestEqual( TEXT( "The take index of the shot the take is created from is unchanged" ), TestStoryboard.Shot->NameElements.TakeIndex, 3 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreatedTakeIsSavedInTheSandboxTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.CreatedTakeIsSavedInTheFolderOfTheTest", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreatedTakeIsSavedInTheSandboxTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipAssetsToolsTakeTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FAssetsToolsTakeTestStoryboard TestStoryboard( Storyboard );
    if( !TestStoryboard.IsValid() )
    {
        AddError( FAssetsToolsTakeTestStoryboard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    const FBoardSectionTake* Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *TestStoryboard.Section );
    if( !TestNotNull( TEXT( "A take is returned for a section playing a shot" ), Take ) )
    {
        return true;
    }
    const UMovieSceneSequence* TakeSequence = Take->GetSequence();
    TestFalse( TEXT( "The created take has no file before it is saved" ), FTestStoryboardSandbox::IsOnDisk( TakeSequence ) );

    const bool bSaved = Storyboard.Save();

    TestTrue( TEXT( "The modified assets of the test are saved" ), bSaved );
    TestTrue( TEXT( "The created take is in the folder of the test" ), Storyboard.IsInFolder( TakeSequence ) );
    TestTrue( TEXT( "The created take has a file once saved" ), FTestStoryboardSandbox::IsOnDisk( TakeSequence ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreateTakeRefusesLockedLevelTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.CreateTakeInLockedLevelCreatesNoTake", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreateTakeRefusesLockedLevelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // No skip under revision control here: the tool refuses before it duplicates the shot
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FAssetsToolsTakeTestStoryboard TestStoryboard( Storyboard );
    if( !TestStoryboard.IsValid() )
    {
        AddError( FAssetsToolsTakeTestStoryboard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    const FBoardSectionTake* Take = nullptr;

    {
        FAssetsToolsTakeLockedLevel LockedLevel;
        if( !LockedLevel.Level )
        {
            AddError( TEXT( "The editor has no current level to lock: the test cannot run" ) );
            return false;
        }

        Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *TestStoryboard.Section );
    }

    // The folder of the test holds 1 shot: the one the section plays
    TestNull( TEXT( "No take is returned while the current level is locked" ), Take );
    TestEqual( TEXT( "The section still has 1 take while the current level is locked" ), TestStoryboard.Section->GetTakes().Num(), 1 );
    TestTrue( TEXT( "The section still plays its shot while the current level is locked" ), TestStoryboard.Section->GetSequence() == TestStoryboard.Shot );
    TestEqual( TEXT( "The folder of the test holds no other shot than the one of the section while the current level is locked" ), Storyboard.FindAssets( UShotSequence::StaticClass() ).Num(), 1 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
