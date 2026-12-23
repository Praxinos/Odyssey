// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the row of a note track in the outliner of the
// Sequencer, like the user does with the mouse and the keyboard: its
// 'Note' button, and the text box of the menu of this button.
//
// The tests typing in the text box may create the asset of a note,
// through the asset tools and the naming convention, next to the
// focused shot: their shot is a real asset of the sandbox folder of
// the module (Saved/Automation/Tmp/EposTracksEditorTests), deleted
// with everything created in it (see FDrivenTestStoryboard).
//
// Unlike the other tests of the Epos tracks editor, these tests need
// an editor which renders: they do nothing with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.

#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "Templates/SharedPointer.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/SWidget.h"

#include "NoteTrack/MovieSceneNoteSection.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "NoteTrack/NoteTrackEditor.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Tests/EposTracksEditorDrivenTestUtils.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested:
// - EPOS-BUG-312: the note typed in the text box always covers the playback range of the focused sequence, whatever the current frame;
// - a new line typed with Shift+Enter: the text box reads the Shift key from the keyboard of the platform, which has none here;
// - a second click on the 'Note' button: only engine code decides whether its menu closes;
// - Escape pressed in the text box: the menu stays opened here, so the text box tells nothing;
// - a click outside the menu while a text is typed: engine code closes the menu and commits the text without Enter, which adds no section (see the Assets test NoteTextCommittedWithoutEnterAddsNoSection of FNoteTrackEditor::OnNoteTextCommited());
// - the label of the text box of the menu ('New Note'): a test would only repeat the text written in the code;
// - the selection of the section created with Enter: the section is not selected here, which is reported as a suspected defect, not asserted.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * Create a shot of 48 frames with empty note tracks, as an asset of
 * the folder of the assets of the tests.
 *
 * @param TestStoryboard    The fixture deleting the shot at the end of the test.
 * @param NoteTrackCount    Number of note tracks to add to the shot.
 * @param OutNoteTracks     The note tracks of the shot, in the order of their creation. A track which is not created is null.
 * @return                  The shot.
 */
static UShotSequence*
CreateNoteTrackDrivenShot( FDrivenTestStoryboard& TestStoryboard, int32 NoteTrackCount, TArray<UMovieSceneNoteTrack*>& OutNoteTracks )
{
    UShotSequence* Shot = TestStoryboard.Storyboard.CreateShot( TEXT( "Shot" ) );
    Shot->Resize( FramesToTicks( 48 ) );
    for( int32 NoteTrackIndex = 0; NoteTrackIndex < NoteTrackCount; ++NoteTrackIndex )
    {
        OutNoteTracks.Add( Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>() );
    }

    return Shot;
}

/**
 * Add to a test the latent steps typing "Remember the umbrella" in
 * the text box of the menu of the 'Note' button of a note track,
 * like the user does: click on the button, then type once the menu
 * gave the keyboard to its text box.
 *
 * The test fails, and Steps->bIsGestureDone is false after these
 * steps, if the text is not written in the text box: the next steps
 * must not send their keys to another widget.
 *
 * @param Test              Test doing the gestures.
 * @param TestStoryboard    The opened Sequencer of the test.
 * @param Steps             State shared by the steps of the test.
 * @param NoteTrack         The note track whose button is clicked.
 */
static void
AddNoteTrackTypingSteps( FAutomationTestBase& Test, const TSharedRef<FDrivenTestStoryboard>& TestStoryboard, const TSharedRef<FDrivenTestSteps>& Steps, UMovieSceneNoteTrack* NoteTrack )
{
    Test.AddCommand( new FDelayedFunctionLatentCommand( [&Test, TestStoryboard, Steps, NoteTrack]()
    {
        Steps->bIsGestureDone = ClickOnWidget( Test, FindNoteTrackAddButton( TestStoryboard->Driven, *NoteTrack ), TEXT( "The 'Note' button of the note track" ) );
    }, DrawDelay ) );

    // The menu is opened, and gives the keyboard to its text box, on the next ticks
    Test.AddCommand( new FDelayedFunctionLatentCommand( [&Test, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        SimulateTyping( TEXT( "Remember the umbrella" ) );

        const TSharedPtr<SWidget> NewNoteTextBox = FindWidgetInMenusById( FNoteTrackEditor::FSlateDriverId::NewNoteTextBox );
        Steps->bIsGestureDone = Test.TestTrue( TEXT( "The menu of the 'Note' button has a text box" ), NewNoteTextBox.IsValid() )
                                && Test.TestEqual( TEXT( "The text typed before the tested key or click is written in the text box of the menu of the 'Note' button" ), StaticCastSharedPtr<SMultiLineEditableTextBox>( NewNoteTextBox )->GetText().ToString(), FString( TEXT( "Remember the umbrella" ) ) );
    }, GestureDelay ) );
}

/**
 * Add to a test the latent step pressing a key once a text is typed
 * in the text box of the menu of the 'Note' button (see
 * AddNoteTrackTypingSteps()): the key goes to the text box.
 */
static void
AddNoteTrackKeyStep( FAutomationTestBase& Test, const TSharedRef<FDrivenTestSteps>& Steps, const FKey& Key )
{
    Test.AddCommand( new FDelayedFunctionLatentCommand( [Steps, Key]()
    {
        if( Steps->bIsGestureDone )
        {
            SimulateKey( Key );
        }
    }, GestureDelay ) );
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenNoteTrackTextTypedAfterClickOnAddButtonIsWrittenInNewNoteBoxTest, "Odyssey.Epos.TracksEditor.Driven.NoteTrack.TextTypedAfterClickOnAddButtonIsWrittenInNewNoteBox", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenNoteTrackTextTypedAfterClickOnAddButtonIsWrittenInNewNoteBoxTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UMovieSceneNoteTrack* NoteTrack = nullptr;
    UShotSequence* Shot = CreateTestShotWithNoteTrack( Driven->Sequences, ETestSequenceKind::Transient, NoteTrack );
    if( !TestNotNull( TEXT( "The note track of the shot is created" ), NoteTrack ) || !TestTrue( TEXT( "The Sequencer opens on the shot" ), Driven->Open( Shot ) ) )
    {
        Driven->Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, NoteTrack]()
    {
        Steps->bIsGestureDone = ClickOnWidget( *this, FindNoteTrackAddButton( *Driven, *NoteTrack ), TEXT( "The 'Note' button of the note track" ) );
    }, DrawDelay ) );

    // The menu is opened, and gives the keyboard to its text box, on the next ticks
    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            // Nothing is clicked: the keys go to the widget the menu gave the keyboard to
            SimulateTyping( TEXT( "Hello" ) );

            const TSharedPtr<SWidget> NewNoteTextBox = FindWidgetInMenusById( FNoteTrackEditor::FSlateDriverId::NewNoteTextBox );
            if( TestTrue( TEXT( "The menu of the 'Note' button has a text box" ), NewNoteTextBox.IsValid() ) )
            {
                TestEqual( TEXT( "The text typed once the menu of the 'Note' button is opened is written in its text box" ), StaticCastSharedPtr<SMultiLineEditableTextBox>( NewNoteTextBox )->GetText().ToString(), FString( TEXT( "Hello" ) ) );
            }
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenNoteTrackEnterInNewNoteBoxAddsSectionHoldingNoteWithTypedTextTest, "Odyssey.Epos.TracksEditor.Driven.NoteTrack.EnterInNewNoteBoxAddsSectionHoldingNoteWithTypedText", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenNoteTrackEnterInNewNoteBoxAddsSectionHoldingNoteWithTypedTextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestStoryboard> TestStoryboard = MakeShared<FDrivenTestStoryboard>();
    TArray<UMovieSceneNoteTrack*> NoteTracks;
    UShotSequence* Shot = CreateNoteTrackDrivenShot( *TestStoryboard, 1, NoteTracks );
    if( !TestNotNull( TEXT( "The note track of the shot is created" ), NoteTracks[0] ) || !TestTrue( TEXT( "The Sequencer opens on the shot" ), TestStoryboard->Driven.Open( Shot ) ) )
    {
        TestStoryboard->Driven.Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddNoteTrackTypingSteps( *this, TestStoryboard, Steps, NoteTracks[0] );
    AddNoteTrackKeyStep( *this, Steps, EKeys::Enter );

    AddCommand( new FDelayedFunctionLatentCommand( [this, TestStoryboard, Steps, NoteTracks]()
    {
        if( Steps->bIsGestureDone )
        {
            const UMovieSceneNoteSection* NoteSection = GetOnlyNoteSection( NoteTracks[0] );
            if( TestNotNull( TEXT( "The note track holds 1 note section once Enter is pressed in the text box of the menu of its 'Note' button" ), NoteSection ) )
            {
                const UStoryNote* Note = NoteSection->GetNote();
                if( TestNotNull( TEXT( "The section added once Enter is pressed in the text box holds a note" ), Note ) )
                {
                    TestEqual( TEXT( "The text of the note created once Enter is pressed in the text box of the menu of the 'Note' button" ), Note->Text, FString( TEXT( "Remember the umbrella" ) ) );
                }
            }
        }

        TestStoryboard->Driven.Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenNoteTrackAddButtonOfSecondNoteTrackAddsTheNoteToThatTrackTest, "Odyssey.Epos.TracksEditor.Driven.NoteTrack.AddButtonOfSecondNoteTrackAddsTheNoteToThatTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenNoteTrackAddButtonOfSecondNoteTrackAddsTheNoteToThatTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestStoryboard> TestStoryboard = MakeShared<FDrivenTestStoryboard>();
    TArray<UMovieSceneNoteTrack*> NoteTracks;
    UShotSequence* Shot = CreateNoteTrackDrivenShot( *TestStoryboard, 2, NoteTracks );
    if( !TestNotNull( TEXT( "The first note track of the shot is created" ), NoteTracks[0] ) || !TestNotNull( TEXT( "The second note track of the shot is created" ), NoteTracks[1] ) || !TestTrue( TEXT( "The Sequencer opens on the shot" ), TestStoryboard->Driven.Open( Shot ) ) )
    {
        TestStoryboard->Driven.Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddNoteTrackTypingSteps( *this, TestStoryboard, Steps, NoteTracks[1] );
    AddNoteTrackKeyStep( *this, Steps, EKeys::Enter );

    AddCommand( new FDelayedFunctionLatentCommand( [this, TestStoryboard, Steps, NoteTracks]()
    {
        if( Steps->bIsGestureDone )
        {
            TestEqual( TEXT( "The number of sections of the second note track, once a text is typed then Enter is pressed in the menu of its 'Note' button" ), NoteTracks[1]->GetAllSections().Num(), 1 );
            TestEqual( TEXT( "The number of sections of the first note track, once a text is typed then Enter is pressed in the menu of the 'Note' button of the second one" ), NoteTracks[0]->GetAllSections().Num(), 0 );
        }

        TestStoryboard->Driven.Close();
    }, GestureDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
