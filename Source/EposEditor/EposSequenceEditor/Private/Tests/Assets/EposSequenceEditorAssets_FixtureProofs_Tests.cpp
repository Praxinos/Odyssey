// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Proofs of the shared fixtures. Remove once the category files cover them.
//
// Tests of the kind Assets: they prove the sandboxes of Tests/EposSequenceEditorAssetTestUtils.h, which exist for the code creating
// real assets (the creation of a root board through the asset tools) or reading and writing files (the import of an image sequence).
// The assets are created in the sandbox folder of the module (Saved/Automation/Tmp/EposSequenceEditorTests),
// the files in Saved/Automation/Tmp/EposSequenceEditorTestFiles: both are emptied at the start and deleted at the end of each test.

#include "Math/Color.h"
#include "Misc/AutomationTest.h"
#include "Sections/MovieSceneSubSection.h"
#include "UObject/Package.h"

#include "Board/BoardSequence.h"
#include "EposSequenceEditorBlueprintLibrary.h"
#include "Import/ImportImageSequenceImporter.h"
#include "Import/ImportImageSequenceSettings.h"
#include "Import/ImportImageSequenceStruct.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorAssetTestUtils.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-106: a file pattern whose literal characters are special in a regular expression, a file whose name only holds the pattern;
// - EPOS-BUG-107: a keyword used twice in the file pattern;
// - EPOS-BUG-108: the order of the ids which are numbers without leading zeros;
// - EPOS-BUG-109: a folder where no file matches the pattern.

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsAssetsCreateRootBoardSequenceCreatesTheBoardInTheGivenFolderTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.Assets.CreateRootBoardSequenceCreatesTheBoardInTheGivenFolder", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsAssetsCreateRootBoardSequenceCreatesTheBoardInTheGivenFolderTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;

    const UBoardSequence* Board = UBoardSequenceEditorBlueprintLibrary::CreateRootBoardSequence( Storyboard.GetFolder(), TEXT( "TestRootBoard" ) );
    if( !TestNotNull( TEXT( "A root board is created in the folder of the test" ), Board ) )
    {
        return true;
    }

    TestEqual( TEXT( "The package of the new root board has the given name in the given folder" ), Board->GetPackage()->GetName(), FString( TEXT( "/Automation/EposSequenceEditorTests/TestRootBoard" ) ) );
    TestTrue( TEXT( "The new root board is known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( Board ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsAssetsStoryboardSandboxLeavesNoAssetBehindTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.Assets.StoryboardSandboxLeavesNoAssetBehind", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsAssetsStoryboardSandboxLeavesNoAssetBehindTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    bool bWasSaved = false;
    bool bWasRootOnDisk = false;
    bool bWasShotOnDisk = false;
    {
        FTestStoryboardSandbox Storyboard;
        Storyboard.CreateRoot();
        UShotSequence* Shot = Storyboard.CreateShot( TEXT( "Shot" ), 24 );
        FTestStoryboardSandbox::AddSection( Storyboard.Root, Shot, 0, 24 );

        bWasSaved = Storyboard.Save();
        bWasRootOnDisk = FTestStoryboardSandbox::IsOnDisk( Storyboard.Root );
        bWasShotOnDisk = FTestStoryboardSandbox::IsOnDisk( Shot );
    }

    // Without the files, the test would pass with a sandbox which never wrote anything
    if( !bWasSaved || !bWasRootOnDisk || !bWasShotOnDisk )
    {
        AddError( TEXT( "The root board and its shot are not saved in the folder of the test: the test cannot check that they are deleted" ) );
        return true;
    }

    TestFalse( TEXT( "The folder of the assets of the tests does not exist on disk once the sandbox is destroyed" ), FTestStoryboardSandbox::IsFolderOnDisk() );
    TestEqual( TEXT( "The asset registry knows no board in the folder of the assets of the tests once the sandbox is destroyed" ), FTestStoryboardSandbox::FindAssetsOfClassInFolder( UBoardSequence::StaticClass() ).Num(), 0 );
    TestEqual( TEXT( "The asset registry knows no shot in the folder of the assets of the tests once the sandbox is destroyed" ), FTestStoryboardSandbox::FindAssetsOfClassInFolder( UShotSequence::StaticClass() ).Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsAssetsImporterReadsThePanelsOfThePngFilesOfTheFolderTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.Assets.ImporterReadsThePanelsOfThePngFilesOfTheFolder", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsAssetsImporterReadsThePanelsOfThePngFilesOfTheFolderTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFileSandbox Files;
    if( !Files.WritePng( TEXT( "sh010-p01-12.png" ), 4, 2, FColor::Red ) || !Files.WritePng( TEXT( "sh010-p02-30.png" ), 4, 2, FColor::Blue ) )
    {
        AddError( TEXT( "The two images of the test are not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    FImportImageSequenceOptions Options;
    Options.ImageSequencePath.Path = FTestFileSandbox::GetDir();
    Options.FilePattern = TEXT( "{shot}-{panel}-{duration}.png" );

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( Options, ErrorMessage );
    const FImportImageSequenceStruct& ImageSequence = Importer.GetImageSequenceStruct();

    TestEqual( TEXT( "The import of a folder of two images named after the pattern raises no error" ), ErrorMessage, FString() );
    if( !TestEqual( TEXT( "The images, which name no board, are read as one board" ), ImageSequence.Boards.Num(), 1 ) )
    {
        return true;
    }
    if( !TestEqual( TEXT( "The two images of the shot 'sh010' are read as one shot" ), ImageSequence.Boards[0].Shots.Num(), 1 ) )
    {
        return true;
    }

    const FImportImageSequenceShot& Shot = ImageSequence.Boards[0].Shots[0];
    TestEqual( TEXT( "The shot has the id read in the names of the images" ), Shot.Id, FString( TEXT( "sh010" ) ) );
    if( !TestEqual( TEXT( "The shot has one panel for each image" ), Shot.Panels.Num(), 2 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The first panel has the id read in the name of the first image" ), Shot.Panels[0].Id, FString( TEXT( "p01" ) ) );
    TestEqual( TEXT( "The first panel lasts the 12 frames read in the name of the first image" ), Shot.Panels[0].Duration, 12 );
    TestEqual( TEXT( "The first panel has the path of the first image" ), Shot.Panels[0].Pathfile.FilePath, FTestFileSandbox::GetPath( TEXT( "sh010-p01-12.png" ) ) );
    TestEqual( TEXT( "The second panel has the id read in the name of the second image" ), Shot.Panels[1].Id, FString( TEXT( "p02" ) ) );
    TestEqual( TEXT( "The second panel lasts the 30 frames read in the name of the second image" ), Shot.Panels[1].Duration, 30 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsAssetsFileSandboxLeavesNoFileBehindTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.Assets.FileSandboxLeavesNoFileBehind", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsAssetsFileSandboxLeavesNoFileBehindTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    TArray<FString> FileNames;
    {
        FTestFileSandbox Files;
        Files.WritePng( TEXT( "image.png" ), 4, 2, FColor::Green );
        FileNames = Files.FindFiles();
    }

    // Without the file, the test would pass with a sandbox which never wrote anything
    if( FileNames.Num() != 1 || FileNames[0] != TEXT( "image.png" ) )
    {
        AddError( TEXT( "The image of the test is not written in the folder of the files of the tests: the test cannot check that it is deleted" ) );
        return true;
    }

    TestFalse( TEXT( "The folder of the files of the tests does not exist on disk once the sandbox is destroyed" ), FTestFileSandbox::IsDirOnDisk() );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
