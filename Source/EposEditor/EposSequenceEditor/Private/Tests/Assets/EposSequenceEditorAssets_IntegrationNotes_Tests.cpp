// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Integration tests of the scenario "notes": the user gives a note to a shot of his storyboard from the section of the shot in its board,
// reads it back where the editor lists the notes of the current frame (the storyboard viewport), and saves.
//
// Modules crossed: EposTracksEditor (tool creating the note of a board section), EposSequenceEditor (factory of the notes, Board customization,
// storyboard viewport), EposNamingConvention (folder of the note asset, Blueprint library), EposNote (the note asset), EposTracks (note track
// and section) and EposSequence (notes of a frame through the hierarchy).
//
// Links guarded:
// - creation: the tool finds the factory of the notes and asks the naming convention for the folder, from the storyboard played by the Sequencer;
//   the Board customization gives its Sequencer to the Blueprint library of the naming convention;
// - reading: the storyboard viewport of the editor gives the time of its Sequencer, in ticks, to the search of the notes through the hierarchy;
// - save: the note section of a shot still holds its note asset, with its text, once the storyboard is loaded again from its files.
//
// Tests of the kind Assets: the note is an asset created by the asset tools through the naming convention, next to the sequences of the storyboard,
// which are assets too. They are created in the sandbox folder of the module (Saved/Automation/Tmp/EposSequenceEditorTests), emptied at the start
// and deleted at the end of each test.

#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "ISequencer.h"
#include "Layout/Geometry.h"
#include "Misc/AutomationTest.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"
#include "UObject/WeakObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "EposNamingConventionBlueprintLibrary.h"
#include "NoteTrack/MovieSceneNoteSection.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "StoryboardViewport/SStoryboardLevelViewport.h"
#include "Tests/Access/EposSequenceEditorTestAccess_StoryboardLevelViewport.h"
#include "Tests/EposSequenceEditorIntegrationTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-055: two Sequencers opened on boards at the same time;
// - EPOS-BUG-130: the notes of the storyboard viewport once a note section is destroyed;
// - EPOS-BUG-278: the frame given to the creation of a note (the range of the note section is not asserted, and the note is read at the frame
//   it was created at);
// - EPOS-BUG-281: the note asset left by the undo of the creation of a note (no Undo test);
// - EPOS-BUG-282: the note track added for each created note (each shot of these tests gets one note at most);
// - EPOS-BUG-283: the note of a board section playing a board.
// Not tested either:
// - the removal of a note: the tool deleting the note of a board section is covered by the tests of its module
//   (Odyssey.Epos.TracksEditor.ToolsNote.*), and the only reader keeping a list of notes, the storyboard viewport, is EPOS-BUG-130;
// - the notes of the panels of the export: Odyssey.Epos.Integration.Export.Assets.NoteCreatedInAShotIsTheNoteOfThePanelOfThisShot;
// - a note created on a board: the user creates it from the note track of the outliner (FNoteTrackEditor, private to EposTracksEditor);
// - the rows of the note lists of the storyboard viewport: nothing is drawn (the tests run with -nullrhi); the list they are built from is read.

// Every frame below is a displayed frame of the storyboard: 1 displayed frame = 1000 ticks.
// The storyboard of these tests is the one FTestIntegrationStoryboard builds by default:
//
//   Root:        [0, 48) Boards[0]                           [48, 96) Boards[1]
//   Boards[0]:   [0, 24) Shots[0]    [24, 48) Shots[1]
//   Boards[1]:   [0, 24) Shots[2]    [24, 48) Shots[3]
//
// The note is given to Shots[1]: the frames [24, 48) of the storyboard.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** The error raised when the storyboard of a test of the notes is not built with its note. */
static const TCHAR* const IntegrationNotesNotBuiltError = TEXT( "The storyboard of the integration tests is not created, opened and filled, or its second shot does not get one note holding a note asset: the test cannot run" );

/**
 * Find the note section of a shot which holds one note.
 *
 * @return  The only section of the first note track of the shot, or null if the shot has no note track or if this track does not have exactly one section.
 */
static UMovieSceneNoteSection*
FindIntegrationNotesNoteSection( const UShotSequence* Shot )
{
    UMovieScene* MovieScene = Shot ? Shot->GetMovieScene() : nullptr;
    const UMovieSceneNoteTrack* NoteTrack = MovieScene ? MovieScene->FindTrack<UMovieSceneNoteTrack>() : nullptr;
    if( !NoteTrack )
    {
        return nullptr;
    }

    const TArray<UMovieSceneSection*>& Sections = NoteTrack->GetAllSections();

    return Sections.Num() == 1 ? Cast<UMovieSceneNoteSection>( Sections[0] ) : nullptr;
}

/**
 * Create the storyboard of a test, open it in a bare Sequencer, fill it with 2 boards of 2 shots, and give a note to its second shot
 * (Shots[1]) with the tool of the board sections, like the button of the section of the shot does.
 *
 * @return  The note asset held by the note section of the second shot, or null if the storyboard or the note is not created.
 */
static UStoryNote*
BuildIntegrationNotesStoryboardWithNote( FTestIntegrationStoryboard& Storyboard )
{
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() || !Storyboard.Shots.IsValidIndex( 1 ) || !Storyboard.AddNote( 1 ) )
    {
        return nullptr;
    }

    const UMovieSceneNoteSection* NoteSection = FindIntegrationNotesNoteSection( Storyboard.Shots[1] );

    return NoteSection ? NoteSection->GetNote() : nullptr;
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Creation
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationNotesAssetsNoteCreatedOnAShotIsAnAssetOfThePrivateFolderOfTheStoryboardTest, "Odyssey.Epos.Integration.Notes.Assets.NoteCreatedOnAShotIsAnAssetOfThePrivateFolderOfTheStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationNotesAssetsNoteCreatedOnAShotIsAnAssetOfThePrivateFolderOfTheStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;

    // The note is created from the board of the shot, which is itself played by the storyboard
    const UStoryNote* Note = BuildIntegrationNotesStoryboardWithNote( Storyboard );
    if( !Note )
    {
        AddError( IntegrationNotesNotBuiltError );
        return true;
    }

    // No note exists yet: the naming convention puts the first one next to the sequences played by the storyboard, all created in its private folder
    TestEqual( TEXT( "The first note created on a shot of the storyboard 'IntegrationStoryboard' is an asset of the folder 'IntegrationStoryboard_Private' next to it" ), FTestStoryboardSandbox::GetFolderOf( Note ), FString( TEXT( "/Automation/EposSequenceEditorTests/IntegrationStoryboard_Private" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationNotesAssetsNamingLibraryPutsANewNoteInThePrivateFolderOfTheOpenedStoryboardTest, "Odyssey.Epos.Integration.Notes.Assets.NamingLibraryPutsANewNoteInThePrivateFolderOfTheOpenedStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationNotesAssetsNamingLibraryPutsANewNoteInThePrivateFolderOfTheOpenedStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The library of the naming convention has no Sequencer of its own: the Board customization of the opened storyboard gives it one
    FString Path;
    FString Name;
    UEposNamingConventionBlueprintLibrary::GenerateNoteAssetPathName( Path, Name );

    TestEqual( TEXT( "The library of the naming convention puts a new note of the opened storyboard 'IntegrationStoryboard' in the folder 'IntegrationStoryboard_Private' of its sequences" ), Path, FString( TEXT( "/Automation/EposSequenceEditorTests/IntegrationStoryboard_Private" ) ) );

    return true;
}

//---
// Reading
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationNotesAssetsStoryboardViewportListsTheNoteOfTheShotUnderTheCurrentFrameTest, "Odyssey.Epos.Integration.Notes.Assets.StoryboardViewportListsTheNoteOfTheShotUnderTheCurrentFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationNotesAssetsStoryboardViewportListsTheNoteOfTheShotUnderTheCurrentFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;

    // The note is created in the bare Sequencer, then the storyboard is opened in the real editor, which shows the storyboard viewport
    const UStoryNote* Note = BuildIntegrationNotesStoryboardWithNote( Storyboard );
    if( !Note )
    {
        AddError( IntegrationNotesNotBuiltError );
        return true;
    }
    Storyboard.Close();
    if( !Storyboard.OpenInEditor() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // Declared after the storyboard: released before the editor is closed
    const TArray<TSharedRef<SStoryboardLevelViewport>> OpenViewports = SStoryboardLevelViewport::GetOpenViewports();
    if( OpenViewports.Num() == 0 || SStoryboardLevelViewport::FTest::GetSequencer( *OpenViewports[0] ) != Storyboard.GetSequencer() )
    {
        AddError( TEXT( "The level editor shows no storyboard viewport on the Sequencer of the opened storyboard: the test cannot run" ) );
        return true;
    }
    SStoryboardLevelViewport& Viewport = *OpenViewports[0];

    // The frame 24 of the storyboard is the frame 24 of its first board and the first frame of the second shot, the frame the note was created at.
    // Read as a tick, 24 would be in the first shot, which holds no note
    Storyboard.Refresh();
    Storyboard.FocusRoot();
    Storyboard.GoToFrame( 24 );
    Viewport.Tick( FGeometry(), 0., 0.f );

    const TArray<TWeakObjectPtr<UStoryNote>>& ViewportNotes = SStoryboardLevelViewport::FTest::GetNotes( Viewport );

    if( TestEqual( TEXT( "The storyboard viewport lists 1 note at the frame 24 of a storyboard, first frame of the shot played over [24, 48), which holds one note" ), ViewportNotes.Num(), 1 ) )
    {
        TestTrue( TEXT( "The note listed by the storyboard viewport is the note asset created on the shot under the current frame" ), ViewportNotes[0].Get() == Note );
    }

    return true;
}

//---
// Save
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationNotesAssetsReloadedStoryboardKeepsTheTextOfTheNoteOfItsShotTest, "Odyssey.Epos.Integration.Notes.Assets.ReloadedStoryboardKeepsTheTextOfTheNoteOfItsShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationNotesAssetsReloadedStoryboardKeepsTheTextOfTheNoteOfItsShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    UStoryNote* Note = BuildIntegrationNotesStoryboardWithNote( Storyboard );
    if( !Note )
    {
        AddError( IntegrationNotesNotBuiltError );
        return true;
    }

    // The user writes his note: another text than the one the factory gives to a new note
    Note->Text = TEXT( "The hero opens the door" );
    Note->MarkPackageDirty();

    // The note and the sections read before are dangling from here
    if( !Storyboard.Reload() || !Storyboard.Shots.IsValidIndex( 1 ) )
    {
        AddError( TEXT( "The storyboard is not saved, unloaded and loaded again from its files with its shots: the test cannot run" ) );
        return true;
    }

    const UMovieSceneNoteSection* ReloadedNoteSection = FindIntegrationNotesNoteSection( Storyboard.Shots[1] );
    const UStoryNote* ReloadedNote = ReloadedNoteSection ? ReloadedNoteSection->GetNote() : nullptr;

    if( TestNotNull( TEXT( "The note section of the second shot of the storyboard loaded from its files holds a note asset" ), ReloadedNote ) )
    {
        TestEqual( TEXT( "The note of the shot of the storyboard loaded from its files has the text written before the save" ), ReloadedNote->Text, FString( TEXT( "The hero opens the door" ) ) );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
