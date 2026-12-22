// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Containers/Array.h"
#include "LevelSequence.h"
#include "Math/Range.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameRate.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "Tracks/MovieSceneCinematicShotTrack.h"

#include "Board/BoardSequence.h"
#include "EposMovieSceneSequence.h"
#include "Render/EposSequenceRenderHelpers.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-105: the frame rate argument moved before the input file by the customization of the encoder settings;
// - EPOS-BUG-115: a cinematic shot section which is not created;
// - EPOS-BUG-116: the job of the render queue found again by the name of the transient level sequence, its transaction, a job which is not created.
// Not tested either, until the suspected bug is decided and gets its id (not yet in the document):
// - the sequence which keeps the transient level sequence alive (mLevelSequenceRender, EposSequenceRenderHelpers.cpp:77):
//   only the first sequence by display name receives it and nothing clears it.
//
// The test sequences are named "TestBoard" and "TestShot" and have no naming convention elements: their display name is their object name,
// so a board always comes before a shot in the alphabetical order of the display names.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Give a playback range to a test sequence, in ticks of the sequence.
 *
 * @param Sequence  The board or shot receiving the range.
 * @param StartTick The first tick of the range.
 * @param EndTick   The tick ending the range (excluded).
 */
static void
SetRenderTestPlaybackRange( UEposMovieSceneSequence* Sequence, int32 StartTick, int32 EndTick )
{
    Sequence->GetMovieScene()->SetPlaybackRange( TRange<FFrameNumber>( FFrameNumber( StartTick ), FFrameNumber( EndTick ) ) );
}

/**
 * The transient level sequence the render creates to play Epos sequences, destroyed on destruction.
 *
 * On destruction, the sequences forget the level sequence, which the next garbage collection frees.
 *
 * How to use it: declare it after FTestSequences, once the sequences have their rates and their playback range.
 */
struct FTestRenderLevelSequence
{
    /** @param InSequences  The boards and shots given to EposSequenceRenderHelpers::CreateLevelSequenceTransient(), in this order. */
    explicit FTestRenderLevelSequence( const TArray<UEposMovieSceneSequence*>& InSequences )
        : Sequences( InSequences )
        , LevelSequence( EposSequenceRenderHelpers::CreateLevelSequenceTransient( InSequences ) )
    {
    }

    ~FTestRenderLevelSequence()
    {
        for( UEposMovieSceneSequence* Sequence : Sequences )
        {
            Sequence->mLevelSequenceRender = nullptr;
        }

        if( LevelSequence )
        {
            LevelSequence->MarkAsGarbage();
        }
    }

    FTestRenderLevelSequence( const FTestRenderLevelSequence& ) = delete;
    FTestRenderLevelSequence& operator=( const FTestRenderLevelSequence& ) = delete;

    /** Return the sections of the cinematic shot track of the level sequence, in the order they were added; none without level sequence or track. */
    TArray<UMovieSceneSubSection*> GetShotSections() const
    {
        TArray<UMovieSceneSubSection*> ShotSections;
        if( !LevelSequence )
        {
            return ShotSections;
        }

        // The sections are read through the base class of the tracks
        const UMovieSceneTrack* ShotTrack = LevelSequence->GetMovieScene()->FindTrack<UMovieSceneCinematicShotTrack>();
        if( !ShotTrack )
        {
            return ShotSections;
        }

        const TArray<UMovieSceneSection*>& AllSections = ShotTrack->GetAllSections();
        for( UMovieSceneSection* Section : AllSections )
        {
            if( UMovieSceneSubSection* ShotSection = Cast<UMovieSceneSubSection>( Section ) )
            {
                ShotSections.Add( ShotSection );
            }
        }

        return ShotSections;
    }

    /** The sequences given to the render helper. */
    TArray<UEposMovieSceneSequence*> Sequences;

    /** The level sequence created by the render helper, or null if it created none. */
    ULevelSequence* LevelSequence;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorRenderNoSequenceGivesNoLevelSequenceTest, "Odyssey.Epos.SequenceEditor.Render.NoSequenceGivesNoLevelSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorRenderNoSequenceGivesNoLevelSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestRenderLevelSequence Render( TArray<UEposMovieSceneSequence*>{} );

    TestNull( TEXT( "No level sequence is created for an empty list of sequences" ), Render.LevelSequence );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorRenderLevelSequencePlaysTheSequenceTest, "Odyssey.Epos.SequenceEditor.Render.LevelSequencePlaysTheSequenceInACinematicShotSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorRenderLevelSequencePlaysTheSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    SetRenderTestPlaybackRange( Shot, FramesToTicks( 0 ), FramesToTicks( 24 ) );

    FTestRenderLevelSequence Render( TArray<UEposMovieSceneSequence*>{ Shot } );
    const TArray<UMovieSceneSubSection*> ShotSections = Render.GetShotSections();

    if( TestEqual( TEXT( "The level sequence of one shot has 1 cinematic shot section" ), ShotSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The cinematic shot section plays the shot" ), ShotSections[0]->GetSequence() == Shot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorRenderShotSectionSpansThePlaybackRangeTest, "Odyssey.Epos.SequenceEditor.Render.ShotSectionSpansThePlaybackRangeOfTheSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorRenderShotSectionSpansThePlaybackRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    SetRenderTestPlaybackRange( Shot, FramesToTicks( 12 ), FramesToTicks( 36 ) );

    FTestRenderLevelSequence Render( TArray<UEposMovieSceneSequence*>{ Shot } );
    const TArray<UMovieSceneSubSection*> ShotSections = Render.GetShotSections();

    if( TestEqual( TEXT( "The level sequence of one shot has 1 cinematic shot section" ), ShotSections.Num(), 1 ) )
    {
        TestEqual( TEXT( "The section of a shot played over its frames [12, 36) starts at the tick 12000" ), ShotSections[0]->GetInclusiveStartFrame().Value, 12000 );
        TestEqual( TEXT( "The section of a shot played over its frames [12, 36) ends at the tick 36000" ), ShotSections[0]->GetExclusiveEndFrame().Value, 36000 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorRenderPlaybackRangeOfASingleSequenceTest, "Odyssey.Epos.SequenceEditor.Render.LevelSequencePlaybackRangeIsTheOneOfASingleSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorRenderPlaybackRangeOfASingleSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    SetRenderTestPlaybackRange( Shot, FramesToTicks( 12 ), FramesToTicks( 36 ) );

    FTestRenderLevelSequence Render( TArray<UEposMovieSceneSequence*>{ Shot } );
    if( !TestNotNull( TEXT( "A level sequence is created for one shot" ), Render.LevelSequence ) )
    {
        return true;
    }

    const TRange<FFrameNumber> PlaybackRange = Render.LevelSequence->GetMovieScene()->GetPlaybackRange();

    TestEqual( TEXT( "The level sequence of a shot played over its frames [12, 36) is played from the tick 12000" ), PlaybackRange.GetLowerBoundValue().Value, 12000 );
    TestEqual( TEXT( "The level sequence of a shot played over its frames [12, 36) is played up to the tick 36000" ), PlaybackRange.GetUpperBoundValue().Value, 36000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorRenderTickResolutionOfTheSequenceTest, "Odyssey.Epos.SequenceEditor.Render.LevelSequenceTakesTheTickResolutionOfTheSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorRenderTickResolutionOfTheSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    // Not the tick resolution a new level sequence gets from the engine (24000 or 60000 ticks per second)
    Shot->GetMovieScene()->SetTickResolutionDirectly( FFrameRate( 48000, 1 ) );
    SetRenderTestPlaybackRange( Shot, 0, 48000 );

    FTestRenderLevelSequence Render( TArray<UEposMovieSceneSequence*>{ Shot } );
    if( !TestNotNull( TEXT( "A level sequence is created for one shot" ), Render.LevelSequence ) )
    {
        return true;
    }

    const FFrameRate TickResolution = Render.LevelSequence->GetMovieScene()->GetTickResolution();

    TestEqual( TEXT( "The level sequence of a shot of 48000 ticks per second has 48000 ticks" ), TickResolution.Numerator, 48000 );
    TestEqual( TEXT( "The level sequence of a shot of 48000 ticks per second has them per 1 second" ), TickResolution.Denominator, 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorRenderDisplayRateOfTheSequenceTest, "Odyssey.Epos.SequenceEditor.Render.LevelSequenceTakesTheDisplayRateOfTheSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorRenderDisplayRateOfTheSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    // Not the display rate a new level sequence gets from the engine (30 frames per second)
    Shot->GetMovieScene()->SetDisplayRate( FFrameRate( 12, 1 ) );
    SetRenderTestPlaybackRange( Shot, FramesToTicks( 0 ), FramesToTicks( 24 ) );

    FTestRenderLevelSequence Render( TArray<UEposMovieSceneSequence*>{ Shot } );
    if( !TestNotNull( TEXT( "A level sequence is created for one shot" ), Render.LevelSequence ) )
    {
        return true;
    }

    const FFrameRate DisplayRate = Render.LevelSequence->GetMovieScene()->GetDisplayRate();

    TestEqual( TEXT( "The level sequence of a shot displayed at 12 frames per second displays 12 frames" ), DisplayRate.Numerator, 12 );
    TestEqual( TEXT( "The level sequence of a shot displayed at 12 frames per second displays them per 1 second" ), DisplayRate.Denominator, 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorRenderFinestTickResolutionTest, "Odyssey.Epos.SequenceEditor.Render.LevelSequenceKeepsTheFinestTickResolutionOfTheSequences", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorRenderFinestTickResolutionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;

    // The finest sequence is the last one in the order of the names: the board (24000 ticks per second) then the shot (48000)
    UBoardSequence* CoarseBoard = Sequences.CreateBoard();
    SetRenderTestPlaybackRange( CoarseBoard, 0, 24000 );
    UShotSequence* FineShot = Sequences.CreateShot();
    FineShot->GetMovieScene()->SetTickResolutionDirectly( FFrameRate( 48000, 1 ) );
    SetRenderTestPlaybackRange( FineShot, 0, 48000 );

    // The finest sequence is the first one in the order of the names: the board (48000 ticks per second) then the shot (24000)
    UBoardSequence* FineBoard = Sequences.CreateBoard();
    FineBoard->GetMovieScene()->SetTickResolutionDirectly( FFrameRate( 48000, 1 ) );
    SetRenderTestPlaybackRange( FineBoard, 0, 48000 );
    UShotSequence* CoarseShot = Sequences.CreateShot();
    SetRenderTestPlaybackRange( CoarseShot, 0, 24000 );

    FTestRenderLevelSequence FinestLastRender( TArray<UEposMovieSceneSequence*>{ CoarseBoard, FineShot } );
    FTestRenderLevelSequence FinestFirstRender( TArray<UEposMovieSceneSequence*>{ FineBoard, CoarseShot } );

    if( TestNotNull( TEXT( "A level sequence is created for a board followed by a finer shot" ), FinestLastRender.LevelSequence ) )
    {
        TestEqual( TEXT( "The level sequence of a board of 24000 ticks per second followed by a shot of 48000 has 48000 ticks per second" ), FinestLastRender.LevelSequence->GetMovieScene()->GetTickResolution().Numerator, 48000 );
    }
    if( TestNotNull( TEXT( "A level sequence is created for a board followed by a coarser shot" ), FinestFirstRender.LevelSequence ) )
    {
        TestEqual( TEXT( "The level sequence of a board of 48000 ticks per second followed by a shot of 24000 has 48000 ticks per second" ), FinestFirstRender.LevelSequence->GetMovieScene()->GetTickResolution().Numerator, 48000 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorRenderHighestDisplayRateTest, "Odyssey.Epos.SequenceEditor.Render.LevelSequenceKeepsTheHighestDisplayRateOfTheSequences", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorRenderHighestDisplayRateTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;

    // The highest rate is the one of the last sequence in the order of the names: the board (24 frames per second) then the shot (48)
    UBoardSequence* SlowBoard = Sequences.CreateBoard();
    SetRenderTestPlaybackRange( SlowBoard, FramesToTicks( 0 ), FramesToTicks( 24 ) );
    UShotSequence* FastShot = Sequences.CreateShot();
    FastShot->GetMovieScene()->SetDisplayRate( FFrameRate( 48, 1 ) );
    SetRenderTestPlaybackRange( FastShot, FramesToTicks( 0 ), FramesToTicks( 24 ) );

    // The highest rate is the one of the first sequence in the order of the names: the board (48 frames per second) then the shot (24)
    UBoardSequence* FastBoard = Sequences.CreateBoard();
    FastBoard->GetMovieScene()->SetDisplayRate( FFrameRate( 48, 1 ) );
    SetRenderTestPlaybackRange( FastBoard, FramesToTicks( 0 ), FramesToTicks( 24 ) );
    UShotSequence* SlowShot = Sequences.CreateShot();
    SetRenderTestPlaybackRange( SlowShot, FramesToTicks( 0 ), FramesToTicks( 24 ) );

    FTestRenderLevelSequence HighestLastRender( TArray<UEposMovieSceneSequence*>{ SlowBoard, FastShot } );
    FTestRenderLevelSequence HighestFirstRender( TArray<UEposMovieSceneSequence*>{ FastBoard, SlowShot } );

    if( TestNotNull( TEXT( "A level sequence is created for a board followed by a faster shot" ), HighestLastRender.LevelSequence ) )
    {
        TestEqual( TEXT( "The level sequence of a board displayed at 24 frames per second followed by a shot at 48 is displayed at 48 frames per second" ), HighestLastRender.LevelSequence->GetMovieScene()->GetDisplayRate().Numerator, 48 );
    }
    if( TestNotNull( TEXT( "A level sequence is created for a board followed by a slower shot" ), HighestFirstRender.LevelSequence ) )
    {
        TestEqual( TEXT( "The level sequence of a board displayed at 48 frames per second followed by a shot at 24 is displayed at 48 frames per second" ), HighestFirstRender.LevelSequence->GetMovieScene()->GetDisplayRate().Numerator, 48 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorRenderShotSectionsOrderedByDisplayNameTest, "Odyssey.Epos.SequenceEditor.Render.ShotSectionsAreOrderedByDisplayName", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorRenderShotSectionsOrderedByDisplayNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    SetRenderTestPlaybackRange( Board, FramesToTicks( 0 ), FramesToTicks( 48 ) );
    UShotSequence* Shot = Sequences.CreateShot();
    SetRenderTestPlaybackRange( Shot, FramesToTicks( 0 ), FramesToTicks( 24 ) );

    // Given in the reverse order of their names ("TestShot", "TestBoard")
    FTestRenderLevelSequence Render( TArray<UEposMovieSceneSequence*>{ Shot, Board } );
    const TArray<UMovieSceneSubSection*> ShotSections = Render.GetShotSections();

    if( TestEqual( TEXT( "The level sequence of a shot and a board has 2 cinematic shot sections" ), ShotSections.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first section plays the board, whose name \"TestBoard\" comes first" ), ShotSections[0]->GetSequence() == Board );
        TestTrue( TEXT( "The second section plays the shot, whose name \"TestShot\" comes last" ), ShotSections[1]->GetSequence() == Shot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorRenderShotSectionStartsAfterThePreviousOneTest, "Odyssey.Epos.SequenceEditor.Render.ShotSectionStartsWhereThePreviousOneEnds", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorRenderShotSectionStartsAfterThePreviousOneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    SetRenderTestPlaybackRange( Board, FramesToTicks( 0 ), FramesToTicks( 48 ) );
    UShotSequence* Shot = Sequences.CreateShot();
    SetRenderTestPlaybackRange( Shot, FramesToTicks( 12 ), FramesToTicks( 36 ) );

    FTestRenderLevelSequence Render( TArray<UEposMovieSceneSequence*>{ Board, Shot } );
    const TArray<UMovieSceneSubSection*> ShotSections = Render.GetShotSections();

    // The board is played over [0, 48000); the 24 frames of the shot follow it
    if( TestEqual( TEXT( "The level sequence of a board and a shot has 2 cinematic shot sections" ), ShotSections.Num(), 2 ) )
    {
        TestEqual( TEXT( "The section of a shot following a board of 48 frames starts at the tick 48000" ), ShotSections[1]->GetInclusiveStartFrame().Value, 48000 );
        TestEqual( TEXT( "The section of a shot of 24 frames following a board of 48 frames ends at the tick 72000" ), ShotSections[1]->GetExclusiveEndFrame().Value, 72000 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorRenderPlaybackRangeCoversEverySequenceTest, "Odyssey.Epos.SequenceEditor.Render.LevelSequencePlaybackRangeCoversEverySequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorRenderPlaybackRangeCoversEverySequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    SetRenderTestPlaybackRange( Board, FramesToTicks( 0 ), FramesToTicks( 48 ) );
    UShotSequence* Shot = Sequences.CreateShot();
    SetRenderTestPlaybackRange( Shot, FramesToTicks( 12 ), FramesToTicks( 36 ) );

    FTestRenderLevelSequence Render( TArray<UEposMovieSceneSequence*>{ Board, Shot } );
    if( !TestNotNull( TEXT( "A level sequence is created for a board and a shot" ), Render.LevelSequence ) )
    {
        return true;
    }

    const TRange<FFrameNumber> PlaybackRange = Render.LevelSequence->GetMovieScene()->GetPlaybackRange();

    TestEqual( TEXT( "The level sequence of a board of 48 frames and a shot of 24 frames is played from the tick 0" ), PlaybackRange.GetLowerBoundValue().Value, 0 );
    TestEqual( TEXT( "The level sequence of a board of 48 frames and a shot of 24 frames is played up to the tick 72000" ), PlaybackRange.GetUpperBoundValue().Value, 72000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorRenderShotSectionRangeConvertedToFinestTickResolutionTest, "Odyssey.Epos.SequenceEditor.Render.ShotSectionRangeIsConvertedToTheFinestTickResolution", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorRenderShotSectionRangeConvertedToFinestTickResolutionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    // Half a second of a board of 12000 ticks per second: its ticks [3000, 9000)
    UBoardSequence* Board = Sequences.CreateBoard();
    Board->GetMovieScene()->SetTickResolutionDirectly( FFrameRate( 12000, 1 ) );
    SetRenderTestPlaybackRange( Board, 3000, 9000 );
    // One second of a shot of 24000 ticks per second
    UShotSequence* Shot = Sequences.CreateShot();
    SetRenderTestPlaybackRange( Shot, 0, 24000 );

    FTestRenderLevelSequence Render( TArray<UEposMovieSceneSequence*>{ Board, Shot } );
    const TArray<UMovieSceneSubSection*> ShotSections = Render.GetShotSections();

    // In the 24000 ticks per second of the level sequence, a tick of the board lasts 2 ticks
    if( TestEqual( TEXT( "The level sequence of a board and a shot has 2 cinematic shot sections" ), ShotSections.Num(), 2 ) )
    {
        TestEqual( TEXT( "The section of a board starting at its tick 3000 of 12000 per second starts at the tick 6000 of 24000 per second" ), ShotSections[0]->GetInclusiveStartFrame().Value, 6000 );
        TestEqual( TEXT( "The section of a board ending at its tick 9000 of 12000 per second ends at the tick 18000 of 24000 per second" ), ShotSections[0]->GetExclusiveEndFrame().Value, 18000 );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
