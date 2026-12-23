// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Integration tests of the scenario "clone a shot and create takes": in a storyboard of two boards of two shots, the user clones the first shot,
// or creates a take of it, then saves, closes and opens the storyboard again, and switches back to the first take.
//
// Modules crossed: EposTracksEditor (tools cloning a section, creating and switching a take), EposNamingConvention (name elements of the clone
// and of the take, formatter of the names), EposSequence (shots, their name elements and their displayed name), EposTracks (board sections
// and their takes), EposSequenceEditor (factories and Sequencer of the storyboard) and the asset tools, the save and the load of the engine.
//
// Links guarded:
// - clone: the tool gives the naming convention the Sequencer of the storyboard, whose shots of EVERY board number the clone, and the formatter
//   names its section; the duplicated asset and its name elements are saved, and found again by the board once loaded from the files;
// - takes: the tool names the take from the elements the insertion gave to the shot, and the section shows the take; the section, the take
//   and the shot played before it are saved, and found again once loaded from the files (the takes which are not played are only held by the section);
// - take switch after a reload: the tool finds the loaded take in the loaded section, and the Sequencer plays its shot.
//
// Tests of the kind Assets: the clone and the take are assets duplicated by the asset tools, next to the shots of the storyboard, and the reload
// needs their files. They are created in the sandbox folder of the module (Saved/Automation/Tmp/EposSequenceEditorTests), emptied at the start
// and deleted at the end of each test.
//
// The tests are skipped when revision control is enabled in the editor (run them with -SCCProvider=None): the asset tools then save
// the duplicated asset by themselves and ask the provider to add its file, a pending change in the workspace of the user which the sandbox does not revert.

#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "ISequencer.h"
#include "ISourceControlModule.h"
#include "Misc/AutomationTest.h"
#include "MovieSceneSequence.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "UObject/Package.h"
#include "UObject/UObjectIterator.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "Tests/EposSequenceEditorIntegrationTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-038: the take index of a take created when the section already holds several takes (only the first created take is tested here);
// - EPOS-BUG-055: two Sequencers opened on boards at the same time;
// - EPOS-BUG-138, EPOS-BUG-258, EPOS-BUG-344: the content of the shot (camera, animations, notes) cloned for the clone or for the take:
//   the shots of these tests are empty;
// - EPOS-BUG-146: the duplication of the shot which fails;
// - EPOS-BUG-237: the takes of a section playing a board;
// - EPOS-BUG-259, EPOS-BUG-351, EPOS-BUG-356: the clone or the take of a section which does not belong to the focused board
//   (the board owning the section is always focused here);
// - EPOS-BUG-260: the duration of a clone whose tick resolution is not the one of its board;
// - EPOS-BUG-288, EPOS-BUG-289, EPOS-BUG-326: the undo of the creation of a take, of its switch and of a clone (no test of the kind Undo is written);
// - EPOS-BUG-290: the take saved by the asset tools when revision control is enabled (the tests are skipped then).
// Not tested either:
// - the thumbnails of the clone and of the take: nothing is rendered (the tests run with -nullrhi);
// - the reload through a scan of the asset registry: FTestIntegrationStoryboard::Reload() unloads the packages and loads the storyboard from its file.

// Every frame below is a displayed frame of the storyboard: 1 displayed frame = 1000 ticks.
//
// The storyboard of the tests (FTestIntegrationStoryboard::BuildHierarchy), named by the naming convention of the tests
// (shots "ts_{shot-index}_{take-index}": shot index from 8 by 6 on 5 digits, take index from 3 by 2 on 3 digits):
//
//   Root:        [0, 48) Boards[0]                              [48, 96) Boards[1]
//   Boards[0]:   [0, 24) "ts_00008_003"   [24, 48) "ts_00014_003"
//   Boards[1]:   [0, 24) "ts_00020_003"   [24, 48) "ts_00026_003"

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
SkipIntegrationCloneAndTakesTestUnderRevisionControl( FAutomationTestBase& Test )
{
    if( !ISourceControlModule::Get().IsEnabled() )
    {
        return false;
    }

    Test.AddWarning( TEXT( "SKIPPED: revision control is enabled in this editor: IAssetTools::DuplicateAsset would save the duplicated shot and add it to revision control. Run the tests with -SCCProvider=None" ) );

    return true;
}

/**
 * Create the storyboard of a test, open it in a Sequencer and fill it with two boards of two shots.
 *
 * @return  Whether the storyboard is created, opened and filled.
 */
static bool
BuildIntegrationCloneAndTakesStoryboard( FTestIntegrationStoryboard& Storyboard )
{
    return Storyboard.CreateRoot() && Storyboard.OpenInSequencer() && Storyboard.BuildHierarchy();
}

/** Return the name a section of a board shows, or an empty text when the section is not a board section. */
static FString
GetIntegrationCloneAndTakesSectionName( const UMovieSceneSubSection* Section )
{
    const UMovieSceneCinematicBoardSection* BoardSection = Cast<UMovieSceneCinematicBoardSection>( Section );

    return BoardSection ? BoardSection->GetBoardDisplayName() : FString();
}

/** Return the names shown by the sections playing the shots of Boards[BoardIndex], from the first one to the last one in time, separated by ", ". */
static FString
GetIntegrationCloneAndTakesShotNames( const FTestIntegrationStoryboard& Storyboard, int32 BoardIndex )
{
    TArray<FString> Names;
    const int32 ShotCount = Storyboard.ShotSections.Num();
    for( int32 ShotIndex = 0; ShotIndex < ShotCount; ++ShotIndex )
    {
        if( Storyboard.GetBoardIndexOfShot( ShotIndex ) == BoardIndex )
        {
            Names.Add( GetIntegrationCloneAndTakesSectionName( Storyboard.ShotSections[ShotIndex] ) );
        }
    }

    return FString::Join( Names, TEXT( ", " ) );
}

/** Return the displayed names of the shots of the takes of a section, in the order of the takes, separated by ", "; "<none>" stands for a take without shot. */
static FString
GetIntegrationCloneAndTakesTakeNames( const UMovieSceneSubSection* Section )
{
    TArray<FString> Names;
    const UMovieSceneCinematicBoardSection* BoardSection = Cast<UMovieSceneCinematicBoardSection>( Section );
    if( BoardSection )
    {
        const TArray<FBoardSectionTake> Takes = BoardSection->GetTakes();
        for( const FBoardSectionTake& Take : Takes )
        {
            const UMovieSceneSequence* TakeSequence = Take.GetSequence();
            Names.Add( TakeSequence ? TakeSequence->GetDisplayName().ToString() : FString( TEXT( "<none>" ) ) );
        }
    }

    return FString::Join( Names, TEXT( ", " ) );
}

/**
 * Clone the section of the first shot of the first board ("ts_00008_003"), with the tool, while its board is focused.
 * The clone is asked at the frame 60 of the board, after its two shots: it follows them.
 *
 * @return  The section of the clone, or null if nothing is cloned.
 */
static UMovieSceneSubSection*
CloneIntegrationCloneAndTakesFirstShot( FTestIntegrationStoryboard& Storyboard )
{
    UMovieSceneCinematicBoardSection* ShotSection = Storyboard.ShotSections.IsValidIndex( 0 ) ? Cast<UMovieSceneCinematicBoardSection>( Storyboard.ShotSections[0] ) : nullptr;
    if( !ShotSection || !Storyboard.FocusBoard( 0 ) )
    {
        return nullptr;
    }

    UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( Storyboard.GetSequencer(), ShotSection, FrameToTick( 60 ), /* iEmptyDrawings */ false );
    Storyboard.Refresh();

    return ClonedSection;
}

/**
 * Create a take of the first shot of the first board ("ts_00008_003"), with the tool, while its board is focused.
 * Storyboard.ShotSections[0] then plays the shot of the take; Storyboard.Shots[0] is still the shot played before.
 *
 * @return  Whether a take is created and its section plays another shot than before.
 */
static bool
CreateIntegrationCloneAndTakesTakeOfFirstShot( FTestIntegrationStoryboard& Storyboard )
{
    if( !Storyboard.ShotSections.IsValidIndex( 0 ) || !Storyboard.FocusBoard( 0 ) )
    {
        return false;
    }

    UMovieSceneSubSection* ShotSection = Storyboard.ShotSections[0];
    const UMovieSceneSequence* FirstShot = ShotSection->GetSequence();

    const FBoardSectionTake* CreatedTake = BoardSequenceTools::CreateTake( Storyboard.GetSequencer(), *ShotSection );
    Storyboard.Refresh();

    return CreatedTake != nullptr && ShotSection->GetSequence() != FirstShot;
}

/**
 * Save the storyboard, unload it and load it again from its files (FTestIntegrationStoryboard::Reload()), and check that EVERY package
 * of the sandbox folder loaded before was really unloaded.
 *
 * Reload() only checks that the package of the root board is unloaded. A package still referenced (the shot duplicated for a clone or for a take,
 * the shot only held by the takes of a section) would stay in memory, and the root board loaded from its file would then link to the object
 * in memory: nothing would be read from the file of this package. The packages unloaded then loaded again are other objects than the ones
 * kept here: a package kept here which is still valid was never unloaded.
 *
 * @return  Whether the storyboard is loaded again and none of the packages loaded before is still in memory.
 */
static bool
ReloadIntegrationCloneAndTakesStoryboard( FTestIntegrationStoryboard& Storyboard )
{
    const FString FolderPrefix = Storyboard.Sandbox.GetFolder() + TEXT( "/" );

    TArray<TWeakObjectPtr<UPackage>> PackagesLoadedBefore;
    for( TObjectIterator<UPackage> PackageIterator; PackageIterator; ++PackageIterator )
    {
        if( PackageIterator->GetName().StartsWith( FolderPrefix ) )
        {
            PackagesLoadedBefore.Add( *PackageIterator );
        }
    }

    if( !Storyboard.Reload() )
    {
        return false;
    }

    for( const TWeakObjectPtr<UPackage>& PackageLoadedBefore : PackagesLoadedBefore )
    {
        if( PackageLoadedBefore.IsValid() )
        {
            return false;
        }
    }

    return true;
}

/** Return the message of the error raised when the take of a test is not created. */
static const TCHAR*
GetIntegrationCloneAndTakesNoTakeMessage()
{
    return TEXT( "The take of the first shot of the first board is not created: the test cannot run" );
}

/** Return the message of the error raised when the storyboard of a test is not loaded again from its files. */
static const TCHAR*
GetIntegrationCloneAndTakesNotReloadedMessage()
{
    return TEXT( "The storyboard is not saved, unloaded with every asset of its folder and loaded again from its files with its 4 sections playing a shot: the test cannot run" );
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Clone
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCloneAndTakesAssetsClonedShotIsNamedAfterTheShotsOfEveryBoardOfTheStoryboardTest, "Odyssey.Epos.Integration.CloneAndTakes.Assets.ClonedShotIsNamedAfterTheShotsOfEveryBoardOfTheStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCloneAndTakesAssetsClonedShotIsNamedAfterTheShotsOfEveryBoardOfTheStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIntegrationCloneAndTakesTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestIntegrationStoryboard Storyboard;
    if( !BuildIntegrationCloneAndTakesStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    const UMovieSceneSubSection* ClonedSection = CloneIntegrationCloneAndTakesFirstShot( Storyboard );

    if( TestNotNull( TEXT( "A section is returned by the clone of the first shot of the first board" ), ClonedSection ) )
    {
        // The highest shot index of the storyboard is 26, in the second board: the clone gets 26 + 6 = 32, and the first take index, 3.
        // Numbered after the shots of its own board only (8 and 14), it would be "ts_00020_003"; keeping the elements of the cloned shot, "ts_00008_003"
        TestEqual( TEXT( "The section of the clone of a shot of the first board shows the shot index following the highest one of the two boards of the storyboard" ), GetIntegrationCloneAndTakesSectionName( ClonedSection ), FString( TEXT( "ts_00032_003" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCloneAndTakesAssetsReloadedBoardPlaysTheClonedShotAfterItsShotsTest, "Odyssey.Epos.Integration.CloneAndTakes.Assets.ReloadedBoardPlaysTheClonedShotAfterItsShots", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCloneAndTakesAssetsReloadedBoardPlaysTheClonedShotAfterItsShotsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIntegrationCloneAndTakesTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestIntegrationStoryboard Storyboard;
    if( !BuildIntegrationCloneAndTakesStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( !CloneIntegrationCloneAndTakesFirstShot( Storyboard ) )
    {
        AddError( TEXT( "The first shot of the first board is not cloned: the test cannot run" ) );
        return true;
    }

    // Every asset is unloaded: the sections and the names read below come from the files
    if( !ReloadIntegrationCloneAndTakesStoryboard( Storyboard ) )
    {
        AddError( TEXT( "The storyboard is not saved, unloaded with every asset of its folder and loaded again from its files: the test cannot run" ) );
        return true;
    }

    // The clone, asked after the two shots of the board, follows them; its name elements (shot index 32, take index 3) are read from its file
    TestEqual( TEXT( "The first board loaded from its file plays its two shots then the clone, each one with the name it had when the storyboard was saved" ), GetIntegrationCloneAndTakesShotNames( Storyboard, 0 ), FString( TEXT( "ts_00008_003, ts_00014_003, ts_00032_003" ) ) );

    return true;
}

//---
// Takes
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCloneAndTakesAssetsSectionOfCreatedTakeShowsTheNextTakeOfItsShotTest, "Odyssey.Epos.Integration.CloneAndTakes.Assets.SectionOfCreatedTakeShowsTheNextTakeOfItsShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCloneAndTakesAssetsSectionOfCreatedTakeShowsTheNextTakeOfItsShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIntegrationCloneAndTakesTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestIntegrationStoryboard Storyboard;
    if( !BuildIntegrationCloneAndTakesStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( GetIntegrationCloneAndTakesSectionName( Storyboard.ShotSections[0] ) != TEXT( "ts_00008_003" ) )
    {
        AddError( TEXT( "The section of the first shot of the first board does not show 'ts_00008_003' before the take is created: the test cannot run" ) );
        return true;
    }

    const bool bIsTakeCreated = CreateIntegrationCloneAndTakesTakeOfFirstShot( Storyboard );

    if( TestTrue( TEXT( "A take is created for the section of the first shot of the first board, which then plays another shot" ), bIsTakeCreated ) )
    {
        // The shot was inserted with the shot index 8 and the take index 3: its take keeps the shot index and gets the take index 3 + 2 = 5
        TestEqual( TEXT( "The section of a shot inserted as 'ts_00008_003' shows the same shot index and the following take index once a take is created" ), GetIntegrationCloneAndTakesSectionName( Storyboard.ShotSections[0] ), FString( TEXT( "ts_00008_005" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCloneAndTakesAssetsReloadedSectionPlaysTheCreatedTakeTest, "Odyssey.Epos.Integration.CloneAndTakes.Assets.ReloadedSectionPlaysTheCreatedTake", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCloneAndTakesAssetsReloadedSectionPlaysTheCreatedTakeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIntegrationCloneAndTakesTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestIntegrationStoryboard Storyboard;
    if( !BuildIntegrationCloneAndTakesStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( !CreateIntegrationCloneAndTakesTakeOfFirstShot( Storyboard ) )
    {
        AddError( GetIntegrationCloneAndTakesNoTakeMessage() );
        return true;
    }

    // Every asset is unloaded: the section, the shot it plays and its name elements come from the files
    if( !ReloadIntegrationCloneAndTakesStoryboard( Storyboard ) || Storyboard.ShotSections.Num() != 4 )
    {
        AddError( GetIntegrationCloneAndTakesNotReloadedMessage() );
        return true;
    }

    // The take created before the save: shot index 8, take index 5. The shot played before the take is "ts_00008_003"
    TestEqual( TEXT( "The first section of the first board loaded from its file plays the take created before the storyboard was saved" ), GetIntegrationCloneAndTakesSectionName( Storyboard.ShotSections[0] ), FString( TEXT( "ts_00008_005" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCloneAndTakesAssetsReloadedSectionListsTheShotPlayedBeforeTheTakeTest, "Odyssey.Epos.Integration.CloneAndTakes.Assets.ReloadedSectionListsTheShotPlayedBeforeTheTake", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCloneAndTakesAssetsReloadedSectionListsTheShotPlayedBeforeTheTakeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIntegrationCloneAndTakesTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestIntegrationStoryboard Storyboard;
    if( !BuildIntegrationCloneAndTakesStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( !CreateIntegrationCloneAndTakesTakeOfFirstShot( Storyboard ) )
    {
        AddError( GetIntegrationCloneAndTakesNoTakeMessage() );
        return true;
    }

    // Every asset is unloaded. The shot played before the take is not played anymore: only the takes of the section hold it,
    // so it is saved and loaded again only if the section saves its takes
    if( !ReloadIntegrationCloneAndTakesStoryboard( Storyboard ) || Storyboard.ShotSections.Num() != 4 )
    {
        AddError( GetIntegrationCloneAndTakesNotReloadedMessage() );
        return true;
    }

    TestEqual( TEXT( "The first section of the first board loaded from its file lists the shot it played first, then the take created before the storyboard was saved" ), GetIntegrationCloneAndTakesTakeNames( Storyboard.ShotSections[0] ), FString( TEXT( "ts_00008_003, ts_00008_005" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCloneAndTakesAssetsTakeSwitchedAfterReloadIsThePlayedShotTest, "Odyssey.Epos.Integration.CloneAndTakes.Assets.TakeSwitchedAfterReloadIsThePlayedShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCloneAndTakesAssetsTakeSwitchedAfterReloadIsThePlayedShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIntegrationCloneAndTakesTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestIntegrationStoryboard Storyboard;
    if( !BuildIntegrationCloneAndTakesStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( !CreateIntegrationCloneAndTakesTakeOfFirstShot( Storyboard ) )
    {
        AddError( GetIntegrationCloneAndTakesNoTakeMessage() );
        return true;
    }

    // Every asset is unloaded, then the storyboard loaded from its files is opened again, on the board owning the section
    if( !ReloadIntegrationCloneAndTakesStoryboard( Storyboard ) || Storyboard.ShotSections.Num() != 4 || !Storyboard.OpenInSequencer() || !Storyboard.FocusBoard( 0 ) )
    {
        AddError( TEXT( "The storyboard is not unloaded with every asset of its folder, loaded again from its files then opened on its first board: the test cannot run" ) );
        return true;
    }

    UMovieSceneCinematicBoardSection* ShotSection = Cast<UMovieSceneCinematicBoardSection>( Storyboard.ShotSections[0] );
    const TArray<FBoardSectionTake> Takes = ShotSection ? ShotSection->GetTakes() : TArray<FBoardSectionTake>();
    if( GetIntegrationCloneAndTakesSectionName( ShotSection ) != TEXT( "ts_00008_005" ) || Takes.Num() != 2 )
    {
        AddError( TEXT( "The first section of the loaded first board does not play the take 'ts_00008_005' of its 2 takes: the test cannot run" ) );
        return true;
    }

    // Back to the first take of the section: the shot played before the take was created
    BoardSequenceTools::SwitchTake( Storyboard.GetSequencer(), *ShotSection, &Takes[0] );
    Storyboard.Refresh();

    // The sequence the Sequencer enters through the section is the one it plays for it
    const bool bIsShotFocused = Storyboard.FocusShot( 0 );

    if( TestTrue( TEXT( "The Sequencer enters the sequence of the first section of the first board once its take is switched" ), bIsShotFocused ) )
    {
        const UMovieSceneSequence* FocusedSequence = Storyboard.GetSequencer()->GetFocusedMovieSceneSequence();
        TestEqual( TEXT( "The Sequencer opened on the loaded storyboard plays, for the section switched to its first take, the shot inserted first" ), FocusedSequence ? FocusedSequence->GetDisplayName().ToString() : FString(), FString( TEXT( "ts_00008_003" ) ) );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
