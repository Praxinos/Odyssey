// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the command "New Note" the editor of the note track maps in the Sequencer (FNoteTrackEditor::OnInitialize),
// and of the text committed in the text box of the outliner (FNoteTrackEditor::OnNoteTextCommited, reached through
// FNoteTrackEditor::FTest of Tests/Access).
//
// Tests of the kind Assets: both create the asset of the note themselves, through the asset tools and the naming convention,
// next to the root sequence. The root sequence is then a real asset of the sandbox folder of the module
// (Saved/Automation/Tmp/EposTracksEditorTests), so that the created note lands in it and is deleted with it.
// The handlers which receive an existing note are tested by the Core tests of this category.

#include "Containers/Array.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Commands/UICommandList.h"
#include "ISequencer.h"
#include "Internationalization/Text.h"
#include "Misc/AutomationTest.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"
#include "Types/SlateEnums.h"

#include "EposTracksEditorCommands.h"
#include "NoteTrack/MovieSceneNoteSection.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "NoteTrack/NoteTrackEditor.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Tests/Access/EposTracksEditorTestAccess_NoteTrackEditor.h"
#include "Tests/EposTracksEditorAssetTestUtils.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-152: the creation of a note in a sequence which is not a board nor a shot (a dialog is opened);
// - EPOS-BUG-180: OnNoteTextCommited when the note is not created.
//
// Not tested either:
// - the range of the section of the note typed in the text box of the outliner, and its selection in the Sequencer;
// - the note typed in the text box of the outliner of a read-only sequence;
// - the name of the asset of the note, which holds a new identifier at each creation;
// - the folder of the asset of the note and the range of its section: they are decided by the naming convention and by
//   FNoteTrackEditor::AddNewMasterNote, and are tested there (Paths tests of EposNamingConvention, Assets tests of ToolsNote,
//   Core tests of this category).

// Every duration below is given in displayed frames: 1 displayed frame = 1000 ticks.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * Execute the command "New Note" of a Sequencer opened on a shot, and return the note section it creates in the shot.
 *
 * An error is added to the test when the command is not mapped in the Sequencer, so that a missing mapping is not reported
 * as a missing section.
 *
 * @param Test          The running test, which receives the error.
 * @param TestSequencer The Sequencer of the test, opened on the shot.
 * @param Shot          The shot focused in the Sequencer.
 * @return              The only section of the note track of the shot, or null if the shot has no note track or not exactly one note section.
 */
static UMovieSceneNoteSection*
ExecuteAssetsNoteTrackEditorNewNoteCommand( FAutomationTestBase& Test, const FTestSpawningSequencer& TestSequencer, const UShotSequence* Shot )
{
    const TSharedPtr<FUICommandList> CommandBindings = TestSequencer.Sequencer->GetCommandBindings();
    const bool bExecuted = CommandBindings.IsValid() && CommandBindings->ExecuteAction( FEposTracksEditorCommands::Get().NewSectionWithNoteAtCurrentFrame.ToSharedRef() );
    if( !bExecuted )
    {
        Test.AddError( TEXT( "The command New Note is not mapped in the Sequencer of the test: the test cannot run" ) );
        return nullptr;
    }

    return GetOnlyNoteSection( Shot->GetMovieScene()->FindTrack<UMovieSceneNoteTrack>() );
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorNewNoteCommandAddsSectionHoldingNewNoteAssetTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.Assets.NewNoteCommandAddsSectionHoldingNewNoteAsset", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorNewNoteCommandAddsSectionHoldingNewNoteAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    UShotSequence* Shot = Storyboard.CreateShot( TEXT( "Shot" ) );
    Shot->Resize( FramesToTicks( 48 ) );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    const UMovieSceneNoteSection* Section = ExecuteAssetsNoteTrackEditorNewNoteCommand( *this, TestSequencer, Shot );

    if( TestNotNull( TEXT( "The command New Note adds 1 note section to the note track of the focused root shot" ), Section ) )
    {
        const UStoryNote* Note = Section->GetNote();
        if( TestNotNull( TEXT( "The section added by the command New Note holds a note" ), Note ) )
        {
            TestTrue( TEXT( "The note held by the section added by the command New Note is an asset known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( Note ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorNoteTextCommittedWithEnterCreatesNoteHoldingTextTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.Assets.NoteTextCommittedWithEnterAddsSectionHoldingNoteWithTypedText", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorNoteTextCommittedWithEnterCreatesNoteHoldingTextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    UShotSequence* Shot = Storyboard.CreateShot( TEXT( "Shot" ) );
    Shot->Resize( FramesToTicks( 48 ) );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( TEXT( "The note track is not created in the movie scene of the test shot: the test cannot run" ) );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<FNoteTrackEditor> TrackEditor = MakeShared<FNoteTrackEditor>( TestSequencer.Sequencer.ToSharedRef() );

    FNoteTrackEditor::FTest::OnNoteTextCommited( *TrackEditor, FText::FromString( TEXT( "Remember the umbrella" ) ), ETextCommit::OnEnter, Track );

    const UMovieSceneNoteSection* Section = GetOnlyNoteSection( Track );
    if( TestNotNull( TEXT( "The note track given to the text box of the outliner holds 1 note section once a text is committed with Enter" ), Section ) )
    {
        const UStoryNote* Note = Section->GetNote();
        if( TestNotNull( TEXT( "The section added for a text committed with Enter holds a note" ), Note ) )
        {
            TestEqual( TEXT( "The note created for a text committed with Enter has the committed text" ), Note->Text, FString( TEXT( "Remember the umbrella" ) ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorNoteTextCommittedWithoutEnterAddsNoSectionTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.Assets.NoteTextCommittedWithoutEnterAddsNoSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorNoteTextCommittedWithoutEnterAddsNoSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    UShotSequence* Shot = Storyboard.CreateShot( TEXT( "Shot" ) );
    Shot->Resize( FramesToTicks( 48 ) );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( TEXT( "The note track is not created in the movie scene of the test shot: the test cannot run" ) );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<FNoteTrackEditor> TrackEditor = MakeShared<FNoteTrackEditor>( TestSequencer.Sequencer.ToSharedRef() );

    // The focus leaves the text box while a text is typed: the creation of the note is given up
    FNoteTrackEditor::FTest::OnNoteTextCommited( *TrackEditor, FText::FromString( TEXT( "Remember the umbrella" ) ), ETextCommit::OnUserMovedFocus, Track );

    TestEqual( TEXT( "The note track given to the text box of the outliner holds no section once a text is committed without Enter" ), Track->GetAllSections().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorNoteTextCommittedWithoutEnterCreatesNoNoteAssetTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.Assets.NoteTextCommittedWithoutEnterCreatesNoNoteAsset", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorNoteTextCommittedWithoutEnterCreatesNoNoteAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    UShotSequence* Shot = Storyboard.CreateShot( TEXT( "Shot" ) );
    Shot->Resize( FramesToTicks( 48 ) );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( TEXT( "The note track is not created in the movie scene of the test shot: the test cannot run" ) );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<FNoteTrackEditor> TrackEditor = MakeShared<FNoteTrackEditor>( TestSequencer.Sequencer.ToSharedRef() );

    FNoteTrackEditor::FTest::OnNoteTextCommited( *TrackEditor, FText::FromString( TEXT( "Remember the umbrella" ) ), ETextCommit::OnUserMovedFocus, Track );

    // The folder of the test is emptied when the fixture is created: every note asset found in it would come from this commit
    TestEqual( TEXT( "The folder of the test holds no note asset once a text is committed without Enter" ), Storyboard.FindAssets( UStoryNote::StaticClass() ).Num(), 0 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
