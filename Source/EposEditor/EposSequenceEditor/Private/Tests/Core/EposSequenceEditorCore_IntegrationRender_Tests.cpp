// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Integration tests of the scenario "render a storyboard": the user asks for the movie of the opened storyboard, and the render creates
// the transient level sequence the movie render queue plays (EposSequenceRenderHelpers::CreateLevelSequenceTransient), without any movie render.
//
// Modules crossed: EposSequenceEditor (render helper), EposSequence (boards and shots, their playback range), EposTracks (board track and
// board sections playing the boards and the shots) and the engine (cinematic shot section of the level sequence, compilation of the hierarchy
// of the played sequences, which is what the player of the level sequence evaluates: UMovieSceneCompiledDataManager::CompileHierarchy).
//
// Link guarded:
// - time: the range the render gives to its section and the ranges of the board sections put each shot at its frames of the storyboard.
//
// Tests of the kind Core: the sequences are in memory (FTestBoardHierarchy), no transaction is opened and nothing is written on disk.

#include "Compilation/MovieSceneCompiledDataManager.h"
#include "Containers/Array.h"
#include "Containers/Map.h"
#include "Containers/UnrealString.h"
#include "Evaluation/MovieSceneSequenceHierarchy.h"
#include "Evaluation/MovieSceneSequenceTransform.h"
#include "LevelSequence.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameTime.h"
#include "MovieSceneFwd.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"

#include "Board/BoardSequence.h"
#include "EposMovieSceneSequence.h"
#include "Render/EposSequenceRenderHelpers.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-055: two Sequencers opened on boards at the same time (so no Sequencer is opened on the level sequence of the render);
// - EPOS-BUG-115, EPOS-BUG-461: a cinematic shot section which is not created;
// - EPOS-BUG-116: the job of the render queue found again by the name of the transient level sequence;
// - EPOS-BUG-454, EPOS-BUG-459: the sequence which keeps the transient level sequence alive, and never forgets it;
// - EPOS-BUG-455, EPOS-BUG-460: a sequence without playback range;
// - EPOS-BUG-456, EPOS-BUG-462: sequences of different rates.
// Not tested either:
// - the camera shown by each shot while the level sequence is played: it needs a player of the level sequence (a second Sequencer, or the player
//   of the movie render queue in a game world), and nothing is rendered (the tests run with -nullrhi);
// - the render options dialog and the job of the render queue (FEposSequencePipelineRenderer::RenderMovie): a modal window is on the path.

// Every frame below is a displayed frame of the storyboard, 1000 ticks each.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * The transient level sequence the render creates to play a storyboard, destroyed on destruction.
 *
 * On destruction, the storyboard forgets the level sequence, which the next garbage collection frees.
 *
 * How to use it: declare it after the fixture of the storyboard (FTestBoardHierarchy), so that it is destroyed first.
 */
struct FTestIntegrationRenderCoreLevelSequence
{
    /** @param InStoryboard The root board given to EposSequenceRenderHelpers::CreateLevelSequenceTransient(), like the render of the opened storyboard does. */
    explicit FTestIntegrationRenderCoreLevelSequence( UEposMovieSceneSequence* InStoryboard )
        : Storyboard( InStoryboard )
        , LevelSequence( EposSequenceRenderHelpers::CreateLevelSequenceTransient( TArray<UEposMovieSceneSequence*>{ InStoryboard } ) )
    {
    }

    ~FTestIntegrationRenderCoreLevelSequence()
    {
        Storyboard->mLevelSequenceRender = nullptr;

        if( LevelSequence )
        {
            LevelSequence->MarkAsGarbage();
        }
    }

    FTestIntegrationRenderCoreLevelSequence( const FTestIntegrationRenderCoreLevelSequence& ) = delete;
    FTestIntegrationRenderCoreLevelSequence& operator=( const FTestIntegrationRenderCoreLevelSequence& ) = delete;

    /** The root board given to the render helper. */
    UEposMovieSceneSequence* Storyboard;

    /** The level sequence created by the render helper, or null if it created none. */
    ULevelSequence* LevelSequence;
};

/**
 * Return what the compiled hierarchy of a level sequence knows of a sequence it plays, at any depth, or null if the level sequence does not play it.
 *
 * @param Hierarchy The hierarchy compiled from the level sequence.
 * @param Sequence  The board or shot to look for: it must be played once only.
 */
static const FMovieSceneSubSequenceData*
FindIntegrationRenderCoreSubData( const FMovieSceneSequenceHierarchy& Hierarchy, const UMovieSceneSequence* Sequence )
{
    const TMap<FMovieSceneSequenceID, FMovieSceneSubSequenceData>& AllSubData = Hierarchy.AllSubSequenceData();
    for( const TPair<FMovieSceneSequenceID, FMovieSceneSubSequenceData>& SubData : AllSubData )
    {
        if( SubData.Value.GetSequence() == Sequence )
        {
            return &SubData.Value;
        }
    }

    return nullptr;
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Time
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationRenderLevelSequencePlaysAShotAtItsFramesOfTheStoryboardTest, "Odyssey.Epos.Integration.Render.LevelSequencePlaysAShotAtItsFramesOfTheStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationRenderLevelSequencePlaysAShotAtItsFramesOfTheStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // Root board: [0, 24) Boards[1], [24, 48) SideShot; Boards[1]: [0, 24) LeafShot
    FTestBoardHierarchy Storyboard( 2 );
    if( !Storyboard.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The storyboard of the test is not built (%s): the test cannot run" ), *Storyboard.GetBuildFailure() ) );
        return true;
    }

    FTestIntegrationRenderCoreLevelSequence Render( Storyboard.GetRootBoard() );
    if( !Render.LevelSequence )
    {
        AddError( TEXT( "The render created no level sequence for the storyboard: the test cannot run" ) );
        return true;
    }

    // What the player of the level sequence evaluates
    FMovieSceneSequenceHierarchy Hierarchy;
    UMovieSceneCompiledDataManager::CompileHierarchy( Render.LevelSequence, &Hierarchy, EMovieSceneServerClientMask::All );

    const FMovieSceneSubSequenceData* SideShotData = FindIntegrationRenderCoreSubData( Hierarchy, Storyboard.SideShot );
    if( TestNotNull( TEXT( "The level sequence plays the shot played by the root board of the storyboard" ), SideShotData ) )
    {
        // The storyboard shows the shot from its frame 24: the frame 30 of the movie is the frame 30 - 24 = 6 of the shot
        const FFrameTime ShotTime = SideShotData->RootToSequenceTransform.TransformTime( FFrameTime( FrameToTick( 30 ) ) );

        TestEqual( TEXT( "The frame 30 of the level sequence plays the tick 6000 of the shot the storyboard shows from its frame 24" ), ShotTime.RoundToFrame().Value, 6000 );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
