// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "NamingFormatter.h"
#include "Tests/EposNamingConventionTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md, EPOS-BUG-048):
// the {season} and {episode} keywords of a sequence which is not a serie.

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterBoardIndexIsPaddedTest, "Odyssey.Epos.NamingConvention.Formatter.Board.IndexIsPadded", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterBoardIndexIsPaddedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    const UBoardSequence* Board = CreateTestBoard( 20 );
    UDefaultNamingFormatterBoard* Formatter = NewObject<UDefaultNamingFormatterBoard>();

    FString Name;
    TestTrue( TEXT( "The name of a board with an index is formatted" ), Formatter->FormatName( Board, FString( TEXT( "b_{board-index}_end" ) ), Name ) );
    TestEqual( TEXT( "The index keyword becomes the index of the board, on the number of digits of the settings" ), Name, FString( TEXT( "b_020_end" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterBoardTextKeywordsAreReplacedTest, "Odyssey.Epos.NamingConvention.Formatter.Board.TextKeywordsAreReplaced", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterBoardTextKeywordsAreReplacedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    UBoardSequence* Board = CreateTestBoard( 20 );
    SetTestCommonNameElements( Board->NameElements );
    UDefaultNamingFormatterBoard* Formatter = NewObject<UDefaultNamingFormatterBoard>();

    FString Name;
    TestTrue( TEXT( "The name of the board is formatted" ), Formatter->FormatName( Board, FString( TestCommonPattern ), Name ) );
    TestEqual( TEXT( "Each text keyword becomes its own name element of the board" ), Name, FString( TestCommonName ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterBoardSeasonIsPaddedTest, "Odyssey.Epos.NamingConvention.Formatter.Board.SeasonIsPadded", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterBoardSeasonIsPaddedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    UBoardSequence* Board = CreateTestBoard( 20 );
    Board->NameElements.IsSerie = true;
    Board->NameElements.Season = 2;
    Board->NameElements.Episode = 7;
    UDefaultNamingFormatterBoard* Formatter = NewObject<UDefaultNamingFormatterBoard>();

    FString Name;
    TestTrue( TEXT( "The name of the board of a serie is formatted" ), Formatter->FormatName( Board, FString( TEXT( "s{season}" ) ), Name ) );
    TestEqual( TEXT( "The season keyword becomes the season, on the number of digits of the seasons in the settings" ), Name, FString( TEXT( "s002" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterBoardEpisodeIsPaddedTest, "Odyssey.Epos.NamingConvention.Formatter.Board.EpisodeIsPadded", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterBoardEpisodeIsPaddedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    UBoardSequence* Board = CreateTestBoard( 20 );
    Board->NameElements.IsSerie = true;
    Board->NameElements.Season = 2;
    Board->NameElements.Episode = 7;
    UDefaultNamingFormatterBoard* Formatter = NewObject<UDefaultNamingFormatterBoard>();

    FString Name;
    TestTrue( TEXT( "The name of the board of a serie is formatted" ), Formatter->FormatName( Board, FString( TEXT( "e{episode}" ) ), Name ) );
    TestEqual( TEXT( "The episode keyword becomes the episode, on the number of digits of the episodes in the settings" ), Name, FString( TEXT( "e00007" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterBoardSamePatternAndResultTest, "Odyssey.Epos.NamingConvention.Formatter.Board.PatternVariableCanReceiveTheName", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterBoardSamePatternAndResultTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    const UBoardSequence* Board = CreateTestBoard( 20 );
    UDefaultNamingFormatterBoard* Formatter = NewObject<UDefaultNamingFormatterBoard>();

    FString PatternThenName = TEXT( "b_{board-index}" );
    TestTrue( TEXT( "The name is formatted when the same variable gives the pattern and receives the name" ), Formatter->FormatName( Board, PatternThenName, PatternThenName ) );
    TestEqual( TEXT( "The variable holds the whole formatted name" ), PatternThenName, FString( TEXT( "b_020" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterBoardWithoutIndexIsRefusedTest, "Odyssey.Epos.NamingConvention.Formatter.Board.BoardWithoutIndexIsRefused", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterBoardWithoutIndexIsRefusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    const UBoardSequence* Board = CreateTestBoard( INDEX_NONE );
    UDefaultNamingFormatterBoard* Formatter = NewObject<UDefaultNamingFormatterBoard>();

    FString Name = TEXT( "untouched" );
    TestFalse( TEXT( "The name of a board without index is not formatted" ), Formatter->FormatName( Board, FString( TEXT( "b_{board-index}" ) ), Name ) );
    TestEqual( TEXT( "The received name is left as it was" ), Name, FString( TEXT( "untouched" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterBoardShotIsRefusedTest, "Odyssey.Epos.NamingConvention.Formatter.Board.ShotIsRefused", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterBoardShotIsRefusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    const UShotSequence* Shot = CreateTestShot( 30, 2 );
    UDefaultNamingFormatterBoard* Formatter = NewObject<UDefaultNamingFormatterBoard>();

    FString Name;
    TestFalse( TEXT( "The formatter of the boards does not format the name of a shot" ), Formatter->FormatName( Shot, FString( TEXT( "b_{board-index}" ) ), Name ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterBoardUsesPatternOfSettingsTest, "Odyssey.Epos.NamingConvention.Formatter.Board.PatternOfSettingsIsTheDefault", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterBoardUsesPatternOfSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    const UBoardSequence* Board = CreateTestBoard( 20 );
    UDefaultNamingFormatterBoard* Formatter = NewObject<UDefaultNamingFormatterBoard>();

    FString Name;
    TestTrue( TEXT( "The name of the board is formatted without giving a pattern" ), Formatter->FormatName( Board, Name ) );
    TestEqual( TEXT( "The pattern is the one of the boards in the settings" ), Name, FString( TEXT( "tb_020" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterShotIndexIsPaddedTest, "Odyssey.Epos.NamingConvention.Formatter.Shot.IndexIsPadded", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterShotIndexIsPaddedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    const UShotSequence* Shot = CreateTestShot( 30, 5 );
    UDefaultNamingFormatterShot* Formatter = NewObject<UDefaultNamingFormatterShot>();

    FString Name;
    TestTrue( TEXT( "The name of a shot with an index and a take index is formatted" ), Formatter->FormatName( Shot, FString( TEXT( "s_{shot-index}_end" ) ), Name ) );
    TestEqual( TEXT( "The index keyword becomes the index of the shot, on the number of digits of the shot indexes in the settings" ), Name, FString( TEXT( "s_00030_end" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterShotTakeIndexIsPaddedTest, "Odyssey.Epos.NamingConvention.Formatter.Shot.TakeIndexIsPadded", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterShotTakeIndexIsPaddedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    const UShotSequence* Shot = CreateTestShot( 30, 5 );
    UDefaultNamingFormatterShot* Formatter = NewObject<UDefaultNamingFormatterShot>();

    FString Name;
    TestTrue( TEXT( "The name of a shot with an index and a take index is formatted" ), Formatter->FormatName( Shot, FString( TEXT( "t{take-index}_end" ) ), Name ) );
    TestEqual( TEXT( "The take keyword becomes the take index of the shot, on the number of digits of the takes in the settings" ), Name, FString( TEXT( "t005_end" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterShotFormerTakeKeywordTest, "Odyssey.Epos.NamingConvention.Formatter.Shot.FormerTakeKeywordIsReplaced", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterShotFormerTakeKeywordTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    const UShotSequence* Shot = CreateTestShot( 30, 5 );
    UDefaultNamingFormatterShot* Formatter = NewObject<UDefaultNamingFormatterShot>();

    // Patterns saved by former versions write the take keyword with an underscore
    FString Name;
    TestTrue( TEXT( "The name of the shot is formatted" ), Formatter->FormatName( Shot, FString( TEXT( "s_{take_index}" ) ), Name ) );
    TestEqual( TEXT( "The former take keyword becomes the take index too" ), Name, FString( TEXT( "s_005" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterShotTextKeywordsAreReplacedTest, "Odyssey.Epos.NamingConvention.Formatter.Shot.TextKeywordsAreReplaced", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterShotTextKeywordsAreReplacedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    UShotSequence* Shot = CreateTestShot( 30, 5 );
    SetTestCommonNameElements( Shot->NameElements );
    UDefaultNamingFormatterShot* Formatter = NewObject<UDefaultNamingFormatterShot>();

    FString Name;
    TestTrue( TEXT( "The name of the shot is formatted" ), Formatter->FormatName( Shot, FString( TestCommonPattern ), Name ) );
    TestEqual( TEXT( "Each text keyword becomes its own name element of the shot" ), Name, FString( TestCommonName ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterShotSeasonIsPaddedTest, "Odyssey.Epos.NamingConvention.Formatter.Shot.SeasonIsPadded", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterShotSeasonIsPaddedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    UShotSequence* Shot = CreateTestShot( 30, 5 );
    Shot->NameElements.IsSerie = true;
    Shot->NameElements.Season = 2;
    Shot->NameElements.Episode = 7;
    UDefaultNamingFormatterShot* Formatter = NewObject<UDefaultNamingFormatterShot>();

    FString Name;
    TestTrue( TEXT( "The name of the shot of a serie is formatted" ), Formatter->FormatName( Shot, FString( TEXT( "s{season}" ) ), Name ) );
    TestEqual( TEXT( "The season keyword becomes the season, on the number of digits of the seasons in the settings" ), Name, FString( TEXT( "s002" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterShotEpisodeIsPaddedTest, "Odyssey.Epos.NamingConvention.Formatter.Shot.EpisodeIsPadded", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterShotEpisodeIsPaddedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    UShotSequence* Shot = CreateTestShot( 30, 5 );
    Shot->NameElements.IsSerie = true;
    Shot->NameElements.Season = 2;
    Shot->NameElements.Episode = 7;
    UDefaultNamingFormatterShot* Formatter = NewObject<UDefaultNamingFormatterShot>();

    FString Name;
    TestTrue( TEXT( "The name of the shot of a serie is formatted" ), Formatter->FormatName( Shot, FString( TEXT( "e{episode}" ) ), Name ) );
    TestEqual( TEXT( "The episode keyword becomes the episode, on the number of digits of the episodes in the settings" ), Name, FString( TEXT( "e00007" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterShotWithoutIndexIsRefusedTest, "Odyssey.Epos.NamingConvention.Formatter.Shot.ShotWithoutIndexIsRefused", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterShotWithoutIndexIsRefusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    const UShotSequence* Shot = CreateTestShot( INDEX_NONE, 5 );
    UDefaultNamingFormatterShot* Formatter = NewObject<UDefaultNamingFormatterShot>();

    FString Name = TEXT( "untouched" );
    TestFalse( TEXT( "The name of a shot without index is not formatted" ), Formatter->FormatName( Shot, FString( TEXT( "s_{shot-index}" ) ), Name ) );
    TestEqual( TEXT( "The received name is left as it was" ), Name, FString( TEXT( "untouched" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterShotWithoutTakeIndexIsRefusedTest, "Odyssey.Epos.NamingConvention.Formatter.Shot.ShotWithoutTakeIndexIsRefused", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterShotWithoutTakeIndexIsRefusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    const UShotSequence* Shot = CreateTestShot( 30, INDEX_NONE );
    UDefaultNamingFormatterShot* Formatter = NewObject<UDefaultNamingFormatterShot>();

    FString Name;
    TestFalse( TEXT( "The name of a shot without take index is not formatted" ), Formatter->FormatName( Shot, FString( TEXT( "s_{shot-index}" ) ), Name ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterShotBoardIsRefusedTest, "Odyssey.Epos.NamingConvention.Formatter.Shot.BoardIsRefused", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterShotBoardIsRefusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    const UBoardSequence* Board = CreateTestBoard( 20 );
    UDefaultNamingFormatterShot* Formatter = NewObject<UDefaultNamingFormatterShot>();

    FString Name;
    TestFalse( TEXT( "The formatter of the shots does not format the name of a board" ), Formatter->FormatName( Board, FString( TEXT( "s_{shot-index}" ) ), Name ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingFormatterShotUsesPatternOfSettingsTest, "Odyssey.Epos.NamingConvention.Formatter.Shot.PatternOfSettingsIsTheDefault", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingFormatterShotUsesPatternOfSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    const UShotSequence* Shot = CreateTestShot( 30, 5 );
    UDefaultNamingFormatterShot* Formatter = NewObject<UDefaultNamingFormatterShot>();

    FString Name;
    TestTrue( TEXT( "The name of the shot is formatted without giving a pattern" ), Formatter->FormatName( Shot, Name ) );
    TestEqual( TEXT( "The pattern is the one of the shots in the settings" ), Name, FString( TEXT( "ts_00030_005" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingDisplayNameOfBoardIsFormattedTest, "Odyssey.Epos.NamingConvention.DisplayName.BoardNameFollowsTheConvention", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingDisplayNameOfBoardIsFormattedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    const UBoardSequence* Board = CreateTestBoard( 20 );

    TestEqual( TEXT( "The displayed name of a board is built by the formatter the naming convention module gives to the boards" ), Board->GetDisplayName().ToString(), FString( TEXT( "tb_020" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingDisplayNameOfBoardWithoutIndexTest, "Odyssey.Epos.NamingConvention.DisplayName.BoardWithoutIndexShowsItsObjectName", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingDisplayNameOfBoardWithoutIndexTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    const UBoardSequence* Board = CreateTestBoard( INDEX_NONE );

    TestEqual( TEXT( "The displayed name of a board without index is the name of the object" ), Board->GetDisplayName().ToString(), FString( TEXT( "TestBoard" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingDisplayNameOfShotIsFormattedTest, "Odyssey.Epos.NamingConvention.DisplayName.ShotNameFollowsTheConvention", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingDisplayNameOfShotIsFormattedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    const UShotSequence* Shot = CreateTestShot( 30, 5 );

    TestEqual( TEXT( "The displayed name of a shot is built by the formatter the naming convention module gives to the shots" ), Shot->GetDisplayName().ToString(), FString( TEXT( "ts_00030_005" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingDisplayNameOfShotWithoutIndexTest, "Odyssey.Epos.NamingConvention.DisplayName.ShotWithoutIndexShowsItsObjectName", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingDisplayNameOfShotWithoutIndexTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    const UShotSequence* Shot = CreateTestShot( INDEX_NONE, INDEX_NONE );

    TestEqual( TEXT( "The displayed name of a shot without index is the name of the object" ), Shot->GetDisplayName().ToString(), FString( TEXT( "TestShot" ) ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
