// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Proofs of the integration fixture. Remove once the scenario files cover them.
//
// They prove FTestIntegrationStoryboard (Tests/EposSequenceEditorIntegrationTestUtils.h): the storyboard of several levels built with the tools,
// its content (camera, animation, note), its opening in the real editor, directly or through the asset definition of a shot, its save and reload,
// and what it leaves behind.
// Modules crossed: EposSequenceEditor (factories, asset definitions, editor, libraries), EposTracksEditor (tools), EposNamingConvention
// (folders and names of the created assets), EposSequence, EposTracks and EposNote (the assets and their sections).
//
// Tests of the kind Assets: the storyboard and everything the tools create for it are real assets, created through the asset tools and the naming
// convention in the sandbox folder of the module (Saved/Automation/Tmp/EposSequenceEditorTests), emptied at the start and deleted at the end of each test.

#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "MovieSceneSequence.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "EposSequenceEditorBlueprintLibrary.h"
#include "OdysseyAnimation.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Tests/EposSequenceEditorIntegrationTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-055: two Sequencers opened on boards at the same time;
// - EPOS-BUG-079: the editor found for a root asset cast to the Epos editor without a type check, by the asset definitions;
// - EPOS-BUG-405, EPOS-BUG-406, EPOS-BUG-410, EPOS-BUG-411: the focus of the opened asset when a board plays the same sequence twice,
//   or when an element of the path to the asset is not played.

// Every frame below is a displayed frame of the storyboard: 1 displayed frame = 1000 ticks.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** Return the name a section of a board shows, or an empty text when the section is not a board section. */
static FString
GetIntegrationSectionName( const UMovieSceneSubSection* Section )
{
    const UMovieSceneCinematicBoardSection* BoardSection = Cast<UMovieSceneCinematicBoardSection>( Section );

    return BoardSection ? BoardSection->GetBoardDisplayName() : FString();
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Storyboard built with the tools
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationFixtureProofsAssetsBuiltStoryboardPlaysTwoBoardsOfTwoShotsTest, "Odyssey.Epos.Integration.FixtureProofs.Assets.BuiltStoryboardPlaysTwoBoardsOfTwoShots", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationFixtureProofsAssetsBuiltStoryboardPlaysTwoBoardsOfTwoShotsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    if( !TestEqual( TEXT( "The storyboard built with 2 boards plays 2 boards" ), Storyboard.BoardSections.Num(), 2 )
        || !TestEqual( TEXT( "The storyboard built with 2 boards of 2 shots plays 4 shots" ), Storyboard.ShotSections.Num(), 4 ) )
    {
        return true;
    }

    // 2 boards of 2 shots of 24 frames: each board lasts 48 frames
    TestTrue( TEXT( "The first board covers the frames [0, 48) of the storyboard" ), Storyboard.BoardSections[0]->GetTrueRange() == FramesToRange( 0, 48 ) );
    TestTrue( TEXT( "The second board covers the frames [48, 96) of the storyboard" ), Storyboard.BoardSections[1]->GetTrueRange() == FramesToRange( 48, 96 ) );
    TestTrue( TEXT( "The first shot of the first board covers the frames [0, 24) of its board" ), Storyboard.ShotSections[0]->GetTrueRange() == FramesToRange( 0, 24 ) );
    TestTrue( TEXT( "The second shot of the first board covers the frames [24, 48) of its board" ), Storyboard.ShotSections[1]->GetTrueRange() == FramesToRange( 24, 48 ) );
    TestTrue( TEXT( "The first shot of the second board covers the frames [0, 24) of its board" ), Storyboard.ShotSections[2]->GetTrueRange() == FramesToRange( 0, 24 ) );
    TestTrue( TEXT( "The second shot of the second board covers the frames [24, 48) of its board" ), Storyboard.ShotSections[3]->GetTrueRange() == FramesToRange( 24, 48 ) );
    TestTrue( TEXT( "The storyboard lasts the 96 frames of its two boards" ), Storyboard.Root->GetMovieScene()->GetPlaybackRange() == FramesToRange( 0, 96 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationFixtureProofsAssetsBuiltStoryboardNamesItsSequencesInTheOrderOfTheirCreationTest, "Odyssey.Epos.Integration.FixtureProofs.Assets.BuiltStoryboardNamesItsSequencesInTheOrderOfTheirCreation", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationFixtureProofsAssetsBuiltStoryboardNamesItsSequencesInTheOrderOfTheirCreationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( Storyboard.BoardSections.Num() != 2 || Storyboard.ShotSections.Num() != 4 )
    {
        AddError( TEXT( "The storyboard does not play 2 boards of 2 shots: the test cannot run" ) );
        return true;
    }

    // Naming convention settings of the fixture: boards "tb_{board-index}" from 7 by steps of 5 on 3 digits;
    // shots "ts_{shot-index}_{take-index}" from 8 by steps of 6 on 5 digits, take 3 on 3 digits. The shot index goes on from a board to the next one
    TestEqual( TEXT( "The first board has the first board index" ), GetIntegrationSectionName( Storyboard.BoardSections[0] ), FString( TEXT( "tb_007" ) ) );
    TestEqual( TEXT( "The second board has the first board index plus one step" ), GetIntegrationSectionName( Storyboard.BoardSections[1] ), FString( TEXT( "tb_012" ) ) );
    TestEqual( TEXT( "The first shot of the first board has the first shot index" ), GetIntegrationSectionName( Storyboard.ShotSections[0] ), FString( TEXT( "ts_00008_003" ) ) );
    TestEqual( TEXT( "The second shot of the first board has the first shot index plus one step" ), GetIntegrationSectionName( Storyboard.ShotSections[1] ), FString( TEXT( "ts_00014_003" ) ) );
    TestEqual( TEXT( "The first shot of the second board has the first shot index plus two steps" ), GetIntegrationSectionName( Storyboard.ShotSections[2] ), FString( TEXT( "ts_00020_003" ) ) );
    TestEqual( TEXT( "The second shot of the second board has the first shot index plus three steps" ), GetIntegrationSectionName( Storyboard.ShotSections[3] ), FString( TEXT( "ts_00026_003" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationFixtureProofsAssetsBuiltStoryboardCreatesItsSequencesInItsPrivateFolderTest, "Odyssey.Epos.Integration.FixtureProofs.Assets.BuiltStoryboardCreatesItsSequencesInItsPrivateFolder", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationFixtureProofsAssetsBuiltStoryboardCreatesItsSequencesInItsPrivateFolderTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( Storyboard.Boards.Num() != 2 || Storyboard.Shots.Num() != 4 )
    {
        AddError( TEXT( "The storyboard does not play 2 boards of 2 shots: the test cannot run" ) );
        return true;
    }

    const FString PrivateFolder( TEXT( "/Automation/EposSequenceEditorTests/IntegrationStoryboard_Private" ) );
    TestEqual( TEXT( "The storyboard is the asset 'IntegrationStoryboard' of the sandbox folder" ), Storyboard.Root->GetPackage()->GetName(), FString( TEXT( "/Automation/EposSequenceEditorTests/IntegrationStoryboard" ) ) );
    TestEqual( TEXT( "The first board is created in the private folder of the storyboard" ), FTestStoryboardSandbox::GetFolderOf( Storyboard.Boards[0] ), PrivateFolder );
    TestEqual( TEXT( "The second board is created in the private folder of the storyboard" ), FTestStoryboardSandbox::GetFolderOf( Storyboard.Boards[1] ), PrivateFolder );
    TestEqual( TEXT( "The first shot of the first board is created in the private folder of the storyboard" ), FTestStoryboardSandbox::GetFolderOf( Storyboard.Shots[0] ), PrivateFolder );
    TestEqual( TEXT( "The second shot of the second board is created in the private folder of the storyboard" ), FTestStoryboardSandbox::GetFolderOf( Storyboard.Shots[3] ), PrivateFolder );

    return true;
}

//---
// Content of the shots
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationFixtureProofsAssetsAddCameraWithAnimationCreatesOneAnimationAssetTest, "Odyssey.Epos.Integration.FixtureProofs.Assets.AddCameraWithAnimationCreatesOneAnimationAsset", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationFixtureProofsAssetsAddCameraWithAnimationCreatesOneAnimationAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( Storyboard.Sandbox.FindAssets( UOdysseyAnimation::StaticClass() ).Num() != 0 )
    {
        AddError( TEXT( "The sandbox folder already holds an animation asset: the test cannot run" ) );
        return true;
    }

    // The last shot: the second one of the second board
    const bool bHasCamera = Storyboard.AddCameraWithAnimation( 3 );

    TestTrue( TEXT( "The last shot of the storyboard has a camera once a camera with an animation is added to it" ), bHasCamera );
    TestEqual( TEXT( "The sandbox folder holds 1 animation asset once a camera with an animation is added to a shot" ), Storyboard.Sandbox.FindAssets( UOdysseyAnimation::StaticClass() ).Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationFixtureProofsAssetsAddNoteCreatesOneNoteAssetTest, "Odyssey.Epos.Integration.FixtureProofs.Assets.AddNoteCreatesOneNoteAsset", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationFixtureProofsAssetsAddNoteCreatesOneNoteAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( Storyboard.Sandbox.FindAssets( UStoryNote::StaticClass() ).Num() != 0 )
    {
        AddError( TEXT( "The sandbox folder already holds a note asset: the test cannot run" ) );
        return true;
    }

    // The second shot of the first board
    const bool bHasNote = Storyboard.AddNote( 1 );

    TestTrue( TEXT( "The second shot of the storyboard has one note more once a note is added to it" ), bHasNote );
    TestEqual( TEXT( "The sandbox folder holds 1 note asset once a note is added to a shot" ), Storyboard.Sandbox.FindAssets( UStoryNote::StaticClass() ).Num(), 1 );

    return true;
}

//---
// Real editor
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationFixtureProofsAssetsStoryboardBuiltInTheRealEditorFocusesItsLastShotTest, "Odyssey.Epos.Integration.FixtureProofs.Assets.StoryboardBuiltInTheRealEditorFocusesItsLastShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationFixtureProofsAssetsStoryboardBuiltInTheRealEditorFocusesItsLastShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInEditor() || !Storyboard.BuildHierarchy() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( Storyboard.Shots.Num() != 4 )
    {
        AddError( TEXT( "The storyboard does not play 4 shots: the test cannot run" ) );
        return true;
    }

    const bool bIsFocused = Storyboard.FocusShot( 3 );

    TestTrue( TEXT( "The last shot of the storyboard built in the real editor is focused through its board" ), bIsFocused );
    TestTrue( TEXT( "The focused sequence of the Epos libraries is the last shot of the storyboard built in the real editor" ), UEposSequenceEditorBlueprintLibrary::GetFocusedEposSequence() == Storyboard.Shots[3] );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationFixtureProofsAssetsShotOpenedThroughItsAssetDefinitionOpensTheEditorOfTheStoryboardTest, "Odyssey.Epos.Integration.FixtureProofs.Assets.ShotOpenedThroughItsAssetDefinitionOpensTheEditorOfTheStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationFixtureProofsAssetsShotOpenedThroughItsAssetDefinitionOpensTheEditorOfTheStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() || !Storyboard.Save() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( Storyboard.Shots.Num() != 4 )
    {
        AddError( TEXT( "The storyboard does not play 4 shots: the test cannot run" ) );
        return true;
    }
    Storyboard.Close();

    // The last shot: the second one of the second board
    const bool bIsOpened = Storyboard.OpenAssetInEditor( Storyboard.Shots[3] );

    if( TestTrue( TEXT( "The asset definition of the shots opens the editor of the storyboard for a shot played two boards below it" ), bIsOpened ) )
    {
        TestTrue( TEXT( "The editor opened for the shot plays the storyboard as root sequence" ), Storyboard.GetSequencer()->GetRootMovieSceneSequence() == Storyboard.Root );
        TestTrue( TEXT( "The editor opened for the shot focuses the shot" ), Storyboard.GetSequencer()->GetFocusedMovieSceneSequence() == Storyboard.Shots[3] );
    }

    return true;
}

//---
// Save and reload
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationFixtureProofsAssetsReloadedStoryboardPlaysTheSequencesReadFromItsFilesTest, "Odyssey.Epos.Integration.FixtureProofs.Assets.ReloadedStoryboardPlaysTheSequencesReadFromItsFiles", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationFixtureProofsAssetsReloadedStoryboardPlaysTheSequencesReadFromItsFilesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    const bool bIsReloaded = Storyboard.Reload();

    if( !TestTrue( TEXT( "The storyboard built with the tools is saved, unloaded and loaded again from its files" ), bIsReloaded ) )
    {
        return true;
    }

    if( TestEqual( TEXT( "The reloaded storyboard plays the 2 boards it was built with" ), Storyboard.BoardSections.Num(), 2 )
        && TestEqual( TEXT( "The reloaded storyboard plays the 4 shots it was built with" ), Storyboard.ShotSections.Num(), 4 ) )
    {
        TestTrue( TEXT( "The second board of the reloaded storyboard covers the frames [48, 96)" ), Storyboard.BoardSections[1]->GetTrueRange() == FramesToRange( 48, 96 ) );
        TestTrue( TEXT( "The last shot of the reloaded storyboard covers the frames [24, 48) of its board" ), Storyboard.ShotSections[3]->GetTrueRange() == FramesToRange( 24, 48 ) );
        TestEqual( TEXT( "The last shot of the reloaded storyboard keeps its name" ), GetIntegrationSectionName( Storyboard.ShotSections[3] ), FString( TEXT( "ts_00026_003" ) ) );
    }

    const bool bIsOpenedAgain = Storyboard.OpenInSequencer();
    TestTrue( TEXT( "The reloaded storyboard is opened again in a Sequencer" ), bIsOpenedAgain );

    return true;
}

//---
// What the fixture leaves
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationFixtureProofsAssetsIntegrationStoryboardLeavesNothingBehindTest, "Odyssey.Epos.Integration.FixtureProofs.Assets.IntegrationStoryboardLeavesNothingBehind", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationFixtureProofsAssetsIntegrationStoryboardLeavesNothingBehindTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    bool bWasBuilt = false;
    bool bWasRootOnDisk = false;
    bool bWasLastShotOnDisk = false;
    {
        FTestIntegrationStoryboard Storyboard;

        // The content is added in the bare Sequencer, then the storyboard is opened in the real editor: see the limits of the fixture
        bWasBuilt = Storyboard.CreateRoot() && Storyboard.OpenInSequencer() && Storyboard.BuildHierarchy() && Storyboard.AddCameraWithAnimation( 0 );
        Storyboard.Close();
        bWasBuilt = bWasBuilt && Storyboard.OpenInEditor() && Storyboard.Save();
        bWasRootOnDisk = bWasBuilt && FTestStoryboardSandbox::IsOnDisk( Storyboard.Root );
        bWasLastShotOnDisk = bWasBuilt && FTestStoryboardSandbox::IsOnDisk( Storyboard.Shots.Last() );
    }

    // Without the files and the opened editor, the test would pass with a fixture which never created anything
    if( !bWasBuilt || !bWasRootOnDisk || !bWasLastShotOnDisk )
    {
        AddError( TEXT( "The storyboard is not built, opened in the real editor then saved in the sandbox folder: the test cannot check that nothing is left" ) );
        return true;
    }

    TestFalse( TEXT( "The sandbox folder does not exist on disk once the storyboard of the integration tests is destroyed" ), FTestStoryboardSandbox::IsFolderOnDisk() );
    TestEqual( TEXT( "The asset registry knows no board in the sandbox folder once the storyboard of the integration tests is destroyed" ), FTestStoryboardSandbox::FindAssetsOfClassInFolder( UBoardSequence::StaticClass() ).Num(), 0 );
    TestEqual( TEXT( "The asset registry knows no shot in the sandbox folder once the storyboard of the integration tests is destroyed" ), FTestStoryboardSandbox::FindAssetsOfClassInFolder( UShotSequence::StaticClass() ).Num(), 0 );
    TestEqual( TEXT( "The asset registry knows no animation in the sandbox folder once the storyboard of the integration tests is destroyed" ), FTestStoryboardSandbox::FindAssetsOfClassInFolder( UOdysseyAnimation::StaticClass() ).Num(), 0 );
    TestFalse( TEXT( "The Epos libraries have no Sequencer once the storyboard of the integration tests is destroyed" ), UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().IsValid() );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
