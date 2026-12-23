// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Integration tests of the scenario "render a storyboard": the user fills a storyboard with the tools, asks for its movie, and the render creates
// the transient level sequence the movie render queue plays (EposSequenceRenderHelpers::CreateLevelSequenceTransient), without any movie render.
//
// Modules crossed: EposSequenceEditor (render helper), EposTracksEditor (tools inserting the boards and the shots), EposSequence (boards and shots:
// playback range, displayed name), EposNamingConvention (formatters of the displayed names), EposTracks (board sections) and the engine (compilation
// of the hierarchy of the played sequences, which is what the player of the level sequence evaluates: UMovieSceneCompiledDataManager::CompileHierarchy).
//
// Links guarded:
// - time: the range the render gives to its section, the ranges the tools give to the board sections and the playback ranges they give to
//   the created sequences put a shot of the second board at its frames of the storyboard;
// - order: the render orders the sequences by the name the formatters of the naming convention give them, not by the name of their asset.
//
// Tests of the kind Assets: the tools create each board and shot as an asset, through the naming convention, next to the storyboard. They are created
// in the sandbox folder of the module (Saved/Automation/Tmp/EposSequenceEditorTests), emptied at the start and deleted at the end of each test.

#include "Compilation/MovieSceneCompiledDataManager.h"
#include "Containers/Array.h"
#include "Containers/Map.h"
#include "Evaluation/MovieSceneSequenceHierarchy.h"
#include "Evaluation/MovieSceneSequenceTransform.h"
#include "LevelSequence.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameTime.h"
#include "MovieScene.h"
#include "MovieSceneFwd.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "Tracks/MovieSceneCinematicShotTrack.h"

#include "Board/BoardSequence.h"
#include "EposMovieSceneSequence.h"
#include "Render/EposSequenceRenderHelpers.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorIntegrationTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-011: a sequence created before the formatters of the naming convention are registered;
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-055: two Sequencers opened on boards at the same time (so no Sequencer is opened on the level sequence of the render);
// - EPOS-BUG-115, EPOS-BUG-461: a cinematic shot section which is not created;
// - EPOS-BUG-116: the job of the render queue found again by the name of the transient level sequence;
// - EPOS-BUG-453, EPOS-BUG-458: the order of sequences which have the same displayed name;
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
 * The transient level sequence the render creates to play sequences of a storyboard, destroyed on destruction.
 *
 * On destruction, the sequences forget the level sequence, which the next garbage collection frees: it does not keep the assets of the storyboard.
 *
 * How to use it: declare it after FTestIntegrationStoryboard, so that it is destroyed before the assets are deleted.
 */
struct FTestIntegrationRenderAssetsLevelSequence
{
    /** @param InSequences  The boards and shots given to EposSequenceRenderHelpers::CreateLevelSequenceTransient(), in this order. */
    explicit FTestIntegrationRenderAssetsLevelSequence( const TArray<UEposMovieSceneSequence*>& InSequences )
        : Sequences( InSequences )
        , LevelSequence( EposSequenceRenderHelpers::CreateLevelSequenceTransient( InSequences ) )
    {
    }

    ~FTestIntegrationRenderAssetsLevelSequence()
    {
        for( UEposMovieSceneSequence* Sequence : Sequences )
        {
            Sequence->mLevelSequenceRender = nullptr;
        }

        if( LevelSequence )
        {
            LevelSequence->MarkAsGarbage();
        }
    }

    FTestIntegrationRenderAssetsLevelSequence( const FTestIntegrationRenderAssetsLevelSequence& ) = delete;
    FTestIntegrationRenderAssetsLevelSequence& operator=( const FTestIntegrationRenderAssetsLevelSequence& ) = delete;

    /** Return the sections of the cinematic shot track of the level sequence, in the order they were added; none without level sequence or track. */
    TArray<UMovieSceneSubSection*> GetShotSections() const
    {
        TArray<UMovieSceneSubSection*> ShotSections;
        if( !LevelSequence )
        {
            return ShotSections;
        }

        // The sections are read through the base class of the tracks
        const UMovieSceneTrack* ShotTrack = LevelSequence->GetMovieScene()->FindTrack<UMovieSceneCinematicShotTrack>();
        if( !ShotTrack )
        {
            return ShotSections;
        }

        const TArray<UMovieSceneSection*>& AllSections = ShotTrack->GetAllSections();
        for( UMovieSceneSection* Section : AllSections )
        {
            if( UMovieSceneSubSection* ShotSection = Cast<UMovieSceneSubSection>( Section ) )
            {
                ShotSections.Add( ShotSection );
            }
        }

        return ShotSections;
    }

    /** The sequences given to the render helper. */
    TArray<UEposMovieSceneSequence*> Sequences;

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
FindIntegrationRenderAssetsSubData( const FMovieSceneSequenceHierarchy& Hierarchy, const UMovieSceneSequence* Sequence )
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationRenderAssetsLevelSequencePlaysAShotOfTheSecondBoardAtItsFramesOfTheStoryboardTest, "Odyssey.Epos.Integration.Render.Assets.LevelSequencePlaysAShotOfTheSecondBoardAtItsFramesOfTheStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationRenderAssetsLevelSequencePlaysAShotOfTheSecondBoardAtItsFramesOfTheStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;

    // Storyboard: [0, 48) Boards[0], [48, 96) Boards[1]; Boards[1]: [0, 24) Shots[2], [24, 48) Shots[3]
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The render of the opened storyboard is given its root board
    FTestIntegrationRenderAssetsLevelSequence Render( TArray<UEposMovieSceneSequence*>{ Storyboard.Root } );
    if( !Render.LevelSequence )
    {
        AddError( TEXT( "The render created no level sequence for the storyboard: the test cannot run" ) );
        return true;
    }

    // What the player of the level sequence evaluates
    FMovieSceneSequenceHierarchy Hierarchy;
    UMovieSceneCompiledDataManager::CompileHierarchy( Render.LevelSequence, &Hierarchy, EMovieSceneServerClientMask::All );

    const FMovieSceneSubSequenceData* ShotData = FindIntegrationRenderAssetsSubData( Hierarchy, Storyboard.Shots[2] );
    if( TestNotNull( TEXT( "The level sequence plays the first shot of the second board of the storyboard" ), ShotData ) )
    {
        // The storyboard shows the second board from its frame 48, and this board shows the shot from its frame 0:
        // the frame 60 of the movie is the frame 60 - 48 = 12 of the board, and the frame 12 - 0 = 12 of the shot
        const FFrameTime ShotTime = ShotData->RootToSequenceTransform.TransformTime( FFrameTime( FrameToTick( 60 ) ) );

        TestEqual( TEXT( "The frame 60 of the level sequence plays the tick 12000 of the first shot of the board the storyboard shows from its frame 48" ), ShotTime.RoundToFrame().Value, 12000 );
    }

    return true;
}

//---
// Order
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationRenderAssetsLevelSequenceOrdersTheSequencesByTheirNamingConventionNameTest, "Odyssey.Epos.Integration.Render.Assets.LevelSequenceOrdersTheSequencesByTheirNamingConventionName", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationRenderAssetsLevelSequenceOrdersTheSequencesByTheirNamingConventionNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The assets of the boards are named "BS_<guid>" and the ones of the shots "SS_<guid>": by asset name, a board comes before a shot.
    // With this pattern, the first shot (index 8 on 5 digits) is displayed "as_00008" and the first board "tb_007": by displayed name, the shot comes first
    Storyboard.NamingSettings.Settings->ShotNaming.Pattern = TEXT( "as_{shot-index}" );

    // Given in the order of the asset names
    FTestIntegrationRenderAssetsLevelSequence Render( TArray<UEposMovieSceneSequence*>{ Storyboard.Boards[0], Storyboard.Shots[0] } );
    const TArray<UMovieSceneSubSection*> ShotSections = Render.GetShotSections();

    if( TestEqual( TEXT( "The level sequence of a board and a shot has 2 cinematic shot sections" ), ShotSections.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first section plays the shot, which the naming convention names \"as_00008\"" ), ShotSections[0]->GetSequence() == Storyboard.Shots[0] );
        TestTrue( TEXT( "The second section plays the board, which the naming convention names \"tb_007\"" ), ShotSections[1]->GetSequence() == Storyboard.Boards[0] );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
