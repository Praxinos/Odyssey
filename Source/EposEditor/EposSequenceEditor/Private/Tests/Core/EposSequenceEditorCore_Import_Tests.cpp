// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the import of an image sequence which need no file (Private/Import):
// - the options of the import (ImportImageSequenceSettings.cpp);
// - the refusal by the importer of a folder which does not exist (ImportImageSequenceImporter.cpp);
// - the tile of a panel to import (SImportPanelTileView.cpp), built out of any window: its tooltip, its duration and the gap on its right;
// - the durations computed by the converter of the read structure (ImportImageSequenceConverter.cpp).
//
// The private functions are called through the access of the tests (Tests/Access).
//
// The reading of a folder of images is tested in Assets/EposSequenceEditorAssets_Import_Tests.cpp.

#include "Brushes/SlateNoResource.h"
#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "Internationalization/Text.h"
#include "Layout/Margin.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Templates/SharedPointer.h"
#include "Types/SlateEnums.h"
#include "Widgets/Views/STableViewBase.h"
#include "Widgets/Views/STileView.h"

#include "Board/BoardSequence.h"
#include "Import/ImportImageSequenceConverter.h"
#include "Import/ImportImageSequenceImporter.h"
#include "Import/ImportImageSequenceSettings.h"
#include "Import/ImportImageSequenceStruct.h"
#include "Import/SImportPanelTileView.h"
#include "PatternKeywordList.h"
#include "Tests/Access/EposSequenceEditorTestAccess_ImportImageSequenceConverter.h"
#include "Tests/Access/EposSequenceEditorTestAccess_ImportPanelTileView.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-109: a folder where no file is named after the pattern;
// - EPOS-BUG-110, EPOS-BUG-111, EPOS-BUG-112: the conversion of the read structure to boards, shots and animations (FImportImageSequenceConverter);
// - EPOS-BUG-113: the duration typed in the tile of a panel (negative, null or decimal number): the durations typed here are positive integers;
// - EPOS-BUG-114: the thumbnail and the brush of the item of a panel (FImportPanelItem::CreateThumbnail), which also creates a texture;
// - EPOS-BUG-449: which boards and shots are the even ones (only the alternation between two following boards or shots is asserted);
// - EPOS-BUG-444, EPOS-BUG-450: the gap between two boards (SImportPanelTileView::GetBoardPadding is never used);
// - not listed yet: the gap between two shots of the same id in two following boards, a duration of 1000 frames or more shown with a group separator
//   (the durations used here are under 1000).
//
// Not tested either:
// - the boards, shots and animations created by FImportImageSequenceConverter: it fills the cells of the created animations by drawing the images
//   in a render target (FOdysseyPainterEditorAnimationImport::ImportTextureSequence), and nothing is rendered by the editor of the tests (-nullrhi).
//   Its durations are tested on a converter given a structure with nothing to create;
// - the brushes of the tile of a panel: they only show the parity of its board and of its shot;
// - UImportImageSequenceUISettings: its getter only returns its member, and its setter saves the configuration file of the user;
// - FImportImageSequenceOptionsCustomization: its tooltip reads options only given by a details view;
// - the import without folder: with the test folders of this pass, only the text of its error tells it from the import of a folder without file,
//   and the texts of the errors are not asserted.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * The panels of an image sequence to import with one item per panel, like the dialog of the new storyboards builds them, and the tiles of these items.
 *
 * The tiles are built for a tile view which is never put in a window: nothing is laid out nor drawn. No thumbnail is created.
 *
 *   Item 0:    board "b1"    shot "sh010"    panel "p01"    12 frames    C:/EposTests/b1-sh010-p01.png
 *   Item 1:    board "b1"    shot "sh010"    panel "p02"    24 frames
 *   Item 2:    board "b1"    shot "sh020"    panel "p01"    48 frames
 *   Item 3:    board "b1"    shot "sh030"    panel "p01"    48 frames
 *   Item 4:    board "b2"    shot "sh040"    panel "p01"    48 frames
 *   Item 5:    board "b3"    shot "sh050"    panel "p01"    48 frames
 *
 * The file of the panel of the item 0 is never read: only its path is shown.
 */
struct FImportCoreTestPanelTiles
{
    FImportCoreTestPanelTiles()
        : OwnerTable( SNew( STileView<TSharedPtr<FImportPanelItem>> )
                      .ListItemsSource( &Items )
                      .SelectionMode( ESelectionMode::None )
                      .OnGenerateTile_Static( &SImportPanelTileView::BuildTile, const_cast<const TArray<TSharedPtr<FImportPanelItem>>*>( &Items ) ) )
    {
        // The whole structure is built before the items: they keep pointers to its boards, shots and panels
        ImageSequence.Boards.SetNum( 3 );

        FImportImageSequenceBoard& FirstBoard = ImageSequence.Boards[0];
        FirstBoard.Id = TEXT( "b1" );
        FirstBoard.Shots.SetNum( 3 );
        FirstBoard.Shots[0].Id = TEXT( "sh010" );
        FirstBoard.Shots[0].Panels.SetNum( 2 );
        FirstBoard.Shots[0].Panels[0].Id = TEXT( "p01" );
        FirstBoard.Shots[0].Panels[0].Pathfile.FilePath = TEXT( "C:/EposTests/b1-sh010-p01.png" );
        FirstBoard.Shots[0].Panels[0].Duration = 12;
        FirstBoard.Shots[0].Panels[1].Id = TEXT( "p02" );
        FirstBoard.Shots[0].Panels[1].Duration = 24;
        FirstBoard.Shots[1].Id = TEXT( "sh020" );
        FirstBoard.Shots[1].Panels.SetNum( 1 );
        FirstBoard.Shots[1].Panels[0].Id = TEXT( "p01" );
        FirstBoard.Shots[2].Id = TEXT( "sh030" );
        FirstBoard.Shots[2].Panels.SetNum( 1 );
        FirstBoard.Shots[2].Panels[0].Id = TEXT( "p01" );

        FImportImageSequenceBoard& SecondBoard = ImageSequence.Boards[1];
        SecondBoard.Id = TEXT( "b2" );
        SecondBoard.Shots.SetNum( 1 );
        SecondBoard.Shots[0].Id = TEXT( "sh040" );
        SecondBoard.Shots[0].Panels.SetNum( 1 );
        SecondBoard.Shots[0].Panels[0].Id = TEXT( "p01" );

        FImportImageSequenceBoard& ThirdBoard = ImageSequence.Boards[2];
        ThirdBoard.Id = TEXT( "b3" );
        ThirdBoard.Shots.SetNum( 1 );
        ThirdBoard.Shots[0].Id = TEXT( "sh050" );
        ThirdBoard.Shots[0].Panels.SetNum( 1 );
        ThirdBoard.Shots[0].Panels[0].Id = TEXT( "p01" );

        // One item per panel, in the order of the structure, like SNewStoryboardSettings::MakePanelItems() does
        for( FImportImageSequenceBoard& Board : ImageSequence.Boards )
        {
            for( FImportImageSequenceShot& Shot : Board.Shots )
            {
                for( FImportImageSequencePanel& Panel : Shot.Panels )
                {
                    TSharedPtr<FImportPanelItem> Item = MakeShared<FImportPanelItem>();
                    Item->mRootStruct = &ImageSequence;
                    Item->mBoard = &Board;
                    Item->mShot = &Shot;
                    Item->mPanel = &Panel;
                    Item->mOptions = nullptr;
                    Item->mThumbnail = nullptr;
                    Item->mBrush = &NoThumbnailBrush;

                    Items.Add( Item );
                }
            }
        }
    }

    FImportCoreTestPanelTiles( const FImportCoreTestPanelTiles& ) = delete;
    FImportCoreTestPanelTiles& operator=( const FImportCoreTestPanelTiles& ) = delete;

    /**
     * Build the tile of an item, at the place of the item in the list.
     *
     * @param ItemIndex     The index of the item, from 0 to 5: see the list of the items of the fixture.
     */
    TSharedRef<SImportPanelTileView> MakeTile( int32 ItemIndex )
    {
        const TArray<TSharedPtr<FImportPanelItem>>* ListItemsSource = &Items;
        TSharedRef<SImportPanelTileView> Tile = SNew( SImportPanelTileView, OwnerTable, ListItemsSource ).Item( Items[ItemIndex] );
        // The tile view gives its index to a tile when it generates it
        Tile->SetIndexInList( ItemIndex );

        return Tile;
    }

    /** The panel of the item 0: 12 frames. */
    FImportImageSequencePanel& GetFirstPanel()
    {
        return ImageSequence.Boards[0].Shots[0].Panels[0];
    }

private:
    /** The boards, shots and panels the items point to. */
    FImportImageSequenceStruct ImageSequence;

    /** The brush of the thumbnail of every item: draws nothing. */
    FSlateNoResource NoThumbnailBrush;

    /** One item per panel. */
    TArray<TSharedPtr<FImportPanelItem>> Items;

    /** The tile view owning the tiles, never put in a window. */
    TSharedRef<STableViewBase> OwnerTable;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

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

//---
// SImportPanelTileView: the tile of a panel to import

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportTileTooltipTellsTheFileTheIdsAndTheDurationOfThePanelTest, "Odyssey.Epos.SequenceEditor.Import.TileTooltipTellsTheFileTheIdsAndTheDurationOfThePanel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportTileTooltipTellsTheFileTheIdsAndTheDurationOfThePanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FImportCoreTestPanelTiles Tiles;
    const TSharedRef<SImportPanelTileView> Tile = Tiles.MakeTile( 0 );

    // The source text, not the displayed one: the lines of the tooltip are translated, and the editor of the tests may run in any culture
    const FString Tooltip = SImportPanelTileView::FTest::GetTooltipText( *Tile ).BuildSourceString();

    TestEqual( TEXT( "The tooltip of the tile of the panel p01 of the shot sh010 of the board b1 tells its file, its ids and its duration of 12 frames" ), Tooltip, FString( TEXT( "Pathfile: C:/EposTests/b1-sh010-p01.png\n\nBoard: b1\nShot: sh010\nPanel: p01\nPanel Duration: 12" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportTileShowsTheDurationOfItsPanelTest, "Odyssey.Epos.SequenceEditor.Import.TileShowsTheDurationOfItsPanel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportTileShowsTheDurationOfItsPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FImportCoreTestPanelTiles Tiles;
    const TSharedRef<SImportPanelTileView> Tile = Tiles.MakeTile( 0 );

    // The source text, not the displayed one: the digits of a number depend on the culture of the editor
    TestEqual( TEXT( "The tile of a panel of 12 frames shows 12 as its duration" ), SImportPanelTileView::FTest::GetDurationText( *Tile ).BuildSourceString(), FString( TEXT( "12" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportDurationTypedInATileBecomesTheDurationOfItsPanelTest, "Odyssey.Epos.SequenceEditor.Import.DurationTypedInATileBecomesTheDurationOfItsPanel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportDurationTypedInATileBecomesTheDurationOfItsPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FImportCoreTestPanelTiles Tiles;
    const TSharedRef<SImportPanelTileView> Tile = Tiles.MakeTile( 0 );

    SImportPanelTileView::FTest::OnDurationTextCommitted( *Tile, FText::FromString( TEXT( "36" ) ), ETextCommit::OnEnter );

    TestEqual( TEXT( "36 typed as the duration in the tile of a panel of 12 frames gives a panel of 36 frames" ), Tiles.GetFirstPanel().Duration, 36 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportTileRefusesADurationWhichIsNotANumberTest, "Odyssey.Epos.SequenceEditor.Import.TileRefusesADurationWhichIsNotANumber", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportTileRefusesADurationWhichIsNotANumberTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FImportCoreTestPanelTiles Tiles;
    const TSharedRef<SImportPanelTileView> Tile = Tiles.MakeTile( 0 );

    FText Error;
    const bool bAccepted = SImportPanelTileView::FTest::OnDurationTextVerify( *Tile, FText::FromString( TEXT( "long" ) ), Error );

    TestFalse( TEXT( "The text 'long' typed as the duration of a panel is refused" ), bAccepted );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportTileAcceptsADurationWhichIsAPositiveIntegerTest, "Odyssey.Epos.SequenceEditor.Import.TileAcceptsADurationWhichIsAPositiveInteger", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportTileAcceptsADurationWhichIsAPositiveIntegerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FImportCoreTestPanelTiles Tiles;
    const TSharedRef<SImportPanelTileView> Tile = Tiles.MakeTile( 0 );

    FText Error;
    const bool bAccepted = SImportPanelTileView::FTest::OnDurationTextVerify( *Tile, FText::FromString( TEXT( "36" ) ), Error );

    TestTrue( TEXT( "The text '36' typed as the duration of a panel is accepted" ), bAccepted );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportTileOfTheLastPanelOfAShotIsFollowedByAGapTest, "Odyssey.Epos.SequenceEditor.Import.TileOfTheLastPanelOfAShotIsFollowedByAGap", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportTileOfTheLastPanelOfAShotIsFollowedByAGapTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FImportCoreTestPanelTiles Tiles;
    // The item 1 is the last panel of the shot sh010: the item 2 is the panel of the shot sh020
    const TSharedRef<SImportPanelTileView> Tile = Tiles.MakeTile( 1 );

    const FMargin Padding = SImportPanelTileView::FTest::GetShotPadding( *Tile );

    // The width of the gap is a matter of layout and is not asserted: only that there is one, where the tiles without gap have 0
    TestTrue( TEXT( "The tile of the last panel of a shot, followed by the panel of another shot, has a gap on its right" ), Padding.Right > 0.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportTileOfAPanelFollowedByAPanelOfItsShotHasNoGapTest, "Odyssey.Epos.SequenceEditor.Import.TileOfAPanelFollowedByAPanelOfItsShotHasNoGap", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportTileOfAPanelFollowedByAPanelOfItsShotHasNoGapTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FImportCoreTestPanelTiles Tiles;
    // The items 0 and 1 are the two panels of the shot sh010
    const TSharedRef<SImportPanelTileView> Tile = Tiles.MakeTile( 0 );

    const FMargin Padding = SImportPanelTileView::FTest::GetShotPadding( *Tile );

    TestEqual( TEXT( "The tile of a panel followed by a panel of the same shot has no gap on its right" ), Padding.Right, 0.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportTileOfTheLastPanelToImportHasNoGapTest, "Odyssey.Epos.SequenceEditor.Import.TileOfTheLastPanelToImportHasNoGap", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportTileOfTheLastPanelToImportHasNoGapTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FImportCoreTestPanelTiles Tiles;
    // The item 5 is the last one
    const TSharedRef<SImportPanelTileView> Tile = Tiles.MakeTile( 5 );

    const FMargin Padding = SImportPanelTileView::FTest::GetShotPadding( *Tile );

    TestEqual( TEXT( "The tile of the last panel to import has no gap on its right" ), Padding.Right, 0.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportTilesOfFollowingBoardsAlternateTest, "Odyssey.Epos.SequenceEditor.Import.TilesOfFollowingBoardsAlternate", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportTilesOfFollowingBoardsAlternateTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FImportCoreTestPanelTiles Tiles;
    // The items 3, 4 and 5 are panels of the boards b1, b2 and b3
    const TSharedRef<SImportPanelTileView> FirstBoardTile = Tiles.MakeTile( 3 );
    const TSharedRef<SImportPanelTileView> SecondBoardTile = Tiles.MakeTile( 4 );
    const TSharedRef<SImportPanelTileView> ThirdBoardTile = Tiles.MakeTile( 5 );

    // Which board is the even one is not asserted (EPOS-BUG-449)
    const bool bIsFirstBoardEven = SImportPanelTileView::FTest::IsBoardEven( *FirstBoardTile );

    TestEqual( TEXT( "The tile of a panel of the second board has the other parity than the one of a panel of the first board" ), SImportPanelTileView::FTest::IsBoardEven( *SecondBoardTile ), !bIsFirstBoardEven );
    TestEqual( TEXT( "The tile of a panel of the third board has the same parity as the one of a panel of the first board" ), SImportPanelTileView::FTest::IsBoardEven( *ThirdBoardTile ), bIsFirstBoardEven );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportTilesOfFollowingShotsAlternateTest, "Odyssey.Epos.SequenceEditor.Import.TilesOfFollowingShotsAlternate", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportTilesOfFollowingShotsAlternateTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FImportCoreTestPanelTiles Tiles;
    // The items 1, 2 and 3 are panels of the shots sh010, sh020 and sh030 of the board b1
    const TSharedRef<SImportPanelTileView> FirstShotTile = Tiles.MakeTile( 1 );
    const TSharedRef<SImportPanelTileView> SecondShotTile = Tiles.MakeTile( 2 );
    const TSharedRef<SImportPanelTileView> ThirdShotTile = Tiles.MakeTile( 3 );

    // Which shot is the even one is not asserted (EPOS-BUG-449)
    const bool bIsFirstShotEven = SImportPanelTileView::FTest::IsShotEven( *FirstShotTile );

    TestEqual( TEXT( "The tile of a panel of the second shot of a board has the other parity than the one of a panel of its first shot" ), SImportPanelTileView::FTest::IsShotEven( *SecondShotTile ), !bIsFirstShotEven );
    TestEqual( TEXT( "The tile of a panel of the third shot of a board has the same parity as the one of a panel of its first shot" ), SImportPanelTileView::FTest::IsShotEven( *ThirdShotTile ), bIsFirstShotEven );

    return true;
}

//---
// FImportImageSequenceConverter: durations
//
// A converter converts the structure it is given as soon as it is built, in the board focused by a Sequencer:
// here it is given a structure without board, so nothing is created, in a board without section.

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportConverterGivesToAShotTheSumOfTheDurationsOfItsPanelsTest, "Odyssey.Epos.SequenceEditor.Import.ConverterGivesToAShotTheSumOfTheDurationsOfItsPanels", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportConverterGivesToAShotTheSumOfTheDurationsOfItsPanelsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestSpawningSequencer TestSequencer( Board );

    const FImportImageSequenceStruct NothingToCreate;
    const FImportImageSequenceConverter Converter( &NothingToCreate, true, TestSequencer.Sequencer, Board );

    FImportImageSequenceShot Shot;
    Shot.Panels.SetNum( 3 );
    Shot.Panels[0].Duration = 12;
    Shot.Panels[1].Duration = 24;
    Shot.Panels[2].Duration = 6;

    TestEqual( TEXT( "A shot of 3 panels of 12, 24 and 6 frames lasts 42 frames" ), FImportImageSequenceConverter::FTest::GetShotDuration( Converter, Shot ), 42 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportConverterGivesToABoardTheSumOfTheDurationsOfItsShotsTest, "Odyssey.Epos.SequenceEditor.Import.ConverterGivesToABoardTheSumOfTheDurationsOfItsShots", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportConverterGivesToABoardTheSumOfTheDurationsOfItsShotsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestSpawningSequencer TestSequencer( Board );

    const FImportImageSequenceStruct NothingToCreate;
    const FImportImageSequenceConverter Converter( &NothingToCreate, true, TestSequencer.Sequencer, Board );

    FImportImageSequenceBoard ImportedBoard;
    ImportedBoard.Shots.SetNum( 2 );
    ImportedBoard.Shots[0].Panels.SetNum( 2 );
    ImportedBoard.Shots[0].Panels[0].Duration = 12;
    ImportedBoard.Shots[0].Panels[1].Duration = 24;
    ImportedBoard.Shots[1].Panels.SetNum( 1 );
    ImportedBoard.Shots[1].Panels[0].Duration = 6;

    TestEqual( TEXT( "A board of a shot of 36 frames (12 and 24) and of a shot of 6 frames lasts 42 frames" ), FImportImageSequenceConverter::FTest::GetBoardDuration( Converter, ImportedBoard ), 42 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorImportConverterGivesADurationInTicksOfTheBoardTest, "Odyssey.Epos.SequenceEditor.Import.ConverterGivesADurationInTicksOfTheBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorImportConverterGivesADurationInTicksOfTheBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestSpawningSequencer TestSequencer( Board );

    const FImportImageSequenceStruct NothingToCreate;
    const FImportImageSequenceConverter Converter( &NothingToCreate, true, TestSequencer.Sequencer, Board );

    // The test board displays 24 frames per second and has 24000 ticks per second: 1000 ticks per frame
    TestEqual( TEXT( "A duration of 10 frames lasts 10000 ticks in a board of 1000 ticks per frame" ), FImportImageSequenceConverter::FTest::ConvertFromDisplayRateToTickResolution( Converter, 10 ), 10000 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
