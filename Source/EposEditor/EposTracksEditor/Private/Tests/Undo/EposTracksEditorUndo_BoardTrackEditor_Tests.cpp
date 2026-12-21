// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo of the rename of a board section from its interface in the Sequencer (FCinematicBoardSection).
//
// Unlike the Core tests of the editor of the board track, these tests undo and redo the transaction opened by the interface:
// they are in the Undo folder, and their names hold Undo.
//
// The transaction is the one of the code under test (FCinematicBoardSection::HandleThumbnailTextBlockTextCommitted): the tests open none.
// The Sequencer is closed before the undo: the tests check what the transaction saved, not how a Sequencer follows an undo.

#include "Editor.h"
#include "ISequencer.h"
#include "ISequencerSection.h"
#include "ISequencerTrackEditor.h"
#include "Internationalization/Text.h"
#include "Math/Range.h"
#include "Misc/Attribute.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "Types/SlateEnums.h"
#include "UObject/Object.h"

#include "ArrangeSectionsType.h"
#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/CinematicBoardSection.h"
#include "CinematicBoardTrack/CinematicBoardTrackEditor.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tests/EposTracksEditorUndoTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-161: the height attribute and the delegate an interface leaves on its section once destroyed (the fixture removes them);
// - EPOS-BUG-248: where the section is saved in the transaction of its rename (only the result of the undo and of the redo is asserted).

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * A transient test board holding one section of 24 frames named "Opening", a Sequencer opened on it,
 * and the interface of the section in the Sequencer, created by a track editor of the board track like the Sequencer does.
 *
 * Nothing of it is created inside a transaction.
 *
 * Declare it after FTestSequences and FTestTransactions: the Sequencer is then closed before the transactions are forgotten and the sequences destroyed.
 */
struct FUndoBoardTrackEditorTestSection
{
    explicit FUndoBoardTrackEditorTestSection( FTestSequences& Sequences )
        : ArrangeSectionsSetting( EArrangeSections::OnOneRow )
    {
        UBoardSequence* Board = Sequences.CreateBoard();
        UShotSequence* Shot = Sequences.CreateShot();
        Shot->GetMovieScene()->SetPlaybackRange( FramesToRange( 0, 24 ) );
        Section = Cast<UMovieSceneCinematicBoardSection>( FTestSequences::AddSection( Board, Shot, 0, 24 ) );
        UMovieSceneTrack* Track = Section ? Section->GetTypedOuter<UMovieSceneTrack>() : nullptr;
        if( !Track )
        {
            return;
        }
        Section->SetBoardDisplayName( TEXT( "Opening" ) );

        BareSequencer = MakeUnique<FTestBareSequencer>( Board );
        if( !BareSequencer->Sequencer.IsValid() )
        {
            return;
        }

        TrackEditor = FCinematicBoardTrackEditor::CreateTrackEditor( BareSequencer->Sequencer.ToSharedRef() );
        const TSharedRef<ISequencerSection> SectionInterface = TrackEditor->MakeSectionInterface( *Section, *Track, FGuid() );
        Interface = StaticCastSharedRef<FCinematicBoardSection>( SectionInterface );
    }

    ~FUndoBoardTrackEditorTestSection()
    {
        Close();
    }

    FUndoBoardTrackEditorTestSection( const FUndoBoardTrackEditorTestSection& ) = delete;
    FUndoBoardTrackEditorTestSection& operator=( const FUndoBoardTrackEditorTestSection& ) = delete;

    /** Return the message of the error raised when the fixture is not built. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "The section of the test board, or its interface in a Sequencer opened on the board, is not created: the test cannot run" );
    }

    /** Return true if the section and its interface are created. */
    bool IsValid() const
    {
        return Section && Interface.IsValid();
    }

    /**
     * Release the interface, the track editor, and close the Sequencer.
     *
     * What the interface gave to the section is removed from it: the attribute reading the height of the widget of the interface,
     * and the delegate telling the interface that the section plays another sequence. Both call the interface, which does not remove them itself.
     */
    void Close()
    {
        if( Interface.IsValid() && ::IsValid( Section ) )
        {
            Section->SetWidgetHeight( TAttribute<float>( 0.f ) );
            Section->OnSequenceChanged().Unbind();
        }

        Interface.Reset();
        TrackEditor.Reset();
        BareSequencer.Reset();
    }

    /** The way to arrange the sections during the test. */
    FTestArrangeSectionsSetting ArrangeSectionsSetting;

    /** The section of the board, null if it is not created. */
    UMovieSceneCinematicBoardSection* Section = nullptr;

    /** The Sequencer opened on the board, null once closed. */
    TUniquePtr<FTestBareSequencer> BareSequencer;

    /** The track editor which created the interface: the interface does not keep it alive. */
    TSharedPtr<ISequencerTrackEditor> TrackEditor;

    /** The interface of the section, null if it is not created, and once closed. */
    TSharedPtr<FCinematicBoardSection> Interface;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorUndoBoardTrackEditorUndoOfSectionRenameRestoresThePreviousNameTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.Undo.UndoOfSectionRenameRestoresThePreviousName", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorUndoBoardTrackEditorUndoOfSectionRenameRestoresThePreviousNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestTransactions Transactions;
    FUndoBoardTrackEditorTestSection TestSection( Sequences );
    if( !TestSection.IsValid() )
    {
        AddError( FUndoBoardTrackEditorTestSection::GetNotCreatedMessage() );
        return false;
    }

    TestSection.Interface->HandleThumbnailTextBlockTextCommitted( FText::FromString( TEXT( "Renamed" ) ), ETextCommit::OnEnter );
    if( TestSection.Section->GetBoardDisplayName() != TEXT( "Renamed" ) )
    {
        AddError( TEXT( "The section is not renamed by the name committed with Enter: the undo of the rename cannot be tested" ) );
        return false;
    }
    TestSection.Close();

    TestTrue( TEXT( "The rename of the section is undone" ), GEditor->UndoTransaction() );

    TestEqual( TEXT( "The section named Opening then renamed Renamed is named Opening again, once the rename is undone" ), TestSection.Section->GetBoardDisplayName(), FString( TEXT( "Opening" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorUndoBoardTrackEditorRedoOfSectionRenameGivesTheNewNameAgainTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.Undo.RedoOfSectionRenameGivesTheNewNameAgain", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorUndoBoardTrackEditorRedoOfSectionRenameGivesTheNewNameAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestTransactions Transactions;
    FUndoBoardTrackEditorTestSection TestSection( Sequences );
    if( !TestSection.IsValid() )
    {
        AddError( FUndoBoardTrackEditorTestSection::GetNotCreatedMessage() );
        return false;
    }

    TestSection.Interface->HandleThumbnailTextBlockTextCommitted( FText::FromString( TEXT( "Renamed" ) ), ETextCommit::OnEnter );
    TestSection.Close();
    GEditor->UndoTransaction();
    if( TestSection.Section->GetBoardDisplayName() != TEXT( "Opening" ) )
    {
        AddError( TEXT( "The rename of the section is not undone: its redo cannot be tested" ) );
        return false;
    }

    TestTrue( TEXT( "The rename of the section is redone" ), GEditor->RedoTransaction() );

    TestEqual( TEXT( "The section named Opening then renamed Renamed is named Renamed again, once the rename is redone" ), TestSection.Section->GetBoardDisplayName(), FString( TEXT( "Renamed" ) ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
