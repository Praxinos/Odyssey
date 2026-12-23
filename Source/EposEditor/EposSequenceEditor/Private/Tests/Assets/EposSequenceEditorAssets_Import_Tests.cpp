// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the reading of a folder of images as the boards, shots and panels of a storyboard to import
// (Private/Import/ImportImageSequenceImporter.cpp: FImportImageSequenceImporter).
//
// Tests of the kind Assets: the importer lists the files of a folder on disk. The files are created in the folder of the files of the tests
// of the module (Saved/Automation/Tmp/EposSequenceEditorTestFiles), which is emptied at the start and deleted at the end of each test.
// The importer only reads the names of the files: their content (a small image of one color) is never decoded here.
//
// The refusal which needs no file (a folder which does not exist) is tested in Core/EposSequenceEditorCore_Import_Tests.cpp.

#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "Math/Color.h"
#include "Misc/AutomationTest.h"

#include "Import/ImportImageSequenceImporter.h"
#include "Import/ImportImageSequenceSettings.h"
#include "Import/ImportImageSequenceStruct.h"
#include "Tests/EposSequenceEditorAssetTestUtils.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-106: a file pattern whose literal characters are special in a regular expression, a file whose name only holds the pattern
//   (the names and the patterns used here only hold letters, digits, '-' and the '.' of the extension);
// - EPOS-BUG-107: a keyword used twice in the file pattern;
// - EPOS-BUG-108: the order of the ids which are numbers without leading zeros (the ids used here have the same length);
// - EPOS-BUG-109: a folder where no file is named after the pattern;
// - EPOS-BUG-110, EPOS-BUG-111, EPOS-BUG-112: the conversion of the read structure to boards, shots and animations (FImportImageSequenceConverter);
// - not listed yet (to add, same family as EPOS-BUG-113): a duration of 0 in the name of an image, which the importer replaces by the default
//   duration without error or warning (ImportImageSequenceImporter.cpp, 'else if( frame_duration > 0 )').
//
// Not tested either:
// - FImportImageSequenceConverter: it fills the cells of the created animations by drawing the images in a render target
//   (FOdysseyPainterEditorAnimationImport::ImportTextureSequence), and nothing is rendered by the editor of the tests (-nullrhi);
// - the same panel id read twice in a shot (two files giving the same ids): which file wins is not specified.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Write small images in the folder of the files of a test.
 *
 * @param Files         The folder of the files of the test.
 * @param FileNames     The names of the files to write, with their extension.
 * @return              Whether every file is written.
 */
static bool
WriteImportAssetsTestImages( const FTestFileSandbox& Files, const TArray<const TCHAR*>& FileNames )
{
    for( const TCHAR* FileName : FileNames )
    {
        if( !Files.WritePng( FileName, 4, 2, FColor::Red ) )
        {
            return false;
        }
    }

    return true;
}

/**
 * Return the options importing the folder of the files of the tests: the duration of the panels is not overridden.
 *
 * @param FilePattern   The pattern of the names of the images, like "{shot}-{panel}.png".
 */
static FImportImageSequenceOptions
MakeImportAssetsTestOptions( const TCHAR* FilePattern )
{
    FImportImageSequenceOptions Options;
    Options.ImageSequencePath.Path = FTestFileSandbox::GetDir();
    Options.FilePattern = FilePattern;

    return Options;
}

/**
 * Return the panel of a read structure which holds one board of one shot of one panel.
 *
 * @param ImageSequence     The structure read by the importer.
 * @return                  The panel, or null if the structure does not hold exactly one.
 */
static const FImportImageSequencePanel*
GetImportAssetsTestSinglePanel( const FImportImageSequenceStruct& ImageSequence )
{
    if( ImageSequence.Boards.Num() != 1 || ImageSequence.Boards[0].Shots.Num() != 1 || ImageSequence.Boards[0].Shots[0].Panels.Num() != 1 )
    {
        return nullptr;
    }

    return &ImageSequence.Boards[0].Shots[0].Panels[0];
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsImporterReadsTheIdsInTheNameOfTheImageTest, "Odyssey.Epos.SequenceEditor.Import.Assets.ImporterReadsTheIdsOfAPanelInTheNameOfItsImage", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsImporterReadsTheIdsInTheNameOfTheImageTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFileSandbox Files;
    if( !WriteImportAssetsTestImages( Files, { TEXT( "sh010-p01-12.png" ) } ) )
    {
        AddError( TEXT( "The image of the test is not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( MakeImportAssetsTestOptions( TEXT( "{shot}-{panel}-{duration}.png" ) ), ErrorMessage );

    TestEqual( TEXT( "The import of a folder holding one image named after the pattern raises no error" ), ErrorMessage, FString() );
    if( !TestEqual( TEXT( "The image is read as one board" ), Importer.GetImageSequenceStruct().Boards.Num(), 1 ) )
    {
        return true;
    }

    const FImportImageSequenceBoard& Board = Importer.GetImageSequenceStruct().Boards[0];
    if( !TestEqual( TEXT( "The image is read as one shot" ), Board.Shots.Num(), 1 ) )
    {
        return true;
    }

    const FImportImageSequenceShot& Shot = Board.Shots[0];
    TestEqual( TEXT( "The shot has the id written at the place of {shot} in the name of the image" ), Shot.Id, FString( TEXT( "sh010" ) ) );
    if( TestEqual( TEXT( "The image is read as one panel" ), Shot.Panels.Num(), 1 ) )
    {
        TestEqual( TEXT( "The panel has the id written at the place of {panel} in the name of the image" ), Shot.Panels[0].Id, FString( TEXT( "p01" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsImporterReadsTheDurationInTheNameOfTheImageTest, "Odyssey.Epos.SequenceEditor.Import.Assets.ImporterReadsTheDurationOfAPanelInTheNameOfItsImage", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsImporterReadsTheDurationInTheNameOfTheImageTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFileSandbox Files;
    if( !WriteImportAssetsTestImages( Files, { TEXT( "sh010-p01-12.png" ) } ) )
    {
        AddError( TEXT( "The image of the test is not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( MakeImportAssetsTestOptions( TEXT( "{shot}-{panel}-{duration}.png" ) ), ErrorMessage );

    const FImportImageSequencePanel* Panel = GetImportAssetsTestSinglePanel( Importer.GetImageSequenceStruct() );
    if( !TestNotNull( TEXT( "The image is read as one panel of one shot of one board" ), Panel ) )
    {
        return true;
    }

    TestEqual( TEXT( "The panel lasts the 12 frames written at the place of {duration} in the name of the image" ), Panel->Duration, 12 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsImporterGivesThePathOfTheImageTest, "Odyssey.Epos.SequenceEditor.Import.Assets.ImporterGivesThePathOfItsImageToAPanel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsImporterGivesThePathOfTheImageTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFileSandbox Files;
    if( !WriteImportAssetsTestImages( Files, { TEXT( "sh010-p01-12.png" ) } ) )
    {
        AddError( TEXT( "The image of the test is not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( MakeImportAssetsTestOptions( TEXT( "{shot}-{panel}-{duration}.png" ) ), ErrorMessage );

    const FImportImageSequencePanel* Panel = GetImportAssetsTestSinglePanel( Importer.GetImageSequenceStruct() );
    if( !TestNotNull( TEXT( "The image is read as one panel of one shot of one board" ), Panel ) )
    {
        return true;
    }

    TestEqual( TEXT( "The panel has the path of its image in the imported folder" ), Panel->Pathfile.FilePath, FTestFileSandbox::GetPath( TEXT( "sh010-p01-12.png" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsImporterReadsTheKeywordsWhereThePatternPutsThemTest, "Odyssey.Epos.SequenceEditor.Import.Assets.ImporterReadsEachValueWhereThePatternPutsItsKeyword", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsImporterReadsTheKeywordsWhereThePatternPutsThemTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFileSandbox Files;
    if( !WriteImportAssetsTestImages( Files, { TEXT( "12-p01-sh010.png" ) } ) )
    {
        AddError( TEXT( "The image of the test is not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    // The keywords are in another order than the one the importer declares them in: board, shot, panel, duration
    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( MakeImportAssetsTestOptions( TEXT( "{duration}-{panel}-{shot}.png" ) ), ErrorMessage );

    if( !TestEqual( TEXT( "The image is read as one board" ), Importer.GetImageSequenceStruct().Boards.Num(), 1 ) )
    {
        return true;
    }

    const FImportImageSequenceBoard& Board = Importer.GetImageSequenceStruct().Boards[0];
    if( !TestEqual( TEXT( "The image is read as one shot" ), Board.Shots.Num(), 1 ) )
    {
        return true;
    }

    const FImportImageSequenceShot& Shot = Board.Shots[0];
    TestEqual( TEXT( "The shot has the last value of the name, where the pattern puts {shot}" ), Shot.Id, FString( TEXT( "sh010" ) ) );
    if( TestEqual( TEXT( "The image is read as one panel" ), Shot.Panels.Num(), 1 ) )
    {
        TestEqual( TEXT( "The panel has the second value of the name, where the pattern puts {panel}" ), Shot.Panels[0].Id, FString( TEXT( "p01" ) ) );
        TestEqual( TEXT( "The panel lasts the first value of the name, where the pattern puts {duration}" ), Shot.Panels[0].Duration, 12 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsImporterGroupsThePanelsByShotTest, "Odyssey.Epos.SequenceEditor.Import.Assets.ImporterGroupsThePanelsByShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsImporterGroupsThePanelsByShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFileSandbox Files;
    if( !WriteImportAssetsTestImages( Files, { TEXT( "sh010-p01.png" ), TEXT( "sh010-p02.png" ), TEXT( "sh020-p01.png" ) } ) )
    {
        AddError( TEXT( "The three images of the test are not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( MakeImportAssetsTestOptions( TEXT( "{shot}-{panel}.png" ) ), ErrorMessage );

    if( !TestEqual( TEXT( "The images, which name no board, are read as one board" ), Importer.GetImageSequenceStruct().Boards.Num(), 1 ) )
    {
        return true;
    }

    const FImportImageSequenceBoard& Board = Importer.GetImageSequenceStruct().Boards[0];
    if( !TestEqual( TEXT( "The images of the shots 'sh010' and 'sh020' are read as two shots" ), Board.Shots.Num(), 2 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The shot 'sh010' holds one panel for each of its two images" ), Board.Shots[0].Panels.Num(), 2 );
    TestEqual( TEXT( "The shot 'sh020' holds one panel for its only image" ), Board.Shots[1].Panels.Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsImporterNamesAutoTheBoardOfAPatternWithoutBoardTest, "Odyssey.Epos.SequenceEditor.Import.Assets.ImporterNamesAutoTheBoardOfAPatternWithoutBoardKeyword", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsImporterNamesAutoTheBoardOfAPatternWithoutBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFileSandbox Files;
    if( !WriteImportAssetsTestImages( Files, { TEXT( "sh010-p01.png" ) } ) )
    {
        AddError( TEXT( "The image of the test is not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( MakeImportAssetsTestOptions( TEXT( "{shot}-{panel}.png" ) ), ErrorMessage );

    if( TestEqual( TEXT( "The image, which names no board, is read as one board" ), Importer.GetImageSequenceStruct().Boards.Num(), 1 ) )
    {
        TestEqual( TEXT( "The board of a pattern without {board} has the id 'auto'" ), Importer.GetImageSequenceStruct().Boards[0].Id, FString( TEXT( "auto" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsImporterGroupsTheShotsByBoardTest, "Odyssey.Epos.SequenceEditor.Import.Assets.ImporterGroupsTheShotsByBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsImporterGroupsTheShotsByBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFileSandbox Files;
    if( !WriteImportAssetsTestImages( Files, { TEXT( "bA-sh010-p01.png" ), TEXT( "bA-sh020-p01.png" ), TEXT( "bB-sh010-p01.png" ) } ) )
    {
        AddError( TEXT( "The three images of the test are not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( MakeImportAssetsTestOptions( TEXT( "{board}-{shot}-{panel}.png" ) ), ErrorMessage );

    const TArray<FImportImageSequenceBoard>& Boards = Importer.GetImageSequenceStruct().Boards;
    if( !TestEqual( TEXT( "The images of the boards 'bA' and 'bB' are read as two boards" ), Boards.Num(), 2 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The first board has the id written at the place of {board} in the names of its images" ), Boards[0].Id, FString( TEXT( "bA" ) ) );
    TestEqual( TEXT( "The board 'bA' holds its two shots" ), Boards[0].Shots.Num(), 2 );
    TestEqual( TEXT( "The second board has the id written at the place of {board} in the name of its image" ), Boards[1].Id, FString( TEXT( "bB" ) ) );
    // The shot 'sh010' of the board 'bB' is not the shot 'sh010' of the board 'bA'
    TestEqual( TEXT( "The board 'bB' holds its own shot, even if a shot of the board 'bA' has the same id" ), Boards[1].Shots.Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsPanelWithoutDurationLasts48FramesTest, "Odyssey.Epos.SequenceEditor.Import.Assets.PanelOfAPatternWithoutDurationKeywordLasts48Frames", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsPanelWithoutDurationLasts48FramesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFileSandbox Files;
    if( !WriteImportAssetsTestImages( Files, { TEXT( "sh010-p01.png" ) } ) )
    {
        AddError( TEXT( "The image of the test is not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( MakeImportAssetsTestOptions( TEXT( "{shot}-{panel}.png" ) ), ErrorMessage );

    const FImportImageSequencePanel* Panel = GetImportAssetsTestSinglePanel( Importer.GetImageSequenceStruct() );
    if( !TestNotNull( TEXT( "The image is read as one panel of one shot of one board" ), Panel ) )
    {
        return true;
    }

    TestEqual( TEXT( "A panel whose pattern holds no {duration} lasts 48 frames" ), Panel->Duration, 48 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsOverriddenDurationReplacesTheOneOfTheNameTest, "Odyssey.Epos.SequenceEditor.Import.Assets.OverriddenDurationReplacesTheDurationOfTheNameOfAnImage", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsOverriddenDurationReplacesTheOneOfTheNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFileSandbox Files;
    if( !WriteImportAssetsTestImages( Files, { TEXT( "sh010-p01-12.png" ) } ) )
    {
        AddError( TEXT( "The image of the test is not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    FImportImageSequenceOptions Options = MakeImportAssetsTestOptions( TEXT( "{shot}-{panel}-{duration}.png" ) );
    Options.bShouldOverrideDuration = true;
    Options.OverrideDuration = 7;

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( Options, ErrorMessage );

    const FImportImageSequencePanel* Panel = GetImportAssetsTestSinglePanel( Importer.GetImageSequenceStruct() );
    if( !TestNotNull( TEXT( "The image is read as one panel of one shot of one board" ), Panel ) )
    {
        return true;
    }

    TestEqual( TEXT( "With the duration overridden to 7 frames, a panel whose image is named with 12 frames lasts 7 frames" ), Panel->Duration, 7 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsOverrideDurationIsIgnoredWhenNotAskedTest, "Odyssey.Epos.SequenceEditor.Import.Assets.OverrideDurationIsIgnoredWhenTheOverrideIsNotAsked", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsOverrideDurationIsIgnoredWhenNotAskedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFileSandbox Files;
    if( !WriteImportAssetsTestImages( Files, { TEXT( "sh010-p01-12.png" ) } ) )
    {
        AddError( TEXT( "The image of the test is not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    FImportImageSequenceOptions Options = MakeImportAssetsTestOptions( TEXT( "{shot}-{panel}-{duration}.png" ) );
    Options.bShouldOverrideDuration = false;
    Options.OverrideDuration = 7;

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( Options, ErrorMessage );

    const FImportImageSequencePanel* Panel = GetImportAssetsTestSinglePanel( Importer.GetImageSequenceStruct() );
    if( !TestNotNull( TEXT( "The image is read as one panel of one shot of one board" ), Panel ) )
    {
        return true;
    }

    TestEqual( TEXT( "Without the override asked, a panel whose image is named with 12 frames lasts 12 frames, whatever the override duration is" ), Panel->Duration, 12 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsFileNotNamedAfterThePatternIsLeftOutTest, "Odyssey.Epos.SequenceEditor.Import.Assets.FileNotNamedAfterThePatternIsLeftOut", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsFileNotNamedAfterThePatternIsLeftOutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // 'notes.txt' holds none of the '-' of the pattern
    FTestFileSandbox Files;
    if( !WriteImportAssetsTestImages( Files, { TEXT( "notes.txt" ), TEXT( "sh010-p01-12.png" ) } ) )
    {
        AddError( TEXT( "The two files of the test are not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( MakeImportAssetsTestOptions( TEXT( "{shot}-{panel}-{duration}.png" ) ), ErrorMessage );

    TestEqual( TEXT( "A file which is not named after the pattern raises no error next to one which is" ), ErrorMessage, FString() );
    if( !TestEqual( TEXT( "The two files are read as one board" ), Importer.GetImageSequenceStruct().Boards.Num(), 1 ) )
    {
        return true;
    }

    const FImportImageSequenceBoard& Board = Importer.GetImageSequenceStruct().Boards[0];
    if( TestEqual( TEXT( "Only the file named after the pattern gives a shot" ), Board.Shots.Num(), 1 ) )
    {
        TestEqual( TEXT( "Only the file named after the pattern gives a panel" ), Board.Shots[0].Panels.Num(), 1 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsPatternWithoutShotKeywordIsRefusedTest, "Odyssey.Epos.SequenceEditor.Import.Assets.PatternWithoutShotKeywordIsRefused", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsPatternWithoutShotKeywordIsRefusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFileSandbox Files;
    if( !WriteImportAssetsTestImages( Files, { TEXT( "p01-12.png" ) } ) )
    {
        AddError( TEXT( "The image of the test is not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( MakeImportAssetsTestOptions( TEXT( "{panel}-{duration}.png" ) ), ErrorMessage );

    TestFalse( TEXT( "The import with a pattern which holds no {shot} raises an error" ), ErrorMessage.IsEmpty() );
    TestEqual( TEXT( "The import with a pattern which holds no {shot} reads no board" ), Importer.GetImageSequenceStruct().Boards.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsPatternWithoutPanelKeywordIsRefusedTest, "Odyssey.Epos.SequenceEditor.Import.Assets.PatternWithoutPanelKeywordIsRefused", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsPatternWithoutPanelKeywordIsRefusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFileSandbox Files;
    if( !WriteImportAssetsTestImages( Files, { TEXT( "sh010-12.png" ) } ) )
    {
        AddError( TEXT( "The image of the test is not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( MakeImportAssetsTestOptions( TEXT( "{shot}-{duration}.png" ) ), ErrorMessage );

    TestFalse( TEXT( "The import with a pattern which holds no {panel} raises an error" ), ErrorMessage.IsEmpty() );
    TestEqual( TEXT( "The import with a pattern which holds no {panel} reads no board" ), Importer.GetImageSequenceStruct().Boards.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsEmptyFolderIsRefusedTest, "Odyssey.Epos.SequenceEditor.Import.Assets.EmptyFolderIsRefused", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsEmptyFolderIsRefusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The folder exists and holds no file
    FTestFileSandbox Files;
    if( !FTestFileSandbox::IsDirOnDisk() )
    {
        AddError( TEXT( "The folder of the files of the tests is not created: the test cannot run" ) );
        return true;
    }

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( MakeImportAssetsTestOptions( TEXT( "{shot}-{panel}.png" ) ), ErrorMessage );

    TestFalse( TEXT( "The import of a folder which holds no file raises an error" ), ErrorMessage.IsEmpty() );
    TestEqual( TEXT( "The import of a folder which holds no file reads no board" ), Importer.GetImageSequenceStruct().Boards.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsBoardsAreSortedByIdTest, "Odyssey.Epos.SequenceEditor.Import.Assets.BoardsAreSortedById", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsBoardsAreSortedByIdTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The files are listed by name: the image of the board 'bB' is read before the one of the board 'bA'
    FTestFileSandbox Files;
    if( !WriteImportAssetsTestImages( Files, { TEXT( "sh010-bB-p01.png" ), TEXT( "sh020-bA-p01.png" ) } ) )
    {
        AddError( TEXT( "The two images of the test are not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( MakeImportAssetsTestOptions( TEXT( "{shot}-{board}-{panel}.png" ) ), ErrorMessage );

    const TArray<FImportImageSequenceBoard>& Boards = Importer.GetImageSequenceStruct().Boards;
    if( !TestEqual( TEXT( "The images of the boards 'bA' and 'bB' are read as two boards" ), Boards.Num(), 2 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The first board is 'bA', even if its image is read after the one of 'bB'" ), Boards[0].Id, FString( TEXT( "bA" ) ) );
    TestEqual( TEXT( "The second board is 'bB'" ), Boards[1].Id, FString( TEXT( "bB" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsShotsAreSortedByIdTest, "Odyssey.Epos.SequenceEditor.Import.Assets.ShotsAreSortedById", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsShotsAreSortedByIdTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The files are listed by name: the image of the shot 'sh020' is read before the one of the shot 'sh010'
    FTestFileSandbox Files;
    if( !WriteImportAssetsTestImages( Files, { TEXT( "p01-sh020.png" ), TEXT( "p02-sh010.png" ) } ) )
    {
        AddError( TEXT( "The two images of the test are not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( MakeImportAssetsTestOptions( TEXT( "{panel}-{shot}.png" ) ), ErrorMessage );

    if( !TestEqual( TEXT( "The images, which name no board, are read as one board" ), Importer.GetImageSequenceStruct().Boards.Num(), 1 ) )
    {
        return true;
    }

    const TArray<FImportImageSequenceShot>& Shots = Importer.GetImageSequenceStruct().Boards[0].Shots;
    if( !TestEqual( TEXT( "The images of the shots 'sh010' and 'sh020' are read as two shots" ), Shots.Num(), 2 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The first shot is 'sh010', even if its image is read after the one of 'sh020'" ), Shots[0].Id, FString( TEXT( "sh010" ) ) );
    TestEqual( TEXT( "The second shot is 'sh020'" ), Shots[1].Id, FString( TEXT( "sh020" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportAssetsPanelsAreSortedByIdTest, "Odyssey.Epos.SequenceEditor.Import.Assets.PanelsAreSortedById", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportAssetsPanelsAreSortedByIdTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The files are listed by name: the image of the panel 'p02' is read before the one of the panel 'p01'
    FTestFileSandbox Files;
    if( !WriteImportAssetsTestImages( Files, { TEXT( "10-sh010-p02.png" ), TEXT( "20-sh010-p01.png" ) } ) )
    {
        AddError( TEXT( "The two images of the test are not written in the folder of the files of the tests: the test cannot run" ) );
        return true;
    }

    FString ErrorMessage;
    const FImportImageSequenceImporter Importer( MakeImportAssetsTestOptions( TEXT( "{duration}-{shot}-{panel}.png" ) ), ErrorMessage );

    const TArray<FImportImageSequenceBoard>& Boards = Importer.GetImageSequenceStruct().Boards;
    if( !TestEqual( TEXT( "The images, which name no board, are read as one board" ), Boards.Num(), 1 ) )
    {
        return true;
    }
    if( !TestEqual( TEXT( "The two images of the shot 'sh010' are read as one shot" ), Boards[0].Shots.Num(), 1 ) )
    {
        return true;
    }

    const TArray<FImportImageSequencePanel>& Panels = Boards[0].Shots[0].Panels;
    if( !TestEqual( TEXT( "The shot holds one panel for each of its two images" ), Panels.Num(), 2 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The first panel is 'p01', even if its image is read after the one of 'p02'" ), Panels[0].Id, FString( TEXT( "p01" ) ) );
    TestEqual( TEXT( "The second panel is 'p02'" ), Panels[1].Id, FString( TEXT( "p02" ) ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
