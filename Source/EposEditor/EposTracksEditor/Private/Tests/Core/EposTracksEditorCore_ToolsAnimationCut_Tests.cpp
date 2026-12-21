// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the animation cut tools of BoardSequenceTools and ShotSequenceTools (Tools/EposSequenceTools.h, EposSequenceTools_AnimationCut.cpp).
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-139: ShotSequenceTools::GotoPreviousAnimationCut / GotoNextAnimationCut with a shot opened as root sequence;
// - EPOS-BUG-144: a cut on an animation layer without cell;
// - EPOS-BUG-148: the overloads of BoardSequenceTools::CreateAnimationCut taking a time instead of a section, on a nested board;
// - EPOS-BUG-193: a Sequencer opened on a board whose shot holds a timeline section without animation;
// - EPOS-BUG-216: the cut times of two animations cut on the same frame.
//
// Not tested either:
// - under a board, an animation holding a cell (a cut is a key of its timeline): the thumbnail of the key cannot be built without rendering,
//   and the editor crashes (see FTestSpawningSequencer). So the cuts are created and searched on a root shot only,
//   and BoardSequenceTools::CreateAnimationCut, HasPreviousAnimationCut, HasNextAnimationCut, GotoPreviousAnimationCut and GotoNextAnimationCut are left out;
// - ShotSequenceTools::CanCreateAnimationCut: it always answers true.

#include "Evaluation/MovieSceneEvaluationTemplateInstance.h"
#include "Evaluation/MovieSceneSequenceHierarchy.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "MovieSceneSequenceID.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/UniquePtr.h"

#include "ArrangeSectionsType.h"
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

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * A root shot of 48 frames played by a Sequencer, holding a camera and one animation actor created by ShotSequenceTools::CreateCameraWithAnimation.
 *
 * The animation runs at 24 frames per second, like the shot: the frame N of the animation is the frame N of the shot.
 * Its timeline section covers the whole shot: [0, 48).
 *
 *   Layer:       one cell of 10 frames: [0, 9]
 *   SecondLayer: only when asked, one cell of the given exposure, starting at the frame 0
 *
 * So the animation has a cut on the frame 0 (start of the cell of Layer) and on the frame 10 (end of the cell of Layer).
 * The cells are set before the animation is given to the tool: the timeline section then starts at the first frame of the animation without offset.
 */
struct FTestToolsAnimationCutCoreShot
{
    /**
     * @param SecondLayerExposure   The exposure of the cell of a second layer, or 0 to create only one layer.
     */
    explicit FTestToolsAnimationCutCoreShot( int32 SecondLayerExposure = 0 )
    {
        Animation = Animations.Create();
        if( !Animation )
        {
            // Without animation, the tool would create an animation asset
            return;
        }

        UOdysseyLayerStack* LayerStack = Animation->GetLayerStack();
        Layer = LayerStack->GetCurrentLayer();
        if( !Layer || Layer->GetCells().Num() != 1 )
        {
            return;
        }
        Layer->GetCells()[0]->SetExposure( 10 );

        if( SecondLayerExposure > 0 )
        {
            SecondLayer = LayerStack->AddLayer( UOdysseyAnimationLayerImageRaster::StaticClass() );
            UOdysseyLayerCell* SecondLayerCell = SecondLayer ? SecondLayer->AddCell( SecondLayer->GetDefaultCellClass() ) : nullptr;
            if( !SecondLayerCell )
            {
                return;
            }
            SecondLayerCell->SetExposure( SecondLayerExposure );
        }

        Shot = Sequences.CreateShot();
        Shot->Resize( FramesToTicks( 48 ) );

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Shot );

        FCameraArgs CameraArgs;
        CameraArgs.mSpawnable = true;
        FAnimationArgs AnimationArgs;
        AnimationArgs.mAnimation = Animation;
        AnimationArgs.mSpawnable = true;
        ShotSequenceTools::CreateCameraWithAnimation( TestSequencer->Sequencer.Get(), CameraArgs, AnimationArgs );

        const TArray<FGuid> AnimationBindings = ShotSequenceHelpers::GetAnimationBindings( TestSequencer->GetPlayer(), Shot, MovieSceneSequenceID::Root );
        if( AnimationBindings.Num() == 1 )
        {
            AnimationBinding = AnimationBindings[0];
        }
    }

    FTestToolsAnimationCutCoreShot( const FTestToolsAnimationCutCoreShot& ) = delete;
    FTestToolsAnimationCutCoreShot& operator=( const FTestToolsAnimationCutCoreShot& ) = delete;

    /** Return whether the shot has its animation binding, Layer its cell of 10 frames, and the timeline of the animation its cut on the frame 10. */
    bool IsBuilt() const
    {
        if( !TestSequencer.IsValid() || !AnimationBinding.IsValid() )
        {
            return false;
        }

        const TArray<UOdysseyLayerCell*>& Cells = Layer->GetCells();
        if( Cells.Num() != 1 || Cells[0]->GetExposure() != 10 )
        {
            return false;
        }

        // Without the cuts of the timeline section, the tools find nothing: a test expecting no change would pass without testing anything
        const TArray<FFrameNumber> CutTimes = ShotSequenceHelpers::GetAllAnimationCutTimes( TestSequencer->GetPlayer(), Shot, MovieSceneSequenceID::Root );

        return CutTimes.Contains( FrameToTick( 10 ) );
    }

    /** Return the Sequencer playing the shot, as the tools take it. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer->Sequencer.Get();
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSequences Sequences;
    FTestAnimations Animations;
    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;

    UOdysseyAnimation* Animation = nullptr;
    UOdysseyLayer* Layer = nullptr;
    UOdysseyLayer* SecondLayer = nullptr;
    UShotSequence* Shot = nullptr;

    /** The binding of the animation actor of the shot, invalid if it is not created. */
    FGuid AnimationBinding;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

/**
 * A hierarchy of test sequences without any animation, played by a Sequencer opened on the root board:
 *
 *   RootBoard:   [0, 24) NestedBoard    [24, 48) Shot
 *   NestedBoard: [0, 24) NestedShot
 *
 * Every shot lasts 24 frames and is empty. No sequence is an asset: adding a section resizes no parent board.
 */
struct FTestToolsAnimationCutCoreBoards
{
    FTestToolsAnimationCutCoreBoards()
        : ArrangeSections( EArrangeSections::OnOneRow )
    {
        NestedShot = Sequences.CreateShot();
        NestedShot->Resize( FramesToTicks( 24 ) );
        Shot = Sequences.CreateShot();
        Shot->Resize( FramesToTicks( 24 ) );

        NestedBoard = Sequences.CreateBoard();
        NestedShotSection = FTestSequences::AddSection( NestedBoard, NestedShot, 0, 24 );

        RootBoard = Sequences.CreateBoard();
        NestedBoardSection = FTestSequences::AddSection( RootBoard, NestedBoard, 0, 24 );
        ShotSection = FTestSequences::AddSection( RootBoard, Shot, 24, 24 );

        BareSequencer = MakeUnique<FTestBareSequencer>( RootBoard );
        BareSequencer->Sequencer->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::MovieSceneStructureItemsChanged );
        BareSequencer->Sequencer->ForceEvaluate();
    }

    FTestToolsAnimationCutCoreBoards( const FTestToolsAnimationCutCoreBoards& ) = delete;
    FTestToolsAnimationCutCoreBoards& operator=( const FTestToolsAnimationCutCoreBoards& ) = delete;

    /** Return whether the sections are created and the hierarchy of the Sequencer is compiled with the sequences played by the root board. */
    bool IsBuilt() const
    {
        if( !NestedShotSection || !NestedBoardSection || !ShotSection )
        {
            return false;
        }

        // Without compiled hierarchy, the tools refuse everything: a test expecting a refusal would pass without testing anything
        const FMovieSceneSequenceHierarchy* CompiledHierarchy = BareSequencer->Sequencer->GetEvaluationTemplate().GetHierarchy();

        return CompiledHierarchy && CompiledHierarchy->FindSubData( NestedBoardSection->GetSequenceID() ) && CompiledHierarchy->FindSubData( ShotSection->GetSequenceID() );
    }

    /** Return the Sequencer playing the root board, as the tools take it. */
    ISequencer* GetSequencer() const
    {
        return BareSequencer->Sequencer.Get();
    }

    FTestArrangeSectionsSetting ArrangeSections;
    FTestSequences Sequences;

    UBoardSequence* RootBoard = nullptr;
    UBoardSequence* NestedBoard = nullptr;
    UShotSequence* Shot = nullptr;
    UShotSequence* NestedShot = nullptr;

    UMovieSceneSubSection* NestedBoardSection = nullptr;
    UMovieSceneSubSection* ShotSection = nullptr;
    UMovieSceneSubSection* NestedShotSection = nullptr;

    /** Declared last: the Sequencer is closed before the sequences are destroyed. */
    TUniquePtr<FTestBareSequencer> BareSequencer;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutCreateInsideCellSplitsTheCellTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.CreateAnimationCutInsideCellSplitsTheCellAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutCreateInsideCellSplitsTheCellTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCutCoreShot TestShot;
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

    FTestToolsAnimationCutCoreShot TestShot;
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

    FTestToolsAnimationCutCoreShot TestShot;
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

    FTestToolsAnimationCutCoreShot TestShot;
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

    FTestToolsAnimationCutCoreShot TestShot;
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
    FTestToolsAnimationCutCoreShot TestShot( 6 );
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

    FTestToolsAnimationCutCoreShot TestShot;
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

    FTestToolsAnimationCutCoreShot TestShot;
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

    FTestToolsAnimationCutCoreShot TestShot;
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

    FTestToolsAnimationCutCoreShot TestShot;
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

    FTestToolsAnimationCutCoreBoards Boards;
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

    FTestToolsAnimationCutCoreBoards Boards;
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

    FTestToolsAnimationCutCoreBoards Boards;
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

    FTestToolsAnimationCutCoreBoards Boards;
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

    FTestToolsAnimationCutCoreBoards Boards;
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

    FTestToolsAnimationCutCoreBoards Boards;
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

    FTestToolsAnimationCutCoreBoards Boards;
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Boards.IsBuilt() ) )
    {
        return true;
    }

    // The sections of the root board end on the frame 48
    TestFalse( TEXT( "No animation cut can be created on a frame of the focused board which plays nothing" ), BoardSequenceTools::CanCreateAnimationCut( Boards.GetSequencer(), FrameToTick( 60 ), FGuid() ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
