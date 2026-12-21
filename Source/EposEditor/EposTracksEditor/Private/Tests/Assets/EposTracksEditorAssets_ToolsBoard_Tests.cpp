// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the tools of the board track which create assets (Private/Tools/EposSequenceTools_Board.cpp):
// the creation of a board, the insertion of a board or of a shot in the focused board, and the clone of a section.
//
// Tests of the kind Assets: these tools create real assets (boards, shots) through the asset tools and the naming convention,
// next to the root sequence. The root sequence is then a real asset of the sandbox folder of the module
// (Saved/Automation/Tmp/EposTracksEditorTests), so that the created assets land in it and are deleted with it.
// The tests of the clone refused for a section playing a board or in a locked level are here too:
// if the refusal is lost, the asset the tool then creates lands in the sandbox folder.
//
// The tests cloning a section are skipped when revision control is enabled in the editor (run them with -SCCProvider=None):
// the asset tools then save the duplicated asset by themselves and ask the provider to add its file,
// a pending change in the workspace of the user which the sandbox does not revert.
//
// The tools of the board track which create no asset are tested in Core/EposTracksEditorCore_ToolsBoard_Tests.cpp.

#include "Editor.h"
#include "Engine/Level.h"
#include "Evaluation/MovieSceneSectionParameters.h"
#include "ISequencer.h"
#include "ISourceControlModule.h"
#include "LevelEditorSubsystem.h"
#include "LevelUtils.h"
#include "Math/Range.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameRate.h"
#include "Misc/FrameTime.h"
#include "Misc/QualifiedFrameTime.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "UObject/Package.h"
#include "Variants/MovieSceneTimeWarpVariant.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "SequenceNameElements.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorAssetTestUtils.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-043: an insertion while the focused sequence is a shot, or under a root sequence which is not a board;
// - EPOS-BUG-138: the clone of the animations of several timeline sections sharing one animation;
// - EPOS-BUG-147: an insertion in a read-only board;
// - EPOS-BUG-154: the parameter iEmptyDrawings of CinematicBoardTrackTools::CloneSection, which is not used;
// - EPOS-BUG-193: a Sequencer opened on a board whose shot holds a timeline section without animation (the shots inserted here are empty).
//
// Not tested either:
// - the clone of the content of a shot (camera, animation actors, animations, notes: ShotSequenceTools::CloneInnerContent and CloneInnerAnimation):
//   the shots cloned here are empty. Under a board, an animation holding a cell crashes the editor without rendering (see FTestSpawningSequencer),
//   and the clone of a camera with an animation without cell is not proven to run without a window;
// - the frame rates of the created sequences: they come from the settings of the Epos sequence editor (UEposSequenceEditorSettings),
//   which this module cannot reach. The ranges of the sections asserted here are in ticks of the root board of the test, so they do not depend on them.
//   The only test reading the playback range of a created shot is skipped when the shot does not use 24000 ticks per second:
//   the tool copies the number of ticks of the section without converting it (reported as a suspected bug, not asserted);
// - an insertion while the focused sequence is not an Epos sequence (a level sequence): a test Sequencer opened on a level sequence is not proven;
// - the undo of an insertion or of a clone: see Undo/EposTracksEditorUndo_ToolsBoard_Tests.cpp.

// Every range below is given in displayed frames of the root board of the test: 1 displayed frame = 1000 ticks.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * Skip a test cloning a section when revision control is enabled in the editor, with a warning saying so.
 *
 * IAssetTools::DuplicateAsset, called by CinematicBoardTrackTools::CloneSection, then saves the created asset by itself
 * and asks the revision control provider to add its file: a pending change in the workspace of the user, which the sandbox does not revert.
 * Call it before anything is created.
 *
 * @param Test The running test, which receives the warning.
 * @return true if the test must return at once.
 */
static bool
SkipToolsBoardAssetsTestUnderRevisionControl( FAutomationTestBase& Test )
{
    if( !ISourceControlModule::Get().IsEnabled() )
    {
        return false;
    }

    Test.AddWarning( TEXT( "SKIPPED: revision control is enabled in this editor: IAssetTools::DuplicateAsset would save the cloned shot and add it to revision control. Run the tests with -SCCProvider=None" ) );

    return true;
}

/**
 * Locks the current level of the editor, the one the tools read, and gives it back its previous state on destruction.
 *
 * The level is not modified otherwise: its package is not marked as modified.
 */
struct FToolsBoardAssetsLockedLevel
{
    FToolsBoardAssetsLockedLevel()
        : Level( GEditor->GetEditorSubsystem<ULevelEditorSubsystem>()->GetCurrentLevel() )
        , bWasLocked( Level && Level->bLocked )
    {
        if( Level )
        {
            Level->bLocked = true;
        }
    }

    ~FToolsBoardAssetsLockedLevel()
    {
        if( Level )
        {
            Level->bLocked = bWasLocked;
        }
    }

    FToolsBoardAssetsLockedLevel( const FToolsBoardAssetsLockedLevel& ) = delete;
    FToolsBoardAssetsLockedLevel& operator=( const FToolsBoardAssetsLockedLevel& ) = delete;

    /** The current level of the editor, or null if there is none. */
    ULevel* Level;

private:
    /** Whether the level was locked when the fixture was created. */
    bool bWasLocked;
};

/** Return the number of sections of the board track of a board, 0 if the board has no board track. */
static int32
CountToolsBoardAssetsSections( const UBoardSequence* Board )
{
    // The sections are read through the base class of the tracks
    const UMovieSceneTrack* BoardTrack = FTestSequences::GetBoardTrack( Board );

    return BoardTrack ? BoardTrack->GetAllSections().Num() : 0;
}

/**
 * Insert a shot over the frames 0 to 48 of the focused board, which must be empty, and return its section.
 *
 * The shot is empty: no camera, no animation, no note.
 */
static UMovieSceneCinematicBoardSection*
InsertToolsBoardAssetsShotToClone( FTestSpawningSequencer& TestSequencer )
{
    return Cast<UMovieSceneCinematicBoardSection>( CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) ) );
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCreateBoardCreatesTheAssetAtTheAskedPathTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CreateBoardCreatesTheAssetAtTheAskedPath", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCreateBoardCreatesTheAssetAtTheAskedPathTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;

    const UBoardSequence* Board = BoardSequenceTools::CreateBoard( Storyboard.GetFolder(), TEXT( "CreatedBoard" ) );

    if( TestNotNull( TEXT( "The board is created" ), Board ) )
    {
        TestEqual( TEXT( "The package of the created board has the asked path and name" ), Board->GetPackage()->GetName(), FString( TEXT( "/Automation/EposTracksEditorTests/CreatedBoard" ) ) );
        TestTrue( TEXT( "The created board is known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( Board ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCreateBoardCopiesTheGlobalElementsTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CreateBoardCopiesTheGlobalElementsOfTheNamingConvention", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCreateBoardCopiesTheGlobalElementsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;

    const UBoardSequence* Board = BoardSequenceTools::CreateBoard( Storyboard.GetFolder(), TEXT( "CreatedBoard" ) );

    if( TestNotNull( TEXT( "The board is created" ), Board ) )
    {
        const FBoardNameElements& NameElements = Board->NameElements;
        TestEqual( TEXT( "The studio name of the created board is the one of the naming convention" ), NameElements.StudioName, FString( TEXT( "GlobalStudio" ) ) );
        TestEqual( TEXT( "The studio acronym of the created board is the one of the naming convention" ), NameElements.StudioAcronym, FString( TEXT( "GS" ) ) );
        TestEqual( TEXT( "The license name of the created board is the one of the naming convention" ), NameElements.LicenseName, FString( TEXT( "GlobalLicense" ) ) );
        TestEqual( TEXT( "The license acronym of the created board is the one of the naming convention" ), NameElements.LicenseAcronym, FString( TEXT( "GL" ) ) );
        TestEqual( TEXT( "The production name of the created board is the one of the naming convention" ), NameElements.ProductionName, FString( TEXT( "GlobalProduction" ) ) );
        TestEqual( TEXT( "The production acronym of the created board is the one of the naming convention" ), NameElements.ProductionAcronym, FString( TEXT( "GP" ) ) );
        TestTrue( TEXT( "The created board is a serie like the naming convention says" ), NameElements.IsSerie );
        TestEqual( TEXT( "The season of the created board is the one of the naming convention" ), NameElements.Season, 4 );
        TestEqual( TEXT( "The episode of the created board is the one of the naming convention" ), NameElements.Episode, 6 );
        TestEqual( TEXT( "The part of the created board is the one of the naming convention" ), NameElements.Part, FString( TEXT( "GlobalPart" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCreateBoardCopiesTheInitialsTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CreateBoardCopiesTheInitialsOfTheUser", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCreateBoardCopiesTheInitialsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;

    const UBoardSequence* Board = BoardSequenceTools::CreateBoard( Storyboard.GetFolder(), TEXT( "CreatedBoard" ) );

    if( TestNotNull( TEXT( "The board is created" ), Board ) )
    {
        TestEqual( TEXT( "The initials of the created board are the ones of the user of the naming convention" ), Board->NameElements.Initials, FString( TEXT( "TU" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotCreatesAShotAssetTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotCreatesAShotAssetInThePrivateFolderOfTheRootBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotCreatesAShotAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* ShotSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    if( TestNotNull( TEXT( "A section is inserted in the root board" ), ShotSection ) )
    {
        const UMovieSceneSequence* InsertedSequence = ShotSection->GetSequence();
        TestNotNull( TEXT( "The inserted section plays a shot" ), Cast<UShotSequence>( InsertedSequence ) );
        TestEqual( TEXT( "The asset of the inserted shot is in the private folder of the root board" ), FTestStoryboardSandbox::GetFolderOf( InsertedSequence ), Storyboard.GetPrivateFolder() );
        TestTrue( TEXT( "The asset of the inserted shot is known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( InsertedSequence ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotGivesTheAskedDurationTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotGivesTheAskedDurationToTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotGivesTheAskedDurationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* ShotSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    if( TestNotNull( TEXT( "A section is inserted in the root board" ), ShotSection ) )
    {
        TestTrue( TEXT( "The section inserted at the frame 0 for 48 frames covers the frames [0, 48)" ), ShotSection->GetTrueRange() == FramesToRange( 0, 48 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotInEmptyBoardTakesTheBoardDurationTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotWithoutDurationInAnEmptyBoardTakesTheDurationOfTheBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotInEmptyBoardTakesTheBoardDurationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    // The root board, which has no section, plays the frames [0, 72)
    Storyboard.Root->Resize( FramesToTicks( 72 ) );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* ShotSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ) );

    if( TestNotNull( TEXT( "A section is inserted in the root board" ), ShotSection ) )
    {
        TestTrue( TEXT( "The first section inserted without duration in a board of 72 frames covers the frames [0, 72)" ), ShotSection->GetTrueRange() == FramesToRange( 0, 72 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotTakesTheDurationOfTheSectionAtTheTimeTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotWithoutDurationTakesTheDurationOfTheSectionAtTheTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotTakesTheDurationOfTheSectionAtTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    // The frame 10 is in the first half of the first section, which covers the frames [0, 48): the new section takes its place
    const UMovieSceneSubSection* SecondSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 10 ) );

    if( TestNotNull( TEXT( "A second section is inserted in the root board" ), SecondSection ) )
    {
        TestTrue( TEXT( "The section inserted without duration at a time of a section of 48 frames lasts 48 frames: it covers the frames [0, 48)" ), SecondSection->GetTrueRange() == FramesToRange( 0, 48 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotShiftsTheSectionAtTheTimeTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotInTheFirstHalfOfASectionShiftsThatSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotShiftsTheSectionAtTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    const UMovieSceneSubSection* FirstSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );
    if( !TestNotNull( TEXT( "A first section is inserted in the root board" ), FirstSection ) )
    {
        return false;
    }

    // The frame 10 is in the first half of the first section, which covers the frames [0, 48): the new section of 24 frames takes its place
    CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 10 ), FramesToTicks( 24 ) );

    TestTrue( TEXT( "The section covering the frames [0, 48) covers the frames [24, 72) once a section of 24 frames is inserted in its first half" ), FirstSection->GetTrueRange() == FramesToRange( 24, 72 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotGivesTheSectionDurationToTheShotTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotGivesTheDurationOfTheSectionToTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotGivesTheSectionDurationToTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* ShotSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    if( TestNotNull( TEXT( "A section is inserted in the root board" ), ShotSection ) && TestNotNull( TEXT( "The inserted section plays a sequence" ), ShotSection->GetSequence() ) )
    {
        // The tick resolution of a created shot comes from the settings of the Epos sequence editor, which this module cannot guard
        const UMovieScene* ShotMovieScene = ShotSection->GetSequence()->GetMovieScene();
        if( ShotMovieScene->GetTickResolution() != TestTickRate )
        {
            AddWarning( TEXT( "SKIPPED: the shots created by the Epos sequence editor settings do not use 24000 ticks per second" ) );
            return true;
        }

        // 48 frames of the root board are 2 seconds: 48000 ticks of a shot of 24000 ticks per second
        const TRange<FFrameNumber> ShotRange = ShotMovieScene->GetPlaybackRange();
        TestTrue( TEXT( "The shot of a section of 2 seconds plays the ticks [0, 48000), 2 seconds at 24000 ticks per second" ), ShotRange == TRange<FFrameNumber>( FFrameNumber( 0 ), FFrameNumber( 48000 ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotStoresTheNameElementsTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotStoresTheNameElementsOfTheNamingConvention", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotStoresTheNameElementsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* ShotSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    const UShotSequence* InsertedShot = ShotSection ? Cast<UShotSequence>( ShotSection->GetSequence() ) : nullptr;
    if( TestNotNull( TEXT( "A section playing a shot is inserted in the root board" ), InsertedShot ) )
    {
        // No sequence of the storyboard has name elements: the ones of the settings are taken. The shots are numbered from 8, their takes from 3
        const FShotNameElements& NameElements = InsertedShot->NameElements;
        TestEqual( TEXT( "The index of the first inserted shot is the first shot index of the naming convention" ), NameElements.Index, 8 );
        TestEqual( TEXT( "The take index of the first inserted shot is the first take index of the naming convention" ), NameElements.TakeIndex, 3 );
        TestEqual( TEXT( "The studio name of the inserted shot is the one of the naming convention" ), NameElements.StudioName, FString( TEXT( "GlobalStudio" ) ) );
        TestEqual( TEXT( "The initials of the inserted shot are the ones of the user of the naming convention" ), NameElements.Initials, FString( TEXT( "TU" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotResizesTheBoardTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotResizesTheBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotResizesTheBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    // The root board, which has no section, plays the frames [0, 12)
    Storyboard.Root->Resize( FramesToTicks( 12 ) );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    TestTrue( TEXT( "The board of 12 frames plays the frames [0, 48) once a section of 48 frames is inserted in it" ), Storyboard.Root->GetMovieScene()->GetPlaybackRange() == FramesToRange( 0, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotInInnerBoardResizesItsSectionTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotInAnInnerBoardResizesTheSectionOfTheInnerBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotInInnerBoardResizesItsSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    UBoardSequence* InnerBoard = Storyboard.CreateBoard( TEXT( "Inner" ) );
    InnerBoard->Resize( FramesToTicks( 48 ) );
    UMovieSceneSubSection* InnerSection = FTestStoryboardSandbox::AddSection( Storyboard.Root, InnerBoard, 0, 48 );
    if( !TestNotNull( TEXT( "The section of the inner board is created" ), InnerSection ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    if( !TestTrue( TEXT( "The inner board is the focused sequence once its section is focused" ), TestSequencer.Focus( *InnerSection ) ) )
    {
        return false;
    }

    CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 72 ) );

    TestTrue( TEXT( "The section of the inner board covers the frames [0, 72) of the root board once a shot of 72 frames is inserted in the empty inner board" ), InnerSection->GetTrueRange() == FramesToRange( 0, 72 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotMovesTheTimeTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotMovesTheTimeToTheStartOfTheNewSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotMovesTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    // The frame 60 is after the first section, which covers the frames [0, 48): the new section follows it, from the frame 48
    CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 60 ), FramesToTicks( 24 ) );

    const FFrameTime LocalTime = TestSequencer.Sequencer->GetLocalTime().Time;
    TestEqual( TEXT( "The time is at the tick 48000, the frame 48 where the new section starts, once the section is inserted" ), LocalTime.FrameNumber.Value, 48000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotCreatesTheBoardTrackTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotCreatesTheBoardTrackOfABoardWithoutOne", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotCreatesTheBoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    UMovieSceneCinematicBoardTrack* PreviousBoardTrack = FTestSequences::GetBoardTrack( Storyboard.Root );
    if( PreviousBoardTrack )
    {
        Storyboard.Root->GetMovieScene()->RemoveTrack( *PreviousBoardTrack );
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* ShotSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    TestNotNull( TEXT( "A section is inserted in a root board which had no board track" ), ShotSection );
    TestNotNull( TEXT( "The root board which had no board track has one once a shot is inserted" ), FTestSequences::GetBoardTrack( Storyboard.Root ) );
    TestEqual( TEXT( "The board track created by the insertion holds 1 section" ), CountToolsBoardAssetsSections( Storyboard.Root ), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertBoardCreatesABoardAssetTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertBoardCreatesABoardAssetInThePrivateFolderOfTheRootBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertBoardCreatesABoardAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* BoardSection = CinematicBoardTrackTools::InsertBoard( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    if( TestNotNull( TEXT( "A section is inserted in the root board" ), BoardSection ) )
    {
        const UMovieSceneSequence* InsertedSequence = BoardSection->GetSequence();
        TestNotNull( TEXT( "The inserted section plays a board" ), Cast<UBoardSequence>( InsertedSequence ) );
        TestEqual( TEXT( "The asset of the inserted board is in the private folder of the root board" ), FTestStoryboardSandbox::GetFolderOf( InsertedSequence ), Storyboard.GetPrivateFolder() );
        TestTrue( TEXT( "The asset of the inserted board is known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( InsertedSequence ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertBoardStoresTheNameElementsTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertBoardStoresTheNameElementsOfTheNamingConvention", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertBoardStoresTheNameElementsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* BoardSection = CinematicBoardTrackTools::InsertBoard( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    const UBoardSequence* InsertedBoard = BoardSection ? Cast<UBoardSequence>( BoardSection->GetSequence() ) : nullptr;
    if( TestNotNull( TEXT( "A section playing a board is inserted in the root board" ), InsertedBoard ) )
    {
        // No sequence of the storyboard has name elements: the ones of the settings are taken. The boards are numbered from 7
        const FBoardNameElements& NameElements = InsertedBoard->NameElements;
        TestEqual( TEXT( "The index of the first inserted board is the first board index of the naming convention" ), NameElements.Index, 7 );
        TestEqual( TEXT( "The studio name of the inserted board is the one of the naming convention" ), NameElements.StudioName, FString( TEXT( "GlobalStudio" ) ) );
        TestEqual( TEXT( "The initials of the inserted board are the ones of the user of the naming convention" ), NameElements.Initials, FString( TEXT( "TU" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionOfBoardIsNullTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionOfASectionPlayingABoardCreatesNothing", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionOfBoardIsNullTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    UBoardSequence* InnerBoard = Storyboard.CreateBoard( TEXT( "Inner" ) );
    InnerBoard->Resize( FramesToTicks( 48 ) );
    UMovieSceneCinematicBoardSection* InnerSection = Cast<UMovieSceneCinematicBoardSection>( FTestStoryboardSandbox::AddSection( Storyboard.Root, InnerBoard, 0, 48 ) );
    if( !TestNotNull( TEXT( "The section of the inner board is created" ), InnerSection ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), InnerSection, FrameToTick( 60 ), false );

    TestNull( TEXT( "No section is returned by the clone of a section which plays a board" ), ClonedSection );
    TestEqual( TEXT( "The focused board, which had 1 section, still has 1 section" ), CountToolsBoardAssetsSections( Storyboard.Root ), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionInLockedLevelIsNullTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionCreatesNothingWhenTheCurrentLevelIsLocked", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionInLockedLevelIsNullTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    UMovieSceneCinematicBoardSection* ShotSection = InsertToolsBoardAssetsShotToClone( TestSequencer );
    if( !TestNotNull( TEXT( "The section to clone is inserted in the root board" ), ShotSection ) )
    {
        return false;
    }
    TestSequencer.Refresh();
    const FToolsBoardAssetsLockedLevel LockedLevel;
    if( !LockedLevel.Level )
    {
        AddError( TEXT( "The editor has no current level to lock: the test cannot run" ) );
        return false;
    }
    if( !TestTrue( TEXT( "The current level of the editor is locked" ), FLevelUtils::IsLevelLocked( LockedLevel.Level ) ) )
    {
        return false;
    }

    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), ShotSection, FrameToTick( 60 ), false );

    TestNull( TEXT( "No section is returned by a clone asked while the current level is locked" ), ClonedSection );
    TestEqual( TEXT( "The focused board, which had 1 section, still has 1 section" ), CountToolsBoardAssetsSections( Storyboard.Root ), 1 );
    TestEqual( TEXT( "The folder of the test still holds 1 shot asset, the shot of the section to clone" ), Storyboard.FindAssets( UShotSequence::StaticClass() ).Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionDuplicatesTheShotTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionDuplicatesTheShotInANewAsset", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionDuplicatesTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    UMovieSceneCinematicBoardSection* ShotSection = InsertToolsBoardAssetsShotToClone( TestSequencer );
    if( !TestNotNull( TEXT( "The section to clone is inserted in the root board" ), ShotSection ) )
    {
        return false;
    }
    TestSequencer.Refresh();

    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), ShotSection, FrameToTick( 60 ), false );

    if( TestNotNull( TEXT( "A section is returned by the clone of a section playing a shot" ), ClonedSection ) )
    {
        const UMovieSceneSequence* ClonedSequence = ClonedSection->GetSequence();
        TestNotNull( TEXT( "The cloned section plays a shot" ), Cast<UShotSequence>( ClonedSequence ) );
        TestTrue( TEXT( "The shot of the cloned section is not the shot of the section it is cloned from" ), ClonedSequence != ShotSection->GetSequence() );
        TestEqual( TEXT( "The asset of the cloned shot is in the private folder of the root board" ), FTestStoryboardSandbox::GetFolderOf( ClonedSequence ), Storyboard.GetPrivateFolder() );
        TestTrue( TEXT( "The asset of the cloned shot is known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( ClonedSequence ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionTakesTheDurationOfTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionGivesTheDurationOfTheClonedSectionToTheNewSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionTakesTheDurationOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    UMovieSceneCinematicBoardSection* ShotSection = InsertToolsBoardAssetsShotToClone( TestSequencer );
    if( !TestNotNull( TEXT( "The section to clone is inserted in the root board" ), ShotSection ) )
    {
        return false;
    }
    TestSequencer.Refresh();

    // The frame 60 is after the section to clone, which covers the frames [0, 48): the new section follows it, from the frame 48
    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), ShotSection, FrameToTick( 60 ), false );

    if( TestNotNull( TEXT( "A section is returned by the clone of a section playing a shot" ), ClonedSection ) )
    {
        TestTrue( TEXT( "The clone of a section of 48 frames, asked after it, covers the frames [48, 96)" ), ClonedSection->GetTrueRange() == FramesToRange( 48, 96 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionGivesTheNextShotIndexTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionGivesTheNextShotIndexToTheClone", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionGivesTheNextShotIndexTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    UMovieSceneCinematicBoardSection* ShotSection = InsertToolsBoardAssetsShotToClone( TestSequencer );
    if( !TestNotNull( TEXT( "The section to clone is inserted in the root board" ), ShotSection ) )
    {
        return false;
    }
    TestSequencer.Refresh();

    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), ShotSection, FrameToTick( 60 ), false );

    const UShotSequence* ClonedShot = ClonedSection ? Cast<UShotSequence>( ClonedSection->GetSequence() ) : nullptr;
    if( TestNotNull( TEXT( "A section playing a shot is returned by the clone" ), ClonedShot ) )
    {
        // The shot to clone is the first one, of index 8; the shots are numbered by steps of 6
        TestEqual( TEXT( "The index of the clone of the shot of index 8 is the next shot index of the naming convention" ), ClonedShot->NameElements.Index, 14 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionCopiesTheStartOffsetTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionCopiesTheStartOffsetOfTheClonedSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionCopiesTheStartOffsetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    UMovieSceneCinematicBoardSection* ShotSection = InsertToolsBoardAssetsShotToClone( TestSequencer );
    if( !TestNotNull( TEXT( "The section to clone is inserted in the root board" ), ShotSection ) )
    {
        return false;
    }
    ShotSection->Parameters.StartFrameOffset = FFrameNumber( 5000 );
    TestSequencer.Refresh();

    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), ShotSection, FrameToTick( 60 ), false );

    if( TestNotNull( TEXT( "A section is returned by the clone of a section playing a shot" ), ClonedSection ) )
    {
        TestEqual( TEXT( "The clone of a section starting its shot at the tick 5000 starts its shot at the tick 5000" ), ClonedSection->Parameters.StartFrameOffset.Value, 5000 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionCopiesTheTimeScaleTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionCopiesTheTimeScaleOfTheClonedSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionCopiesTheTimeScaleTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    UMovieSceneCinematicBoardSection* ShotSection = InsertToolsBoardAssetsShotToClone( TestSequencer );
    if( !TestNotNull( TEXT( "The section to clone is inserted in the root board" ), ShotSection ) )
    {
        return false;
    }
    ShotSection->Parameters.TimeScale = 2.0;
    TestSequencer.Refresh();

    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), ShotSection, FrameToTick( 60 ), false );

    if( TestNotNull( TEXT( "A section is returned by the clone of a section playing a shot" ), ClonedSection ) )
    {
        TestTrue( TEXT( "The clone of a section playing its shot at the rate 2 plays its shot at the rate 2" ), ClonedSection->Parameters.TimeScale == FMovieSceneTimeWarpVariant( 2.0 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionCopiesThePreRollTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionCopiesThePreRollOfTheClonedSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionCopiesThePreRollTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    UMovieSceneCinematicBoardSection* ShotSection = InsertToolsBoardAssetsShotToClone( TestSequencer );
    if( !TestNotNull( TEXT( "The section to clone is inserted in the root board" ), ShotSection ) )
    {
        return false;
    }
    ShotSection->SetPreRollFrames( 12000 );
    TestSequencer.Refresh();

    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), ShotSection, FrameToTick( 60 ), false );

    if( TestNotNull( TEXT( "A section is returned by the clone of a section playing a shot" ), ClonedSection ) )
    {
        TestEqual( TEXT( "The clone of a section with a pre-roll of 12000 ticks has a pre-roll of 12000 ticks" ), ClonedSection->GetPreRollFrames(), 12000 );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
