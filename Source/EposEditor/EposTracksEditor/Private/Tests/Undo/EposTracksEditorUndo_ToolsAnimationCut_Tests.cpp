// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo of the animation cut created by ShotSequenceTools::CreateAnimationCut (Tools/EposSequenceTools.h, EposSequenceTools_AnimationCut.cpp).
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-144: a cut on an animation layer without cell;
// - EPOS-BUG-148: the overloads of BoardSequenceTools::CreateAnimationCut taking a time instead of a section, on a nested board;
// - EPOS-BUG-193 (fixed by the commit cb63ab42c, now tested in EposTracksEditorCore_BoardSequenceHelpers_Tests.cpp): a Sequencer opened on a board whose shot holds a timeline section without animation.
//
// Not tested:
// - the undo of a cut created under a board (BoardSequenceTools::CreateAnimationCut): the cut is created on a root shot only. The board tool opens
//   no transaction of its own: it converts the frame, then calls the tool of the shot, whose transaction is the one tested here. The conversion is
//   tested in EposTracksEditorCore_ToolsAnimationCut_Tests.cpp (FTestAnimationCutBoard, possible since the commit 2c604d41d, EPOS-BUG-343).

#include "Editor.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "MovieSceneSequenceID.h"

#include "EposSequenceHelpers.h"
#include "OdysseyAnimation.h"
#include "OdysseyLayer.h"
#include "OdysseyLayerCell.h"
#include "OdysseyLayerStack.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tests/EposTracksEditorUndoTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutUndoOfCutInsideCellRestoresTheCellTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.Undo.UndoOfCutInsideCellRestoresTheCell", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutUndoOfCutInsideCellRestoresTheCellTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // Declared before the shot: the transactions are forgotten before the shot is built, and after it is destroyed
    FTestTransactions Transactions;
    FTestAnimationCutShot TestShot;
    if( !TestTrue( TEXT( "The shot of the test is built" ), TestShot.IsBuilt() ) )
    {
        return true;
    }
    // The frame 4 is inside the cell [0, 9]: the cut splits it into 2 cells
    ShotSequenceTools::CreateAnimationCut( TestShot.GetSequencer(), FrameToTick( 4 ), TestShot.AnimationBinding );
    if( !TestEqual( TEXT( "The layer has 2 cells once its cell is cut" ), TestShot.Layer->GetCells().Num(), 2 ) )
    {
        return true;
    }

    TestTrue( TEXT( "The creation of the animation cut is undone" ), GEditor->UndoTransaction() );

    const TArray<UOdysseyLayerCell*>& Cells = TestShot.Layer->GetCells();
    if( TestEqual( TEXT( "The layer has 1 cell again once the cut is undone" ), Cells.Num(), 1 ) )
    {
        TestEqual( TEXT( "The cell lasts its 10 frames again once the cut is undone" ), Cells[0]->GetExposure(), 10 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutRedoOfCutInsideCellSplitsTheCellAgainTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.Undo.RedoOfCutInsideCellSplitsTheCellAgain", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutRedoOfCutInsideCellSplitsTheCellAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // Declared before the shot: the transactions are forgotten before the shot is built, and after it is destroyed
    FTestTransactions Transactions;
    FTestAnimationCutShot TestShot;
    if( !TestTrue( TEXT( "The shot of the test is built" ), TestShot.IsBuilt() ) )
    {
        return true;
    }
    // The frame 4 is inside the cell [0, 9]: the cut splits it into 2 cells
    ShotSequenceTools::CreateAnimationCut( TestShot.GetSequencer(), FrameToTick( 4 ), TestShot.AnimationBinding );
    GEditor->UndoTransaction();
    if( !TestEqual( TEXT( "The layer has 1 cell once the cut is undone" ), TestShot.Layer->GetCells().Num(), 1 ) )
    {
        return true;
    }

    TestTrue( TEXT( "The creation of the animation cut is redone" ), GEditor->RedoTransaction() );

    const TArray<UOdysseyLayerCell*>& Cells = TestShot.Layer->GetCells();
    if( TestEqual( TEXT( "The layer has 2 cells again once the cut is redone" ), Cells.Num(), 2 ) )
    {
        TestEqual( TEXT( "The cell before the cut lasts 4 frames once the cut is redone" ), Cells[0]->GetExposure(), 4 );
        TestEqual( TEXT( "The cell after the cut lasts 6 frames once the cut is redone" ), Cells[1]->GetExposure(), 6 );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
