// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the sections of the board track in the track area of
// the Sequencer, like the user does with the mouse and the keyboard:
// the edition in place of their title, their drag, their context
// menu, the list of the notes of their shot.
//
// What the context menu of a section lists is tested without the
// interface (BoardTrackEditor.SectionContextMenu..., in Tests/Core):
// here, only that a right click on a section opens this menu, and
// that a click on its entries reaches them.
//
// Unlike the other tests of the Epos tracks editor, these tests need
// an editor which renders: they are skipped with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.

#include "Containers/UnrealString.h"
#include "ISequencer.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "MovieSceneSection.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/SharedPointer.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/STextBlock.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "CinematicBoardWidgets/SCinematicBoardSectionContent.h"
#include "CinematicBoardWidgets/SCinematicBoardSectionTitle.h"
#include "NoteTrack/MovieSceneNoteSection.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Tests/EposTracksEditorDrivenTestUtils.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * A transient board whose board track holds one section, over the
 * frames 0 to 48, playing a shot of 48 frames without any track.
 */
struct FBoardSectionDrivenBoard
{
    explicit FBoardSectionDrivenBoard( FTestSequences& Sequences )
    {
        Board = Sequences.CreateBoard();
        Shot = Sequences.CreateShot();
        Shot->Resize( FramesToTicks( 48 ) );
        Section = FTestSequences::AddSection( Board, Shot, 0, 48 );
    }

    /**
     * Give to the shot a note track holding one note, over the frames 0 to 48 of the shot.
     *
     * @return  False if the note is not created.
     */
    bool AddNote( const TCHAR* NoteText )
    {
        UMovieSceneNoteTrack* NoteTrack = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
        UMovieSceneNoteSection* NoteSection = NoteTrack ? Cast<UMovieSceneNoteSection>( AddTestNote( NoteTrack, 0, 48 ) ) : nullptr;
        UStoryNote* Note = NoteSection ? NoteSection->GetNote() : nullptr;
        if( !Note )
            return false;

        Note->Text = NoteText;

        return true;
    }

    /** The board. */
    UBoardSequence* Board = nullptr;

    /** The shot played by the section. */
    UShotSequence* Shot = nullptr;

    /** The section of the board, or null if it is not created. */
    UMovieSceneSubSection* Section = nullptr;
};

/**
 * Open a driven Sequencer on a board, and show the frames -12 to 60
 * in its track area.
 *
 * @param Test              Test opening the Sequencer: it fails if the content of the board is not created, or if the Sequencer does not open.
 * @param bIsContentCreated True if the sections and the notes of the test are created.
 * @return                  True if the Sequencer is opened. If not, it is closed.
 */
static bool
OpenBoardSectionDrivenSequencer( FAutomationTestBase& Test, FDrivenTestSequencer& Driven, UBoardSequence* Board, bool bIsContentCreated )
{
    if( !Test.TestTrue( TEXT( "The content of the board is created" ), bIsContentCreated ) || !Test.TestTrue( TEXT( "The Sequencer opens on the board" ), Driven.Open( Board ) ) )
    {
        Driven.Close();
        return false;
    }
    Driven.ShowFrames( -12, 60 );

    return true;
}

/**
 * Give a point of the body of a section of the board track of a
 * driven Sequencer, on the screen: the bottom of the section, under
 * its title, its thumbnails and its notes, is the place where the
 * Sequencer handles the section itself (context menu, drag, double
 * click).
 *
 * @param Test              Test asking the point: it fails if the section is not found, or not shown.
 * @param HorizontalRatio   Place of the point in the width of the section: 0 is its start, 1 its end.
 * @param OutPoint          Point on the screen.
 * @return                  True if the point is given.
 */
static bool
GetBoardSectionBodyPoint( FAutomationTestBase& Test, const FDrivenTestSequencer& Driven, const UMovieSceneSection& Section, float HorizontalRatio, FVector2D& OutPoint )
{
    const TSharedPtr<SWidget> SectionContent = FindBoardSectionContent( Driven, Section );

    return Test.TestTrue( TEXT( "The section of the board track is found" ), SectionContent.IsValid() ) && Test.TestTrue( TEXT( "The body of the section of the board track is shown" ), GetWidgetPointOnScreen( SectionContent.ToSharedRef(), FVector2f( HorizontalRatio, 0.95f ), OutPoint ) );
}

/**
 * Click with the right button of the mouse on the body of a section
 * of the board track of a driven Sequencer: the context menu of the
 * section is opened on a next tick.
 *
 * @param Test  Test doing the click: it fails if the section is not found, or not shown.
 * @return      True if the click is done.
 */
static bool
RightClickOnBoardSectionBody( FAutomationTestBase& Test, const FDrivenTestSequencer& Driven, const UMovieSceneSection& Section )
{
    FVector2D SectionMiddle;
    if( !GetBoardSectionBodyPoint( Test, Driven, Section, 0.5f, SectionMiddle ) )
        return false;

    SimulateClickWith( SectionMiddle, EKeys::RightMouseButton, MakeNoModifierKeys() );

    return true;
}

/**
 * Return the text shown for a note in the list of the notes of a
 * section of the board track of a driven Sequencer, or null if the
 * list holds no such text.
 *
 * @param NoteText  Text shown for the note.
 */
static TSharedPtr<SWidget>
FindBoardSectionNoteText( const FDrivenTestSequencer& Driven, const UMovieSceneSection& Section, const FString& NoteText )
{
    const TSharedPtr<SWidget> SectionContent = FindBoardSectionContent( Driven, Section );
    const TSharedPtr<SWidget> SectionNotes = SectionContent.IsValid() ? FindWidgetById( SectionContent.ToSharedRef(), SCinematicBoardSectionContent::FSlateDriverId::Notes ) : nullptr;
    if( !SectionNotes.IsValid() )
        return nullptr;

    return FindWidget( SectionNotes.ToSharedRef(), [&NoteText]( const TSharedRef<SWidget>& Widget )
    {
        return Widget->GetType() == FName( TEXT( "STextBlock" ) ) && StaticCastSharedRef<STextBlock>( Widget )->GetText().ToString() == NoteText;
    } );
}

/**
 * Click with the right button of the mouse on the text shown for a
 * note in the list of the notes of a section of the board track of a
 * driven Sequencer: the menu of the note is opened on a next tick.
 *
 * @param Test      Test doing the click: it fails if the text is not found, or not shown.
 * @param NoteText  Text shown for the note.
 * @return          True if the click is done.
 */
static bool
RightClickOnBoardSectionNote( FAutomationTestBase& Test, const FDrivenTestSequencer& Driven, const UMovieSceneSection& Section, const FString& NoteText )
{
    const TSharedPtr<SWidget> NoteTextWidget = FindBoardSectionNoteText( Driven, Section, NoteText );
    FVector2D NoteTextCenter;
    if( !Test.TestTrue( TEXT( "The note of the section of the board track is found" ), NoteTextWidget.IsValid() ) || !Test.TestTrue( TEXT( "The note of the section of the board track is shown" ), GetWidgetCenterOnScreen( NoteTextWidget.ToSharedRef(), NoteTextCenter ) ) )
        return false;

    SimulateClickWith( NoteTextCenter, EKeys::RightMouseButton, MakeNoModifierKeys() );

    return true;
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardSectionNameTypedAfterDoubleClickOnTitleRenamesTheSectionTest, "Odyssey.Epos.TracksEditor.Driven.BoardSection.NameTypedAfterDoubleClickOnTitleRenamesTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardSectionNameTypedAfterDoubleClickOnTitleRenamesTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UBoardSequence* Board = Driven->Sequences.CreateBoard();
    UShotSequence* Shot = Driven->Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 48 ) );
    UMovieSceneCinematicBoardSection* Section = Cast<UMovieSceneCinematicBoardSection>( FTestSequences::AddSection( Board, Shot, 0, 48 ) );
    if( !TestNotNull( TEXT( "The section of the shot is created" ), Section ) || !TestTrue( TEXT( "The Sequencer opens on the board" ), Driven->Open( Board ) ) )
    {
        Driven->Close();
        return false;
    }
    Driven->ShowFrames( -12, 60 );

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Section]()
    {
        const TSharedPtr<SWidget> SectionContent = FindBoardSectionContent( *Driven, *Section );
        const TSharedPtr<SWidget> SectionName = SectionContent.IsValid() ? FindWidgetById( SectionContent.ToSharedRef(), SCinematicBoardSectionTitle::FSlateDriverId::Name ) : nullptr;
        Steps->bIsGestureDone = DoubleClickOnWidget( *this, SectionName, TEXT( "The name of the section of the shot" ) );
    }, DrawDelay ) );

    // The edition in place starts on a next tick, with the whole name selected
    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Section]()
    {
        if( Steps->bIsGestureDone )
        {
            SimulateTyping( TEXT( "Opening" ) );
            SimulateKey( EKeys::Enter );

            TestEqual( TEXT( "The name typed in place of the title of the section is the name of the section" ), Section->GetBoardDisplayName(), FString( TEXT( "Opening" ) ) );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardSectionSectionDraggedOverStartOfPreviousSectionTakesItsPlaceTest, "Odyssey.Epos.TracksEditor.Driven.BoardSection.SectionDraggedOverStartOfPreviousSectionTakesItsPlace", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardSectionSectionDraggedOverStartOfPreviousSectionTakesItsPlaceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    // The sections of the board track are kept one after the other, on one row
    const FTestArrangeSectionsSetting ArrangeSections( EArrangeSections::OnOneRow );
    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UBoardSequence* Board = Driven->Sequences.CreateBoard();
    UShotSequence* FirstShot = Driven->Sequences.CreateShot();
    FirstShot->Resize( FramesToTicks( 48 ) );
    UShotSequence* SecondShot = Driven->Sequences.CreateShot();
    SecondShot->Resize( FramesToTicks( 48 ) );
    UMovieSceneSubSection* FirstSection = FTestSequences::AddSection( Board, FirstShot, 0, 48 );
    UMovieSceneSubSection* SecondSection = FTestSequences::AddSection( Board, SecondShot, 48, 48 );
    if( !TestNotNull( TEXT( "The section of the first shot is created" ), FirstSection ) || !TestNotNull( TEXT( "The section of the second shot is created" ), SecondSection ) || !TestTrue( TEXT( "The Sequencer opens on the board" ), Driven->Open( Board ) ) )
    {
        Driven->Close();
        return false;
    }
    // 200 frames in the track area
    Driven->ShowFrames( -20, 180 );

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, SecondSection]()
    {
        const TSharedPtr<SWidget> SecondSectionContent = FindBoardSectionContent( *Driven, *SecondSection );
        // The bottom of a section, under its title and its thumbnails, is the place where the section itself is dragged
        FVector2D SecondSectionQuarter = FVector2D::ZeroVector;
        FVector2D SecondSectionMiddle = FVector2D::ZeroVector;
        if( !TestTrue( TEXT( "The section of the second shot is found" ), SecondSectionContent.IsValid() )
            || !TestTrue( TEXT( "The first quarter of the section of the second shot is shown" ), GetWidgetPointOnScreen( SecondSectionContent.ToSharedRef(), FVector2f( 0.25f, 0.95f ), SecondSectionQuarter ) )
            || !TestTrue( TEXT( "The middle of the section of the second shot is shown" ), GetWidgetPointOnScreen( SecondSectionContent.ToSharedRef(), FVector2f( 0.5f, 0.95f ), SecondSectionMiddle ) ) )
            return;

        // The section lasts 48 frames: a quarter of its width is 12 frames.
        // 36 frames to the left bring its start from the frame 48 to the frame 12: in the first half of the previous section, which covers the frames 0 to 48.
        Steps->MousePoint = SecondSectionMiddle;
        Steps->DragOffset = FVector2D( ( SecondSectionQuarter.X - SecondSectionMiddle.X ) * 3., 0. );
        Steps->bIsGestureDone = true;
    }, DrawDelay ) );

    AddDragSteps( *this, Steps, /* MoveCount */ 8 );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, FirstSection, SecondSection]()
    {
        if( Steps->bIsGestureDone )
        {
            TestEqual( TEXT( "The section dragged over the start of the previous section starts where the previous section started" ), SecondSection->GetInclusiveStartFrame(), FrameToTick( 0 ) );
            TestEqual( TEXT( "The previous section starts at the end of the section dragged over its start" ), FirstSection->GetInclusiveStartFrame(), FrameToTick( 48 ) );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardSectionRightEdgeDraggedToTheLeftMovesTheEndOfTheSectionTest, "Odyssey.Epos.TracksEditor.Driven.BoardSection.RightEdgeDraggedToTheLeftMovesTheEndOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardSectionRightEdgeDraggedToTheLeftMovesTheEndOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    const FBoardSectionDrivenBoard Content( Driven->Sequences );
    if( !OpenBoardSectionDrivenSequencer( *this, *Driven, Content.Board, Content.Section != nullptr ) )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();
    UMovieSceneSubSection* Section = Content.Section;

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Section]()
    {
        FVector2D SectionMiddle;
        FVector2D SectionThreeQuarters;
        if( !GetBoardSectionBodyPoint( *this, *Driven, *Section, 0.5f, SectionMiddle ) || !GetBoardSectionBodyPoint( *this, *Driven, *Section, 0.75f, SectionThreeQuarters ) )
            return;

        // The section lasts 48 frames: a quarter of its width is 12 frames
        const double QuarterWidth = SectionThreeQuarters.X - SectionMiddle.X;
        // The Sequencer resizes a section dragged by its edge, and moves a section dragged a few pixels further inside: the drag starts on the last pixel of the section
        Steps->MousePoint = FVector2D( SectionMiddle.X + QuarterWidth * 2. - 1., SectionMiddle.Y );
        Steps->DragOffset = FVector2D( -QuarterWidth, 0. );
        Steps->bIsGestureDone = true;
    }, DrawDelay ) );

    AddDragSteps( *this, Steps, /* MoveCount */ 8 );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Section]()
    {
        if( Steps->bIsGestureDone )
        {
            // The end goes 12 frames to the left of the frame 48, on a whole frame
            TestEqual( TEXT( "The section whose right edge is dragged a quarter of its width to the left ends a quarter of its duration sooner" ), Section->GetExclusiveEndFrame(), FrameToTick( 36 ) );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardSectionDoubleClickOnSectionBodyFocusesTheSequenceOfTheSectionTest, "Odyssey.Epos.TracksEditor.Driven.BoardSection.DoubleClickOnSectionBodyFocusesTheSequenceOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardSectionDoubleClickOnSectionBodyFocusesTheSequenceOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    const FBoardSectionDrivenBoard Content( Driven->Sequences );
    if( !OpenBoardSectionDrivenSequencer( *this, *Driven, Content.Board, Content.Section != nullptr ) )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();
    UMovieSceneSubSection* Section = Content.Section;
    UShotSequence* Shot = Content.Shot;

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Section]()
    {
        FVector2D SectionMiddle;
        if( !GetBoardSectionBodyPoint( *this, *Driven, *Section, 0.5f, SectionMiddle ) )
            return;

        SimulateDoubleClick( SectionMiddle );
        Steps->bIsGestureDone = true;
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Shot]()
    {
        if( Steps->bIsGestureDone )
        {
            TestTrue( TEXT( "The shot of the section double clicked on its body is the focused sequence of the Sequencer" ), Driven->GetSequencer()->GetFocusedMovieSceneSequence() == Shot );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardSectionClickOnTranslationEntryMakesTheSectionAffectTheTranslationTest, "Odyssey.Epos.TracksEditor.Driven.BoardSection.ClickOnTranslationEntryMakesTheSectionAffectTheTranslation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardSectionClickOnTranslationEntryMakesTheSectionAffectTheTranslationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    const FBoardSectionDrivenBoard Content( Driven->Sequences );
    if( !OpenBoardSectionDrivenSequencer( *this, *Driven, Content.Board, Content.Section != nullptr ) )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();
    UMovieSceneSubSection* Section = Content.Section;

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Section]()
    {
        Steps->bIsGestureDone = RightClickOnBoardSectionBody( *this, *Driven, *Section );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            Steps->bIsGestureDone = ClickOnMenuEntry( *this, TEXT( "Translation" ) );
        }
    }, GestureDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Section]()
    {
        if( Steps->bIsGestureDone )
        {
            // A new section affects no channel of the transform: the entry turns on the 3 channels of the translation
            TestEqual( TEXT( "The channels affected by the section, after a click on the translation entry of its context menu, are the ones of the translation" ), static_cast<uint32>( Section->GetMask().GetChannels() ), static_cast<uint32>( EMovieSceneTransformChannel::Translation ) );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardSectionClickOnAdvancedEntryOpensSubMenuListingEditNamingElementsTest, "Odyssey.Epos.TracksEditor.Driven.BoardSection.ClickOnAdvancedEntryOpensSubMenuListingEditNamingElements", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardSectionClickOnAdvancedEntryOpensSubMenuListingEditNamingElementsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    const FBoardSectionDrivenBoard Content( Driven->Sequences );
    if( !OpenBoardSectionDrivenSequencer( *this, *Driven, Content.Board, Content.Section != nullptr ) )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();
    UMovieSceneSubSection* Section = Content.Section;

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Section]()
    {
        Steps->bIsGestureDone = RightClickOnBoardSectionBody( *this, *Driven, *Section );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            Steps->bIsGestureDone = ClickOnMenuEntry( *this, TEXT( "Advanced" ) );
        }
    }, GestureDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestTrue( TEXT( "The sub-menu of the advanced options of a section of the board track lists the edition of the naming elements" ), FindMenuEntry( TEXT( "Edit Naming Elements" ) ).IsValid() );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardSectionNoteOfTheShotIsListedInItsBoardSectionTest, "Odyssey.Epos.TracksEditor.Driven.BoardSection.NoteOfTheShotIsListedInItsBoardSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardSectionNoteOfTheShotIsListedInItsBoardSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    FBoardSectionDrivenBoard Content( Driven->Sequences );
    const bool bIsNoteCreated = Content.AddNote( TEXT( "Hello note" ) );
    if( !OpenBoardSectionDrivenSequencer( *this, *Driven, Content.Board, Content.Section != nullptr && bIsNoteCreated ) )
        return false;

    UMovieSceneSubSection* Section = Content.Section;

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Section]()
    {
        const TSharedPtr<SWidget> NoteText = FindBoardSectionNoteText( *Driven, *Section, TEXT( "Hello note" ) );
        FVector2D NoteTextCenter;
        if( TestTrue( TEXT( "The list of the notes of the section holds the text of the note of its shot" ), NoteText.IsValid() ) )
        {
            TestTrue( TEXT( "The text of the note of the shot is shown in the section" ), GetWidgetCenterOnScreen( NoteText.ToSharedRef(), NoteTextCenter ) );
        }

        Driven->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardSectionMultiLineNoteShowsItsFirstLineFollowedByDotsTest, "Odyssey.Epos.TracksEditor.Driven.BoardSection.MultiLineNoteShowsItsFirstLineFollowedByDots", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardSectionMultiLineNoteShowsItsFirstLineFollowedByDotsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    FBoardSectionDrivenBoard Content( Driven->Sequences );
    const bool bIsNoteCreated = Content.AddNote( TEXT( "One\nTwo" ) );
    if( !OpenBoardSectionDrivenSequencer( *this, *Driven, Content.Board, Content.Section != nullptr && bIsNoteCreated ) )
        return false;

    UMovieSceneSubSection* Section = Content.Section;

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Section]()
    {
        TestTrue( TEXT( "The list of the notes of the section shows the first line of a note of two lines, followed by dots" ), FindBoardSectionNoteText( *Driven, *Section, TEXT( "One..." ) ).IsValid() );

        Driven->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardSectionRightClickOnNoteOfBoardSectionOpensMenuWithEditThenDeleteTest, "Odyssey.Epos.TracksEditor.Driven.BoardSection.RightClickOnNoteOfBoardSectionOpensMenuWithEditThenDelete", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardSectionRightClickOnNoteOfBoardSectionOpensMenuWithEditThenDeleteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    FBoardSectionDrivenBoard Content( Driven->Sequences );
    const bool bIsNoteCreated = Content.AddNote( TEXT( "Hello note" ) );
    if( !OpenBoardSectionDrivenSequencer( *this, *Driven, Content.Board, Content.Section != nullptr && bIsNoteCreated ) )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();
    UMovieSceneSubSection* Section = Content.Section;

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Section]()
    {
        Steps->bIsGestureDone = RightClickOnBoardSectionNote( *this, *Driven, *Section, TEXT( "Hello note" ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestEqual( TEXT( "The menu of a note of a section of the board track has the text of the note as title, then its edition and its deletion" ), FString::Join( GetMenuTexts(), TEXT( " | " ) ), FString( TEXT( "NOTE: HELLO NOTE | Edit... | Delete" ) ) );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardSectionMenuOfLongNoteIsTitledWithItsFirstTwentyCharactersFollowedByDotsTest, "Odyssey.Epos.TracksEditor.Driven.BoardSection.MenuOfLongNoteIsTitledWithItsFirstTwentyCharactersFollowedByDots", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardSectionMenuOfLongNoteIsTitledWithItsFirstTwentyCharactersFollowedByDotsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    FBoardSectionDrivenBoard Content( Driven->Sequences );
    const bool bIsNoteCreated = Content.AddNote( TEXT( "A note longer than twenty characters" ) );
    if( !OpenBoardSectionDrivenSequencer( *this, *Driven, Content.Board, Content.Section != nullptr && bIsNoteCreated ) )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();
    UMovieSceneSubSection* Section = Content.Section;

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Section]()
    {
        Steps->bIsGestureDone = RightClickOnBoardSectionNote( *this, *Driven, *Section, TEXT( "A note longer than twenty characters" ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            const TArray<FString> MenuTexts = GetMenuTexts();
            // The first 20 characters of the note are "A note longer than t"
            TestEqual( TEXT( "The title of the menu of a note of more than 20 characters is its first 20 characters followed by dots" ), MenuTexts.Num() > 0 ? MenuTexts[0] : FString(), FString( TEXT( "NOTE: A NOTE LONGER THAN T..." ) ) );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardSectionDeleteEntryOfNoteMenuRemovesTheNoteOfTheShotTest, "Odyssey.Epos.TracksEditor.Driven.BoardSection.DeleteEntryOfNoteMenuRemovesTheNoteOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardSectionDeleteEntryOfNoteMenuRemovesTheNoteOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    FBoardSectionDrivenBoard Content( Driven->Sequences );
    const bool bIsNoteCreated = Content.AddNote( TEXT( "Hello note" ) );
    if( !OpenBoardSectionDrivenSequencer( *this, *Driven, Content.Board, Content.Section != nullptr && bIsNoteCreated ) )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();
    UMovieSceneSubSection* Section = Content.Section;
    UShotSequence* Shot = Content.Shot;

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Section]()
    {
        Steps->bIsGestureDone = RightClickOnBoardSectionNote( *this, *Driven, *Section, TEXT( "Hello note" ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            Steps->bIsGestureDone = ClickOnMenuEntry( *this, TEXT( "Delete" ) );
        }
    }, GestureDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Shot]()
    {
        if( Steps->bIsGestureDone )
        {
            // The note track of the shot held only this note: it is removed with its last section
            TestEqual( TEXT( "The number of note tracks of the shot, after a click on the delete entry of the menu of its only note" ), FindTestNoteTracks( Shot ).Num(), 0 );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
