// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "Delegates/Delegate.h"
#include "Internationalization/Text.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameRate.h"
#include "Misc/FrameTime.h"
#include "MovieScene.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/SharedPointer.h"
#include "Types/SlateEnums.h"

#include "Board/BoardSequence.h"
#include "Helpers/SectionHelpersConvert.h"
#include "Shot/ShotSequence.h"
#include "Tests/Access/EposTracksEditorTestAccess_CppOnly.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Category "BlueprintLibrary": EposTracksEditorBlueprintLibrary, Helpers/SectionHelpersConvert, EposTracksToolbarHelpers.
//
// Tested here:
// - SectionHelpersConvert::FrameToSecond;
// - the commit of the name typed in the menus of EposTracksToolbarHelpers (MakeCameraEntries / MakeAnimationEntries): the file-static
//   TextCommited, reached through CallTextCommited (Tests/Access/EposTracksEditorTestAccess_CppOnly.h).
//
// Not tested:
// - UEposTracksEditorBlueprintLibrary::GetEposTracksEditorDefaultSettings only returns the settings object: no behavior of its own;
// - the visible properties of the settings menus of EposTracksToolbarHelpers: lambdas given to widgets;
// - a name committed with Enter while the delegate is not bound: TextCommited executes the delegate without checking it.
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

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolbarHelpersNameCommittedWithEnterIsStoredTest, "Odyssey.Epos.TracksEditor.ToolbarHelpers.NameCommittedWithEnterIsStored", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolbarHelpersNameCommittedWithEnterIsStoredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    const TSharedRef<FString> Name = MakeShared<FString>( TEXT( "OldName" ) );
    // The delegate must be bound: it is executed on Enter
    const FSimpleDelegate OnTextCommit = FSimpleDelegate::CreateLambda( []() {} );

    CallTextCommited( FText::FromString( TEXT( "NewName" ) ), ETextCommit::OnEnter, Name, OnTextCommit );

    TestEqual( TEXT( "The name committed with Enter replaces the shared name" ), *Name, FString( TEXT( "NewName" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolbarHelpersNameCommittedWithEnterExecutesTheDelegateOnceTest, "Odyssey.Epos.TracksEditor.ToolbarHelpers.NameCommittedWithEnterExecutesTheDelegateOnce", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolbarHelpersNameCommittedWithEnterExecutesTheDelegateOnceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    const TSharedRef<FString> Name = MakeShared<FString>( TEXT( "OldName" ) );
    int32 ExecutionCount = 0;
    const FSimpleDelegate OnTextCommit = FSimpleDelegate::CreateLambda( [&ExecutionCount]() { ExecutionCount++; } );

    CallTextCommited( FText::FromString( TEXT( "NewName" ) ), ETextCommit::OnEnter, Name, OnTextCommit );

    TestEqual( TEXT( "The delegate is executed once when the name is committed with Enter" ), ExecutionCount, 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolbarHelpersDelegateOfTheCommitWithEnterReadsTheNewNameTest, "Odyssey.Epos.TracksEditor.ToolbarHelpers.DelegateOfTheCommitWithEnterReadsTheNewName", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolbarHelpersDelegateOfTheCommitWithEnterReadsTheNewNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The callers of MakeCameraEntries / MakeAnimationEntries read the shared name inside the delegate: it must already be stored
    const TSharedRef<FString> Name = MakeShared<FString>( TEXT( "OldName" ) );
    FString NameReadByTheDelegate = TEXT( "NotExecuted" );
    const FSimpleDelegate OnTextCommit = FSimpleDelegate::CreateLambda( [Name, &NameReadByTheDelegate]() { NameReadByTheDelegate = *Name; } );

    CallTextCommited( FText::FromString( TEXT( "NewName" ) ), ETextCommit::OnEnter, Name, OnTextCommit );

    TestEqual( TEXT( "The delegate reads the committed name in the shared name" ), NameReadByTheDelegate, FString( TEXT( "NewName" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolbarHelpersNameCommittedByFocusLossIsStoredTest, "Odyssey.Epos.TracksEditor.ToolbarHelpers.NameCommittedByFocusLossIsStored", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolbarHelpersNameCommittedByFocusLossIsStoredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    const TSharedRef<FString> Name = MakeShared<FString>( TEXT( "OldName" ) );
    const FSimpleDelegate OnTextCommit = FSimpleDelegate::CreateLambda( []() {} );

    CallTextCommited( FText::FromString( TEXT( "NewName" ) ), ETextCommit::OnUserMovedFocus, Name, OnTextCommit );

    TestEqual( TEXT( "The name committed by moving the focus replaces the shared name" ), *Name, FString( TEXT( "NewName" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolbarHelpersNameCommittedByFocusLossDoesNotExecuteTheDelegateTest, "Odyssey.Epos.TracksEditor.ToolbarHelpers.NameCommittedByFocusLossDoesNotExecuteTheDelegate", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolbarHelpersNameCommittedByFocusLossDoesNotExecuteTheDelegateTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    const TSharedRef<FString> Name = MakeShared<FString>( TEXT( "OldName" ) );
    int32 ExecutionCount = 0;
    const FSimpleDelegate OnTextCommit = FSimpleDelegate::CreateLambda( [&ExecutionCount]() { ExecutionCount++; } );

    CallTextCommited( FText::FromString( TEXT( "NewName" ) ), ETextCommit::OnUserMovedFocus, Name, OnTextCommit );

    TestEqual( TEXT( "The delegate is not executed when the name is committed by moving the focus" ), ExecutionCount, 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolbarHelpersClearedCommitIsIgnoredTest, "Odyssey.Epos.TracksEditor.ToolbarHelpers.ClearedCommitIsIgnored", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolbarHelpersClearedCommitIsIgnoredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    const TSharedRef<FString> Name = MakeShared<FString>( TEXT( "OldName" ) );
    int32 ExecutionCount = 0;
    const FSimpleDelegate OnTextCommit = FSimpleDelegate::CreateLambda( [&ExecutionCount]() { ExecutionCount++; } );

    // Escape in the text box: the text given with the commit is not the name wanted by the user
    CallTextCommited( FText::FromString( TEXT( "NewName" ) ), ETextCommit::OnCleared, Name, OnTextCommit );

    TestEqual( TEXT( "The shared name is kept when the commit is cleared" ), *Name, FString( TEXT( "OldName" ) ) );
    TestEqual( TEXT( "The delegate is not executed when the commit is cleared" ), ExecutionCount, 0 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
