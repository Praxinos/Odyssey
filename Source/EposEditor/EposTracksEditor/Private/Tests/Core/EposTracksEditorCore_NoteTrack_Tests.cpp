// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneTrack.h"

#include "NoteTrack/MovieSceneNoteSection.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md): the behaviors of the note track listed as EPOS-BUG-239 to EPOS-BUG-243
// and EPOS-BUG-249, among them a note added with a negative duration (EPOS-BUG-239).
//
// The sections are removed through a pointer to UMovieSceneTrack: its RemoveSection and RemoveSectionAt are what the Sequencer calls,
// and they call the overrides of the note track.
//
// The search of the row of a new note (first row free at its time, notes which only touch) is owned by the engine
// (UMovieSceneSection::InitialPlacementOnRow): only the forwarding done by the note track is tested here.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Add an empty note track to a new transient test shot, or return null if the track is not created. */
static UMovieSceneNoteTrack*
CreateNoteTrackOnTestShot( FTestSequences& Sequences )
{
    UShotSequence* Shot = Sequences.CreateShot();

    return Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
}

/** Return the message of the error raised when the note track of a test is not created. */
static const TCHAR*
GetNoteTrackNotCreatedMessage()
{
    return TEXT( "The note track is not created in the movie scene of the test shot: the test cannot run" );
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksNoteTrackNewNoteTakesRequestedRangeTest, "Odyssey.Epos.Tracks.NoteTrack.NewNoteTakesRequestedRange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksNoteTrackNewNoteTakesRequestedRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = CreateNoteTrackOnTestShot( Sequences );
    if( !Track )
    {
        AddError( GetNoteTrackNotCreatedMessage() );
        return false;
    }

    const UMovieSceneSection* Section = Track->AddNewNote( NewObject<UStoryNote>(), FrameToTick( 24 ), FramesToTicks( 48 ) );

    if( TestNotNull( TEXT( "Adding a note to a note track creates a section" ), Section ) )
    {
        TestTrue( TEXT( "The section of a note added at frame 24 for 48 frames covers the frames 24 to 72" ), Section->GetRange() == FramesToRange( 24, 72 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksNoteTrackNewNoteSectionHoldsNoteTest, "Odyssey.Epos.Tracks.NoteTrack.NewNoteSectionHoldsNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksNoteTrackNewNoteSectionHoldsNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = CreateNoteTrackOnTestShot( Sequences );
    if( !Track )
    {
        AddError( GetNoteTrackNotCreatedMessage() );
        return false;
    }
    UStoryNote* Note = NewObject<UStoryNote>();

    const UMovieSceneNoteSection* Section = Cast<UMovieSceneNoteSection>( Track->AddNewNote( Note, FrameToTick( 0 ), FramesToTicks( 48 ) ) );

    if( TestNotNull( TEXT( "Adding a note to a note track creates a note section" ), Section ) )
    {
        TestTrue( TEXT( "The section created for a note holds that note" ), Section->GetNote() == Note );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksNoteTrackNewNoteSectionIsAddedToTrackTest, "Odyssey.Epos.Tracks.NoteTrack.NewNoteSectionIsAddedToTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksNoteTrackNewNoteSectionIsAddedToTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = CreateNoteTrackOnTestShot( Sequences );
    if( !Track )
    {
        AddError( GetNoteTrackNotCreatedMessage() );
        return false;
    }

    const UMovieSceneSection* Section = Track->AddNewNote( NewObject<UStoryNote>(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    const TArray<UMovieSceneSection*>& TrackSections = Track->GetAllSections();
    if( TestEqual( TEXT( "A note track holds 1 section after a note is added to it" ), TrackSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The section of the note track is the one returned when the note is added" ), TrackSections[0] == Section );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksNoteTrackNewNoteOnEmptyTrackGoesToFirstRowTest, "Odyssey.Epos.Tracks.NoteTrack.NewNoteOnEmptyTrackGoesToFirstRow", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksNoteTrackNewNoteOnEmptyTrackGoesToFirstRowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = CreateNoteTrackOnTestShot( Sequences );
    if( !Track )
    {
        AddError( GetNoteTrackNotCreatedMessage() );
        return false;
    }

    const UMovieSceneSection* Section = Track->AddNewNote( NewObject<UStoryNote>(), FrameToTick( 24 ), FramesToTicks( 48 ) );

    if( TestNotNull( TEXT( "Adding a note to an empty note track creates a section" ), Section ) )
    {
        TestEqual( TEXT( "The first note added to a note track without asking for a row goes to the row 0" ), Section->GetRowIndex(), 0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksNoteTrackNewNoteOverlappingAnotherGoesToNextRowTest, "Odyssey.Epos.Tracks.NoteTrack.NewNoteOverlappingAnotherGoesToNextRow", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksNoteTrackNewNoteOverlappingAnotherGoesToNextRowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = CreateNoteTrackOnTestShot( Sequences );
    if( !Track )
    {
        AddError( GetNoteTrackNotCreatedMessage() );
        return false;
    }
    const UMovieSceneSection* FirstSection = Track->AddNewNote( NewObject<UStoryNote>(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    const UMovieSceneSection* SecondSection = Track->AddNewNote( NewObject<UStoryNote>(), FrameToTick( 24 ), FramesToTicks( 48 ) );

    if( TestNotNull( TEXT( "Adding a first note creates a section" ), FirstSection ) && TestNotNull( TEXT( "Adding a second note creates a section" ), SecondSection ) )
    {
        TestEqual( TEXT( "A note added over the frames 24 to 72 while the row 0 is taken over the frames 0 to 48 goes to the row 1" ), SecondSection->GetRowIndex(), 1 );
        TestEqual( TEXT( "The note already on the row 0 stays on it when an overlapping note is added without asking for a row" ), FirstSection->GetRowIndex(), 0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksNoteTrackNewNoteOnFreeRowTakesThatRowTest, "Odyssey.Epos.Tracks.NoteTrack.NewNoteOnFreeRowTakesThatRow", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksNoteTrackNewNoteOnFreeRowTakesThatRowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = CreateNoteTrackOnTestShot( Sequences );
    if( !Track )
    {
        AddError( GetNoteTrackNotCreatedMessage() );
        return false;
    }
    const UMovieSceneSection* FirstSection = Track->AddNewNote( NewObject<UStoryNote>(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    const UMovieSceneSection* SecondSection = Track->AddNewNoteOnRow( NewObject<UStoryNote>(), FrameToTick( 0 ), FramesToTicks( 48 ), 2 );

    if( TestNotNull( TEXT( "Adding a first note creates a section" ), FirstSection ) && TestNotNull( TEXT( "Adding a note on a row creates a section" ), SecondSection ) )
    {
        TestEqual( TEXT( "A note added on the row 2, which holds no note, is on the row 2" ), SecondSection->GetRowIndex(), 2 );
        TestEqual( TEXT( "The note of the row 0 stays on it when a note is added on the row 2, which holds no note" ), FirstSection->GetRowIndex(), 0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksNoteTrackNewNoteOnTakenRowMovesDownNotesFromThatRowTest, "Odyssey.Epos.Tracks.NoteTrack.NewNoteOnTakenRowMovesDownNotesFromThatRow", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksNoteTrackNewNoteOnTakenRowMovesDownNotesFromThatRowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = CreateNoteTrackOnTestShot( Sequences );
    if( !Track )
    {
        AddError( GetNoteTrackNotCreatedMessage() );
        return false;
    }
    // Row 0: frames 0 to 48. Row 1: frames 24 to 72.
    const UMovieSceneSection* FirstRowSection = Track->AddNewNote( NewObject<UStoryNote>(), FrameToTick( 0 ), FramesToTicks( 48 ) );
    const UMovieSceneSection* SecondRowSection = Track->AddNewNote( NewObject<UStoryNote>(), FrameToTick( 24 ), FramesToTicks( 48 ) );

    const UMovieSceneSection* NewSection = Track->AddNewNoteOnRow( NewObject<UStoryNote>(), FrameToTick( 48 ), FramesToTicks( 24 ), 1 );

    if( TestNotNull( TEXT( "Adding a first note creates a section" ), FirstRowSection )
        && TestNotNull( TEXT( "Adding a second note creates a section" ), SecondRowSection )
        && TestNotNull( TEXT( "Adding a note on a row creates a section" ), NewSection ) )
    {
        TestEqual( TEXT( "A note added on the row 1 over the frames 48 to 72, where the row 1 is taken, is on the row 1" ), NewSection->GetRowIndex(), 1 );
        TestEqual( TEXT( "The note which was on the row 1 moves to the row 2 when a note is added over it on the row 1" ), SecondRowSection->GetRowIndex(), 2 );
        TestEqual( TEXT( "The note of the row 0 stays on it when a note is added on the taken row 1" ), FirstRowSection->GetRowIndex(), 0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksNoteTrackRemoveSectionKeepsOtherSectionsTest, "Odyssey.Epos.Tracks.NoteTrack.RemoveSectionKeepsOtherSections", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksNoteTrackRemoveSectionKeepsOtherSectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = CreateNoteTrackOnTestShot( Sequences );
    if( !Track )
    {
        AddError( GetNoteTrackNotCreatedMessage() );
        return false;
    }
    UMovieSceneSection* FirstSection = Track->AddNewNote( NewObject<UStoryNote>(), FrameToTick( 0 ), FramesToTicks( 48 ) );
    const UMovieSceneSection* SecondSection = Track->AddNewNote( NewObject<UStoryNote>(), FrameToTick( 48 ), FramesToTicks( 48 ) );
    if( !FirstSection )
    {
        AddError( TEXT( "Adding a note creates no section: the removal of a section cannot be tested" ) );
        return false;
    }

    UMovieSceneTrack* BaseTrack = Track;
    BaseTrack->RemoveSection( *FirstSection );

    const TArray<UMovieSceneSection*>& TrackSections = Track->GetAllSections();
    if( TestEqual( TEXT( "A note track with 2 sections holds 1 section after one of them is removed" ), TrackSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The section left in the note track is the one which was not removed" ), TrackSections[0] == SecondSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksNoteTrackRemoveSectionAtRemovesSectionOfIndexTest, "Odyssey.Epos.Tracks.NoteTrack.RemoveSectionAtRemovesSectionOfIndex", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksNoteTrackRemoveSectionAtRemovesSectionOfIndexTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = CreateNoteTrackOnTestShot( Sequences );
    if( !Track )
    {
        AddError( GetNoteTrackNotCreatedMessage() );
        return false;
    }
    const UMovieSceneSection* FirstSection = Track->AddNewNote( NewObject<UStoryNote>(), FrameToTick( 0 ), FramesToTicks( 48 ) );
    Track->AddNewNote( NewObject<UStoryNote>(), FrameToTick( 48 ), FramesToTicks( 48 ) );

    UMovieSceneTrack* BaseTrack = Track;
    BaseTrack->RemoveSectionAt( 1 );

    const TArray<UMovieSceneSection*>& TrackSections = Track->GetAllSections();
    if( TestEqual( TEXT( "A note track with 2 sections holds 1 section after the section of index 1 is removed" ), TrackSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The section left in the note track is the first one added, which had the index 0" ), TrackSections[0] == FirstSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksNoteTrackRemoveAllAnimationDataEmptiesTrackTest, "Odyssey.Epos.Tracks.NoteTrack.RemoveAllAnimationDataEmptiesTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksNoteTrackRemoveAllAnimationDataEmptiesTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = CreateNoteTrackOnTestShot( Sequences );
    if( !Track )
    {
        AddError( GetNoteTrackNotCreatedMessage() );
        return false;
    }
    Track->AddNewNote( NewObject<UStoryNote>(), FrameToTick( 0 ), FramesToTicks( 48 ) );
    Track->AddNewNote( NewObject<UStoryNote>(), FrameToTick( 24 ), FramesToTicks( 48 ) );

    Track->RemoveAllAnimationData();

    TestEqual( TEXT( "A note track with 2 sections holds no section after all its animation data is removed" ), Track->GetAllSections().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksNoteTrackRowHeightBelowMinimumIsRaisedTest, "Odyssey.Epos.Tracks.NoteTrack.RowHeightBelowMinimumIsRaised", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksNoteTrackRowHeightBelowMinimumIsRaisedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = CreateNoteTrackOnTestShot( Sequences );
    if( !Track )
    {
        AddError( GetNoteTrackNotCreatedMessage() );
        return false;
    }

    Track->SetRowHeight( 4 );

    TestEqual( TEXT( "A row height of 4 given to a note track becomes the smallest row height, 16" ), Track->GetRowHeight(), 16 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksNoteTrackRowHeightAboveMinimumIsKeptTest, "Odyssey.Epos.Tracks.NoteTrack.RowHeightAboveMinimumIsKept", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksNoteTrackRowHeightAboveMinimumIsKeptTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = CreateNoteTrackOnTestShot( Sequences );
    if( !Track )
    {
        AddError( GetNoteTrackNotCreatedMessage() );
        return false;
    }

    Track->SetRowHeight( 80 );

    TestEqual( TEXT( "A row height of 80 given to a note track is kept" ), Track->GetRowHeight(), 80 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
