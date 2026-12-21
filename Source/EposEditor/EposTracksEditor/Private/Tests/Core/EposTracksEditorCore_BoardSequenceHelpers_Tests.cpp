// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of BoardSequenceHelpers (EposSequenceHelpers.h).
//
// Behaviors left out until the suspected bugs are decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-009: the default frames returned by GetCameraTransformTimesRecursive for a section playing a board.
// - EPOS-BUG-016: the animation cut times when the parent of a binding is not a possessable, or when two components hold a timeline.
// - EPOS-BUG-017: GetInnerSequence with a sequence id unknown to the hierarchy, and the hierarchy read by each function.
// - EPOS-BUG-019: the order of the camera transform times of keys spread over several channels.
// - EPOS-BUG-020: BuildAnimationsOpacityChannelProxy.
//
// Also left out:
// - the lookups of the spawned actors and of their templates in a shot of a NESTED board: the spawnables of the tests are created by
//   BoardSequenceTools::CreateCameraWithAnimation in a shot of the root board (see FTestSpawnedBoardSequenceHelpersHierarchy), only possessables are used under a nested board.
// - a spawnable animation actor whose animation holds a cell: its thumbnail cannot be built without rendering (see FTestSpawningSequencer).

#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneDoubleChannel.h"
#include "CineCameraActor.h"
#include "Evaluation/MovieSceneEvaluationTemplateInstance.h"
#include "Evaluation/MovieSceneSequenceHierarchy.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameTime.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieScene3DTransformSection.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/UniquePtr.h"
#include "Tracks/MovieScene3DTransformTrack.h"

#include "ArrangeSectionsType.h"
#include "Board/BoardSequence.h"
#include "EposSequenceHelpers.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationActor.h"
#include "OdysseyAnimationComponent.h"
#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested here: the timeline sections of an animation of a shot played by a board (BuildAnimationsTimelineChannelProxy, GetAllAnimationCutTimes with cuts).
// With a Sequencer opened on the board, a timeline section without animation makes the section of the board track assert (EPOS-BUG-193).
// The same functions are tested on a shot in EposTracksEditorCore_ShotSequenceHelpers_Tests.cpp.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** What the shots of a FTestBoardSequenceHelpersHierarchy hold. */
enum class ETestBoardSequenceHelpersContent
{
    /** The shots are empty. */
    SequencesOnly,
    /** Each shot possesses a camera and animation actors spawned in the world of the editor. */
    WithPossessedActors,
};

/**
 * A hierarchy of test sequences played by a Sequencer:
 *
 *   RootBoard:   [0, 24) NestedBoard    [24, 48) Shot
 *   NestedBoard: [0, 24) NestedShot
 *
 * Every shot lasts 24 frames. With ETestBoardSequenceHelpersContent::WithPossessedActors, Shot possesses FirstAnimation, Camera and SecondAnimation,
 * and NestedShot possesses NestedCamera and NestedAnimation.
 *
 * No sequence is an asset: adding a section resizes no parent board.
 */
struct FTestBoardSequenceHelpersHierarchy
{
    explicit FTestBoardSequenceHelpersHierarchy( ETestBoardSequenceHelpersContent Content )
        : ArrangeSections( EArrangeSections::OnOneRow )
        , bPossessesActors( Content == ETestBoardSequenceHelpersContent::WithPossessedActors )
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

        if( bPossessesActors )
        {
            FirstAnimation = Actors.Spawn<AOdysseyAnimationActor>();
            Camera = Actors.Spawn<ACineCameraActor>();
            SecondAnimation = Actors.Spawn<AOdysseyAnimationActor>();
            NestedCamera = Actors.Spawn<ACineCameraActor>();
            NestedAnimation = Actors.Spawn<AOdysseyAnimationActor>();

            FirstAnimationBinding = Possess( *Shot, FirstAnimation );
            CameraBinding = Possess( *Shot, Camera );
            SecondAnimationBinding = Possess( *Shot, SecondAnimation );
            NestedCameraBinding = Possess( *NestedShot, NestedCamera );
            NestedAnimationBinding = Possess( *NestedShot, NestedAnimation );
        }

        BareSequencer = MakeUnique<FTestBareSequencer>( RootBoard );
        Refresh();
    }

    FTestBoardSequenceHelpersHierarchy( const FTestBoardSequenceHelpersHierarchy& ) = delete;
    FTestBoardSequenceHelpersHierarchy& operator=( const FTestBoardSequenceHelpersHierarchy& ) = delete;

    /** Make a sequence possess an object, and return the new binding, invalid if the object is not possessed. */
    static FGuid Possess( UMovieSceneSequence& Sequence, UObject* Object )
    {
        return Object ? Sequence.CreatePossessable( Object ) : FGuid();
    }

    /** Return whether the sections are created, the Sequencer is opened, its hierarchy is compiled with the 3 played sequences and, when asked, every actor is possessed. */
    bool IsBuilt() const
    {
        if( !NestedShotSection || !NestedBoardSection || !ShotSection )
        {
            return false;
        }

        if( !BareSequencer.IsValid() || !BareSequencer->Sequencer.IsValid() )
        {
            return false;
        }

        // Without compiled hierarchy, the functions under test return nothing: a test expecting nothing would pass without testing anything
        const FMovieSceneSequenceHierarchy* CompiledHierarchy = BareSequencer->Sequencer->GetEvaluationTemplate().GetHierarchy();
        if( !CompiledHierarchy || !CompiledHierarchy->FindSubData( GetNestedBoardID() ) || !CompiledHierarchy->FindSubData( GetShotID() ) || !CompiledHierarchy->FindSubData( GetNestedShotID() ) )
        {
            return false;
        }

        if( !bPossessesActors )
        {
            return true;
        }

        return FirstAnimationBinding.IsValid() && CameraBinding.IsValid() && SecondAnimationBinding.IsValid() && NestedCameraBinding.IsValid() && NestedAnimationBinding.IsValid();
    }

    /** Make the Sequencer compile the hierarchy again: to call after a change of the sequences. */
    void Refresh()
    {
        if( BareSequencer.IsValid() && BareSequencer->Sequencer.IsValid() )
        {
            BareSequencer->Sequencer->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::MovieSceneStructureItemsChanged );
            BareSequencer->Sequencer->ForceEvaluate();
        }
    }

    /** Return the player of the hierarchy. */
    IMovieScenePlayer& GetPlayer() const
    {
        return *BareSequencer->Sequencer;
    }

    /** Return the id of NestedBoard in the hierarchy: the engine gives a sequence played by the root the id of its section. */
    FMovieSceneSequenceID GetNestedBoardID() const
    {
        return NestedBoardSection->GetSequenceID();
    }

    /** Return the id of Shot in the hierarchy: the engine gives a sequence played by the root the id of its section. */
    FMovieSceneSequenceID GetShotID() const
    {
        return ShotSection->GetSequenceID();
    }

    /** Return the id of NestedShot in the hierarchy: the engine combines the id of its section with the id of the section of its parent. */
    FMovieSceneSequenceID GetNestedShotID() const
    {
        return NestedShotSection->GetSequenceID().AccumulateParentID( NestedBoardSection->GetSequenceID() );
    }

    FTestArrangeSectionsSetting ArrangeSections;
    FTestSequences Sequences;
    FTestEditorActors Actors;

    UBoardSequence* RootBoard = nullptr;
    UBoardSequence* NestedBoard = nullptr;
    UShotSequence* Shot = nullptr;
    UShotSequence* NestedShot = nullptr;

    UMovieSceneSubSection* NestedBoardSection = nullptr;
    UMovieSceneSubSection* ShotSection = nullptr;
    UMovieSceneSubSection* NestedShotSection = nullptr;

    AOdysseyAnimationActor* FirstAnimation = nullptr;
    ACineCameraActor* Camera = nullptr;
    AOdysseyAnimationActor* SecondAnimation = nullptr;
    ACineCameraActor* NestedCamera = nullptr;
    AOdysseyAnimationActor* NestedAnimation = nullptr;

    FGuid FirstAnimationBinding;
    FGuid CameraBinding;
    FGuid SecondAnimationBinding;
    FGuid NestedCameraBinding;
    FGuid NestedAnimationBinding;

    /** Declared last: the Sequencer is closed before the actors and the sequences are destroyed. */
    TUniquePtr<FTestBareSequencer> BareSequencer;

private:
    bool bPossessesActors = false;
};

/** Add a transform track holding one section without key to a binding of a test shot, and return the section, or null if it is not created. */
static UMovieScene3DTransformSection*
AddBoardSequenceHelpersTransformSection( UShotSequence* Shot, const FGuid& Binding )
{
    UMovieSceneTrack* Track = Shot->GetMovieScene()->AddTrack( UMovieScene3DTransformTrack::StaticClass(), Binding );
    if( !Track )
    {
        return nullptr;
    }

    UMovieScene3DTransformSection* Section = Cast<UMovieScene3DTransformSection>( Track->CreateNewSection() );
    if( !Section )
    {
        return nullptr;
    }

    Section->SetRange( TRange<FFrameNumber>::All() );
    Track->AddSection( *Section );

    return Section;
}

/** Return the first channel (location X) of a transform section, or null if the section has no channel. */
static FMovieSceneDoubleChannel*
GetBoardSequenceHelpersFirstTransformChannel( const UMovieSceneSection* Section )
{
    const TArrayView<FMovieSceneDoubleChannel*> Channels = Section->GetChannelProxy().GetChannels<FMovieSceneDoubleChannel>();

    return Channels.Num() > 0 ? Channels[0] : nullptr;
}

/** Create a test shot of 24 frames without any track. */
static UShotSequence*
CreateBoardSequenceHelpersEmptyShot( FTestSequences& Sequences )
{
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 24 ) );

    return Shot;
}

/**
 * Create a test shot of 24 frames whose camera cut lasts the whole shot, and whose camera has a transform section with a key on each given frame.
 *
 * The keys are all on the first channel (location X) of the transform section. The camera is a binding of the shot only: no actor is spawned.
 */
static UShotSequence*
CreateBoardSequenceHelpersShotWithCameraKeys( FTestSequences& Sequences, const TArray<int32>& KeyFrames )
{
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieScene* MovieScene = Shot->GetMovieScene();

    const FGuid CameraBinding = MovieScene->AddPossessable( TEXT( "Camera" ), ACineCameraActor::StaticClass() );

    UMovieSceneTrack* CutTrack = MovieScene->AddCameraCutTrack( UMovieSceneSingleCameraCutTrack::StaticClass() );
    UMovieSceneSingleCameraCutSection* CutSection = CutTrack ? Cast<UMovieSceneSingleCameraCutSection>( CutTrack->CreateNewSection() ) : nullptr;
    if( CutSection )
    {
        CutSection->SetCameraGuid( CameraBinding );
        CutTrack->AddSection( *CutSection );
    }

    // Gives the range [0, 24) to the playback of the shot and to the section of its camera cut
    Shot->Resize( FramesToTicks( 24 ) );

    UMovieScene3DTransformSection* TransformSection = AddBoardSequenceHelpersTransformSection( Shot, CameraBinding );
    FMovieSceneDoubleChannel* Channel = TransformSection ? GetBoardSequenceHelpersFirstTransformChannel( TransformSection ) : nullptr;
    if( Channel )
    {
        for( const int32 KeyFrame : KeyFrames )
        {
            Channel->AddLinearKey( FrameToTick( KeyFrame ), 0.0 );
        }
    }

    return Shot;
}

/**
 * A board playing two shots, whose first shot holds a SPAWNABLE camera and a SPAWNABLE animation actor, played by a Sequencer with a spawn register:
 *
 *   Board: [0, 48) FirstShot    [48, 96) SecondShot
 *
 * FirstShot holds the camera and the animation actor created by BoardSequenceTools::CreateCameraWithAnimation; SecondShot is empty.
 * Once the fixture is built, the time is in FirstShot: its camera and its animation actor are spawned in the world of the editor,
 * and they are the only new camera and the only new animation actor of this world (SpawnedCamera, SpawnedAnimation).
 * LeaveFirstShot() moves the time into SecondShot: the spawn register then destroys both actors, and only their templates remain in FirstShot.
 *
 * The animation of the animation actor has no cell: see the known crashes of FTestSpawningSequencer.
 */
struct FTestSpawnedBoardSequenceHelpersHierarchy
{
    FTestSpawnedBoardSequenceHelpersHierarchy()
        : ArrangeSections( EArrangeSections::OnOneRow )
    {
        Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
        FirstShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset );
        FirstShot->Resize( FramesToTicks( 48 ) );
        SecondShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset );
        SecondShot->Resize( FramesToTicks( 48 ) );
        FirstShotSection = FTestSequences::AddSection( Board, FirstShot, 0, 48 );
        SecondShotSection = FTestSequences::AddSection( Board, SecondShot, 48, 48 );

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Board );
        if( !FirstShotSection || !SecondShotSection )
        {
            return;
        }

        FCameraArgs CameraArgs;
        CameraArgs.mSpawnable = true;

        FAnimationArgs AnimationArgs;
        AnimationArgs.mAnimation = Animations.CreateWithoutCell();
        AnimationArgs.mSpawnable = true;

        BoardSequenceTools::CreateCameraWithAnimation( TestSequencer->Sequencer.Get(), *FirstShotSection, FrameToTick( 0 ), CameraArgs, AnimationArgs );
        TestSequencer->Refresh();

        CameraBinding = BoardSequenceHelpers::GetCameraBinding( GetPlayer(), *FirstShotSection, MovieSceneSequenceID::Root );

        const TArray<FGuid> AnimationBindings = BoardSequenceHelpers::GetAnimationBindings( GetPlayer(), *FirstShotSection, MovieSceneSequenceID::Root );
        if( AnimationBindings.Num() == 1 )
        {
            AnimationBinding = AnimationBindings[0];
        }

        // The spawned actors are known by the world, not by the functions under test
        const TArray<ACineCameraActor*> NewCameras = WorldScope.GetNewActorsOfClass<ACineCameraActor>();
        if( NewCameras.Num() == 1 )
        {
            SpawnedCamera = NewCameras[0];
        }

        const TArray<AOdysseyAnimationActor*> NewAnimations = WorldScope.GetNewActorsOfClass<AOdysseyAnimationActor>();
        if( NewAnimations.Num() == 1 )
        {
            SpawnedAnimation = NewAnimations[0];
        }
    }

    FTestSpawnedBoardSequenceHelpersHierarchy( const FTestSpawnedBoardSequenceHelpersHierarchy& ) = delete;
    FTestSpawnedBoardSequenceHelpersHierarchy& operator=( const FTestSpawnedBoardSequenceHelpersHierarchy& ) = delete;

    /** Return whether the sections are created, the Sequencer is opened, the camera and the animation of the first shot are bound, and each one is spawned once in the world. */
    bool IsBuilt() const
    {
        if( !FirstShotSection || !SecondShotSection )
        {
            return false;
        }

        if( !TestSequencer.IsValid() || !TestSequencer->Sequencer.IsValid() )
        {
            return false;
        }

        return CameraBinding.IsValid() && AnimationBinding.IsValid() && SpawnedCamera != nullptr && SpawnedAnimation != nullptr;
    }

    /**
     * Move the time to frame 60, inside the second shot: [48, 96).
     *
     * @return  Whether the camera and the animation actor of the first shot are not in the world anymore.
     */
    bool LeaveFirstShot()
    {
        TestSequencer->GoToFrame( 60 );

        const int32 CameraCount = WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num();
        const int32 AnimationCount = WorldScope.GetNewActorsOfClass<AOdysseyAnimationActor>().Num();

        return CameraCount == 0 && AnimationCount == 0;
    }

    /** Return the player of the hierarchy. */
    IMovieScenePlayer& GetPlayer() const
    {
        return *TestSequencer->Sequencer;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestArrangeSectionsSetting ArrangeSections;
    FTestSequences Sequences;
    FTestAnimations Animations;
    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;

    UBoardSequence* Board = nullptr;
    UShotSequence* FirstShot = nullptr;
    UShotSequence* SecondShot = nullptr;

    UMovieSceneSubSection* FirstShotSection = nullptr;
    UMovieSceneSubSection* SecondShotSection = nullptr;

    /** The binding of the spawnable camera of the first shot. */
    FGuid CameraBinding;

    /** The binding of the spawnable animation actor of the first shot. */
    FGuid AnimationBinding;

    /** The camera of the first shot spawned in the world when the fixture is built: destroyed once the time leaves the first shot. */
    ACineCameraActor* SpawnedCamera = nullptr;

    /** The animation actor of the first shot spawned in the world when the fixture is built: destroyed once the time leaves the first shot. */
    AOdysseyAnimationActor* SpawnedAnimation = nullptr;

    /** Declared last: the Sequencer is closed before the world, the animations and the sequences are restored or destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersFindSequenceOfSubSectionReturnsTheRootForARootSectionTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.FindSequenceOfSubSectionReturnsTheRootForARootSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersFindSequenceOfSubSectionReturnsTheRootForARootSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::SequencesOnly );
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    FMovieSceneSequenceID OwnerID = MovieSceneSequenceID::Invalid;
    UMovieSceneSequence* Owner = BoardSequenceHelpers::FindSequenceOfSubSection( Hierarchy.GetPlayer(), *Hierarchy.ShotSection, OwnerID );

    TestTrue( TEXT( "The sequence of a section of the root board is the root board" ), Owner == Hierarchy.RootBoard );
    TestTrue( TEXT( "The id of the sequence of a section of the root board is the root id" ), OwnerID == MovieSceneSequenceID::Root );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersFindSequenceOfSubSectionReturnsTheNestedBoardForItsSectionTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.FindSequenceOfSubSectionReturnsTheNestedBoardForItsSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersFindSequenceOfSubSectionReturnsTheNestedBoardForItsSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::SequencesOnly );
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    FMovieSceneSequenceID OwnerID = MovieSceneSequenceID::Invalid;
    UMovieSceneSequence* Owner = BoardSequenceHelpers::FindSequenceOfSubSection( Hierarchy.GetPlayer(), *Hierarchy.NestedShotSection, OwnerID );

    TestTrue( TEXT( "The sequence of a section of a nested board is the nested board" ), Owner == Hierarchy.NestedBoard );
    TestTrue( TEXT( "The id of the sequence of a section of a nested board is the id of the nested board" ), OwnerID == Hierarchy.GetNestedBoardID() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersFindSequenceOfSubSectionReturnsNothingForAnUnknownSectionTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.FindSequenceOfSubSectionReturnsNothingForAnUnknownSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersFindSequenceOfSubSectionReturnsNothingForAnUnknownSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::SequencesOnly );
    UBoardSequence* UnplayedBoard = Hierarchy.Sequences.CreateBoard();
    UMovieSceneSubSection* UnplayedSection = FTestSequences::AddSection( UnplayedBoard, CreateBoardSequenceHelpersEmptyShot( Hierarchy.Sequences ), 0, 24 );
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Hierarchy.IsBuilt() ) || !TestNotNull( TEXT( "The section of the board the player does not play is created" ), UnplayedSection ) )
    {
        return true;
    }

    FMovieSceneSequenceID OwnerID = MovieSceneSequenceID::Root;
    UMovieSceneSequence* Owner = BoardSequenceHelpers::FindSequenceOfSubSection( Hierarchy.GetPlayer(), *UnplayedSection, OwnerID );

    TestNull( TEXT( "A section of a board the player does not play has no sequence" ), Owner );
    TestTrue( TEXT( "The id of the sequence of a section the player does not play is invalid" ), OwnerID == MovieSceneSequenceID::Invalid );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetInnerSequenceOfSectionReturnsThePlayedSequenceTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetInnerSequenceOfSectionReturnsThePlayedSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetInnerSequenceOfSectionReturnsThePlayedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::SequencesOnly );
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    const BoardSequenceHelpers::FInnerSequenceResult Result = BoardSequenceHelpers::GetInnerSequence( Hierarchy.GetPlayer(), *Hierarchy.ShotSection, MovieSceneSequenceID::Root );

    TestTrue( TEXT( "The inner sequence of a section of the root board is the shot it plays" ), Result.mInnerSequence == Hierarchy.Shot );
    TestTrue( TEXT( "The inner movie scene of a section of the root board is the one of the shot it plays" ), Result.mInnerMovieScene == Hierarchy.Shot->GetMovieScene() );
    TestTrue( TEXT( "The inner id of a section of the root board is the id of the shot it plays" ), Result.mInnerSequenceId == Hierarchy.GetShotID() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetInnerSequenceOfSectionReturnsTheSequenceOfANestedSectionTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetInnerSequenceOfSectionReturnsTheSequenceOfANestedSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetInnerSequenceOfSectionReturnsTheSequenceOfANestedSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::SequencesOnly );
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    const BoardSequenceHelpers::FInnerSequenceResult Result = BoardSequenceHelpers::GetInnerSequence( Hierarchy.GetPlayer(), *Hierarchy.NestedShotSection, Hierarchy.GetNestedBoardID() );

    TestTrue( TEXT( "The inner sequence of a section of a nested board is the shot it plays" ), Result.mInnerSequence == Hierarchy.NestedShot );
    TestTrue( TEXT( "The inner movie scene of a section of a nested board is the one of the shot it plays" ), Result.mInnerMovieScene == Hierarchy.NestedShot->GetMovieScene() );
    TestTrue( TEXT( "The inner id of a section of a nested board is the id of the shot it plays" ), Result.mInnerSequenceId == Hierarchy.GetNestedShotID() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetInnerSequenceOfSectionReturnsNothingForASectionOfAnotherSequenceTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetInnerSequenceOfSectionReturnsNothingForASectionOfAnotherSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetInnerSequenceOfSectionReturnsNothingForASectionOfAnotherSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::SequencesOnly );
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    // The section belongs to the nested board, and the id is the one of the root board
    const BoardSequenceHelpers::FInnerSequenceResult Result = BoardSequenceHelpers::GetInnerSequence( Hierarchy.GetPlayer(), *Hierarchy.NestedShotSection, MovieSceneSequenceID::Root );

    TestNull( TEXT( "A section has no inner sequence in a sequence that does not hold it" ), Result.mInnerSequence );
    TestNull( TEXT( "A section has no inner movie scene in a sequence that does not hold it" ), Result.mInnerMovieScene );
    TestTrue( TEXT( "A section has an invalid inner id in a sequence that does not hold it" ), Result.mInnerSequenceId == MovieSceneSequenceID::Invalid );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetInnerSequenceAtFrameReturnsTheSequenceUnderTheFrameTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetInnerSequenceAtFrameReturnsTheSequenceUnderTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetInnerSequenceAtFrameReturnsTheSequenceUnderTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::SequencesOnly );
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    // Frame 30 is in the second section of the root board: [24, 48)
    const BoardSequenceHelpers::FInnerSequenceResult Result = BoardSequenceHelpers::GetInnerSequence( Hierarchy.GetPlayer(), Hierarchy.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 30 ) );

    TestTrue( TEXT( "The inner sequence at a frame is the shot of the section under this frame" ), Result.mInnerSequence == Hierarchy.Shot );
    TestTrue( TEXT( "The inner movie scene at a frame is the one of the shot of the section under this frame" ), Result.mInnerMovieScene == Hierarchy.Shot->GetMovieScene() );
    TestTrue( TEXT( "The inner id at a frame is the id of the shot of the section under this frame" ), Result.mInnerSequenceId == Hierarchy.GetShotID() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetInnerSequenceAtFrameConvertsTheFrameToInnerTimeTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetInnerSequenceAtFrameConvertsTheFrameToInnerTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetInnerSequenceAtFrameConvertsTheFrameToInnerTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::SequencesOnly );
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    const BoardSequenceHelpers::FInnerSequenceResult Result = BoardSequenceHelpers::GetInnerSequence( Hierarchy.GetPlayer(), Hierarchy.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 30 ) );

    // Frame 30 of the board is 6 frames after the start of the section [24, 48), and the shot starts at frame 0: 6 frames = 6000 ticks
    TestEqual( TEXT( "The inner time of frame 30, in a section starting at frame 24, is frame 6 of the shot, in ticks" ), Result.mInnerTime.AsDecimal(), 6000.0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetInnerSequenceAtFrameAddsTheStartOffsetOfTheSectionTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetInnerSequenceAtFrameAddsTheStartOffsetOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetInnerSequenceAtFrameAddsTheStartOffsetOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::SequencesOnly );
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    Hierarchy.ShotSection->Parameters.StartFrameOffset = FrameToTick( 5 );
    Hierarchy.Refresh();

    const BoardSequenceHelpers::FInnerSequenceResult Result = BoardSequenceHelpers::GetInnerSequence( Hierarchy.GetPlayer(), Hierarchy.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 30 ) );

    // 6 frames after the start of the section, in a section starting 5 frames after the start of the shot: 11 frames = 11000 ticks
    TestEqual( TEXT( "The inner time of frame 30, in a section starting at frame 24 with a start offset of 5 frames, is frame 11 of the shot, in ticks" ), Result.mInnerTime.AsDecimal(), 11000.0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetInnerSequenceAtFrameReturnsNothingAfterTheLastSectionTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetInnerSequenceAtFrameReturnsNothingAfterTheLastSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetInnerSequenceAtFrameReturnsNothingAfterTheLastSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::SequencesOnly );
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    // The last section of the root board ends at frame 48
    const BoardSequenceHelpers::FInnerSequenceResult Result = BoardSequenceHelpers::GetInnerSequence( Hierarchy.GetPlayer(), Hierarchy.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 60 ) );

    TestNull( TEXT( "There is no inner sequence at a frame after the last section" ), Result.mInnerSequence );
    TestTrue( TEXT( "The inner id at a frame after the last section is invalid" ), Result.mInnerSequenceId == MovieSceneSequenceID::Invalid );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetInnerSequenceAtFrameReturnsNothingWithoutBoardTrackTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetInnerSequenceAtFrameReturnsNothingWithoutBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetInnerSequenceAtFrameReturnsNothingWithoutBoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::SequencesOnly );
    if( !TestTrue( TEXT( "The hierarchy of the test is built" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    // A shot has no board track
    const BoardSequenceHelpers::FInnerSequenceResult Result = BoardSequenceHelpers::GetInnerSequence( Hierarchy.GetPlayer(), Hierarchy.Shot, Hierarchy.GetShotID(), FrameToTick( 6 ) );

    TestNull( TEXT( "There is no inner sequence in a sequence without board track" ), Result.mInnerSequence );
    TestTrue( TEXT( "The inner id in a sequence without board track is invalid" ), Result.mInnerSequenceId == MovieSceneSequenceID::Invalid );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraBindingOfSectionReturnsTheCameraOfTheShotTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraBindingOfSectionReturnsTheCameraOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraBindingOfSectionReturnsTheCameraOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    const FGuid CameraBinding = BoardSequenceHelpers::GetCameraBinding( Hierarchy.GetPlayer(), *Hierarchy.ShotSection, MovieSceneSequenceID::Root );

    TestTrue( TEXT( "The camera binding of a section is the binding of the camera of its shot, not the one of its animations" ), CameraBinding == Hierarchy.CameraBinding );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraBindingAtFrameReturnsTheCameraOfTheShotUnderTheFrameTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraBindingAtFrameReturnsTheCameraOfTheShotUnderTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraBindingAtFrameReturnsTheCameraOfTheShotUnderTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    const FGuid CameraBinding = BoardSequenceHelpers::GetCameraBinding( Hierarchy.GetPlayer(), Hierarchy.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 30 ) );

    TestTrue( TEXT( "The camera binding at a frame is the binding of the camera of the shot under this frame" ), CameraBinding == Hierarchy.CameraBinding );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraBindingAtFrameIgnoresTheShotsOfANestedBoardTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraBindingAtFrameIgnoresTheShotsOfANestedBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraBindingAtFrameIgnoresTheShotsOfANestedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    // Frame 6 is in the section of the nested board, whose shot possesses a camera
    const FGuid CameraBinding = BoardSequenceHelpers::GetCameraBinding( Hierarchy.GetPlayer(), Hierarchy.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 6 ) );

    TestFalse( TEXT( "There is no camera binding at a frame over a nested board" ), CameraBinding.IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraBindingRecursiveReturnsTheCameraOfTheShotOfANestedBoardTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraBindingRecursiveReturnsTheCameraOfTheShotOfANestedBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraBindingRecursiveReturnsTheCameraOfTheShotOfANestedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    UMovieSceneSequence* CameraSequence = nullptr;
    FMovieSceneSequenceID CameraSequenceID = MovieSceneSequenceID::Invalid;
    const FGuid CameraBinding = BoardSequenceHelpers::GetCameraBindingRecursive( Hierarchy.GetPlayer(), Hierarchy.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 6 ), &CameraSequence, &CameraSequenceID );

    TestTrue( TEXT( "The recursive camera binding at a frame over a nested board is the binding of the camera of the shot of this board" ), CameraBinding == Hierarchy.NestedCameraBinding );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraBindingRecursiveReportsTheShotHoldingTheCameraTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraBindingRecursiveReportsTheShotHoldingTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraBindingRecursiveReportsTheShotHoldingTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    UMovieSceneSequence* CameraSequence = nullptr;
    FMovieSceneSequenceID CameraSequenceID = MovieSceneSequenceID::Invalid;
    BoardSequenceHelpers::GetCameraBindingRecursive( Hierarchy.GetPlayer(), Hierarchy.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 6 ), &CameraSequence, &CameraSequenceID );

    TestTrue( TEXT( "The sequence reported with the recursive camera binding is the shot of the nested board" ), CameraSequence == Hierarchy.NestedShot );
    TestTrue( TEXT( "The id reported with the recursive camera binding is the id of the shot of the nested board" ), CameraSequenceID == Hierarchy.GetNestedShotID() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraSpawnedOfSectionReturnsThePossessedCameraTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraSpawnedOfSectionReturnsThePossessedCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraSpawnedOfSectionReturnsThePossessedCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    ACineCameraActor* Camera = BoardSequenceHelpers::GetCameraSpawned( Hierarchy.GetPlayer(), *Hierarchy.ShotSection, MovieSceneSequenceID::Root, Hierarchy.CameraBinding );

    TestTrue( TEXT( "The camera of a section is the camera actor possessed by its shot" ), Camera == Hierarchy.Camera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraSpawnedAtFrameReturnsThePossessedCameraTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraSpawnedAtFrameReturnsThePossessedCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraSpawnedAtFrameReturnsThePossessedCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    ACineCameraActor* Camera = BoardSequenceHelpers::GetCameraSpawned( Hierarchy.GetPlayer(), Hierarchy.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 30 ), Hierarchy.CameraBinding );

    TestTrue( TEXT( "The camera at a frame is the camera actor possessed by the shot under this frame" ), Camera == Hierarchy.Camera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraSpawnedOrTemplateOfSectionReturnsThePossessedCameraTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraSpawnedOrTemplateOfSectionReturnsThePossessedCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraSpawnedOrTemplateOfSectionReturnsThePossessedCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    ACineCameraActor* Camera = BoardSequenceHelpers::GetCameraSpawnedOrTemplate( Hierarchy.GetPlayer(), *Hierarchy.ShotSection, MovieSceneSequenceID::Root, Hierarchy.CameraBinding );

    TestTrue( TEXT( "The camera or template of a section is the camera actor possessed by its shot" ), Camera == Hierarchy.Camera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraSpawnedOrTemplateAtFrameReturnsThePossessedCameraTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraSpawnedOrTemplateAtFrameReturnsThePossessedCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraSpawnedOrTemplateAtFrameReturnsThePossessedCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    ACineCameraActor* Camera = BoardSequenceHelpers::GetCameraSpawnedOrTemplate( Hierarchy.GetPlayer(), Hierarchy.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 30 ), Hierarchy.CameraBinding );

    TestTrue( TEXT( "The camera or template at a frame is the camera actor possessed by the shot under this frame" ), Camera == Hierarchy.Camera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationBindingsOfSectionReturnsTheAnimationsOfTheShotTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationBindingsOfSectionReturnsTheAnimationsOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationBindingsOfSectionReturnsTheAnimationsOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    const TArray<FGuid> AnimationBindings = BoardSequenceHelpers::GetAnimationBindings( Hierarchy.GetPlayer(), *Hierarchy.ShotSection, MovieSceneSequenceID::Root );

    TestEqual( TEXT( "A section whose shot possesses 2 animations and a camera has 2 animation bindings" ), AnimationBindings.Num(), 2 );
    TestTrue( TEXT( "The animation bindings of a section hold the binding of the first animation of its shot" ), AnimationBindings.Contains( Hierarchy.FirstAnimationBinding ) );
    TestTrue( TEXT( "The animation bindings of a section hold the binding of the second animation of its shot" ), AnimationBindings.Contains( Hierarchy.SecondAnimationBinding ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationBindingsAtFrameReturnsTheAnimationsOfTheShotUnderTheFrameTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationBindingsAtFrameReturnsTheAnimationsOfTheShotUnderTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationBindingsAtFrameReturnsTheAnimationsOfTheShotUnderTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    const TArray<FGuid> AnimationBindings = BoardSequenceHelpers::GetAnimationBindings( Hierarchy.GetPlayer(), Hierarchy.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 30 ) );

    TestEqual( TEXT( "A frame over a shot possessing 2 animations and a camera has 2 animation bindings" ), AnimationBindings.Num(), 2 );
    TestTrue( TEXT( "The animation bindings at a frame hold the binding of the first animation of the shot under this frame" ), AnimationBindings.Contains( Hierarchy.FirstAnimationBinding ) );
    TestTrue( TEXT( "The animation bindings at a frame hold the binding of the second animation of the shot under this frame" ), AnimationBindings.Contains( Hierarchy.SecondAnimationBinding ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationBindingsAtFrameIgnoresTheShotsOfANestedBoardTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationBindingsAtFrameIgnoresTheShotsOfANestedBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationBindingsAtFrameIgnoresTheShotsOfANestedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    // Frame 6 is in the section of the nested board, whose shot possesses an animation
    const TArray<FGuid> AnimationBindings = BoardSequenceHelpers::GetAnimationBindings( Hierarchy.GetPlayer(), Hierarchy.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 6 ) );

    TestEqual( TEXT( "There is no animation binding at a frame over a nested board" ), AnimationBindings.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationBindingsRecursiveReturnsTheAnimationsOfTheShotOfANestedBoardTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationBindingsRecursiveReturnsTheAnimationsOfTheShotOfANestedBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationBindingsRecursiveReturnsTheAnimationsOfTheShotOfANestedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    UMovieSceneSequence* AnimationSequence = nullptr;
    FMovieSceneSequenceID AnimationSequenceID = MovieSceneSequenceID::Invalid;
    const TArray<FGuid> AnimationBindings = BoardSequenceHelpers::GetAnimationBindingsRecursive( Hierarchy.GetPlayer(), Hierarchy.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 6 ), &AnimationSequence, &AnimationSequenceID );

    if( TestEqual( TEXT( "A frame over a nested board whose shot possesses 1 animation and a camera has 1 recursive animation binding" ), AnimationBindings.Num(), 1 ) )
    {
        TestTrue( TEXT( "The recursive animation binding at a frame over a nested board is the binding of the animation of the shot of this board" ), AnimationBindings[0] == Hierarchy.NestedAnimationBinding );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationBindingsRecursiveReportsTheShotHoldingTheAnimationsTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationBindingsRecursiveReportsTheShotHoldingTheAnimations", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationBindingsRecursiveReportsTheShotHoldingTheAnimationsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    UMovieSceneSequence* AnimationSequence = nullptr;
    FMovieSceneSequenceID AnimationSequenceID = MovieSceneSequenceID::Invalid;
    BoardSequenceHelpers::GetAnimationBindingsRecursive( Hierarchy.GetPlayer(), Hierarchy.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 6 ), &AnimationSequence, &AnimationSequenceID );

    TestTrue( TEXT( "The sequence reported with the recursive animation bindings is the shot of the nested board" ), AnimationSequence == Hierarchy.NestedShot );
    TestTrue( TEXT( "The id reported with the recursive animation bindings is the id of the shot of the nested board" ), AnimationSequenceID == Hierarchy.GetNestedShotID() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationSpawnedOfSectionReturnsThePossessedAnimationTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationSpawnedOfSectionReturnsThePossessedAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationSpawnedOfSectionReturnsThePossessedAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    const TArray<AOdysseyAnimationActor*> Animations = BoardSequenceHelpers::GetAnimationSpawned( Hierarchy.GetPlayer(), *Hierarchy.ShotSection, MovieSceneSequenceID::Root, Hierarchy.SecondAnimationBinding );

    if( TestEqual( TEXT( "An animation binding of a section possessing 1 actor gives 1 animation" ), Animations.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation of a binding of a section is the animation actor possessed by this binding" ), Animations[0] == Hierarchy.SecondAnimation );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationSpawnedAtFrameReturnsThePossessedAnimationTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationSpawnedAtFrameReturnsThePossessedAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationSpawnedAtFrameReturnsThePossessedAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    const TArray<AOdysseyAnimationActor*> Animations = BoardSequenceHelpers::GetAnimationSpawned( Hierarchy.GetPlayer(), Hierarchy.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 30 ), Hierarchy.SecondAnimationBinding );

    if( TestEqual( TEXT( "An animation binding possessing 1 actor in the shot under a frame gives 1 animation" ), Animations.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation of a binding at a frame is the animation actor possessed by this binding in the shot under this frame" ), Animations[0] == Hierarchy.SecondAnimation );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationSpawnedOrTemplateOfSectionReturnsThePossessedAnimationTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationSpawnedOrTemplateOfSectionReturnsThePossessedAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationSpawnedOrTemplateOfSectionReturnsThePossessedAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    const TArray<AOdysseyAnimationActor*> Animations = BoardSequenceHelpers::GetAnimationSpawnedOrTemplate( Hierarchy.GetPlayer(), *Hierarchy.ShotSection, MovieSceneSequenceID::Root, Hierarchy.SecondAnimationBinding );

    if( TestEqual( TEXT( "An animation binding of a section possessing 1 actor gives 1 animation or template" ), Animations.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation or template of a binding of a section is the animation actor possessed by this binding" ), Animations[0] == Hierarchy.SecondAnimation );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationSpawnedOrTemplateAtFrameReturnsThePossessedAnimationTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationSpawnedOrTemplateAtFrameReturnsThePossessedAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationSpawnedOrTemplateAtFrameReturnsThePossessedAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    const TArray<AOdysseyAnimationActor*> Animations = BoardSequenceHelpers::GetAnimationSpawnedOrTemplate( Hierarchy.GetPlayer(), Hierarchy.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 30 ), Hierarchy.SecondAnimationBinding );

    if( TestEqual( TEXT( "An animation binding possessing 1 actor in the shot under a frame gives 1 animation or template" ), Animations.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation or template of a binding at a frame is the animation actor possessed by this binding in the shot under this frame" ), Animations[0] == Hierarchy.SecondAnimation );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraTransformTimesRecursiveConvertsTheKeysOfAShotToBoardTimeTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraTransformTimesRecursiveConvertsTheKeysOfAShotToBoardTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraTransformTimesRecursiveConvertsTheKeysOfAShotToBoardTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestArrangeSectionsSetting ArrangeSections( EArrangeSections::OnOneRow );
    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestSequences::AddSection( Board, CreateBoardSequenceHelpersEmptyShot( Sequences ), 0, 24 );
    UMovieSceneSubSection* Section = FTestSequences::AddSection( Board, CreateBoardSequenceHelpersShotWithCameraKeys( Sequences, { 2, 5 } ), 24, 24 );
    if( !TestNotNull( TEXT( "The section of the shot with camera keys is created" ), Section ) )
    {
        return true;
    }

    TArray<FFrameTime> DefaultFrameTimes;
    const TArray<FFrameTime> KeyTimes = BoardSequenceHelpers::GetCameraTransformTimesRecursive( *Section, DefaultFrameTimes );

    // The section starts at frame 24 of the board and the shot starts at frame 0: keys 2 and 5 of the shot are frames 26 and 29 of the board
    if( TestEqual( TEXT( "A section whose shot has 2 camera keys has 2 camera transform times" ), KeyTimes.Num(), 2 ) )
    {
        TestEqual( TEXT( "The camera key at frame 2 of a shot, in a section starting at frame 24, is at frame 26 of the board, in ticks" ), KeyTimes[0].AsDecimal(), 26000.0 );
        TestEqual( TEXT( "The camera key at frame 5 of a shot, in a section starting at frame 24, is at frame 29 of the board, in ticks" ), KeyTimes[1].AsDecimal(), 29000.0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraTransformTimesRecursiveGivesNoDefaultFrameForAShotWithKeysTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraTransformTimesRecursiveGivesNoDefaultFrameForAShotWithKeys", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraTransformTimesRecursiveGivesNoDefaultFrameForAShotWithKeysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestArrangeSectionsSetting ArrangeSections( EArrangeSections::OnOneRow );
    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneSubSection* Section = FTestSequences::AddSection( Board, CreateBoardSequenceHelpersShotWithCameraKeys( Sequences, { 2, 5 } ), 0, 24 );
    if( !TestNotNull( TEXT( "The section of the shot with camera keys is created" ), Section ) )
    {
        return true;
    }

    TArray<FFrameTime> DefaultFrameTimes;
    BoardSequenceHelpers::GetCameraTransformTimesRecursive( *Section, DefaultFrameTimes );

    TestEqual( TEXT( "A section whose shot has camera keys has no default frame" ), DefaultFrameTimes.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraTransformTimesRecursiveGivesTheStartOfAShotWithoutKeyAsDefaultFrameTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraTransformTimesRecursiveGivesTheStartOfAShotWithoutKeyAsDefaultFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraTransformTimesRecursiveGivesTheStartOfAShotWithoutKeyAsDefaultFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestArrangeSectionsSetting ArrangeSections( EArrangeSections::OnOneRow );
    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestSequences::AddSection( Board, CreateBoardSequenceHelpersEmptyShot( Sequences ), 0, 24 );
    UMovieSceneSubSection* Section = FTestSequences::AddSection( Board, CreateBoardSequenceHelpersShotWithCameraKeys( Sequences, TArray<int32>() ), 24, 24 );
    if( !TestNotNull( TEXT( "The section of the shot without camera key is created" ), Section ) )
    {
        return true;
    }

    TArray<FFrameTime> DefaultFrameTimes;
    BoardSequenceHelpers::GetCameraTransformTimesRecursive( *Section, DefaultFrameTimes );

    // The camera cut of the shot starts at frame 0 of the shot, which is frame 24 of the board
    if( TestEqual( TEXT( "A section whose shot has a camera without key has 1 default frame" ), DefaultFrameTimes.Num(), 1 ) )
    {
        TestEqual( TEXT( "The default frame of a shot without camera key, in a section starting at frame 24, is frame 24 of the board, in ticks" ), DefaultFrameTimes[0].AsDecimal(), 24000.0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraTransformTimesRecursiveConvertsTheKeysOfTheShotsOfANestedBoardTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraTransformTimesRecursiveConvertsTheKeysOfTheShotsOfANestedBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraTransformTimesRecursiveConvertsTheKeysOfTheShotsOfANestedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestArrangeSectionsSetting ArrangeSections( EArrangeSections::OnOneRow );
    FTestSequences Sequences;

    // NestedBoard: [0, 24) shot with a key at frame 2    [24, 48) shot with a key at frame 5
    UBoardSequence* NestedBoard = Sequences.CreateBoard();
    FTestSequences::AddSection( NestedBoard, CreateBoardSequenceHelpersShotWithCameraKeys( Sequences, { 2 } ), 0, 24 );
    FTestSequences::AddSection( NestedBoard, CreateBoardSequenceHelpersShotWithCameraKeys( Sequences, { 5 } ), 24, 24 );

    // RootBoard: [0, 24) empty shot    [24, 72) NestedBoard
    UBoardSequence* RootBoard = Sequences.CreateBoard();
    FTestSequences::AddSection( RootBoard, CreateBoardSequenceHelpersEmptyShot( Sequences ), 0, 24 );
    UMovieSceneSubSection* NestedBoardSection = FTestSequences::AddSection( RootBoard, NestedBoard, 24, 48 );
    if( !TestNotNull( TEXT( "The section of the nested board is created" ), NestedBoardSection ) )
    {
        return true;
    }

    TArray<FFrameTime> DefaultFrameTimes;
    const TArray<FFrameTime> KeyTimes = BoardSequenceHelpers::GetCameraTransformTimesRecursive( *NestedBoardSection, DefaultFrameTimes );

    // First shot: key 2 is frame 2 of the nested board, so frame 24 + 2 = 26 of the root board
    // Second shot: key 5 is frame 24 + 5 = 29 of the nested board, so frame 24 + 29 = 53 of the root board
    if( TestEqual( TEXT( "A section whose nested board plays 2 shots with 1 camera key each has 2 camera transform times" ), KeyTimes.Num(), 2 ) )
    {
        TestEqual( TEXT( "The camera key of the first shot of a nested board is at frame 26 of the root board, in ticks" ), KeyTimes[0].AsDecimal(), 26000.0 );
        TestEqual( TEXT( "The camera key of the second shot of a nested board is at frame 53 of the root board, in ticks" ), KeyTimes[1].AsDecimal(), 53000.0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersBuildCameraTransformChannelProxyExposesTheChannelsOfTheCameraTransformSectionTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.BuildCameraTransformChannelProxyExposesTheChannelsOfTheCameraTransformSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersBuildCameraTransformChannelProxyExposesTheChannelsOfTheCameraTransformSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    UMovieScene3DTransformSection* TransformSection = AddBoardSequenceHelpersTransformSection( Hierarchy.Shot, Hierarchy.CameraBinding );
    FMovieSceneDoubleChannel* SectionChannel = TransformSection ? GetBoardSequenceHelpersFirstTransformChannel( TransformSection ) : nullptr;
    if( !TestNotNull( TEXT( "The transform section of the camera is created with its channels" ), SectionChannel ) )
    {
        return true;
    }
    Hierarchy.Refresh();

    const FChannelProxyBySectionMap Proxies = BoardSequenceHelpers::BuildCameraTransformChannelProxy( Hierarchy.GetPlayer(), *Hierarchy.ShotSection, MovieSceneSequenceID::Root );

    TestEqual( TEXT( "A section whose shot has 1 camera transform section has 1 camera transform proxy" ), Proxies.Num(), 1 );

    const TSharedPtr<FMovieSceneChannelProxy>* Proxy = Proxies.Find( TWeakObjectPtr<UMovieSceneSection>( TransformSection ) );
    if( TestNotNull( TEXT( "The camera transform proxy is stored under the transform section of the camera" ), Proxy ) && TestTrue( TEXT( "The camera transform proxy is valid" ), Proxy->IsValid() ) )
    {
        const TArrayView<FMovieSceneDoubleChannel*> ProxyChannels = ( *Proxy )->GetChannels<FMovieSceneDoubleChannel>();
        const int32 SectionChannelCount = TransformSection->GetChannelProxy().GetChannels<FMovieSceneDoubleChannel>().Num();
        if( TestEqual( TEXT( "The camera transform proxy exposes as many double channels as the transform section" ), ProxyChannels.Num(), SectionChannelCount ) && SectionChannelCount > 0 )
        {
            TestTrue( TEXT( "The first channel of the camera transform proxy is the first channel of the transform section itself" ), ProxyChannels[0] == SectionChannel );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersBuildAnimationsTransformChannelProxyMapsTheTransformSectionsToTheirAnimationTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.BuildAnimationsTransformChannelProxyMapsTheTransformSectionsToTheirAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersBuildAnimationsTransformChannelProxyMapsTheTransformSectionsToTheirAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    UMovieScene3DTransformSection* TransformSection = AddBoardSequenceHelpersTransformSection( Hierarchy.Shot, Hierarchy.FirstAnimationBinding );
    if( !TestNotNull( TEXT( "The transform section of the first animation is created" ), TransformSection ) )
    {
        return true;
    }
    Hierarchy.Refresh();

    const TMap<FGuid, FChannelProxyBySectionMap> Proxies = BoardSequenceHelpers::BuildAnimationsTransformChannelProxy( Hierarchy.GetPlayer(), *Hierarchy.ShotSection, MovieSceneSequenceID::Root );

    const FChannelProxyBySectionMap* FirstAnimationProxies = Proxies.Find( Hierarchy.FirstAnimationBinding );
    if( TestNotNull( TEXT( "The transform proxies hold an entry for the animation with a transform section" ), FirstAnimationProxies ) )
    {
        TestEqual( TEXT( "An animation with 1 transform section has 1 transform proxy" ), FirstAnimationProxies->Num(), 1 );
        TestTrue( TEXT( "The transform proxy of an animation is stored under its transform section" ), FirstAnimationProxies->Contains( TWeakObjectPtr<UMovieSceneSection>( TransformSection ) ) );
    }

    const FChannelProxyBySectionMap* SecondAnimationProxies = Proxies.Find( Hierarchy.SecondAnimationBinding );
    if( TestNotNull( TEXT( "The transform proxies hold an entry for the animation without transform section" ), SecondAnimationProxies ) )
    {
        TestEqual( TEXT( "An animation without transform section has no transform proxy" ), SecondAnimationProxies->Num(), 0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraSpawnedOfSectionReturnsTheSpawnedCameraTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraSpawnedOfSectionReturnsTheSpawnedCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraSpawnedOfSectionReturnsTheSpawnedCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    ACineCameraActor* Camera = BoardSequenceHelpers::GetCameraSpawned( Hierarchy.GetPlayer(), *Hierarchy.FirstShotSection, MovieSceneSequenceID::Root, Hierarchy.CameraBinding );

    TestTrue( TEXT( "The camera of a section is the camera actor spawned in the world for its shot" ), Camera == Hierarchy.SpawnedCamera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraSpawnedAtFrameReturnsTheSpawnedCameraTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraSpawnedAtFrameReturnsTheSpawnedCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraSpawnedAtFrameReturnsTheSpawnedCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    // Frame 6 is in the section of the first shot: [0, 48)
    ACineCameraActor* Camera = BoardSequenceHelpers::GetCameraSpawned( Hierarchy.GetPlayer(), Hierarchy.Board, MovieSceneSequenceID::Root, FrameToTick( 6 ), Hierarchy.CameraBinding );

    TestTrue( TEXT( "The camera at a frame is the camera actor spawned in the world for the shot under this frame" ), Camera == Hierarchy.SpawnedCamera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraSpawnedOfSectionReturnsNothingOnceTheCameraIsNotSpawnedTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraSpawnedOfSectionReturnsNothingOnceTheCameraIsNotSpawned", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraSpawnedOfSectionReturnsNothingOnceTheCameraIsNotSpawnedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }
    if( !TestTrue( TEXT( "The actors of the first shot are destroyed once the time is in the second shot" ), Hierarchy.LeaveFirstShot() ) )
    {
        return true;
    }

    ACineCameraActor* Camera = BoardSequenceHelpers::GetCameraSpawned( Hierarchy.GetPlayer(), *Hierarchy.FirstShotSection, MovieSceneSequenceID::Root, Hierarchy.CameraBinding );

    TestNull( TEXT( "A section whose spawnable camera is not spawned has no camera" ), Camera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraSpawnedOrTemplateOfSectionReturnsTheSpawnedCameraTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraSpawnedOrTemplateOfSectionReturnsTheSpawnedCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraSpawnedOrTemplateOfSectionReturnsTheSpawnedCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    ACineCameraActor* Camera = BoardSequenceHelpers::GetCameraSpawnedOrTemplate( Hierarchy.GetPlayer(), *Hierarchy.FirstShotSection, MovieSceneSequenceID::Root, Hierarchy.CameraBinding );

    TestTrue( TEXT( "The camera or template of a section is the camera actor spawned in the world, not its template, while it is spawned" ), Camera == Hierarchy.SpawnedCamera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraSpawnedOrTemplateOfSectionReturnsTheTemplateOnceTheCameraIsNotSpawnedTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraSpawnedOrTemplateOfSectionReturnsTheTemplateOnceTheCameraIsNotSpawned", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraSpawnedOrTemplateOfSectionReturnsTheTemplateOnceTheCameraIsNotSpawnedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }
    if( !TestTrue( TEXT( "The actors of the first shot are destroyed once the time is in the second shot" ), Hierarchy.LeaveFirstShot() ) )
    {
        return true;
    }

    ACineCameraActor* Camera = BoardSequenceHelpers::GetCameraSpawnedOrTemplate( Hierarchy.GetPlayer(), *Hierarchy.FirstShotSection, MovieSceneSequenceID::Root, Hierarchy.CameraBinding );

    // The template of a spawnable is an actor stored in the sequence of its binding, not in a world
    if( TestNotNull( TEXT( "A section whose spawnable camera is not spawned still has a camera or template" ), Camera ) )
    {
        TestTrue( TEXT( "The camera or template of a section whose camera is not spawned is the template stored in its shot" ), Camera->GetTypedOuter<UShotSequence>() == Hierarchy.FirstShot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraSpawnedOrTemplateAtFrameReturnsTheTemplateOnceTheCameraIsNotSpawnedTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraSpawnedOrTemplateAtFrameReturnsTheTemplateOnceTheCameraIsNotSpawned", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraSpawnedOrTemplateAtFrameReturnsTheTemplateOnceTheCameraIsNotSpawnedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }
    if( !TestTrue( TEXT( "The actors of the first shot are destroyed once the time is in the second shot" ), Hierarchy.LeaveFirstShot() ) )
    {
        return true;
    }

    // Frame 6 is in the section of the first shot: [0, 48)
    ACineCameraActor* Camera = BoardSequenceHelpers::GetCameraSpawnedOrTemplate( Hierarchy.GetPlayer(), Hierarchy.Board, MovieSceneSequenceID::Root, FrameToTick( 6 ), Hierarchy.CameraBinding );

    if( TestNotNull( TEXT( "A frame over a shot whose spawnable camera is not spawned still has a camera or template" ), Camera ) )
    {
        TestTrue( TEXT( "The camera or template at a frame over a shot whose camera is not spawned is the template stored in this shot" ), Camera->GetTypedOuter<UShotSequence>() == Hierarchy.FirstShot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraSpawnedOfSectionReturnsNothingForAnAnimationBindingTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraSpawnedOfSectionReturnsNothingForAnAnimationBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraSpawnedOfSectionReturnsNothingForAnAnimationBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    ACineCameraActor* Camera = BoardSequenceHelpers::GetCameraSpawned( Hierarchy.GetPlayer(), *Hierarchy.FirstShotSection, MovieSceneSequenceID::Root, Hierarchy.AnimationBinding );

    TestNull( TEXT( "The binding of a spawned animation actor gives no camera" ), Camera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraSpawnedOrTemplateOfSectionReturnsNothingForTheTemplateOfAnAnimationTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraSpawnedOrTemplateOfSectionReturnsNothingForTheTemplateOfAnAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraSpawnedOrTemplateOfSectionReturnsNothingForTheTemplateOfAnAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }
    if( !TestTrue( TEXT( "The actors of the first shot are destroyed once the time is in the second shot" ), Hierarchy.LeaveFirstShot() ) )
    {
        return true;
    }

    ACineCameraActor* Camera = BoardSequenceHelpers::GetCameraSpawnedOrTemplate( Hierarchy.GetPlayer(), *Hierarchy.FirstShotSection, MovieSceneSequenceID::Root, Hierarchy.AnimationBinding );

    TestNull( TEXT( "The binding of an animation actor which is not spawned gives no camera or template" ), Camera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraSpawnedAtFrameReturnsNothingForACameraOfAnotherShotTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraSpawnedAtFrameReturnsNothingForACameraOfAnotherShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraSpawnedAtFrameReturnsNothingForACameraOfAnotherShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    // Frame 60 is in the section of the second shot, [48, 96), and the camera is a binding of the first shot
    ACineCameraActor* Camera = BoardSequenceHelpers::GetCameraSpawned( Hierarchy.GetPlayer(), Hierarchy.Board, MovieSceneSequenceID::Root, FrameToTick( 60 ), Hierarchy.CameraBinding );

    TestNull( TEXT( "The binding of the spawned camera of a shot gives no camera at a frame over another shot" ), Camera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraSpawnedAtFrameReturnsNothingAfterTheLastSectionTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraSpawnedAtFrameReturnsNothingAfterTheLastSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraSpawnedAtFrameReturnsNothingAfterTheLastSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    // The last section of the board ends at frame 96
    ACineCameraActor* Camera = BoardSequenceHelpers::GetCameraSpawned( Hierarchy.GetPlayer(), Hierarchy.Board, MovieSceneSequenceID::Root, FrameToTick( 200 ), Hierarchy.CameraBinding );

    TestNull( TEXT( "The binding of a spawned camera gives no camera at a frame after the last section" ), Camera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetCameraSpawnedOfSectionReturnsNothingForASectionPlayingABoardTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetCameraSpawnedOfSectionReturnsNothingForASectionPlayingABoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetCameraSpawnedOfSectionReturnsNothingForASectionPlayingABoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    // The camera is possessed by the shot of the nested board, and the section plays the nested board
    ACineCameraActor* Camera = BoardSequenceHelpers::GetCameraSpawned( Hierarchy.GetPlayer(), *Hierarchy.NestedBoardSection, MovieSceneSequenceID::Root, Hierarchy.NestedCameraBinding );

    TestNull( TEXT( "A section playing a board has no camera, even for the binding of the camera of a shot of this board" ), Camera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationSpawnedOfSectionReturnsTheSpawnedAnimationTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationSpawnedOfSectionReturnsTheSpawnedAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationSpawnedOfSectionReturnsTheSpawnedAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    const TArray<AOdysseyAnimationActor*> Animations = BoardSequenceHelpers::GetAnimationSpawned( Hierarchy.GetPlayer(), *Hierarchy.FirstShotSection, MovieSceneSequenceID::Root, Hierarchy.AnimationBinding );

    if( TestEqual( TEXT( "A spawned animation binding of a section gives 1 animation" ), Animations.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation of a binding of a section is the animation actor spawned in the world for its shot" ), Animations[0] == Hierarchy.SpawnedAnimation );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationSpawnedAtFrameReturnsTheSpawnedAnimationTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationSpawnedAtFrameReturnsTheSpawnedAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationSpawnedAtFrameReturnsTheSpawnedAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    // Frame 6 is in the section of the first shot: [0, 48)
    const TArray<AOdysseyAnimationActor*> Animations = BoardSequenceHelpers::GetAnimationSpawned( Hierarchy.GetPlayer(), Hierarchy.Board, MovieSceneSequenceID::Root, FrameToTick( 6 ), Hierarchy.AnimationBinding );

    if( TestEqual( TEXT( "A spawned animation binding of the shot under a frame gives 1 animation" ), Animations.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation of a binding at a frame is the animation actor spawned in the world for the shot under this frame" ), Animations[0] == Hierarchy.SpawnedAnimation );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationSpawnedOfSectionReturnsNothingOnceTheAnimationIsNotSpawnedTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationSpawnedOfSectionReturnsNothingOnceTheAnimationIsNotSpawned", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationSpawnedOfSectionReturnsNothingOnceTheAnimationIsNotSpawnedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }
    if( !TestTrue( TEXT( "The actors of the first shot are destroyed once the time is in the second shot" ), Hierarchy.LeaveFirstShot() ) )
    {
        return true;
    }

    const TArray<AOdysseyAnimationActor*> Animations = BoardSequenceHelpers::GetAnimationSpawned( Hierarchy.GetPlayer(), *Hierarchy.FirstShotSection, MovieSceneSequenceID::Root, Hierarchy.AnimationBinding );

    TestEqual( TEXT( "A spawnable animation binding which is not spawned gives no animation" ), Animations.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationSpawnedOrTemplateOfSectionReturnsTheSpawnedAnimationTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationSpawnedOrTemplateOfSectionReturnsTheSpawnedAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationSpawnedOrTemplateOfSectionReturnsTheSpawnedAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    const TArray<AOdysseyAnimationActor*> Animations = BoardSequenceHelpers::GetAnimationSpawnedOrTemplate( Hierarchy.GetPlayer(), *Hierarchy.FirstShotSection, MovieSceneSequenceID::Root, Hierarchy.AnimationBinding );

    if( TestEqual( TEXT( "A spawned animation binding of a section gives 1 animation or template" ), Animations.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation or template of a binding of a section is the animation actor spawned in the world, not its template, while it is spawned" ), Animations[0] == Hierarchy.SpawnedAnimation );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationSpawnedOrTemplateOfSectionReturnsTheTemplateOnceTheAnimationIsNotSpawnedTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationSpawnedOrTemplateOfSectionReturnsTheTemplateOnceTheAnimationIsNotSpawned", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationSpawnedOrTemplateOfSectionReturnsTheTemplateOnceTheAnimationIsNotSpawnedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }
    if( !TestTrue( TEXT( "The actors of the first shot are destroyed once the time is in the second shot" ), Hierarchy.LeaveFirstShot() ) )
    {
        return true;
    }

    const TArray<AOdysseyAnimationActor*> Animations = BoardSequenceHelpers::GetAnimationSpawnedOrTemplate( Hierarchy.GetPlayer(), *Hierarchy.FirstShotSection, MovieSceneSequenceID::Root, Hierarchy.AnimationBinding );

    // The template of a spawnable is an actor stored in the sequence of its binding, not in a world
    if( TestEqual( TEXT( "A spawnable animation binding which is not spawned still gives 1 animation or template" ), Animations.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation or template of a binding which is not spawned is the template stored in its shot" ), Animations[0]->GetTypedOuter<UShotSequence>() == Hierarchy.FirstShot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationSpawnedOrTemplateAtFrameReturnsTheTemplateOnceTheAnimationIsNotSpawnedTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationSpawnedOrTemplateAtFrameReturnsTheTemplateOnceTheAnimationIsNotSpawned", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationSpawnedOrTemplateAtFrameReturnsTheTemplateOnceTheAnimationIsNotSpawnedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }
    if( !TestTrue( TEXT( "The actors of the first shot are destroyed once the time is in the second shot" ), Hierarchy.LeaveFirstShot() ) )
    {
        return true;
    }

    // Frame 6 is in the section of the first shot: [0, 48)
    const TArray<AOdysseyAnimationActor*> Animations = BoardSequenceHelpers::GetAnimationSpawnedOrTemplate( Hierarchy.GetPlayer(), Hierarchy.Board, MovieSceneSequenceID::Root, FrameToTick( 6 ), Hierarchy.AnimationBinding );

    if( TestEqual( TEXT( "A spawnable animation binding which is not spawned, in the shot under a frame, still gives 1 animation or template" ), Animations.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation or template of a binding which is not spawned, at a frame, is the template stored in the shot under this frame" ), Animations[0]->GetTypedOuter<UShotSequence>() == Hierarchy.FirstShot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationSpawnedOfSectionReturnsNothingForACameraBindingTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationSpawnedOfSectionReturnsNothingForACameraBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationSpawnedOfSectionReturnsNothingForACameraBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    const TArray<AOdysseyAnimationActor*> Animations = BoardSequenceHelpers::GetAnimationSpawned( Hierarchy.GetPlayer(), *Hierarchy.FirstShotSection, MovieSceneSequenceID::Root, Hierarchy.CameraBinding );

    TestEqual( TEXT( "The binding of a spawned camera gives no animation" ), Animations.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationSpawnedOrTemplateOfSectionReturnsNothingForTheTemplateOfACameraTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationSpawnedOrTemplateOfSectionReturnsNothingForTheTemplateOfACamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationSpawnedOrTemplateOfSectionReturnsNothingForTheTemplateOfACameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }
    if( !TestTrue( TEXT( "The actors of the first shot are destroyed once the time is in the second shot" ), Hierarchy.LeaveFirstShot() ) )
    {
        return true;
    }

    const TArray<AOdysseyAnimationActor*> Animations = BoardSequenceHelpers::GetAnimationSpawnedOrTemplate( Hierarchy.GetPlayer(), *Hierarchy.FirstShotSection, MovieSceneSequenceID::Root, Hierarchy.CameraBinding );

    TestEqual( TEXT( "The binding of a camera which is not spawned gives no animation or template" ), Animations.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationSpawnedAtFrameReturnsNothingForAnAnimationOfAnotherShotTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationSpawnedAtFrameReturnsNothingForAnAnimationOfAnotherShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationSpawnedAtFrameReturnsNothingForAnAnimationOfAnotherShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    // Frame 60 is in the section of the second shot, [48, 96), and the animation is a binding of the first shot
    const TArray<AOdysseyAnimationActor*> Animations = BoardSequenceHelpers::GetAnimationSpawned( Hierarchy.GetPlayer(), Hierarchy.Board, MovieSceneSequenceID::Root, FrameToTick( 60 ), Hierarchy.AnimationBinding );

    TestEqual( TEXT( "The binding of the spawned animation of a shot gives no animation at a frame over another shot" ), Animations.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationSpawnedAtFrameReturnsNothingAfterTheLastSectionTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationSpawnedAtFrameReturnsNothingAfterTheLastSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationSpawnedAtFrameReturnsNothingAfterTheLastSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSpawnedBoardSequenceHelpersHierarchy Hierarchy;
    if( !TestTrue( TEXT( "The hierarchy of the test is built and the actors of its first shot are spawned" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    // The last section of the board ends at frame 96
    const TArray<AOdysseyAnimationActor*> Animations = BoardSequenceHelpers::GetAnimationSpawned( Hierarchy.GetPlayer(), Hierarchy.Board, MovieSceneSequenceID::Root, FrameToTick( 200 ), Hierarchy.AnimationBinding );

    TestEqual( TEXT( "The binding of a spawned animation gives no animation at a frame after the last section" ), Animations.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardSequenceHelpersGetAnimationSpawnedOfSectionReturnsNothingForASectionPlayingABoardTest, "Odyssey.Epos.Sequence.BoardSequenceHelpers.GetAnimationSpawnedOfSectionReturnsNothingForASectionPlayingABoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardSequenceHelpersGetAnimationSpawnedOfSectionReturnsNothingForASectionPlayingABoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestBoardSequenceHelpersHierarchy Hierarchy( ETestBoardSequenceHelpersContent::WithPossessedActors );
    if( !TestTrue( TEXT( "The hierarchy of the test is built and its actors are possessed" ), Hierarchy.IsBuilt() ) )
    {
        return true;
    }

    // The animation is possessed by the shot of the nested board, and the section plays the nested board
    const TArray<AOdysseyAnimationActor*> Animations = BoardSequenceHelpers::GetAnimationSpawned( Hierarchy.GetPlayer(), *Hierarchy.NestedBoardSection, MovieSceneSequenceID::Root, Hierarchy.NestedAnimationBinding );

    TestEqual( TEXT( "A section playing a board has no animation, even for the binding of the animation of a shot of this board" ), Animations.Num(), 0 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
