// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo of a note added by the editor of the note track (FNoteTrackEditor::HandleAssetAdded),
// of the undo of the note track added by its menu entry, and of the undo of a text committed in the content of a note section
// (SNoteSectionContent). The handlers which are not public are reached through the classes FTest of Tests/Access.
//
// Unlike the Core tests of the editor of the note track, these tests undo or redo the transaction the editor opens:
// they are in the Undo folder, and their names hold Undo.
//
// The tests open no transaction themselves: the transaction undone is the one opened by the tested code.

#include "Containers/Array.h"
#include "Editor.h"
#include "ISequencer.h"
#include "ISequencerTrackEditor.h"
#include "Internationalization/Text.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"
#include "Types/SlateEnums.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

#include "NoteTrack/MovieSceneNoteSection.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "NoteTrack/NoteSection.h"
#include "NoteTrack/NoteTrackEditor.h"
#include "NoteTrack/SNoteSectionContent.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Tests/Access/EposTracksEditorTestAccess_NoteSectionContent.h"
#include "Tests/Access/EposTracksEditorTestAccess_NoteTrackEditor.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tests/EposTracksEditorUndoTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-180: the transaction left by OnNoteTextCommited when the note is not created;
// - EPOS-BUG-181: the transaction recorded by HandleAssetAdded for a read-only sequence;
// - EPOS-BUG-243: the note track saving nothing itself (the undo tested here goes through the editor, which saves the track);
// - EPOS-BUG-249: the undo of a note dropped on a row already taken.
//
// Not tested either:
// - the undo of a note attached to an object binding (see the Core tests of this category);
// - the undo of the note typed in the text box of the outliner (FNoteTrackEditor::OnNoteTextCommited): it creates the asset of the note,
//   which the undo does not delete.

// The track editor tested is an instance created by its factory on the Sequencer of the test, like the Sequencer creates its own one.
//
// Every duration below is given in displayed frames: 1 displayed frame = 1000 ticks.

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorUndoOfAddedNoteRemovesCreatedTrackTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.Undo.UndoOfAddedNoteRemovesCreatedNoteTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorUndoOfAddedNoteRemovesCreatedTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 48 ) );
    FTestTransactions Transactions;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FNoteTrackEditor::CreateTrackEditor( TestSequencer.Sequencer.ToSharedRef() );
    TrackEditor->HandleAssetAdded( NewObject<UStoryNote>(), FGuid() );
    TestNotNull( TEXT( "A note track is created in the focused shot before the undo" ), Shot->GetMovieScene()->FindTrack<UMovieSceneNoteTrack>() );

    TestTrue( TEXT( "The addition of the note is undone" ), GEditor->UndoTransaction() );

    TestNull( TEXT( "The focused shot, which had no note track, has none once the addition of a note is undone" ), Shot->GetMovieScene()->FindTrack<UMovieSceneNoteTrack>() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorUndoOfAddedNoteRemovesSectionTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.Undo.UndoOfAddedNoteRemovesSectionFromExistingNoteTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorUndoOfAddedNoteRemovesSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 48 ) );
    UMovieSceneNoteTrack* ExistingTrack = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !ExistingTrack )
    {
        AddError( TEXT( "The note track is not created in the movie scene of the test shot: the test cannot run" ) );
        return false;
    }
    FTestTransactions Transactions;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FNoteTrackEditor::CreateTrackEditor( TestSequencer.Sequencer.ToSharedRef() );
    TrackEditor->HandleAssetAdded( NewObject<UStoryNote>(), FGuid() );
    TestEqual( TEXT( "The note track the focused shot already had holds 1 section before the undo" ), ExistingTrack->GetAllSections().Num(), 1 );

    TestTrue( TEXT( "The addition of the note is undone" ), GEditor->UndoTransaction() );

    TestEqual( TEXT( "The note track the focused shot already had holds no section once the addition of a note is undone" ), ExistingTrack->GetAllSections().Num(), 0 );
    TestTrue( TEXT( "The note track the focused shot already had is still its note track once the addition of a note is undone" ), Shot->GetMovieScene()->FindTrack<UMovieSceneNoteTrack>() == ExistingTrack );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorRedoOfAddedNoteRestoresSectionTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.Undo.RedoOfAddedNoteRestoresSectionHoldingNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorRedoOfAddedNoteRestoresSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 48 ) );
    FTestTransactions Transactions;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FNoteTrackEditor::CreateTrackEditor( TestSequencer.Sequencer.ToSharedRef() );
    UStoryNote* Note = NewObject<UStoryNote>();
    TrackEditor->HandleAssetAdded( Note, FGuid() );
    GEditor->UndoTransaction();

    TestTrue( TEXT( "The addition of the note is redone" ), GEditor->RedoTransaction() );

    const UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->FindTrack<UMovieSceneNoteTrack>();
    if( TestNotNull( TEXT( "The focused shot has its note track again once the addition of a note is redone" ), Track ) )
    {
        const TArray<UMovieSceneSection*>& TrackSections = Track->GetAllSections();
        if( TestEqual( TEXT( "The note track holds 1 section once the addition of a note is redone" ), TrackSections.Num(), 1 ) )
        {
            const UMovieSceneNoteSection* Section = Cast<UMovieSceneNoteSection>( TrackSections[0] );
            if( TestNotNull( TEXT( "The section of the note track is a note section once the addition of a note is redone" ), Section ) )
            {
                TestTrue( TEXT( "The section restored by the redo holds the added note" ), Section->GetNote() == Note );
            }
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorUndoOfAddNoteTrackMenuEntryRemovesTrackTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.Undo.UndoOfAddNoteTrackMenuEntryRemovesAddedNoteTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorUndoOfAddNoteTrackMenuEntryRemovesTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 48 ) );
    FTestTransactions Transactions;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<FNoteTrackEditor> TrackEditor = MakeShared<FNoteTrackEditor>( TestSequencer.Sequencer.ToSharedRef() );
    FNoteTrackEditor::FTest::HandleAddNoteTrackMenuEntryExecute( *TrackEditor );
    TestEqual( TEXT( "The focused shot has 1 note track before the undo" ), FindTestNoteTracks( Shot ).Num(), 1 );

    TestTrue( TEXT( "The execution of the menu entry Note Track is undone" ), GEditor->UndoTransaction() );

    TestEqual( TEXT( "The focused shot, which had no note track, has none once the execution of the menu entry Note Track is undone" ), FindTestNoteTracks( Shot ).Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteSectionContentUndoOfCommittedTextRestoresPreviousTextTest, "Odyssey.Epos.TracksEditor.NoteSectionContent.Undo.UndoOfTextCommittedWithEnterRestoresPreviousTextOfNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteSectionContentUndoOfCommittedTextRestoresPreviousTextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = nullptr;
    UShotSequence* Shot = CreateTestShotWithNoteTrack( Sequences, ETestSequenceKind::Transient, Track );
    // Transactional like the notes created by the factory of the notes: a note which is not is saved by no transaction
    UStoryNote* Note = NewObject<UStoryNote>( GetTransientPackage(), NAME_None, RF_Transactional );
    Note->Text = TEXT( "Remember the umbrella" );
    UMovieSceneSection* Section = Track ? Track->AddNewNote( Note, FrameToTick( 0 ), FramesToTicks( 48 ) ) : nullptr;
    if( !Section )
    {
        AddError( TEXT( "The note section is not created in the note track of the test shot: the test cannot run" ) );
        return false;
    }
    FTestTransactions Transactions;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<FNoteSection> NoteSection = MakeShared<FNoteSection>( *Section, TWeakPtr<ISequencer>( TestSequencer.Sequencer ) );
    const TSharedRef<SNoteSectionContent> Content = SNew( SNoteSectionContent, NoteSection );
    SNoteSectionContent::FTest::OnNoteTextCommited( *Content, FText::FromString( TEXT( "Bring the raincoat" ) ), ETextCommit::OnEnter );
    TestEqual( TEXT( "The note has the committed text before the undo" ), Note->Text, FString( TEXT( "Bring the raincoat" ) ) );

    TestTrue( TEXT( "The commit of the text of the note is undone" ), GEditor->UndoTransaction() );

    TestEqual( TEXT( "The note has its previous text once the commit of another text is undone" ), Note->Text, FString( TEXT( "Remember the umbrella" ) ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
