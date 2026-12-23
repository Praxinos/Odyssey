// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the animation cut tools of BoardSequenceTools and ShotSequenceTools (Tools/EposSequenceTools.h, EposSequenceTools_AnimationCut.cpp).
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-139: ShotSequenceTools::GotoPreviousAnimationCut / GotoNextAnimationCut with a shot opened as root sequence;
// - EPOS-BUG-144: a cut on an animation layer without cell;
// - EPOS-BUG-148: the overloads of BoardSequenceTools::CreateAnimationCut taking a time instead of a section, on a nested board;
// - EPOS-BUG-193 (fixed by the commit cb63ab42c, now tested in EposTracksEditorCore_BoardSequenceHelpers_Tests.cpp): a Sequencer opened on a board whose shot holds a timeline section without animation;
// - EPOS-BUG-216: the cut times of two animations cut on the same frame.
//
// Not tested either:
// - ShotSequenceTools::CanCreateAnimationCut: it always answers true.
//
// The cuts are mostly created and searched on a root shot (FTestAnimationCutShot). Under a board (FTestAnimationCutBoard: an animation holding a cell,
// which crashed the editor run without rendering before the commit 2c604d41d, EPOS-BUG-343), only the conversion of the frame of the board to the frame
// of the shot is tested: BoardSequenceTools::CreateAnimationCut (with a section, and with a frame of the board only), HasPreviousAnimationCut,
// HasNextAnimationCut, GotoPreviousAnimationCut and GotoNextAnimationCut, then ShotSequenceTools::GotoPreviousAnimationCut and GotoNextAnimationCut
// with the shot focused under the board.
// Not tested under a board: the guard of BoardSequenceTools::CreateAnimationCut on a frame outside the given section (the frame of the shot is then
// outside the timeline section of the animation, which changes nothing either: the guard cannot be told from it).

#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "MovieSceneSequenceID.h"
#include "Sections/MovieSceneSubSection.h"

#include "Board/BoardSequence.h"
#include "EposSequenceHelpers.h"
#include "LayerStack/Layers/LayerImageRaster/OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimation.h"
#include "OdysseyLayer.h"
#include "OdysseyLayerCell.h"
#include "OdysseyLayerStack.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutCreateInsideCellSplitsTheCellTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.CreateAnimationCutInsideCellSplitsTheCellAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutCreateInsideCellSplitsTheCellTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutShot TestShot;
    if( !TestTrue( TEXT( "The shot of the test is built" ), TestShot.IsBuilt() ) )
    {
        return true;
    }

    // The frame 4 is inside the cell [0, 9]
    ShotSequenceTools::CreateAnimationCut( TestShot.GetSequencer(), FrameToTick( 4 ), TestShot.AnimationBinding );

    const TArray<UOdysseyLayerCell*>& Cells = TestShot.Layer->GetCells();
    if( TestEqual( TEXT( "The layer has 2 cells once its cell of 10 frames is cut" ), Cells.Num(), 2 ) )
    {
        TestEqual( TEXT( "The cell before a cut on the frame 4 lasts the 4 frames before the cut" ), Cells[0]->GetExposure(), 4 );
        TestEqual( TEXT( "The cell after a cut on the frame 4 lasts the 6 frames left" ), Cells[1]->GetExposure(), 6 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutCreateOnFirstFrameOfCellAddsNoCellTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.CreateAnimationCutOnTheFirstFrameOfCellAddsNoCell", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutCreateOnFirstFrameOfCellAddsNoCellTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutShot TestShot;
    if( !TestTrue( TEXT( "The shot of the test is built" ), TestShot.IsBuilt() ) )
    {
        return true;
    }

    // The cell [0, 9] already starts on the frame 0
    ShotSequenceTools::CreateAnimationCut( TestShot.GetSequencer(), FrameToTick( 0 ), TestShot.AnimationBinding );

    const TArray<UOdysseyLayerCell*>& Cells = TestShot.Layer->GetCells();
    if( TestEqual( TEXT( "The layer still has 1 cell after a cut on the first frame of its cell" ), Cells.Num(), 1 ) )
    {
        TestEqual( TEXT( "The cell keeps its 10 frames after a cut on its first frame" ), Cells[0]->GetExposure(), 10 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutCreateAfterLastCellAddsCellTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.CreateAnimationCutAfterTheLastCellAddsCellStartingAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutCreateAfterLastCellAddsCellTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutShot TestShot;
    if( !TestTrue( TEXT( "The shot of the test is built" ), TestShot.IsBuilt() ) )
    {
        return true;
    }

    // The frame 20 is after the cell [0, 9]
    ShotSequenceTools::CreateAnimationCut( TestShot.GetSequencer(), FrameToTick( 20 ), TestShot.AnimationBinding );

    // The new cell starts on the frame 20 when the cells before it last 20 frames from the frame 0
    const TArray<UOdysseyLayerCell*>& Cells = TestShot.Layer->GetCells();
    if( TestEqual( TEXT( "The layer has 2 cells after a cut after its last cell" ), Cells.Num(), 2 ) )
    {
        TestEqual( TEXT( "The last cell is extended up to the frame before a cut on the frame 20" ), Cells[0]->GetExposure(), 20 );
        TestEqual( TEXT( "The cell added by a cut after the last cell lasts 1 frame" ), Cells[1]->GetExposure(), 1 );
    }
    TestEqual( TEXT( "The cells still start on the frame 0 after a cut after the last cell" ), TestShot.Layer->GetCellsOffset(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutCreateBeforeFirstCellAddsCellTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.CreateAnimationCutBeforeTheFirstCellAddsCellStartingAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutCreateBeforeFirstCellAddsCellTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutShot TestShot;
    if( !TestTrue( TEXT( "The shot of the test is built" ), TestShot.IsBuilt() ) )
    {
        return true;
    }
    // The cell of 10 frames now starts on the frame 5: [5, 14]
    TestShot.Layer->SetCellsOffset( 5 );

    ShotSequenceTools::CreateAnimationCut( TestShot.GetSequencer(), FrameToTick( 2 ), TestShot.AnimationBinding );

    const TArray<UOdysseyLayerCell*>& Cells = TestShot.Layer->GetCells();
    TestEqual( TEXT( "The cells start on the frame of a cut before the first cell" ), TestShot.Layer->GetCellsOffset(), 2 );
    if( TestEqual( TEXT( "The layer has 2 cells after a cut before its first cell" ), Cells.Num(), 2 ) )
    {
        TestEqual( TEXT( "The cell added by a cut on the frame 2 lasts the 3 frames before the cell starting on the frame 5" ), Cells[0]->GetExposure(), 3 );
        TestEqual( TEXT( "The cell after a cut before the first cell keeps its 10 frames" ), Cells[1]->GetExposure(), 10 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutCreateOutsideTimelineSectionAddsNoCellTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.CreateAnimationCutOutsideTheTimelineSectionAddsNoCell", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutCreateOutsideTimelineSectionAddsNoCellTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutShot TestShot;
    if( !TestTrue( TEXT( "The shot of the test is built" ), TestShot.IsBuilt() ) )
    {
        return true;
    }

    // The timeline section of the animation covers the shot: [0, 48)
    ShotSequenceTools::CreateAnimationCut( TestShot.GetSequencer(), FrameToTick( 60 ), TestShot.AnimationBinding );

    const TArray<UOdysseyLayerCell*>& Cells = TestShot.Layer->GetCells();
    if( TestEqual( TEXT( "The layer still has 1 cell after a cut outside the timeline section of its animation" ), Cells.Num(), 1 ) )
    {
        TestEqual( TEXT( "The cell keeps its 10 frames after a cut outside the timeline section of its animation" ), Cells[0]->GetExposure(), 10 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutCreateSplitsTheCellOfEachLayerTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.CreateAnimationCutSplitsTheCellOfEachLayer", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutCreateSplitsTheCellOfEachLayerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The second layer has one cell of 6 frames: [0, 5]
    FTestAnimationCutShot TestShot( 6 );
    if( !TestTrue( TEXT( "The shot of the test is built" ), TestShot.IsBuilt() ) || !TestNotNull( TEXT( "The second layer of the animation is created" ), TestShot.SecondLayer ) )
    {
        return true;
    }

    // The frame 4 is inside the cell of each layer
    ShotSequenceTools::CreateAnimationCut( TestShot.GetSequencer(), FrameToTick( 4 ), TestShot.AnimationBinding );

    const TArray<UOdysseyLayerCell*>& Cells = TestShot.Layer->GetCells();
    if( TestEqual( TEXT( "The first layer has 2 cells once its cell of 10 frames is cut" ), Cells.Num(), 2 ) )
    {
        TestEqual( TEXT( "The cell of the first layer before a cut on the frame 4 lasts 4 frames" ), Cells[0]->GetExposure(), 4 );
        TestEqual( TEXT( "The cell of the first layer after a cut on the frame 4 lasts the 6 frames left" ), Cells[1]->GetExposure(), 6 );
    }
    const TArray<UOdysseyLayerCell*>& SecondLayerCells = TestShot.SecondLayer->GetCells();
    if( TestEqual( TEXT( "The second layer has 2 cells once its cell of 6 frames is cut" ), SecondLayerCells.Num(), 2 ) )
    {
        TestEqual( TEXT( "The cell of the second layer before a cut on the frame 4 lasts 4 frames" ), SecondLayerCells[0]->GetExposure(), 4 );
        TestEqual( TEXT( "The cell of the second layer after a cut on the frame 4 lasts the 2 frames left" ), SecondLayerCells[1]->GetExposure(), 2 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutShotHasPreviousIsTrueAfterACutTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.ShotHasPreviousAnimationCutIsTrueAfterCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutShotHasPreviousIsTrueAfterACutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutShot TestShot;
    if( !TestTrue( TEXT( "The shot of the test is built" ), TestShot.IsBuilt() ) )
    {
        return true;
    }

    // The cuts are on the frames 0 and 10
    TestTrue( TEXT( "The frame 1 has a previous animation cut: the one on the frame 0" ), ShotSequenceTools::HasPreviousAnimationCut( TestShot.GetSequencer(), FrameToTick( 1 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutShotHasPreviousIsFalseOnTheFirstCutTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.ShotHasPreviousAnimationCutIsFalseOnTheFirstCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutShotHasPreviousIsFalseOnTheFirstCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutShot TestShot;
    if( !TestTrue( TEXT( "The shot of the test is built" ), TestShot.IsBuilt() ) )
    {
        return true;
    }

    // The cuts are on the frames 0 and 10: the cut on the asked frame is not a previous one
    TestFalse( TEXT( "The frame 0, which holds the first animation cut, has no previous animation cut" ), ShotSequenceTools::HasPreviousAnimationCut( TestShot.GetSequencer(), FrameToTick( 0 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutShotHasNextIsTrueBeforeACutTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.ShotHasNextAnimationCutIsTrueBeforeCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutShotHasNextIsTrueBeforeACutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutShot TestShot;
    if( !TestTrue( TEXT( "The shot of the test is built" ), TestShot.IsBuilt() ) )
    {
        return true;
    }

    // The cuts are on the frames 0 and 10
    TestTrue( TEXT( "The frame 9 has a next animation cut: the one on the frame 10" ), ShotSequenceTools::HasNextAnimationCut( TestShot.GetSequencer(), FrameToTick( 9 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutShotHasNextIsFalseOnTheLastCutTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.ShotHasNextAnimationCutIsFalseOnTheLastCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutShotHasNextIsFalseOnTheLastCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutShot TestShot;
    if( !TestTrue( TEXT( "The shot of the test is built" ), TestShot.IsBuilt() ) )
    {
        return true;
    }

    // The cuts are on the frames 0 and 10: the cut on the asked frame is not a next one
    TestFalse( TEXT( "The frame 10, which holds the last animation cut, has no next animation cut" ), ShotSequenceTools::HasNextAnimationCut( TestShot.GetSequencer(), FrameToTick( 10 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardCanCreateInSectionOfShotTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardCanCreateAnimationCutInsideSectionPlayingShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardCanCreateInSectionOfShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardHierarchy Boards;
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Boards.IsBuilt() ) )
    {
        return true;
    }

    // The section of the shot is [24, 48)
    TestTrue( TEXT( "An animation cut can be created on a frame inside a section playing a shot" ), BoardSequenceTools::CanCreateAnimationCut( Boards.GetSequencer(), *Boards.ShotSection, FrameToTick( 30 ), FGuid() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardCannotCreateOutsideSectionTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardCanCreateAnimationCutIsFalseOutsideTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardCannotCreateOutsideSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardHierarchy Boards;
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Boards.IsBuilt() ) )
    {
        return true;
    }

    // The section of the shot is [24, 48): the frame 48 is the first one after it
    TestFalse( TEXT( "No animation cut can be created on the first frame after the section playing the shot" ), BoardSequenceTools::CanCreateAnimationCut( Boards.GetSequencer(), *Boards.ShotSection, FrameToTick( 48 ), FGuid() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardCannotCreateInSectionOfBoardTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardCanCreateAnimationCutIsFalseForSectionPlayingBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardCannotCreateInSectionOfBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardHierarchy Boards;
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Boards.IsBuilt() ) )
    {
        return true;
    }

    // The section of the nested board is [0, 24)
    TestFalse( TEXT( "No animation cut can be created on a frame inside a section playing a board" ), BoardSequenceTools::CanCreateAnimationCut( Boards.GetSequencer(), *Boards.NestedBoardSection, FrameToTick( 10 ), FGuid() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardCannotCreateInSectionOfAnotherBoardTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardCanCreateAnimationCutIsFalseForSectionOfAnotherBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardCannotCreateInSectionOfAnotherBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardHierarchy Boards;
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Boards.IsBuilt() ) )
    {
        return true;
    }

    // The section [0, 24) plays a shot, but it belongs to the nested board, and the focused sequence is the root board
    TestFalse( TEXT( "No animation cut can be created in a section which does not belong to the focused board" ), BoardSequenceTools::CanCreateAnimationCut( Boards.GetSequencer(), *Boards.NestedShotSection, FrameToTick( 10 ), FGuid() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardCanCreateOnFrameOfShotTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardCanCreateAnimationCutOnFramePlayingShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardCanCreateOnFrameOfShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardHierarchy Boards;
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Boards.IsBuilt() ) )
    {
        return true;
    }

    // The frame 30 is in the section of the shot: [24, 48)
    TestTrue( TEXT( "An animation cut can be created on a frame of the focused board which plays a shot" ), BoardSequenceTools::CanCreateAnimationCut( Boards.GetSequencer(), FrameToTick( 30 ), FGuid() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardCannotCreateOnFrameOfBoardTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardCanCreateAnimationCutIsFalseOnFramePlayingBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardCannotCreateOnFrameOfBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardHierarchy Boards;
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Boards.IsBuilt() ) )
    {
        return true;
    }

    // The frame 10 is in the section of the nested board: [0, 24)
    TestFalse( TEXT( "No animation cut can be created on a frame of the focused board which plays a board" ), BoardSequenceTools::CanCreateAnimationCut( Boards.GetSequencer(), FrameToTick( 10 ), FGuid() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardCannotCreateOnFrameWithoutSectionTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardCanCreateAnimationCutIsFalseOnFrameWithoutSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardCannotCreateOnFrameWithoutSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardHierarchy Boards;
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Boards.IsBuilt() ) )
    {
        return true;
    }

    // The sections of the root board end on the frame 48
    TestFalse( TEXT( "No animation cut can be created on a frame of the focused board which plays nothing" ), BoardSequenceTools::CanCreateAnimationCut( Boards.GetSequencer(), FrameToTick( 60 ), FGuid() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardCreateInsideCellSplitsTheCellTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardCreateAnimationCutInsideCellSplitsTheCellAtTheFrameOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardCreateInsideCellSplitsTheCellTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutBoard TestBoard;
    if( !TestTrue( TEXT( "The board of the test is built" ), TestBoard.IsBuilt() ) )
    {
        return true;
    }

    // The frame 28 of the board is the frame 4 of the shot, whose section starts at the frame 24: inside the cell [0, 9]
    BoardSequenceTools::CreateAnimationCut( TestBoard.GetSequencer(), *TestBoard.ShotSection, FrameToTick( 28 ), TestBoard.AnimationBinding );
    // The focused board is notified again, now that the animation holds 2 cells
    TestBoard.TestSequencer->Refresh();

    const TArray<UOdysseyLayerCell*>& Cells = TestBoard.Layer->GetCells();
    if( TestEqual( TEXT( "The layer has 2 cells once its cell of 10 frames is cut from the board" ), Cells.Num(), 2 ) )
    {
        TestEqual( TEXT( "The cell before a cut on the frame 28 of the board lasts the 4 frames of the shot before the cut" ), Cells[0]->GetExposure(), 4 );
        TestEqual( TEXT( "The cell after a cut on the frame 28 of the board lasts the 6 frames left" ), Cells[1]->GetExposure(), 6 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardHasNextIsTrueBeforeACutTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardHasNextAnimationCutIsTrueBeforeCutOfTheShotUnderTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardHasNextIsTrueBeforeACutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutBoard TestBoard;
    if( !TestTrue( TEXT( "The board of the test is built" ), TestBoard.IsBuilt() ) )
    {
        return true;
    }

    // The cuts are on the frames 0 and 10 of the shot: the frame 30 of the board is the frame 6 of the shot
    TestTrue( TEXT( "The frame 30 of the board has a next animation cut: the one on the frame 10 of the shot" ), BoardSequenceTools::HasNextAnimationCut( TestBoard.GetSequencer(), FrameToTick( 30 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardGotoNextMovesTheTimeToTheCutTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardGotoNextAnimationCutMovesTheTimeToTheFrameOfTheBoardPlayingTheCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardGotoNextMovesTheTimeToTheCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutBoard TestBoard;
    if( !TestTrue( TEXT( "The board of the test is built" ), TestBoard.IsBuilt() ) )
    {
        return true;
    }

    // The frame 30 of the board is the frame 6 of the shot: the next cut is on the frame 10 of the shot
    BoardSequenceTools::GotoNextAnimationCut( TestBoard.GetSequencer(), FrameToTick( 30 ) );

    // The frame 10 of the shot is played by the frame 24 + 10 = 34 of the board: 34000 ticks
    TestEqual( TEXT( "The time goes to the frame 34 of the board, which plays the next cut of the shot, in ticks" ), TestBoard.GetSequencer()->GetGlobalTime().Time.GetFrame().Value, 34000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardCreateOnFrameOfBoardSplitsTheCellTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardCreateAnimationCutOnFrameOfTheBoardSplitsTheCellAtTheFrameOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardCreateOnFrameOfBoardSplitsTheCellTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutBoard TestBoard;
    if( !TestTrue( TEXT( "The board of the test is built" ), TestBoard.IsBuilt() ) )
    {
        return true;
    }

    // No section is given: the frame 28 of the board is played by the section of the shot, which starts at the frame 24.
    // It is the frame 4 of the shot, inside the cell [0, 9]
    BoardSequenceTools::CreateAnimationCut( TestBoard.GetSequencer(), FrameToTick( 28 ), TestBoard.AnimationBinding );
    // The focused board is notified again, now that the animation holds 2 cells
    TestBoard.TestSequencer->Refresh();

    const TArray<UOdysseyLayerCell*>& Cells = TestBoard.Layer->GetCells();
    if( TestEqual( TEXT( "The layer has 2 cells once its cell of 10 frames is cut on a frame of the board" ), Cells.Num(), 2 ) )
    {
        TestEqual( TEXT( "The cell before a cut on the frame 28 of the board, given without section, lasts the 4 frames of the shot before the cut" ), Cells[0]->GetExposure(), 4 );
        TestEqual( TEXT( "The cell after a cut on the frame 28 of the board, given without section, lasts the 6 frames left" ), Cells[1]->GetExposure(), 6 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardHasPreviousIsTrueAfterACutTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardHasPreviousAnimationCutIsTrueAfterCutOfTheShotUnderTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardHasPreviousIsTrueAfterACutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutBoard TestBoard;
    if( !TestTrue( TEXT( "The board of the test is built" ), TestBoard.IsBuilt() ) )
    {
        return true;
    }

    // The cuts are on the frames 0 and 10 of the shot: the frame 25 of the board is the frame 1 of the shot
    TestTrue( TEXT( "The frame 25 of the board has a previous animation cut: the one on the frame 0 of the shot" ), BoardSequenceTools::HasPreviousAnimationCut( TestBoard.GetSequencer(), FrameToTick( 25 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardHasPreviousIsFalseOnTheFirstCutTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardHasPreviousAnimationCutIsFalseOnTheFirstCutOfTheShotUnderTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardHasPreviousIsFalseOnTheFirstCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutBoard TestBoard;
    if( !TestTrue( TEXT( "The board of the test is built" ), TestBoard.IsBuilt() ) )
    {
        return true;
    }

    // The cuts are on the frames 0 and 10 of the shot: the frame 24 of the board is the frame 0 of the shot, which holds the first cut.
    // Compared without conversion, the frame 24 would be after both cuts
    TestFalse( TEXT( "The frame 24 of the board, which plays the first animation cut of the shot, has no previous animation cut" ), BoardSequenceTools::HasPreviousAnimationCut( TestBoard.GetSequencer(), FrameToTick( 24 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardHasPreviousIsFalseInShotWithoutAnimationTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardHasPreviousAnimationCutIsFalseOnFramePlayingShotWithoutAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardHasPreviousIsFalseInShotWithoutAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutBoard TestBoard;
    if( !TestTrue( TEXT( "The board of the test is built" ), TestBoard.IsBuilt() ) )
    {
        return true;
    }

    // The frame 5 of the board is played by the first shot [0, 24), which has no animation: the cuts on the frames 0 and 10 belong to the second shot
    TestFalse( TEXT( "A frame of the board playing a shot without animation has no previous animation cut, even after the frame of a cut of another shot" ), BoardSequenceTools::HasPreviousAnimationCut( TestBoard.GetSequencer(), FrameToTick( 5 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardHasNextIsFalseOnTheLastCutTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardHasNextAnimationCutIsFalseOnTheLastCutOfTheShotUnderTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardHasNextIsFalseOnTheLastCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutBoard TestBoard;
    if( !TestTrue( TEXT( "The board of the test is built" ), TestBoard.IsBuilt() ) )
    {
        return true;
    }

    // The cuts are on the frames 0 and 10 of the shot: the frame 34 of the board is the frame 10 of the shot, which holds the last cut
    TestFalse( TEXT( "The frame 34 of the board, which plays the last animation cut of the shot, has no next animation cut" ), BoardSequenceTools::HasNextAnimationCut( TestBoard.GetSequencer(), FrameToTick( 34 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardHasNextIsFalseInShotWithoutAnimationTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardHasNextAnimationCutIsFalseOnFramePlayingShotWithoutAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardHasNextIsFalseInShotWithoutAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutBoard TestBoard;
    if( !TestTrue( TEXT( "The board of the test is built" ), TestBoard.IsBuilt() ) )
    {
        return true;
    }

    // The frame 5 of the board is played by the first shot [0, 24), which has no animation: the cuts on the frames 0 and 10 belong to the second shot
    TestFalse( TEXT( "A frame of the board playing a shot without animation has no next animation cut, even before the frame of a cut of another shot" ), BoardSequenceTools::HasNextAnimationCut( TestBoard.GetSequencer(), FrameToTick( 5 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardGotoPreviousMovesTheTimeToTheCutTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardGotoPreviousAnimationCutMovesTheTimeToTheFrameOfTheBoardPlayingTheCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardGotoPreviousMovesTheTimeToTheCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutBoard TestBoard;
    if( !TestTrue( TEXT( "The board of the test is built" ), TestBoard.IsBuilt() ) )
    {
        return true;
    }

    // The frame 40 of the board is the frame 16 of the shot: the previous cut is on the frame 10 of the shot
    BoardSequenceTools::GotoPreviousAnimationCut( TestBoard.GetSequencer(), FrameToTick( 40 ) );

    // The frame 10 of the shot is played by the frame 24 + 10 = 34 of the board: 34000 ticks
    TestEqual( TEXT( "The time goes to the frame 34 of the board, which plays the previous cut of the shot, in ticks" ), TestBoard.GetSequencer()->GetGlobalTime().Time.GetFrame().Value, 34000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardGotoPreviousOnTheFirstCutKeepsTheTimeTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardGotoPreviousAnimationCutOnTheFirstCutOfTheShotKeepsTheTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardGotoPreviousOnTheFirstCutKeepsTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutBoard TestBoard;
    if( !TestTrue( TEXT( "The board of the test is built" ), TestBoard.IsBuilt() ) )
    {
        return true;
    }
    // The time is not on the asked frame: a cut on the asked frame taken as the previous one would move the time to the frame 24 of the board
    TestBoard.TestSequencer->GoToFrame( 30 );
    ISequencer* Sequencer = TestBoard.GetSequencer();
    if( !TestEqual( TEXT( "The time is on the frame 30 of the board before the tool, in ticks" ), Sequencer->GetGlobalTime().Time.GetFrame().Value, 30000 ) )
    {
        return true;
    }

    // The frame 24 of the board is the frame 0 of the shot, which holds the first cut: there is no previous cut.
    // Compared without conversion, the frame 24 would be after the cut on the frame 10 of the shot, played by the frame 34 of the board
    BoardSequenceTools::GotoPreviousAnimationCut( Sequencer, FrameToTick( 24 ) );

    TestEqual( TEXT( "The time stays on the frame 30 of the board when the shot has no previous animation cut, in ticks" ), Sequencer->GetGlobalTime().Time.GetFrame().Value, 30000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutBoardGotoNextOnTheLastCutKeepsTheTimeTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardGotoNextAnimationCutOnTheLastCutOfTheShotKeepsTheTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutBoardGotoNextOnTheLastCutKeepsTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutBoard TestBoard;
    if( !TestTrue( TEXT( "The board of the test is built" ), TestBoard.IsBuilt() ) )
    {
        return true;
    }
    ISequencer* Sequencer = TestBoard.GetSequencer();
    if( !TestEqual( TEXT( "The time is on the frame 24 of the board before the tool, in ticks" ), Sequencer->GetGlobalTime().Time.GetFrame().Value, 24000 ) )
    {
        return true;
    }

    // The frame 34 of the board is the frame 10 of the shot, which holds the last cut: there is no next cut.
    // The time is not on the asked frame: a cut on the asked frame taken as the next one would move the time to the frame 34 of the board
    BoardSequenceTools::GotoNextAnimationCut( Sequencer, FrameToTick( 34 ) );

    TestEqual( TEXT( "The time stays on the frame 24 of the board when the shot has no next animation cut, in ticks" ), Sequencer->GetGlobalTime().Time.GetFrame().Value, 24000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutShotUnderBoardGotoNextMovesTheTimeToTheCutTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.ShotGotoNextAnimationCutInShotFocusedUnderBoardMovesTheTimeToTheFrameOfTheBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutShotUnderBoardGotoNextMovesTheTimeToTheCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutBoard TestBoard;
    if( !TestTrue( TEXT( "The board of the test is built" ), TestBoard.IsBuilt() ) )
    {
        return true;
    }
    if( !TestTrue( TEXT( "The shot is the focused sequence once its section is focused" ), TestBoard.TestSequencer->Focus( *TestBoard.ShotSection ) ) )
    {
        return true;
    }

    // The frame is now the one of the focused shot: the next cut after its frame 6 is on its frame 10
    ShotSequenceTools::GotoNextAnimationCut( TestBoard.GetSequencer(), FrameToTick( 6 ) );

    // The global time is the one of the root board: the frame 10 of the shot is played by the frame 24 + 10 = 34 of the board, 34000 ticks
    TestEqual( TEXT( "The global time goes to the frame 34 of the board, which plays the next cut of the focused shot, in ticks" ), TestBoard.GetSequencer()->GetGlobalTime().Time.GetFrame().Value, 34000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutShotUnderBoardGotoPreviousMovesTheTimeToTheCutTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.ShotGotoPreviousAnimationCutInShotFocusedUnderBoardMovesTheTimeToTheFrameOfTheBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutShotUnderBoardGotoPreviousMovesTheTimeToTheCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestAnimationCutBoard TestBoard;
    if( !TestTrue( TEXT( "The board of the test is built" ), TestBoard.IsBuilt() ) )
    {
        return true;
    }
    if( !TestTrue( TEXT( "The shot is the focused sequence once its section is focused" ), TestBoard.TestSequencer->Focus( *TestBoard.ShotSection ) ) )
    {
        return true;
    }

    // The frame is now the one of the focused shot: the previous cut before its frame 16 is on its frame 10
    ShotSequenceTools::GotoPreviousAnimationCut( TestBoard.GetSequencer(), FrameToTick( 16 ) );

    // The global time is the one of the root board: the frame 10 of the shot is played by the frame 24 + 10 = 34 of the board, 34000 ticks
    TestEqual( TEXT( "The global time goes to the frame 34 of the board, which plays the previous cut of the focused shot, in ticks" ), TestBoard.GetSequencer()->GetGlobalTime().Time.GetFrame().Value, 34000 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
