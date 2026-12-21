// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "Containers/Array.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Math/Color.h"
#include "Math/IntPoint.h"
#include "Misc/FrameRate.h"
#include "Misc/Optional.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "UObject/Package.h"

#include "Board/BoardSequence.h"
#include "LayerStack/Layers/LayerImageRaster/OdysseyAnimationLayerImageRaster.h"
#include "NoteTrack/MovieSceneNoteSection.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "OdysseyAnimation.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Tests/EposTracksEditorAssetTestUtils.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"
#include "Tools/ResourceAssetTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Tests of the kind Assets: the tools tested here create real assets (notes, animations) through the asset tools and the naming convention,
// next to the root sequence of the Sequencer. The root sequence is then a real asset of the sandbox folder of the module
// (Saved/Automation/Tmp/EposTracksEditorTests), so that the created assets land in it and are deleted with it.
//
// Tested here:
// - the creation of a note in a shot (BoardSequenceTools / ShotSequenceTools::CreateNote, Private/Tools/EposSequenceTools_Note.cpp);
// - the creation and the copy of the assets of the project (ProjectAssetTools, Private/Tools/ResourceAssetTools.cpp).
// The deletion and the list of the notes create no asset: see Core/EposTracksEditorCore_ToolsNote_Tests.cpp.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-152: the note created for a sequence which is not an Epos sequence (a dialog, and an assert when it is cancelled);
// - EPOS-BUG-250: the folder of a new note when several folders hold as many notes (every note of these tests goes to one folder).
//
// Not tested until decided either (suspicions reported by this step, without id yet in Documentation/Tests/EposSuspectedBugs.md):
// - the note track of a second note created in a shot: CreateNote adds a new note track for each note, when the note track editor
//   reuses the existing one (every shot of these tests receives one note);
// - the frame given to CreateNote: it is not used, the section always covers the playback range of the shot
//   (every note of these tests is asked at the frame 0).
//
// Not tested either:
// - the folder and the name the naming convention gives to a new note or animation, beyond the private folder of a root shot:
//   they are owned by NamingConvention::GenerateNoteAssetPathName and GenerateAnimationAssetPathName;
// - the new note section selected in the Sequencer: the selection of a Sequencer without window is not verified;
// - the undo of the creation of a note: it needs both this folder and the undo, see the report of the step;
// - ProjectAssetTools::CloneAnimation: the copy of an animation holding a cell is not verified without rendering;
// - the background layer of ProjectAssetTools::CreateAnimation: its filling is not verified without rendering;
// - the asserts of ProjectAssetTools on a sequence which is not an Epos sequence.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Create a shot asset of 36 frames without any track, not saved, in the folder of the test. */
static UShotSequence*
CreateToolsNoteAssetsShot( FTestStoryboardSandbox& Storyboard )
{
    UShotSequence* Shot = Storyboard.CreateShot( TEXT( "Shot" ) );
    Shot->Resize( FramesToTicks( 36 ) );

    return Shot;
}

/** Return the note tracks of the movie scene of a sequence. */
static TArray<const UMovieSceneNoteTrack*>
FindToolsNoteAssetsNoteTracks( const UMovieSceneSequence* Sequence )
{
    TArray<const UMovieSceneNoteTrack*> NoteTracks;
    const TArray<UMovieSceneTrack*>& Tracks = Sequence->GetMovieScene()->GetTracks();
    for( const UMovieSceneTrack* Track : Tracks )
    {
        if( const UMovieSceneNoteTrack* NoteTrack = Cast<UMovieSceneNoteTrack>( Track ) )
        {
            NoteTracks.Add( NoteTrack );
        }
    }

    return NoteTracks;
}

/** Return the note section of a sequence having one note track which holds one section, or null in any other case. */
static const UMovieSceneNoteSection*
FindToolsNoteAssetsOnlyNoteSection( const UMovieSceneSequence* Sequence )
{
    const TArray<const UMovieSceneNoteTrack*> NoteTracks = FindToolsNoteAssetsNoteTracks( Sequence );
    if( NoteTracks.Num() != 1 )
    {
        return nullptr;
    }

    const TArray<UMovieSceneSection*>& NoteSections = NoteTracks[0]->GetAllSections();

    return NoteSections.Num() == 1 ? Cast<UMovieSceneNoteSection>( NoteSections[0] ) : nullptr;
}

/** Return the message of the error raised when the tool creates no note section in the shot of a test. */
static const TCHAR*
GetToolsNoteAssetsNoSectionMessage()
{
    return TEXT( "The shot does not have 1 note track holding 1 note section once the note is created: the test cannot run" );
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteCreateNoteAddsOneNoteTrackWithOneSectionTest, "Odyssey.Epos.TracksEditor.ToolsNote.Assets.CreateNoteInRootShotAddsOneNoteTrackWithOneSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteCreateNoteAddsOneNoteTrackWithOneSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestStoryboardSandbox Storyboard;
    UShotSequence* Shot = CreateToolsNoteAssetsShot( Storyboard );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    ShotSequenceTools::CreateNote( TestSequencer.Sequencer.Get(), FrameToTick( 0 ) );

    const TArray<const UMovieSceneNoteTrack*> NoteTracks = FindToolsNoteAssetsNoteTracks( Shot );
    if( TestEqual( TEXT( "A shot without note has 1 note track once a note is created" ), NoteTracks.Num(), 1 ) )
    {
        TestEqual( TEXT( "The note track of the created note holds 1 section" ), NoteTracks[0]->GetAllSections().Num(), 1 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteCreateNoteCoversThePlaybackRangeOfTheShotTest, "Odyssey.Epos.TracksEditor.ToolsNote.Assets.CreateNoteInRootShotCoversThePlaybackRangeOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteCreateNoteCoversThePlaybackRangeOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestStoryboardSandbox Storyboard;
    UShotSequence* Shot = CreateToolsNoteAssetsShot( Storyboard );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    ShotSequenceTools::CreateNote( TestSequencer.Sequencer.Get(), FrameToTick( 0 ) );

    const UMovieSceneNoteSection* NoteSection = FindToolsNoteAssetsOnlyNoteSection( Shot );
    if( !NoteSection )
    {
        AddError( GetToolsNoteAssetsNoSectionMessage() );
        return false;
    }
    TestTrue( TEXT( "The section of a note created in a shot of 36 frames covers the frames 0 to 36" ), NoteSection->GetRange() == FramesToRange( 0, 36 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteCreateNoteHoldsANoteWithTheDefaultTextTest, "Odyssey.Epos.TracksEditor.ToolsNote.Assets.CreateNoteInRootShotHoldsANoteWithTheDefaultTextOfTheNoteFactory", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteCreateNoteHoldsANoteWithTheDefaultTextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestStoryboardSandbox Storyboard;
    UShotSequence* Shot = CreateToolsNoteAssetsShot( Storyboard );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    ShotSequenceTools::CreateNote( TestSequencer.Sequencer.Get(), FrameToTick( 0 ) );

    const UMovieSceneNoteSection* NoteSection = FindToolsNoteAssetsOnlyNoteSection( Shot );
    if( !NoteSection )
    {
        AddError( GetToolsNoteAssetsNoSectionMessage() );
        return false;
    }
    const UStoryNote* Note = NoteSection->GetNote();
    if( TestNotNull( TEXT( "The section of the created note holds a note" ), Note ) )
    {
        TestEqual( TEXT( "The created note has the default text of the factory of the notes" ), Note->Text, FString( TEXT( "Write a note here" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteCreateNoteCreatesItsAssetInThePrivateFolderTest, "Odyssey.Epos.TracksEditor.ToolsNote.Assets.CreateNoteInRootShotCreatesTheAssetOfTheNoteInThePrivateFolderOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteCreateNoteCreatesItsAssetInThePrivateFolderTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestStoryboardSandbox Storyboard;
    UShotSequence* Shot = CreateToolsNoteAssetsShot( Storyboard );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    ShotSequenceTools::CreateNote( TestSequencer.Sequencer.Get(), FrameToTick( 0 ) );

    const UMovieSceneNoteSection* NoteSection = FindToolsNoteAssetsOnlyNoteSection( Shot );
    if( !NoteSection )
    {
        AddError( GetToolsNoteAssetsNoSectionMessage() );
        return false;
    }
    const UStoryNote* Note = NoteSection->GetNote();
    if( TestNotNull( TEXT( "The section of the created note holds a note" ), Note ) )
    {
        TestEqual( TEXT( "The asset of the note created in a root shot without note is in the private folder of the shot" ), FTestStoryboardSandbox::GetFolderOf( Note ), Shot->GetPackage()->GetName() + TEXT( "_Private" ) );
        TestTrue( TEXT( "The asset of the created note is known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( Note ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteBoardCreateNoteAddsTheNoteTrackToTheShotOfTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsNote.Assets.CreateNoteOfBoardSectionAddsTheNoteTrackToTheShotOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteBoardCreateNoteAddsTheNoteTrackToTheShotOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    UShotSequence* Shot = CreateToolsNoteAssetsShot( Storyboard );
    const UMovieSceneSubSection* ShotSection = FTestStoryboardSandbox::AddSection( Storyboard.Root, Shot, 0, 36 );
    if( !ShotSection )
    {
        AddError( TEXT( "The section of the shot is not created in the root board: the test cannot run" ) );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    // The board is the focused sequence: the note is created in the shot played by the given section of the board
    BoardSequenceTools::CreateNote( TestSequencer.Sequencer.Get(), *ShotSection, FrameToTick( 0 ) );

    TestEqual( TEXT( "The shot of the section has 1 note track once a note is created from the board" ), FindToolsNoteAssetsNoteTracks( Shot ).Num(), 1 );
    TestEqual( TEXT( "The board has no note track once a note is created in the shot of one of its sections" ), FindToolsNoteAssetsNoteTracks( Storyboard.Root ).Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteBoardCreateNoteKeepsTheBoardFocusedTest, "Odyssey.Epos.TracksEditor.ToolsNote.Assets.CreateNoteOfBoardSectionKeepsTheBoardFocused", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteBoardCreateNoteKeepsTheBoardFocusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    UShotSequence* Shot = CreateToolsNoteAssetsShot( Storyboard );
    const UMovieSceneSubSection* ShotSection = FTestStoryboardSandbox::AddSection( Storyboard.Root, Shot, 0, 36 );
    if( !ShotSection )
    {
        AddError( TEXT( "The section of the shot is not created in the root board: the test cannot run" ) );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    // The tool focuses the shot while it creates the note
    BoardSequenceTools::CreateNote( TestSequencer.Sequencer.Get(), *ShotSection, FrameToTick( 0 ) );

    TestTrue( TEXT( "The root board is the focused sequence again once the note is created in the shot of its section" ), TestSequencer.Sequencer->GetFocusedTemplateID() == MovieSceneSequenceID::Root );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteCloneNoteCopiesTheTextOfTheClonedNoteTest, "Odyssey.Epos.TracksEditor.ToolsNote.Assets.CloneNoteCreatesAnotherNoteWithTheTextOfTheClonedNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteCloneNoteCopiesTheTextOfTheClonedNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestStoryboardSandbox Storyboard;
    UShotSequence* Shot = CreateToolsNoteAssetsShot( Storyboard );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    UStoryNote* Note = ProjectAssetTools::CreateNote( *TestSequencer.Sequencer, Shot, MovieSceneSequenceID::Root );
    if( !Note )
    {
        AddError( TEXT( "The note to clone is not created: the test cannot run" ) );
        return false;
    }
    Note->Text = TEXT( "Text of the cloned note" );

    const UStoryNote* ClonedNote = ProjectAssetTools::CloneNote( *TestSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, Note );

    if( TestNotNull( TEXT( "Cloning a note asset creates a note" ), ClonedNote ) )
    {
        TestTrue( TEXT( "The clone of a note is another object than the cloned note" ), ClonedNote != Note );
        TestEqual( TEXT( "The clone of a note has the text of the cloned note" ), ClonedNote->Text, FString( TEXT( "Text of the cloned note" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteCloneNoteCreatesItsAssetInThePrivateFolderTest, "Odyssey.Epos.TracksEditor.ToolsNote.Assets.CloneNoteCreatesTheAssetOfTheCloneInThePrivateFolderOfTheRootShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteCloneNoteCreatesItsAssetInThePrivateFolderTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestStoryboardSandbox Storyboard;
    UShotSequence* Shot = CreateToolsNoteAssetsShot( Storyboard );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    UStoryNote* Note = ProjectAssetTools::CreateNote( *TestSequencer.Sequencer, Shot, MovieSceneSequenceID::Root );
    if( !Note )
    {
        AddError( TEXT( "The note to clone is not created: the test cannot run" ) );
        return false;
    }

    // The cloned note is in no note track of the shot: the shot still has no note for the naming convention
    const UStoryNote* ClonedNote = ProjectAssetTools::CloneNote( *TestSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, Note );

    if( TestNotNull( TEXT( "Cloning a note asset creates a note" ), ClonedNote ) )
    {
        TestEqual( TEXT( "The asset of the clone of a note, for a root shot without note, is in the private folder of the shot" ), FTestStoryboardSandbox::GetFolderOf( ClonedNote ), Shot->GetPackage()->GetName() + TEXT( "_Private" ) );
        TestTrue( TEXT( "The asset of the clone of a note is known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( ClonedNote ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteCreateAnimationTakesTheAskedSizeTest, "Odyssey.Epos.TracksEditor.ToolsNote.Assets.CreateAnimationGivesTheAskedSizeToTheAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteCreateAnimationTakesTheAskedSizeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestStoryboardSandbox Storyboard;
    UShotSequence* Shot = CreateToolsNoteAssetsShot( Storyboard );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    const UOdysseyAnimation* Animation = ProjectAssetTools::CreateAnimation( TestSequencer.GetPlayer(), Shot, MovieSceneSequenceID::Root, FIntPoint( 64, 40 ), EOdysseyAnimationFormat::BGRA8, FFrameRate( 12, 1 ), UOdysseyAnimationLayerImageRaster::StaticClass(), TOptional<FLinearColor>() );

    if( TestNotNull( TEXT( "The animation asset is created" ), Animation ) )
    {
        TestEqual( TEXT( "An animation created with the size 64 x 40 is 64 pixels wide" ), Animation->GetWidth(), 64 );
        TestEqual( TEXT( "An animation created with the size 64 x 40 is 40 pixels high" ), Animation->GetHeight(), 40 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteCreateAnimationTakesTheAskedFrameRateTest, "Odyssey.Epos.TracksEditor.ToolsNote.Assets.CreateAnimationGivesTheAskedFrameRateToTheAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteCreateAnimationTakesTheAskedFrameRateTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestStoryboardSandbox Storyboard;
    UShotSequence* Shot = CreateToolsNoteAssetsShot( Storyboard );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    const UOdysseyAnimation* Animation = ProjectAssetTools::CreateAnimation( TestSequencer.GetPlayer(), Shot, MovieSceneSequenceID::Root, FIntPoint( 64, 40 ), EOdysseyAnimationFormat::BGRA8, FFrameRate( 12, 1 ), UOdysseyAnimationLayerImageRaster::StaticClass(), TOptional<FLinearColor>() );

    if( TestNotNull( TEXT( "The animation asset is created" ), Animation ) )
    {
        TestEqual( TEXT( "An animation created with the frame rate 12 / 1 plays 12 frames per second" ), Animation->GetFramesPerSecond(), 12.f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteCreateAnimationCreatesItsAssetInThePrivateFolderTest, "Odyssey.Epos.TracksEditor.ToolsNote.Assets.CreateAnimationCreatesTheAssetInThePrivateFolderOfTheRootShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteCreateAnimationCreatesItsAssetInThePrivateFolderTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestStoryboardSandbox Storyboard;
    UShotSequence* Shot = CreateToolsNoteAssetsShot( Storyboard );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    const UOdysseyAnimation* Animation = ProjectAssetTools::CreateAnimation( TestSequencer.GetPlayer(), Shot, MovieSceneSequenceID::Root, FIntPoint( 64, 40 ), EOdysseyAnimationFormat::BGRA8, FFrameRate( 12, 1 ), UOdysseyAnimationLayerImageRaster::StaticClass(), TOptional<FLinearColor>() );

    if( TestNotNull( TEXT( "The animation asset is created" ), Animation ) )
    {
        TestEqual( TEXT( "The asset of an animation created for a root shot without animation is in the private folder of the shot" ), FTestStoryboardSandbox::GetFolderOf( Animation ), Shot->GetPackage()->GetName() + TEXT( "_Private" ) );
        TestTrue( TEXT( "The asset of the created animation is known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( Animation ) );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
