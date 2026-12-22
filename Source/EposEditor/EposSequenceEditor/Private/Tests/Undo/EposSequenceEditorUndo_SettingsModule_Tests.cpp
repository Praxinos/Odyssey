// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Test of the kind Undo of the factory of the notes (Private/Note): a note created by the factory is recorded by the transactions,
// which only an undo shows.

#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "Misc/FeedbackContext.h"
#include "ScopedTransaction.h"
#include "UObject/Package.h"

#include "Note/StoryNoteFactoryNew.h"
#include "StoryNote.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tests/EposSequenceEditorUndoTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleUndoTextOfANewNoteIsUndoneTest, "Odyssey.Epos.SequenceEditor.NoteFactory.Undo.TextChangeOfANewNoteIsUndone", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleUndoTextOfANewNoteIsUndoneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    UStoryNoteFactoryNew* NoteFactory = NewObject<UStoryNoteFactoryNew>();

    // The factory is given no transactional flag: the note is recorded by the transactions only if the factory makes it so
    UStoryNote* Note = Cast<UStoryNote>( NoteFactory->FactoryCreateNew( UStoryNote::StaticClass(), GetTransientPackage(), NAME_None, RF_Transient, nullptr, GWarn ) );
    if( !Note )
    {
        AddError( TEXT( "The factory of the notes creates no note: the test cannot run" ) );
        return true;
    }
    Note->Text = TEXT( "First text" );

    FTestTransactions Transactions;

    {
        const FScopedTransaction Transaction( GetTestTransactionName() );
        Note->Modify();
        Note->Text = TEXT( "Second text" );
    }

    GEditor->UndoTransaction();

    TestEqual( TEXT( "The note created by the factory holds its first text again once the change of its text is undone" ), Note->Text, FString( TEXT( "First text" ) ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
