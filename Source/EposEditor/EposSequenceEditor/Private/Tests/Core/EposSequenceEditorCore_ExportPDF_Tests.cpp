// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Engine/Texture2D.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "MovieScene.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/SharedPointer.h"
#include "UObject/SoftObjectPtr.h"

#include "Board/BoardSequence.h"
#include "Export/ExportStruct.h"
#include "Export/PDF/ExportPDFBlueprintLibrary.h"
#include "Export/PDF/ExportPDFExporter.h"
#include "Export/PDF/ExportPDFSettings.h"
#include "Export/PDF/PDFDocExportWidget.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "SequenceNameElements.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-018: the notes of the inactive sections at the frame of a panel;
// - EPOS-BUG-085, EPOS-BUG-086, EPOS-BUG-087: the scene renderer behind the texture of a panel (nothing is rendered by the tests anyway);
// - EPOS-BUG-094: the duration of the last panel once the Sequencer is destroyed, the shot name of a panel without sequence;
// - EPOS-BUG-095: a panel whose sequence is destroyed;
// - EPOS-BUG-096, EPOS-BUG-104: the dialog of the export as a PDF;
// - EPOS-BUG-097, EPOS-BUG-098, EPOS-BUG-099: the writing of the PDF file (error path, path with non-ASCII characters, margins).

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Build a panel of the export, like the converter of the export does for a frame of a sequence.
 *
 * @param Sequence      The sequence shown by the panel.
 * @param SequenceID    The id of this sequence in the hierarchy of the Sequencer.
 * @param Frame         The displayed frame of the panel, in the root sequence.
 */
static FExportPanel
MakeExportPDFTestPanel( UMovieSceneSequence* Sequence, FMovieSceneSequenceID SequenceID, int32 Frame )
{
    FExportPanel Panel;
    Panel.GlobalFrame = FrameToTick( Frame );
    Panel.mSequence = Sequence;
    Panel.mSequenceId = SequenceID;

    return Panel;
}

/**
 * Add a section holding a new note to the row 0 of a note track.
 *
 * Two sections must not overlap: the track would move one of them to another row.
 *
 * @param Track             The note track receiving the section.
 * @param Text              The text of the new note.
 * @param StartFrame        The first displayed frame of the new section.
 * @param DurationInFrames  The duration of the new section, in displayed frames.
 */
static void
AddExportPDFTestNote( UMovieSceneNoteTrack* Track, const TCHAR* Text, int32 StartFrame, int32 DurationInFrames )
{
    UStoryNote* Note = NewObject<UStoryNote>();
    Note->Text = Text;

    Track->AddNewNoteOnRow( Note, FrameToTick( StartFrame ), FramesToTicks( DurationInFrames ), 0 );
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPDFRootBoardNameTest, "Odyssey.Epos.SequenceEditor.ExportPDF.RootBoardNameIsTheDisplayedNameOfTheRootBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPDFRootBoardNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // Boards are named "tb_{board-index}", the index on 3 digits
    const FTestNamingConventionSettings NamingSettings;
    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    Hierarchy.Boards[0]->NameElements.Index = 20;
    Hierarchy.Boards[1]->NameElements.Index = 30;

    // The only panel shows the shot played by the inner board
    FExportStruct ExportStruct;
    ExportStruct.mSequencer = Hierarchy.TestSequencer->Sequencer;
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Hierarchy.LeafShot, Hierarchy.GetSequenceID( 1 ), 0 ) );

    const FText RootBoardName = UExportPDFBlueprintLibrary::GetRootBoardName( ExportStruct );

    TestEqual( TEXT( "The name of the storyboard is the displayed name of the root board, not the one of the board playing the shot of the panel" ), RootBoardName.ToString(), FString( TEXT( "tb_020" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPDFRootBoardNameWithoutPanelTest, "Odyssey.Epos.SequenceEditor.ExportPDF.RootBoardNameIsEmptyWithoutPanel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPDFRootBoardNameWithoutPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    FExportStruct ExportStruct;
    ExportStruct.mSequencer = Hierarchy.TestSequencer->Sequencer;

    const FText RootBoardName = UExportPDFBlueprintLibrary::GetRootBoardName( ExportStruct );

    TestTrue( TEXT( "The name of the storyboard is empty when the export holds no panel" ), RootBoardName.IsEmpty() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPDFNameElementsPerShotTest, "Odyssey.Epos.SequenceEditor.ExportPDF.NameElementsOfPanelsHoldOneEntryPerShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPDFNameElementsPerShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* FirstShot = Sequences.CreateShot();
    UShotSequence* SecondShot = Sequences.CreateShot();
    FirstShot->NameElements.ProductionName = TEXT( "First production" );
    SecondShot->NameElements.ProductionName = TEXT( "Second production" );

    // The first shot gives two panels in a row, then one more after the panel of the second shot
    FExportStruct ExportStruct;
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( FirstShot, MovieSceneSequenceID::Root, 0 ) );
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( FirstShot, MovieSceneSequenceID::Root, 6 ) );
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( SecondShot, MovieSceneSequenceID::Root, 12 ) );
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( FirstShot, MovieSceneSequenceID::Root, 18 ) );

    const TArray<FSequenceNameElements> NameElements = UExportPDFBlueprintLibrary::GetNameElementsOfPanels( ExportStruct );

    if( TestEqual( TEXT( "4 panels made from 2 shots give 2 sets of name elements" ), NameElements.Num(), 2 ) )
    {
        TestEqual( TEXT( "The first name elements are the ones of the shot of the first panel" ), NameElements[0].ProductionName, FString( TEXT( "First production" ) ) );
        TestEqual( TEXT( "The second name elements are the ones of the next shot met in the panels" ), NameElements[1].ProductionName, FString( TEXT( "Second production" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPDFNameElementsSkipNonShotTest, "Odyssey.Epos.SequenceEditor.ExportPDF.NameElementsOfPanelsSkipPanelsWhoseSequenceIsNotAShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPDFNameElementsSkipNonShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* Shot = Sequences.CreateShot();
    Board->NameElements.ProductionName = TEXT( "Production of the board" );
    Shot->NameElements.ProductionName = TEXT( "Production of the shot" );

    FExportStruct ExportStruct;
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Board, MovieSceneSequenceID::Root, 0 ) );
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Shot, MovieSceneSequenceID::Root, 6 ) );

    const TArray<FSequenceNameElements> NameElements = UExportPDFBlueprintLibrary::GetNameElementsOfPanels( ExportStruct );

    if( TestEqual( TEXT( "A panel of a board and a panel of a shot give 1 set of name elements" ), NameElements.Num(), 1 ) )
    {
        TestEqual( TEXT( "The name elements are the ones of the shot" ), NameElements[0].ProductionName, FString( TEXT( "Production of the shot" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPDFPanelFrameFormattedTest, "Odyssey.Epos.SequenceEditor.ExportPDF.PanelFrameFormattedFollowsTheFrameDisplayOfTheSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPDFPanelFrameFormattedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The Sequencer of the fixture displays the times as frames, on 4 digits
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    FExportStruct ExportStruct;
    ExportStruct.mSequencer = Hierarchy.TestSequencer->Sequencer;
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Hierarchy.LeafShot, Hierarchy.GetSequenceID( 0 ), 5 ) );
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Hierarchy.LeafShot, Hierarchy.GetSequenceID( 0 ), 12 ) );

    const FString FrameFormatted = UExportPDFBlueprintLibrary::GetPanelFrameFormatted( ExportStruct, 1 );

    TestEqual( TEXT( "The frame of the second panel, 12000 ticks, is written as the displayed frame 12 on 4 digits" ), FrameFormatted, FString( TEXT( "0012" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPDFPanelFrameTest, "Odyssey.Epos.SequenceEditor.ExportPDF.PanelFrameIsTheRootFrameOfThePanel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPDFPanelFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();

    FExportStruct ExportStruct;
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Shot, MovieSceneSequenceID::Root, 6 ) );
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Shot, MovieSceneSequenceID::Root, 18 ) );

    const FFrameNumber PanelFrame = UExportPDFBlueprintLibrary::GetPanelFrame( ExportStruct, 1 );

    TestEqual( TEXT( "The frame of the second panel, at the displayed frame 18, is 18000 ticks" ), PanelFrame.Value, 18000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPDFPanelDurationUntilNextPanelTest, "Odyssey.Epos.SequenceEditor.ExportPDF.PanelDurationRunsUntilTheNextPanel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPDFPanelDurationUntilNextPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();

    FExportStruct ExportStruct;
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Shot, MovieSceneSequenceID::Root, 6 ) );
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Shot, MovieSceneSequenceID::Root, 18 ) );
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Shot, MovieSceneSequenceID::Root, 20 ) );

    const int32 Duration = UExportPDFBlueprintLibrary::GetPanelDuration( ExportStruct, 0 );

    TestEqual( TEXT( "A panel at the frame 6 followed by a panel at the frame 18 lasts 12 frames, 12000 ticks" ), Duration, 12000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPDFLastPanelDurationTest, "Odyssey.Epos.SequenceEditor.ExportPDF.LastPanelDurationRunsUntilTheEndOfTheRootSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPDFLastPanelDurationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The root board plays the frames [0, 48)
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    FExportStruct ExportStruct;
    ExportStruct.mSequencer = Hierarchy.TestSequencer->Sequencer;
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Hierarchy.LeafShot, Hierarchy.GetSequenceID( 0 ), 6 ) );
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Hierarchy.SideShot, Hierarchy.SideShotSection->GetSequenceID(), 30 ) );

    const int32 Duration = UExportPDFBlueprintLibrary::GetPanelDuration( ExportStruct, 1 );

    TestEqual( TEXT( "The last panel, at the frame 30 of a root board ending at the frame 48, lasts 18 frames, 18000 ticks" ), Duration, 18000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPDFLastPanelDurationOutsideRootTest, "Odyssey.Epos.SequenceEditor.ExportPDF.LastPanelDurationIsZeroOutsideThePlaybackRangeOfTheRootSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPDFLastPanelDurationOutsideRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The root board plays the frames [0, 48): the frame 60 is outside, 12 frames after the end
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    FExportStruct ExportStruct;
    ExportStruct.mSequencer = Hierarchy.TestSequencer->Sequencer;
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Hierarchy.LeafShot, Hierarchy.GetSequenceID( 0 ), 6 ) );
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Hierarchy.SideShot, Hierarchy.SideShotSection->GetSequenceID(), 60 ) );

    const int32 Duration = UExportPDFBlueprintLibrary::GetPanelDuration( ExportStruct, 1 );

    TestEqual( TEXT( "The last panel, 12 frames after the end of the root board, has no duration" ), Duration, 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPDFPanelShotNameTest, "Odyssey.Epos.SequenceEditor.ExportPDF.PanelShotNameIsTheDisplayedNameOfTheSequenceOfThePanel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPDFPanelShotNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // Shots are named "ts_{shot-index}_{take-index}", the index on 5 digits and the take on 3 digits
    const FTestNamingConventionSettings NamingSettings;
    FTestSequences Sequences;
    UShotSequence* FirstShot = Sequences.CreateShot();
    UShotSequence* SecondShot = Sequences.CreateShot();
    FirstShot->NameElements.Index = 10;
    FirstShot->NameElements.TakeIndex = 1;
    SecondShot->NameElements.Index = 12;
    SecondShot->NameElements.TakeIndex = 2;

    FExportStruct ExportStruct;
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( FirstShot, MovieSceneSequenceID::Root, 0 ) );
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( SecondShot, MovieSceneSequenceID::Root, 24 ) );

    const FText ShotName = UExportPDFBlueprintLibrary::GetPanelShotName( ExportStruct, 1 );

    TestEqual( TEXT( "The shot name of the second panel is the displayed name of the shot of this panel" ), ShotName.ToString(), FString( TEXT( "ts_00012_002" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPDFPanelNotesOfShotTest, "Odyssey.Epos.SequenceEditor.ExportPDF.PanelNotesHoldTheNoteOfTheShotAtTheFrameOfThePanel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPDFPanelNotesOfShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The root board plays the side shot over its frames [24, 48)
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    UMovieSceneNoteTrack* NoteTrack = Hierarchy.SideShot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    AddExportPDFTestNote( NoteTrack, TEXT( "Frames 0 to 10 of the shot" ), 0, 10 );
    AddExportPDFTestNote( NoteTrack, TEXT( "Frames 10 to 20 of the shot" ), 10, 10 );
    Hierarchy.TestSequencer->Refresh();

    // The frames 30 and 36 of the root board are the frames 6 and 12 of the side shot
    FExportStruct ExportStruct;
    ExportStruct.mSequencer = Hierarchy.TestSequencer->Sequencer;
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Hierarchy.SideShot, Hierarchy.SideShotSection->GetSequenceID(), 30 ) );
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Hierarchy.SideShot, Hierarchy.SideShotSection->GetSequenceID(), 36 ) );

    const TArray<UStoryNote*> Notes = UExportPDFBlueprintLibrary::GetPanelNotes( ExportStruct, 1 );

    if( TestEqual( TEXT( "The second panel has 1 note" ), Notes.Num(), 1 ) )
    {
        TestEqual( TEXT( "The note of the second panel is the one of the note section holding the frame 12 of the shot" ), Notes[0]->Text, FString( TEXT( "Frames 10 to 20 of the shot" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPDFPanelNotesOfRootBoardTest, "Odyssey.Epos.SequenceEditor.ExportPDF.PanelNotesHoldTheNoteOfTheRootBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPDFPanelNotesOfRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    UMovieSceneNoteTrack* NoteTrack = Hierarchy.GetRootBoard()->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    AddExportPDFTestNote( NoteTrack, TEXT( "Frames 0 to 24 of the board" ), 0, 24 );
    AddExportPDFTestNote( NoteTrack, TEXT( "Frames 24 to 48 of the board" ), 24, 24 );
    Hierarchy.TestSequencer->Refresh();

    // The panel shows the side shot, which holds no note
    FExportStruct ExportStruct;
    ExportStruct.mSequencer = Hierarchy.TestSequencer->Sequencer;
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Hierarchy.SideShot, Hierarchy.SideShotSection->GetSequenceID(), 30 ) );

    const TArray<UStoryNote*> Notes = UExportPDFBlueprintLibrary::GetPanelNotes( ExportStruct, 0 );

    if( TestEqual( TEXT( "A panel of a shot without note, in a root board with a note at the frame of the panel, has 1 note" ), Notes.Num(), 1 ) )
    {
        TestEqual( TEXT( "The note of the panel is the one of the note section of the root board holding the frame 30" ), Notes[0]->Text, FString( TEXT( "Frames 24 to 48 of the board" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPDFPanelIndexOutOfRangeTest, "Odyssey.Epos.SequenceEditor.ExportPDF.PanelIndexOutOfRangeGivesNothing", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPDFPanelIndexOutOfRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // With a Sequencer and a note at the frame of the only panel: only the refusal of the index explains an empty result
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    UMovieSceneNoteTrack* NoteTrack = Hierarchy.GetRootBoard()->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    AddExportPDFTestNote( NoteTrack, TEXT( "Frames 0 to 48 of the board" ), 0, 48 );
    Hierarchy.TestSequencer->Refresh();

    FExportStruct ExportStruct;
    ExportStruct.mSequencer = Hierarchy.TestSequencer->Sequencer;
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Hierarchy.LeafShot, Hierarchy.GetSequenceID( 0 ), 12 ) );

    // The index 1 is the first one after the only panel
    TestTrue( TEXT( "The formatted frame of a panel which does not exist is empty" ), UExportPDFBlueprintLibrary::GetPanelFrameFormatted( ExportStruct, 1 ).IsEmpty() );
    TestEqual( TEXT( "The frame of a panel which does not exist is 0" ), UExportPDFBlueprintLibrary::GetPanelFrame( ExportStruct, 1 ).Value, 0 );
    TestEqual( TEXT( "The duration of a panel which does not exist is 0" ), UExportPDFBlueprintLibrary::GetPanelDuration( ExportStruct, 1 ), 0 );
    TestTrue( TEXT( "The shot name of a panel which does not exist is empty" ), UExportPDFBlueprintLibrary::GetPanelShotName( ExportStruct, 1 ).IsEmpty() );
    TestNull( TEXT( "The texture of a panel which does not exist is null" ), UExportPDFBlueprintLibrary::GetPanelTexture2D( ExportStruct, 1, 64 ) );
    TestEqual( TEXT( "A panel which does not exist has no note" ), UExportPDFBlueprintLibrary::GetPanelNotes( ExportStruct, 1 ).Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPDFPanelWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.ExportPDF.PanelWithoutSequencerGivesNothing", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPDFPanelWithoutSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();

    // The export keeps no Sequencer: the one it was built with is closed
    FExportStruct ExportStruct;
    ExportStruct.Panels.Add( MakeExportPDFTestPanel( Shot, MovieSceneSequenceID::Root, 12 ) );

    TestTrue( TEXT( "The name of the storyboard is empty without Sequencer" ), UExportPDFBlueprintLibrary::GetRootBoardName( ExportStruct ).IsEmpty() );
    TestTrue( TEXT( "The formatted frame of a panel is empty without Sequencer" ), UExportPDFBlueprintLibrary::GetPanelFrameFormatted( ExportStruct, 0 ).IsEmpty() );
    TestNull( TEXT( "The texture of a panel is null without Sequencer" ), UExportPDFBlueprintLibrary::GetPanelTexture2D( ExportStruct, 0, 64 ) );
    TestEqual( TEXT( "A panel has no note without Sequencer" ), UExportPDFBlueprintLibrary::GetPanelNotes( ExportStruct, 0 ).Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPDFExportWithoutLayoutTest, "Odyssey.Epos.SequenceEditor.ExportPDF.ExportFailsWithoutLayoutWidgetClass", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPDFExportWithoutLayoutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // No export path and no file name: nothing can be written
    FExportStruct ExportStruct;
    FExportPDFOptions Options;
    Options.PDFDocWidgetSoftClass.Reset();

    FExportPDFExporter Exporter( TWeakPtr<ISequencer>(), &ExportStruct, &Options );
    const bool bIsExported = Exporter.Export();

    TestFalse( TEXT( "The export as a PDF fails when the options give no widget class for the layout" ), bIsExported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPDFDefaultLayoutTest, "Odyssey.Epos.SequenceEditor.ExportPDF.DefaultLayoutIsAWidgetClassOfThePlugin", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPDFDefaultLayoutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The options as the code builds them, not the ones of the user
    FExportPDFOptions Options;

    // Null when the widget blueprint does not exist anymore in the content of the plugin, or does not derive from UPDFDocExportWidget anymore
    const UClass* LayoutClass = Options.PDFDocWidgetSoftClass.LoadSynchronous();

    TestNotNull( TEXT( "The default layout of the export as a PDF is loaded as a class of PDF layout widget" ), LayoutClass );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
