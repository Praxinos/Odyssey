// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Containers/Array.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameRate.h"
#include "Misc/FrameTime.h"
#include "MovieScene.h"
#include "Sections/MovieSceneSubSection.h"

#include "Board/BoardSequence.h"
#include "Helpers/SectionHelpersConvert.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Category "BlueprintLibrary": EposTracksEditorBlueprintLibrary, Helpers/SectionHelpersConvert, EposTracksToolbarHelpers.
//
// Only SectionHelpersConvert::FrameToSecond is tested here:
// - UEposTracksEditorBlueprintLibrary::GetEposTracksEditorDefaultSettings only returns the settings object: no behavior of its own;
// - the logic of EposTracksToolbarHelpers (commit of the name, visible properties of the settings) is in a file-static function
//   and in lambdas given to widgets: it needs an exposure in the production code.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-151: the root property taken by the filters of the settings menus of EposTracksToolbarHelpers (first parent or last parent).

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Tolerance of the comparisons of the times in seconds: far below the duration of one tick of a test sequence (1 / 24000 s). */
static constexpr double BlueprintLibraryTestSecondsTolerance = 1.e-9;

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSectionHelpersConvertFrameToSecondKeepsTheOrderOfTheKeysTest, "Odyssey.Epos.TracksEditor.SectionHelpersConvert.FrameToSecondKeepsTheOrderOfTheKeys", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSectionHelpersConvertFrameToSecondKeepsTheOrderOfTheKeysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* Shot = Sequences.CreateShot();
    const UMovieSceneSubSection* Section = FTestSequences::AddSection( Board, Shot, 0, 48 );
    if( !TestNotNull( TEXT( "The section of the shot is created" ), Section ) )
    {
        return false;
    }

    // The board has 24000 ticks per second; the keys are not sorted
    const TArray<FFrameTime> FrameKeys = { FFrameTime( FFrameNumber( 48000 ) ), FFrameTime( FFrameNumber( -12000 ) ), FFrameTime( FFrameNumber( 24000 ) ) };

    const TArray<double> SecondKeys = SectionHelpersConvert::FrameToSecond( Section, FrameKeys );

    if( TestEqual( TEXT( "3 keys in ticks give 3 keys in seconds" ), SecondKeys.Num(), 3 ) )
    {
        TestEqual( TEXT( "The first key, at 48000 ticks, is at 2 seconds" ), SecondKeys[0], 2.0, BlueprintLibraryTestSecondsTolerance );
        TestEqual( TEXT( "The second key, at -12000 ticks, is at -0.5 second" ), SecondKeys[1], -0.5, BlueprintLibraryTestSecondsTolerance );
        TestEqual( TEXT( "The third key, at 24000 ticks, is at 1 second" ), SecondKeys[2], 1.0, BlueprintLibraryTestSecondsTolerance );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSectionHelpersConvertFrameToSecondKeepsTheSubFrameTest, "Odyssey.Epos.TracksEditor.SectionHelpersConvert.FrameToSecondKeepsTheSubFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSectionHelpersConvertFrameToSecondKeepsTheSubFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* Shot = Sequences.CreateShot();
    const UMovieSceneSubSection* Section = FTestSequences::AddSection( Board, Shot, 0, 48 );
    if( !TestNotNull( TEXT( "The section of the shot is created" ), Section ) )
    {
        return false;
    }

    const TArray<FFrameTime> FrameKeys = { FFrameTime( FFrameNumber( 12000 ), 0.5f ) };

    const TArray<double> SecondKeys = SectionHelpersConvert::FrameToSecond( Section, FrameKeys );

    if( TestEqual( TEXT( "1 key in ticks gives 1 key in seconds" ), SecondKeys.Num(), 1 ) )
    {
        // 12000.5 ticks / 24000 ticks per second; without the half tick the result is 0.5
        TestEqual( TEXT( "A key at 12000 ticks and a half is half a tick after 0.5 second" ), SecondKeys[0], 0.5000208333333, BlueprintLibraryTestSecondsTolerance );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSectionHelpersConvertFrameToSecondUsesTheTickResolutionOfTheOwningMovieSceneTest, "Odyssey.Epos.TracksEditor.SectionHelpersConvert.FrameToSecondUsesTheTickResolutionOfTheMovieSceneOwningTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSectionHelpersConvertFrameToSecondUsesTheTickResolutionOfTheOwningMovieSceneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* Shot = Sequences.CreateShot();
    const UMovieSceneSubSection* Section = FTestSequences::AddSection( Board, Shot, 0, 48 );
    if( !TestNotNull( TEXT( "The section of the shot is created" ), Section ) )
    {
        return false;
    }

    // The board owning the section gets 60000 ticks per second; the shot the section plays keeps 24000 ticks per second
    Board->GetMovieScene()->SetTickResolutionDirectly( FFrameRate( 60000, 1 ) );

    const TArray<FFrameTime> FrameKeys = { FFrameTime( FFrameNumber( 30000 ) ) };

    const TArray<double> SecondKeys = SectionHelpersConvert::FrameToSecond( Section, FrameKeys );

    if( TestEqual( TEXT( "1 key in ticks gives 1 key in seconds" ), SecondKeys.Num(), 1 ) )
    {
        // 30000 / 60000; with the 24000 ticks per second of the played shot the result is 1.25
        TestEqual( TEXT( "A key at 30000 ticks of a board of 60000 ticks per second is at 0.5 second" ), SecondKeys[0], 0.5, BlueprintLibraryTestSecondsTolerance );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
