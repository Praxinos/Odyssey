// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the sections of a note track in the track area of
// the Sequencer, like the user does with the mouse and the keyboard:
// the edition in place of the text of their note, their tool bar.
//
// Unlike the other tests of the Epos tracks editor, these tests need
// an editor which renders: they are skipped with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.

#include "Editor.h"
#include "Editor/TransBuffer.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "MovieSceneSection.h"
#include "Templates/SharedPointer.h"
#include "UObject/Package.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/STextBlock.h"

#include "NoteTrack/MovieSceneNoteSection.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "NoteTrack/SNoteSectionContent.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Tests/EposTracksEditorDrivenTestUtils.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested:
// - a new line typed with Shift+Enter: the text box reads the Shift key from the keyboard of the platform, which has none here;
// - the editor of the note (button of the tool bar, double click with Ctrl down): it opens a window, and changes the list of the recent assets of the user;
// - the tool bar hidden before the mouse comes over the section: its first state is tested without the interface (NoteSectionContent.ToolbarIsCollapsedBeforeHover), and ToolBarIsHiddenAgainOnceTheMouseLeftTheSection shows it follows the mouse;
// - the same text typed in place: the guard is the one of the handler, tested without the interface (NoteSectionContent.SameTextCommittedWithEnterDoesNotNotifySequencer).

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * Open a driven Sequencer on a shot of 48 frames whose note track has
 * one section, over the frames 0 to 48, and show this section in the
 * track area.
 *
 * @param Test      Test opening the Sequencer: it fails if the section is not created, or the Sequencer not opened.
 * @param Driven    The fixture of the test: closed if the test cannot run.
 * @param Note      The note of the section, or null for a section without note.
 * @return          The section, or null if the test cannot run.
 */
static UMovieSceneNoteSection*
OpenNoteSectionDrivenShot( FAutomationTestBase& Test, FDrivenTestSequencer& Driven, UStoryNote* Note )
{
    UMovieSceneNoteTrack* NoteTrack = nullptr;
    UShotSequence* Shot = CreateTestShotWithNoteTrack( Driven.Sequences, ETestSequenceKind::Transient, NoteTrack );
    UMovieSceneNoteSection* NoteSection = NoteTrack ? Cast<UMovieSceneNoteSection>( NoteTrack->AddNewNote( Note, FrameToTick( 0 ), FramesToTicks( 48 ) ) ) : nullptr;
    if( !Test.TestNotNull( TEXT( "The section of the note is created" ), NoteSection ) || !Test.TestTrue( TEXT( "The Sequencer opens on the shot" ), Driven.Open( Shot ) ) )
    {
        Driven.Close();
        return nullptr;
    }
    Driven.ShowFrames( -12, 60 );

    return NoteSection;
}

/** Return the text box of the edition in place of the text of a note section, which only exists during this edition, or null. */
static TSharedPtr<SMultiLineEditableTextBox>
FindNoteSectionEditionBox( const FDrivenTestSequencer& Driven, const UMovieSceneNoteSection& NoteSection )
{
    const TSharedPtr<SWidget> Content = FindNoteSectionContent( Driven, NoteSection );
    const TSharedPtr<SWidget> Text = Content.IsValid() ? FindWidgetById( Content.ToSharedRef(), SNoteSectionContent::FSlateDriverId::Text ) : nullptr;
    const TSharedPtr<SWidget> EditionBox = Text.IsValid() ? FindWidgetOfType( Text.ToSharedRef(), FName( TEXT( "SMultiLineEditableTextBox" ) ) ) : nullptr;

    return StaticCastSharedPtr<SMultiLineEditableTextBox>( EditionBox );
}

/**
 * Add to a test the latent steps typing "After" in place of the text
 * of a note section, like the user does: double click on the section,
 * then type once the edition in place started, without ending it.
 *
 * The test fails, and Steps->bIsGestureDone is false after these
 * steps, if the text is not written in the text box of the edition:
 * the next steps must not send their keys to another widget.
 *
 * @param Test          Test doing the gestures.
 * @param Driven        The opened Sequencer of the test.
 * @param Steps         State shared by the steps of the test.
 * @param NoteSection   The section whose text is edited.
 */
static void
AddNoteSectionTypingSteps( FAutomationTestBase& Test, const TSharedRef<FDrivenTestSequencer>& Driven, const TSharedRef<FDrivenTestSteps>& Steps, UMovieSceneNoteSection* NoteSection )
{
    Test.AddCommand( new FDelayedFunctionLatentCommand( [&Test, Driven, Steps, NoteSection]()
    {
        Steps->bIsGestureDone = DoubleClickOnWidget( Test, FindNoteSectionContent( *Driven, *NoteSection ), TEXT( "The section of the note" ) );
    }, DrawDelay ) );

    // The edition in place starts on a next tick, with the whole text selected
    Test.AddCommand( new FDelayedFunctionLatentCommand( [&Test, Driven, Steps, NoteSection]()
    {
        if( !Steps->bIsGestureDone )
            return;

        SimulateTyping( TEXT( "After" ) );

        // The text of the text box is bound to the text of the note: its plain text is the typed one
        const TSharedPtr<SMultiLineEditableTextBox> EditionBox = FindNoteSectionEditionBox( *Driven, *NoteSection );
        Steps->bIsGestureDone = Test.TestTrue( TEXT( "The double click on the section of the note starts the edition in place of its text" ), EditionBox.IsValid() )
                                && Test.TestEqual( TEXT( "The text typed before the tested key or click is written in the text box of the edition in place" ), EditionBox->GetPlainText().ToString(), FString( TEXT( "After" ) ) );
    }, GestureDelay ) );
}

/**
 * Add to a test the latent step moving the mouse over the center of
 * a note section, like the user does.
 *
 * The test fails, and Steps->bIsGestureDone is false after this
 * step, if the section is not shown.
 */
static void
AddNoteSectionHoverStep( FAutomationTestBase& Test, const TSharedRef<FDrivenTestSequencer>& Driven, const TSharedRef<FDrivenTestSteps>& Steps, UMovieSceneNoteSection* NoteSection )
{
    Test.AddCommand( new FDelayedFunctionLatentCommand( [&Test, Driven, Steps, NoteSection]()
    {
        const TSharedPtr<SWidget> Content = FindNoteSectionContent( *Driven, *NoteSection );
        FVector2D ContentCenter;
        Steps->bIsGestureDone = Test.TestTrue( TEXT( "The section of the note is found" ), Content.IsValid() )
                                && Test.TestTrue( TEXT( "The section of the note is shown" ), GetWidgetCenterOnScreen( Content.ToSharedRef(), ContentCenter ) );
        if( Steps->bIsGestureDone )
        {
            SimulateHover( ContentCenter );
        }
    }, DrawDelay ) );
}

/**
 * Give an empty place of the track area of a driven Sequencer opened
 * with OpenNoteSectionDrivenShot(), under the only track of the
 * shot, on the screen.
 *
 * @return  False if the window of the Sequencer is not shown.
 */
static bool
GetNoteSectionOutsidePointOnScreen( const FDrivenTestSequencer& Driven, FVector2D& OutPoint )
{
    return Driven.Window.IsValid() && GetWidgetPointOnScreen( Driven.Window.ToSharedRef(), FVector2f( 0.75f, 0.75f ), OutPoint );
}

/** Return the tool bar of a note section in the track area of a driven Sequencer, shown or not, or null. */
static TSharedPtr<SWidget>
FindNoteSectionToolBar( const FDrivenTestSequencer& Driven, const UMovieSceneNoteSection& NoteSection )
{
    const TSharedPtr<SWidget> Content = FindNoteSectionContent( Driven, NoteSection );

    return Content.IsValid() ? FindWidgetById( Content.ToSharedRef(), SNoteSectionContent::FSlateDriverId::ToolBar ) : nullptr;
}

/** Return true if the tool bar of a note section is shown in the track area of a driven Sequencer. */
static bool
IsNoteSectionToolBarShown( const FDrivenTestSequencer& Driven, const UMovieSceneNoteSection& NoteSection )
{
    const TSharedPtr<SWidget> ToolBar = FindNoteSectionToolBar( Driven, NoteSection );
    FVector2D ToolBarCenter;

    return ToolBar.IsValid() && GetWidgetCenterOnScreen( ToolBar.ToSharedRef(), ToolBarCenter );
}

/** Return the button of the tool bar of a note section, which opens the note in its editor, if it is shown, or null. */
static TSharedPtr<SButton>
FindNoteSectionShownEditButton( const FDrivenTestSequencer& Driven, const UMovieSceneNoteSection& NoteSection )
{
    const TSharedPtr<SWidget> ToolBar = FindNoteSectionToolBar( Driven, NoteSection );
    const TSharedPtr<SWidget> EditButton = ToolBar.IsValid() ? FindWidgetOfType( ToolBar.ToSharedRef(), FName( TEXT( "SButton" ) ) ) : nullptr;
    FVector2D EditButtonCenter;
    if( !EditButton.IsValid() || !GetWidgetCenterOnScreen( EditButton.ToSharedRef(), EditButtonCenter ) )
        return nullptr;

    return StaticCastSharedPtr<SButton>( EditButton );
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenNoteSectionTextTypedAfterDoubleClickOnSectionBecomesTheTextOfTheNoteTest, "Odyssey.Epos.TracksEditor.Driven.NoteSection.TextTypedAfterDoubleClickOnSectionBecomesTheTextOfTheNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenNoteSectionTextTypedAfterDoubleClickOnSectionBecomesTheTextOfTheNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UStoryNote* Note = NewObject<UStoryNote>();
    Note->Text = TEXT( "Before" );
    UMovieSceneNoteSection* NoteSection = OpenNoteSectionDrivenShot( *this, *Driven, Note );
    if( !NoteSection )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddNoteSectionTypingSteps( *this, Driven, Steps, NoteSection );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Note]()
    {
        if( Steps->bIsGestureDone )
        {
            SimulateKey( EKeys::Enter );

            TestEqual( TEXT( "The text typed in place of the text of the section is the text of its note" ), Note->Text, FString( TEXT( "After" ) ) );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenNoteSectionClickOutsideAfterTextTypedInPlaceKeepsTheTextOfTheNoteTest, "Odyssey.Epos.TracksEditor.Driven.NoteSection.ClickOutsideAfterTextTypedInPlaceKeepsTheTextOfTheNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenNoteSectionClickOutsideAfterTextTypedInPlaceKeepsTheTextOfTheNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UStoryNote* Note = NewObject<UStoryNote>();
    Note->Text = TEXT( "Before" );
    UMovieSceneNoteSection* NoteSection = OpenNoteSectionDrivenShot( *this, *Driven, Note );
    if( !NoteSection )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddNoteSectionTypingSteps( *this, Driven, Steps, NoteSection );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        FVector2D EmptyPoint;
        Steps->bIsGestureDone = TestTrue( TEXT( "The window of the Sequencer is shown" ), GetNoteSectionOutsidePointOnScreen( *Driven, EmptyPoint ) );
        if( Steps->bIsGestureDone )
        {
            SimulateClick( EmptyPoint );
        }
    }, GestureDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, NoteSection, Note]()
    {
        // The note would keep its text for nothing if the click did not end the edition
        if( Steps->bIsGestureDone && TestFalse( TEXT( "The click outside the section ends the edition in place of its text" ), FindNoteSectionEditionBox( *Driven, *NoteSection ).IsValid() ) )
        {
            TestEqual( TEXT( "The note keeps its text when the edition in place of the text of its section is ended with a click outside the section" ), Note->Text, FString( TEXT( "Before" ) ) );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenNoteSectionTextChangedInPlaceIsOneUndoStepTest, "Odyssey.Epos.TracksEditor.Driven.NoteSection.TextChangedInPlaceIsOneUndoStep", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenNoteSectionTextChangedInPlaceIsOneUndoStepTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    // Transactional like the notes created by the factory of the notes: a note which is not is saved by no transaction
    UStoryNote* Note = NewObject<UStoryNote>( GetTransientPackage(), NAME_None, RF_Transactional );
    Note->Text = TEXT( "Before" );
    UMovieSceneNoteSection* NoteSection = OpenNoteSectionDrivenShot( *this, *Driven, Note );
    if( !NoteSection )
        return false;
    const int32 PreviousUndoStepCount = GEditor->Trans->GetQueueLength();

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddNoteSectionTypingSteps( *this, Driven, Steps, NoteSection );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, PreviousUndoStepCount]()
    {
        if( Steps->bIsGestureDone )
        {
            SimulateKey( EKeys::Enter );

            TestEqual( TEXT( "The double click, the typed text and Enter changing the text of a note in place add 1 undo step" ), GEditor->Trans->GetQueueLength() - PreviousUndoStepCount, 1 );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenNoteSectionSectionShowsTheTextOfItsNoteTest, "Odyssey.Epos.TracksEditor.Driven.NoteSection.SectionShowsTheTextOfItsNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenNoteSectionSectionShowsTheTextOfItsNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UStoryNote* Note = NewObject<UStoryNote>();
    Note->Text = TEXT( "Before" );
    UMovieSceneNoteSection* NoteSection = OpenNoteSectionDrivenShot( *this, *Driven, Note );
    if( !NoteSection )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, NoteSection]()
    {
        const TSharedPtr<SWidget> Content = FindNoteSectionContent( *Driven, *NoteSection );
        const TSharedPtr<SWidget> Text = Content.IsValid() ? FindWidgetById( Content.ToSharedRef(), SNoteSectionContent::FSlateDriverId::Text ) : nullptr;
        const TSharedPtr<SWidget> TextBlock = Text.IsValid() ? FindWidgetOfType( Text.ToSharedRef(), FName( TEXT( "STextBlock" ) ) ) : nullptr;
        FVector2D TextBlockCenter;
        if( TestTrue( TEXT( "The section of the note has a text" ), TextBlock.IsValid() ) && TestTrue( TEXT( "The text of the section of the note is shown" ), GetWidgetCenterOnScreen( TextBlock.ToSharedRef(), TextBlockCenter ) ) )
        {
            TestEqual( TEXT( "The text shown by the section of a note is the text of the note" ), StaticCastSharedPtr<STextBlock>( TextBlock )->GetText().ToString(), FString( TEXT( "Before" ) ) );
        }

        Driven->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenNoteSectionToolBarIsShownWhileTheMouseIsOverTheSectionTest, "Odyssey.Epos.TracksEditor.Driven.NoteSection.ToolBarIsShownWhileTheMouseIsOverTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenNoteSectionToolBarIsShownWhileTheMouseIsOverTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UStoryNote* Note = NewObject<UStoryNote>();
    Note->Text = TEXT( "Before" );
    UMovieSceneNoteSection* NoteSection = OpenNoteSectionDrivenShot( *this, *Driven, Note );
    if( !NoteSection )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddNoteSectionHoverStep( *this, Driven, Steps, NoteSection );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, NoteSection]()
    {
        if( Steps->bIsGestureDone )
        {
            TestTrue( TEXT( "The tool bar of a note section is shown while the mouse is over the section" ), IsNoteSectionToolBarShown( *Driven, *NoteSection ) );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenNoteSectionToolBarIsHiddenAgainOnceTheMouseLeftTheSectionTest, "Odyssey.Epos.TracksEditor.Driven.NoteSection.ToolBarIsHiddenAgainOnceTheMouseLeftTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenNoteSectionToolBarIsHiddenAgainOnceTheMouseLeftTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UStoryNote* Note = NewObject<UStoryNote>();
    Note->Text = TEXT( "Before" );
    UMovieSceneNoteSection* NoteSection = OpenNoteSectionDrivenShot( *this, *Driven, Note );
    if( !NoteSection )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddNoteSectionHoverStep( *this, Driven, Steps, NoteSection );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, NoteSection]()
    {
        // The tool bar would be hidden for nothing if the mouse never showed it
        Steps->bIsGestureDone = Steps->bIsGestureDone && TestTrue( TEXT( "The tool bar of the note section is shown before the mouse leaves the section" ), IsNoteSectionToolBarShown( *Driven, *NoteSection ) );
    }, GestureDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        FVector2D EmptyPoint;
        Steps->bIsGestureDone = TestTrue( TEXT( "The window of the Sequencer is shown" ), GetNoteSectionOutsidePointOnScreen( *Driven, EmptyPoint ) );
        if( Steps->bIsGestureDone )
        {
            SimulateHover( EmptyPoint );
        }
    }, GestureDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, NoteSection]()
    {
        if( Steps->bIsGestureDone )
        {
            TestFalse( TEXT( "The tool bar of a note section is not shown anymore once the mouse left the section" ), IsNoteSectionToolBarShown( *Driven, *NoteSection ) );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenNoteSectionEditButtonIsEnabledForSectionHoldingANoteTest, "Odyssey.Epos.TracksEditor.Driven.NoteSection.EditButtonIsEnabledForSectionHoldingANote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenNoteSectionEditButtonIsEnabledForSectionHoldingANoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UStoryNote* Note = NewObject<UStoryNote>();
    Note->Text = TEXT( "Before" );
    UMovieSceneNoteSection* NoteSection = OpenNoteSectionDrivenShot( *this, *Driven, Note );
    if( !NoteSection )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddNoteSectionHoverStep( *this, Driven, Steps, NoteSection );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, NoteSection]()
    {
        const TSharedPtr<SButton> EditButton = Steps->bIsGestureDone ? FindNoteSectionShownEditButton( *Driven, *NoteSection ) : nullptr;
        if( Steps->bIsGestureDone && TestTrue( TEXT( "The tool bar of the note section under the mouse shows a button" ), EditButton.IsValid() ) )
        {
            TestTrue( TEXT( "The button opening the note in its editor is enabled for a section holding a note" ), EditButton->IsEnabled() );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenNoteSectionEditButtonIsDisabledForSectionWithoutNoteTest, "Odyssey.Epos.TracksEditor.Driven.NoteSection.EditButtonIsDisabledForSectionWithoutNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenNoteSectionEditButtonIsDisabledForSectionWithoutNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UMovieSceneNoteSection* NoteSection = OpenNoteSectionDrivenShot( *this, *Driven, nullptr );
    if( !NoteSection )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddNoteSectionHoverStep( *this, Driven, Steps, NoteSection );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, NoteSection]()
    {
        const TSharedPtr<SButton> EditButton = Steps->bIsGestureDone ? FindNoteSectionShownEditButton( *Driven, *NoteSection ) : nullptr;
        if( Steps->bIsGestureDone && TestTrue( TEXT( "The tool bar of the note section under the mouse shows a button" ), EditButton.IsValid() ) )
        {
            TestFalse( TEXT( "The button opening the note in its editor is disabled for a section without note" ), EditButton->IsEnabled() );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
