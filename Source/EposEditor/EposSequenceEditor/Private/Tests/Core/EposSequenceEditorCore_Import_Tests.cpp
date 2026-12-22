// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the import of an image sequence which need no file (Private/Import):
// the options of the import (ImportImageSequenceSettings.cpp) and the refusal by the importer of a folder which does not exist (ImportImageSequenceImporter.cpp).
//
// The reading of a folder of images is tested in Assets/EposSequenceEditorAssets_Import_Tests.cpp.

#include "Containers/UnrealString.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"

#include "Import/ImportImageSequenceImporter.h"
#include "Import/ImportImageSequenceSettings.h"
#include "Import/ImportImageSequenceStruct.h"
#include "PatternKeywordList.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-109: a folder where no file is named after the pattern;
// - EPOS-BUG-110, EPOS-BUG-111, EPOS-BUG-112: the conversion of the read structure to boards, shots and animations (FImportImageSequenceConverter);
// - EPOS-BUG-113: the duration typed in the tile of a panel (negative, null or decimal number);
// - EPOS-BUG-114: the thumbnail and the brush of the item of a panel (FImportPanelItem::CreateThumbnail), which also creates a texture.
//
// Not tested either:
// - FImportImageSequenceConverter: it fills the cells of the created animations by drawing the images in a render target
//   (FOdysseyPainterEditorAnimationImport::ImportTextureSequence), and nothing is rendered by the editor of the tests (-nullrhi);
// - the tile of a panel to import (SImportPanelTileView): its texts, tooltip, padding, brushes and the commit of a typed duration are private functions
//   given to attributes of inner widgets, which Slate only reads again when the tile is laid out in a window (kind Driven, or access to the private functions);
// - UImportImageSequenceUISettings::SetThumbnailScaleMultiplier: it saves the configuration file of the user;
// - FImportImageSequenceOptionsCustomization: it needs a details view;
// - the import without folder: with the test folders of this pass, only the text of its error tells it from the import of a folder without file,
//   and the texts of the errors are not asserted.

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportOptionsKnowTheKeywordsOfTheFilePatternTest, "Odyssey.Epos.SequenceEditor.Import.OptionsKnowTheKeywordsOfTheFilePattern", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportOptionsKnowTheKeywordsOfTheFilePatternTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // These keywords are the ones the user types in the file pattern, which is saved in the configuration file
    const FImportImageSequenceOptions Options;

    TestEqual( TEXT( "The keyword of the id of the board is {board}" ), Options.mPatternKeywordLists.GetKeyword( EImportImageSequencePatternKeyword::BoardId ).mKeywordWithBraces, FString( TEXT( "{board}" ) ) );
    TestEqual( TEXT( "The keyword of the id of the shot is {shot}" ), Options.mPatternKeywordLists.GetKeyword( EImportImageSequencePatternKeyword::ShotId ).mKeywordWithBraces, FString( TEXT( "{shot}" ) ) );
    TestEqual( TEXT( "The keyword of the id of the panel is {panel}" ), Options.mPatternKeywordLists.GetKeyword( EImportImageSequencePatternKeyword::PanelId ).mKeywordWithBraces, FString( TEXT( "{panel}" ) ) );
    TestEqual( TEXT( "The keyword of the duration of the panel is {duration}" ), Options.mPatternKeywordLists.GetKeyword( EImportImageSequencePatternKeyword::Duration ).mKeywordWithBraces, FString( TEXT( "{duration}" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportImporterRefusesAFolderWhichDoesNotExistTest, "Odyssey.Epos.SequenceEditor.Import.ImporterRefusesAFolderWhichDoesNotExist", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportImporterRefusesAFolderWhichDoesNotExistTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // A folder no test creates
    const FString MissingDir = FPaths::ConvertRelativePathToFull( FPaths::Combine( FPaths::AutomationTransientDir(), TEXT( "EposSequenceEditorImportMissingFolder" ) ) );
    if( IFileManager::Get().DirectoryExists( *MissingDir ) )
    {
        AddError( TEXT( "The folder 'EposSequenceEditorImportMissingFolder' exists in the folder of the automation tests: the test cannot run" ) );
        return true;
    }

    FImportImageSequenceOptions Options;
    Options.ImageSequencePath.Path = MissingDir;
    Options.FilePattern = TEXT( "{shot}-{panel}.png" );

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( Options, ErrorMessage );

    TestFalse( TEXT( "The import of a folder which does not exist raises an error" ), ErrorMessage.IsEmpty() );
    TestEqual( TEXT( "The import of a folder which does not exist reads no board" ), Importer.GetImageSequenceStruct().Boards.Num(), 0 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
