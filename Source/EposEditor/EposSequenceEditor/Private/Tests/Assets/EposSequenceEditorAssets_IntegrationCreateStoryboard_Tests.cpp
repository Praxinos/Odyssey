// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Integration tests of the scenario "create a storyboard": the user fills the creation settings, creates the storyboard, its editor opens,
// he inserts his first board or shot, and closes the editor.
//
// Modules crossed: EposSequenceEditor (creation settings, factories of the boards and shots, asset definition, editor, Board customization,
// Blueprint libraries), EposTracksEditor (tools creating the board and inserting the sequences), EposNamingConvention (folder, name elements
// and formatters of the new assets), EposSequence (name elements and displayed name of the sequences) and EposTracks (board sections).
//
// Links guarded:
// - creation: the path and the name of the creation settings reach the asset file; the naming convention elements given to the storyboard survive a save;
// - opening: the asset definition of the boards opens the Epos editor, whose Board customization makes its Sequencer the one of the Epos libraries;
// - first insertion: the library converts the displayed frames with the rates the factory took from the settings; the tool asks the naming convention
//   for the folder and the name elements, taken from the storyboard; the formatter of the naming convention names the section;
// - closing: the libraries are given back.
//
// Tests of the kind Assets: the storyboard is created by the asset tools, and every inserted sequence is an asset created through the naming convention
// next to it. They are created in the sandbox folder of the module (Saved/Automation/Tmp/EposSequenceEditorTests), emptied at the start and deleted
// at the end of each test.
//
// The storyboard is created by the call the creation dialog does when its button is clicked (BoardSequenceTools::CreateBoard with the path and the name
// of UStoryboardSettings), and opened through the asset definition of the boards: see FTestIntegrationStoryboard.

#include "Containers/UnrealString.h"
#include "HAL/FileManager.h"
#include "ISequencer.h"
#include "Math/Range.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameRate.h"
#include "Misc/Paths.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "EposSequenceEditorBlueprintLibrary.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorIntegrationTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-055: two Sequencers opened on boards at the same time;
// - EPOS-BUG-078: the extension of the toolbar of the level viewports removed with the one of the level sequence editor;
// - EPOS-BUG-118: the level left behind when the creation of the board fails after the level step;
// - EPOS-BUG-348: the movie renderer forced, and saved, by the editor when it opens;
// - EPOS-BUG-368, EPOS-BUG-373: the Sequencer kept by an editor closed by the library while something still holds the editor;
// - EPOS-BUG-495, EPOS-BUG-496, EPOS-BUG-517: the "storyboard exists" error of the creation dialog for the created storyboard.
// Not tested either:
// - the click on the button of the creation dialog (SNewStoryboardSettings::OnCreateStoryboard): it opens the editor through
//   UAssetEditorSubsystem::OpenEditorForAsset, which writes the recent assets of the user (EPOS-BUG-518), and its level step replaces the map of the editor;
// - the thumbnail of the storyboard and of the sections: nothing is rendered (the tests run with -nullrhi).

// Every frame below is a displayed frame of the storyboard, 1000 ticks each, unless a test says otherwise.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Create the storyboard of a test from the creation settings, and open it through the asset definition of the boards.
 *
 * @return  Whether the storyboard is created and opened in the editor of the Epos sequences.
 */
static bool
CreateAndOpenIntegrationStoryboard( FTestIntegrationStoryboard& Storyboard )
{
    return Storyboard.CreateRoot() && Storyboard.OpenAssetInEditor( Storyboard.Root );
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Creation
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCreateStoryboardAssetsStoryboardIsSavedInTheFileOfTheCreationSettingsTest, "Odyssey.Epos.Integration.CreateStoryboard.Assets.StoryboardIsSavedInTheFileOfTheCreationSettings", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCreateStoryboardAssetsStoryboardIsSavedInTheFileOfTheCreationSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;

    // The creation settings of the fixture: storyboard "IntegrationStoryboard" in "/Automation/EposSequenceEditorTests",
    // which is the folder Saved/Automation/Tmp/EposSequenceEditorTests of the project
    const FString StoryboardFile = FPaths::Combine( FPaths::AutomationTransientDir(), TEXT( "EposSequenceEditorTests" ), TEXT( "IntegrationStoryboard.uasset" ) );
    if( IFileManager::Get().FileExists( *StoryboardFile ) )
    {
        AddError( TEXT( "The file of the storyboard already exists before the storyboard is created: the test cannot run" ) );
        return true;
    }

    if( !Storyboard.CreateRoot() || !Storyboard.Save() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    TestTrue( TEXT( "The storyboard created from the creation settings then saved is the file 'IntegrationStoryboard.uasset' of the folder of the settings" ), IFileManager::Get().FileExists( *StoryboardFile ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCreateStoryboardAssetsReloadedStoryboardKeepsTheStudioOfTheNamingConventionTest, "Odyssey.Epos.Integration.CreateStoryboard.Assets.ReloadedStoryboardKeepsTheStudioOfTheNamingConvention", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCreateStoryboardAssetsReloadedStoryboardKeepsTheStudioOfTheNamingConventionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;

    // The naming convention settings of the fixture: studio "GlobalStudio"
    if( !Storyboard.CreateRoot() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The settings change once the storyboard is created: the studio read after the reload can only come from the file
    Storyboard.NamingSettings.Settings->GlobalNaming.StudioName = TEXT( "OtherStudio" );

    if( !Storyboard.Reload() )
    {
        AddError( TEXT( "The storyboard is not saved, unloaded and loaded again from its file: the test cannot run" ) );
        return true;
    }

    TestEqual( TEXT( "The storyboard loaded from its file has the studio name the naming convention settings had when it was created" ), Storyboard.Root->NameElements.StudioName, FString( TEXT( "GlobalStudio" ) ) );

    return true;
}

//---
// Opening
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCreateStoryboardAssetsOpenedStoryboardIsTheRootBoardOfTheEposLibrariesTest, "Odyssey.Epos.Integration.CreateStoryboard.Assets.OpenedStoryboardIsTheRootBoardOfTheEposLibraries", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCreateStoryboardAssetsOpenedStoryboardIsTheRootBoardOfTheEposLibrariesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().IsValid() )
    {
        AddError( TEXT( "The Epos libraries already have a Sequencer before the storyboard is opened: the test cannot run" ) );
        return true;
    }

    if( !CreateAndOpenIntegrationStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The asset definition of the boards opens the Epos editor, and the Board customization of its Sequencer gives it to the libraries
    TestTrue( TEXT( "The root board of the Epos libraries is the created storyboard once its asset is opened" ), UBoardSequenceEditorBlueprintLibrary::GetRootBoardSequence() == Storyboard.Root );

    return true;
}

//---
// First insertion
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCreateStoryboardAssetsInsertedShotIsCreatedInThePrivateFolderOfTheStoryboardTest, "Odyssey.Epos.Integration.CreateStoryboard.Assets.InsertedShotIsCreatedInThePrivateFolderOfTheStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCreateStoryboardAssetsInsertedShotIsCreatedInThePrivateFolderOfTheStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !CreateAndOpenIntegrationStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    const UMovieSceneSubSection* ShotSection = UBoardSequenceEditorBlueprintLibrary::InsertShotSequence( 0, 48 );

    if( TestNotNull( TEXT( "A section is inserted in the opened storyboard" ), ShotSection ) )
    {
        // The storyboard plays no sequence yet: the naming convention puts the first one in the folder named after the storyboard asset
        TestEqual( TEXT( "The first shot inserted in the storyboard 'IntegrationStoryboard' is an asset of the folder 'IntegrationStoryboard_Private' next to it" ), FTestStoryboardSandbox::GetFolderOf( ShotSection->GetSequence() ), FString( TEXT( "/Automation/EposSequenceEditorTests/IntegrationStoryboard_Private" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCreateStoryboardAssetsInsertedShotIsNamedAfterTheShotPatternTest, "Odyssey.Epos.Integration.CreateStoryboard.Assets.InsertedShotIsNamedAfterTheShotPattern", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCreateStoryboardAssetsInsertedShotIsNamedAfterTheShotPatternTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !CreateAndOpenIntegrationStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    const UMovieSceneCinematicBoardSection* ShotSection = Cast<UMovieSceneCinematicBoardSection>( UBoardSequenceEditorBlueprintLibrary::InsertShotSequence( 0, 48 ) );

    if( TestNotNull( TEXT( "A board section is inserted in the opened storyboard" ), ShotSection ) )
    {
        // Naming convention settings of the fixture: pattern "ts_{shot-index}_{take-index}", first shot index 8 on 5 digits, first take index 3 on 3 digits
        TestEqual( TEXT( "The section of the first shot inserted in the storyboard shows the shot pattern filled with the first shot index and the first take index" ), ShotSection->GetBoardDisplayName(), FString( TEXT( "ts_00008_003" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCreateStoryboardAssetsInsertedBoardIsNamedAfterTheBoardPatternTest, "Odyssey.Epos.Integration.CreateStoryboard.Assets.InsertedBoardIsNamedAfterTheBoardPattern", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCreateStoryboardAssetsInsertedBoardIsNamedAfterTheBoardPatternTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !CreateAndOpenIntegrationStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    const UMovieSceneCinematicBoardSection* BoardSection = Cast<UMovieSceneCinematicBoardSection>( UBoardSequenceEditorBlueprintLibrary::InsertBoardSequence( 0, 48 ) );

    if( TestNotNull( TEXT( "A board section is inserted in the opened storyboard" ), BoardSection ) )
    {
        // Naming convention settings of the fixture: pattern "tb_{board-index}", first board index 7 on 3 digits.
        // The storyboard itself, created without index, does not count as a first board
        TestEqual( TEXT( "The section of the first board inserted in the storyboard shows the board pattern filled with the first board index" ), BoardSection->GetBoardDisplayName(), FString( TEXT( "tb_007" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCreateStoryboardAssetsInsertedShotTakesTheProductionOfTheStoryboardTest, "Odyssey.Epos.Integration.CreateStoryboard.Assets.InsertedShotTakesTheProductionOfTheStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCreateStoryboardAssetsInsertedShotTakesTheProductionOfTheStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;

    // The naming convention settings of the fixture: production "GlobalProduction"
    if( !Storyboard.CreateRoot() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The settings change once the storyboard is created, like for a user who starts another production
    Storyboard.NamingSettings.Settings->GlobalNaming.ProductionName = TEXT( "OtherProduction" );

    if( !Storyboard.OpenAssetInEditor( Storyboard.Root ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    const UMovieSceneSubSection* ShotSection = UBoardSequenceEditorBlueprintLibrary::InsertShotSequence( 0, 48 );
    const UShotSequence* Shot = ShotSection ? Cast<UShotSequence>( ShotSection->GetSequence() ) : nullptr;

    if( TestNotNull( TEXT( "A section playing a shot is inserted in the opened storyboard" ), Shot ) )
    {
        TestEqual( TEXT( "The shot inserted in the storyboard has the production name the storyboard was created with, not the one of the settings changed since" ), Shot->NameElements.ProductionName, FString( TEXT( "GlobalProduction" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCreateStoryboardAssetsInsertedShotCoversTheFramesDisplayedAtTheRateOfTheSettingsTest, "Odyssey.Epos.Integration.CreateStoryboard.Assets.InsertedShotCoversTheFramesDisplayedAtTheRateOfTheSettings", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCreateStoryboardAssetsInsertedShotCoversTheFramesDisplayedAtTheRateOfTheSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;

    // New boards of 24000 ticks per second displayed at 12 frames per second: 2000 ticks per displayed frame, not the 1000 of the other tests
    Storyboard.SequenceEditorSettings.Settings->BoardSettings.DefaultTickFrameRate = FFrameRate( 24000, 1 );
    Storyboard.SequenceEditorSettings.Settings->BoardSettings.DefaultDisplayFrameRate = FFrameRate( 12, 1 );

    if( !CreateAndOpenIntegrationStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    const UMovieSceneSubSection* ShotSection = UBoardSequenceEditorBlueprintLibrary::InsertShotSequence( 0, 10 );

    if( TestNotNull( TEXT( "A section is inserted in the opened storyboard" ), ShotSection ) )
    {
        // 10 displayed frames of 2000 ticks
        TestTrue( TEXT( "The shot inserted from the displayed frame 0 to the displayed frame 10 of a storyboard created at 2000 ticks per displayed frame covers the ticks [0, 20000)" ), ShotSection->GetTrueRange() == TRange<FFrameNumber>( FFrameNumber( 0 ), FFrameNumber( 20000 ) ) );
    }

    return true;
}

//---
// Closing
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCreateStoryboardAssetsClosedStoryboardLeavesTheEposLibrariesWithoutRootBoardTest, "Odyssey.Epos.Integration.CreateStoryboard.Assets.ClosedStoryboardLeavesTheEposLibrariesWithoutRootBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCreateStoryboardAssetsClosedStoryboardLeavesTheEposLibrariesWithoutRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !CreateAndOpenIntegrationStoryboard( Storyboard ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( UBoardSequenceEditorBlueprintLibrary::GetRootBoardSequence() != Storyboard.Root )
    {
        AddError( TEXT( "The root board of the Epos libraries is not the opened storyboard: the test cannot check that the libraries are given back" ) );
        return true;
    }

    // The editor is closed through the asset editor subsystem, like the user closing its tab
    Storyboard.Close();

    TestNull( TEXT( "The Epos libraries have no root board once the editor of the storyboard is closed" ), UBoardSequenceEditorBlueprintLibrary::GetRootBoardSequence() );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
