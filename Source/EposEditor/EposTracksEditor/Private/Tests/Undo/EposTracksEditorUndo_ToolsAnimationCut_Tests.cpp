// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo of the animation cut created by ShotSequenceTools::CreateAnimationCut (Tools/EposSequenceTools.h, EposSequenceTools_AnimationCut.cpp).
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-144: a cut on an animation layer without cell;
// - EPOS-BUG-148: the overloads of BoardSequenceTools::CreateAnimationCut taking a time instead of a section, on a nested board;
// - EPOS-BUG-193: a Sequencer opened on a board whose shot holds a timeline section without animation.
//
// Not tested either:
// - under a board, an animation holding a cell (a cut is a key of its timeline): the thumbnail of the key cannot be built without rendering,
//   and the editor crashes (see FTestSpawningSequencer). So the cut is created on a root shot only.

#include "Editor.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "MovieSceneSequenceID.h"
#include "Templates/UniquePtr.h"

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
 * Its timeline section covers the whole shot: [0, 48). Its layer holds one cell of 10 frames: [0, 9].
 * The cell is set before the animation is given to the tool: the timeline section then starts at the first frame of the animation without offset.
 *
 * The transactions of the editor are forgotten when the fixture is created and when it is destroyed.
 */
struct FTestToolsAnimationCutUndoShot
{
    FTestToolsAnimationCutUndoShot()
    {
        Animation = Animations.Create();
        if( !Animation )
        {
            // Without animation, the tool would create an animation asset
            return;
        }

        Layer = Animation->GetLayerStack()->GetCurrentLayer();
        if( !Layer || Layer->GetCells().Num() != 1 )
        {
            return;
        }
        Layer->GetCells()[0]->SetExposure( 10 );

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

    FTestToolsAnimationCutUndoShot( const FTestToolsAnimationCutUndoShot& ) = delete;
    FTestToolsAnimationCutUndoShot& operator=( const FTestToolsAnimationCutUndoShot& ) = delete;

    /** Return whether the shot has its animation binding, the layer its cell of 10 frames, and the timeline of the animation its cut on the frame 10. */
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

        // Without the cuts of the timeline section, the tool cuts nothing: the undo would have nothing to restore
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
    FTestTransactions Transactions;
    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;

    UOdysseyAnimation* Animation = nullptr;
    UOdysseyLayer* Layer = nullptr;
    UShotSequence* Shot = nullptr;

    /** The binding of the animation actor of the shot, invalid if it is not created. */
    FGuid AnimationBinding;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCutUndoOfCutInsideCellRestoresTheCellTest, "Odyssey.Epos.TracksEditor.ToolsAnimationCut.Undo.UndoOfCutInsideCellRestoresTheCell", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCutUndoOfCutInsideCellRestoresTheCellTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCutUndoShot TestShot;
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

    FTestToolsAnimationCutUndoShot TestShot;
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
