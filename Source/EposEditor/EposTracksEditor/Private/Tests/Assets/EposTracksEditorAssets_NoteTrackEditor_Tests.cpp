// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the command "New Note" the editor of the note track maps in the Sequencer (FNoteTrackEditor::OnInitialize).
//
// Tests of the kind Assets: the command creates the asset of the note itself, through the asset tools and the naming convention,
// next to the root sequence. The root sequence is then a real asset of the sandbox folder of the module
// (Saved/Automation/Tmp/EposTracksEditorTests), so that the created note lands in it and is deleted with it.
// The handlers which receive an existing note are tested by the Core tests of this category.

#include "Containers/Array.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Commands/UICommandList.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"

#include "EposTracksEditorCommands.h"
#include "NoteTrack/MovieSceneNoteSection.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Tests/EposTracksEditorAssetTestUtils.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-152: the creation of a note in a sequence which is not a board nor a shot (a dialog is opened);
// - EPOS-BUG-180: OnNoteTextCommited when the note is not created.
//
// Not tested either:
// - the note typed in the text box of the outliner (FNoteTrackEditor::OnNoteTextCommited is private);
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

    const UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->FindTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        return nullptr;
    }

    const TArray<UMovieSceneSection*>& TrackSections = Track->GetAllSections();

    return TrackSections.Num() == 1 ? Cast<UMovieSceneNoteSection>( TrackSections[0] ) : nullptr;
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

#endif // WITH_DEV_AUTOMATION_TESTS
