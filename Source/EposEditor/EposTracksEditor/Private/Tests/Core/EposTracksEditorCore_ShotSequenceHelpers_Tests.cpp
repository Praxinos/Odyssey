// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "Channels/MovieSceneChannelHandle.h"
#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneDoubleChannel.h"
#include "Channels/MovieSceneFloatChannel.h"
#include "CineCameraActor.h"
#include "Containers/Array.h"
#include "Containers/ArrayView.h"
#include "Containers/Map.h"
#include "Containers/UnrealString.h"
#include "Curves/KeyHandle.h"
#include "GameFramework/Actor.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Materials/MaterialParameters.h"
#include "Math/Range.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "Misc/Optional.h"
#include "MovieScene.h"
#include "MovieScenePossessable.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieScene3DAttachSection.h"
#include "Sections/MovieScene3DTransformSection.h"
#include "Sections/MovieSceneComponentMaterialParameterSection.h"
#include "Sections/MovieSceneParameterSection.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"
#include "Tracks/MovieScene3DAttachTrack.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "Tracks/MovieSceneMaterialTrack.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "Board/BoardSequence.h"
#include "EposSequenceHelpers.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationActor.h"
#include "OdysseyAnimationComponent.h"
#include "OdysseyAnimationCutChannel.h"
#include "OdysseyAnimationTimelineSection.h"
#include "OdysseyAnimationTimelineTrack.h"
#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-015: the creation of the material track of a binding without any resolved object;
// - EPOS-BUG-016: the search of a child binding when a parent is not a possessable, or when two children hold the same kind of track;
// - EPOS-BUG-019: the order of the camera transform times when several channels are keyed at different times (the tests key one channel, or one time);
// - EPOS-BUG-020: the opacity channels exposed outside the editor;
// - EPOS-BUG-150: GetAnimationSpawned called without sequence (every lookup of a spawnable gives its shot here);
// - EPOS-BUG-193 (fixed by the commit cb63ab42c, now tested in EposTracksEditorCore_BoardSequenceHelpers_Tests.cpp): a Sequencer opened on a board whose shot holds a timeline section without animation (the animation actor created under a board has its animation);
// - EPOS-BUG-213: which binding wins when a shot holds several cameras, and the order of the animation bindings (the shots with spawnables hold one camera and one animation).
// The lookups of the spawned actors and of their templates are tested with possessables (FTestBareSequencer), then with real spawnables
// (FTestSpawningSequencer): spawned in a root shot, and not spawned in a shot of a board while the time is in another shot.
// Not tested either:
// - a spawnable with several binding references, and the lookups of the bindings (GetCameraBinding, GetAnimationBindings) of spawnables which are not spawned:
//   they are only used here to prepare the tests;
// - under a board, an animation holding a cell: not tested yet here. It crashed the editor run without rendering before the commit 2c604d41d (EPOS-BUG-343, see FTestSpawningSequencer);
// - the creation of the material track by FindOrCreateMaterialParameterTrackAndSections, which needs the binding of the component known by the player;
// - ConvertToOpacityKey with a channel which is not a float channel: the engine asserts on the cast of the handle before the function can answer.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** The two bindings of an animation in a test shot: the one of the actor, and the one of its component. */
struct FTestShotSequenceHelpersAnimationBindings
{
    /** The binding of the animation actor. */
    FGuid AnimationGuid;

    /** The binding of the component of the animation actor: a child of the binding of the actor. */
    FGuid ComponentGuid;
};

/** A test shot whose animation has an opacity key. */
struct FTestShotSequenceHelpersOpacity
{
    /** The binding of the animation actor. */
    FGuid AnimationGuid;

    /** The section holding the opacity parameter. */
    UMovieSceneComponentMaterialParameterSection* Section = nullptr;
};

/** Add a possessable of a class to a test shot, bound to no object. */
static FGuid
AddShotSequenceHelpersPossessable( UShotSequence* Shot, const TCHAR* Name, UClass* Class )
{
    return Shot->GetMovieScene()->AddPossessable( FString( Name ), Class );
}

/** Add a possessable of a class to a test shot, bound to no object, as a child of another possessable. */
static FGuid
AddShotSequenceHelpersChildPossessable( UShotSequence* Shot, const TCHAR* Name, UClass* Class, const FGuid& ParentGuid )
{
    UMovieScene* MovieScene = Shot->GetMovieScene();
    const FGuid Guid = MovieScene->AddPossessable( FString( Name ), Class );
    MovieScene->FindPossessable( Guid )->SetParent( ParentGuid, MovieScene );

    return Guid;
}

/** Add the bindings of an animation to a test shot, bound to no object. */
static FTestShotSequenceHelpersAnimationBindings
AddShotSequenceHelpersAnimationBindings( UShotSequence* Shot )
{
    FTestShotSequenceHelpersAnimationBindings Bindings;
    Bindings.AnimationGuid = AddShotSequenceHelpersPossessable( Shot, TEXT( "Animation" ), AOdysseyAnimationActor::StaticClass() );
    Bindings.ComponentGuid = AddShotSequenceHelpersChildPossessable( Shot, TEXT( "AnimationComponent" ), UOdysseyAnimationComponent::StaticClass(), Bindings.AnimationGuid );

    return Bindings;
}

/** Add a possessable to a test shot, and bind an actor of the world of the editor to it. */
static FGuid
PossessShotSequenceHelpersActor( UShotSequence* Shot, AActor* Actor )
{
    const FGuid Guid = Shot->GetMovieScene()->AddPossessable( Actor->GetName(), Actor->GetClass() );
    Shot->BindPossessableObject( Guid, *Actor, Actor->GetWorld() );

    return Guid;
}

/** Add a new section with a range to a track. */
static UMovieSceneSection*
AddShotSequenceHelpersSection( UMovieSceneTrack* Track, const TRange<FFrameNumber>& Range )
{
    UMovieSceneSection* Section = Track->CreateNewSection();
    Section->SetRange( Range );
    Track->AddSection( *Section );

    return Section;
}

/** Add an attach track to a binding of a test shot. */
static UMovieSceneTrack*
AddShotSequenceHelpersAttachTrack( UShotSequence* Shot, const FGuid& Guid )
{
    return Shot->GetMovieScene()->AddTrack<UMovieScene3DAttachTrack>( Guid );
}

/** Add an animation timeline track to a binding of a test shot. */
static UMovieSceneTrack*
AddShotSequenceHelpersTimelineTrack( UShotSequence* Shot, const FGuid& Guid )
{
    return Shot->GetMovieScene()->AddTrack<UOdysseyAnimationTimelineTrack>( Guid );
}

/** Add a material track to a binding of a test shot. */
static UMovieSceneTrack*
AddShotSequenceHelpersMaterialTrack( UShotSequence* Shot, const FGuid& Guid )
{
    return Shot->GetMovieScene()->AddTrack<UMovieSceneComponentMaterialTrack>( Guid );
}

/** Add a new material parameter section with a range to a material track. */
static UMovieSceneComponentMaterialParameterSection*
AddShotSequenceHelpersMaterialSection( UMovieSceneTrack* MaterialTrack, const TRange<FFrameNumber>& Range )
{
    return CastChecked<UMovieSceneComponentMaterialParameterSection>( AddShotSequenceHelpersSection( MaterialTrack, Range ) );
}

/** Add a new section of the old kind of parameter sections, without end, to a material track. */
static UMovieSceneParameterSection*
AddShotSequenceHelpersLegacyMaterialSection( UMovieSceneTrack* MaterialTrack )
{
    UMovieSceneParameterSection* Section = NewObject<UMovieSceneParameterSection>( MaterialTrack, NAME_None, RF_Transactional );
    Section->SetRange( TRange<FFrameNumber>::All() );
    MaterialTrack->AddSection( *Section );

    return Section;
}

/** Add a key to a scalar parameter of a material parameter section, creating the parameter if needed. */
static void
AddShotSequenceHelpersScalarKey( UMovieSceneComponentMaterialParameterSection* Section, const TCHAR* ParameterName, int32 Frame, float Value )
{
    Section->AddScalarParameterKey( FMaterialParameterInfo( ParameterName ), FrameToTick( Frame ), Value, FString(), FString() );
}

/** Add a transform track with one section without end to a binding of a test shot, and return this section. */
static UMovieSceneSection*
AddShotSequenceHelpersTransformSection( UShotSequence* Shot, const FGuid& Guid )
{
    UMovieSceneTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieScene3DTransformTrack>( Guid );

    return AddShotSequenceHelpersSection( Track, TRange<FFrameNumber>::All() );
}

/**
 * Add a key to one of the channels of a transform section.
 *
 * @param TransformSection  The transform section.
 * @param ChannelIndex      The channel: 0 to 2 for the location, 3 to 5 for the rotation, 6 to 8 for the scale.
 * @param Frame             The displayed frame of the key.
 */
static void
AddShotSequenceHelpersTransformKey( UMovieSceneSection* TransformSection, int32 ChannelIndex, int32 Frame )
{
    TransformSection->GetChannelProxy().GetChannel<FMovieSceneDoubleChannel>( ChannelIndex )->AddLinearKey( FrameToTick( Frame ), 1.0 );
}

/** Add a single camera cut track to a test shot, with a section showing a binding from the frame 0 for a duration in displayed frames. */
static void
AddShotSequenceHelpersCameraCut( UShotSequence* Shot, const FGuid& CameraGuid, int32 DurationInFrames )
{
    UMovieSceneTrack* CameraCutTrack = Shot->GetMovieScene()->AddCameraCutTrack( UMovieSceneSingleCameraCutTrack::StaticClass() );
    UMovieSceneSection* Section = AddShotSequenceHelpersSection( CameraCutTrack, FramesToRange( 0, DurationInFrames ) );
    CastChecked<UMovieSceneSingleCameraCutSection>( Section )->SetCameraGuid( CameraGuid );
}

/** Add a camera binding to a test shot, with a camera cut of 10 displayed frames and a transform section, and return this section. */
static UMovieSceneSection*
AddShotSequenceHelpersCameraWithCut( UShotSequence* Shot )
{
    const FGuid CameraGuid = AddShotSequenceHelpersPossessable( Shot, TEXT( "Camera" ), ACineCameraActor::StaticClass() );
    AddShotSequenceHelpersCameraCut( Shot, CameraGuid, 10 );

    return AddShotSequenceHelpersTransformSection( Shot, CameraGuid );
}

/**
 * Give a playback range of 48 displayed frames to a test shot, and an animation whose opacity has one key.
 *
 * @param Shot      The test shot.
 * @param Frame     The displayed frame of the opacity key.
 * @param Opacity   The value of the opacity key.
 */
static FTestShotSequenceHelpersOpacity
AddShotSequenceHelpersOpacityKey( UShotSequence* Shot, int32 Frame, float Opacity )
{
    Shot->GetMovieScene()->SetPlaybackRange( FramesToRange( 0, 48 ) );

    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneTrack* MaterialTrack = AddShotSequenceHelpersMaterialTrack( Shot, Bindings.ComponentGuid );

    FTestShotSequenceHelpersOpacity Result;
    Result.AnimationGuid = Bindings.AnimationGuid;
    Result.Section = AddShotSequenceHelpersMaterialSection( MaterialTrack, TRange<FFrameNumber>::All() );
    AddShotSequenceHelpersScalarKey( Result.Section, TEXT( "DrawingOpacity" ), Frame, Opacity );

    return Result;
}

/** Return times as their ticks separated by commas. */
static FString
ShotSequenceHelpersTimesToString( TArrayView<const FFrameNumber> Times )
{
    return FString::JoinBy( Times, TEXT( "," ), []( const FFrameNumber& Time ) { return FString::FromInt( Time.Value ); } );
}

/** Create a test shot of 48 frames without any track. */
static UShotSequence*
CreateShotSequenceHelpersSpawnShot( FTestSequences& Sequences, ETestSequenceKind Kind )
{
    UShotSequence* Shot = Sequences.CreateShot( Kind );
    Shot->Resize( FramesToTicks( 48 ) );

    return Shot;
}

/** Return the arguments creating a spawnable camera named by the naming convention. */
static FCameraArgs
MakeShotSequenceHelpersSpawnCameraArgs()
{
    FCameraArgs CameraArgs;
    CameraArgs.mSpawnable = true;

    return CameraArgs;
}

/** Return the arguments creating a spawnable animation actor named by the naming convention, displaying an animation of the test. */
static FAnimationArgs
MakeShotSequenceHelpersSpawnAnimationArgs( UOdysseyAnimation* Animation )
{
    FAnimationArgs AnimationArgs;
    AnimationArgs.mAnimation = Animation;
    AnimationArgs.mSpawnable = true;

    return AnimationArgs;
}

/**
 * A root test shot of 48 frames opened in a Sequencer with a spawn register, holding one spawnable camera and one spawnable animation actor
 * created by the tools of the shots: both are spawned in the world of the editor.
 *
 * The settings read by the tools, the world of the editor and the current viewport are isolated, and restored on destruction.
 * Check GetSetupError() before using it.
 */
struct FTestShotSequenceHelpersSpawnedShot
{
    FTestShotSequenceHelpersSpawnedShot()
        : Shot( CreateShotSequenceHelpersSpawnShot( Sequences, ETestSequenceKind::Transient ) )
        , TestSequencer( Shot )
    {
        // Without its animation, the tool would create an animation asset next to the shot: it is not called
        UOdysseyAnimation* Animation = Animations.Create();
        bHasAnimation = Animation != nullptr;
        if( !bHasAnimation )
        {
            return;
        }

        ShotSequenceTools::CreateCameraWithAnimation( TestSequencer.Sequencer.Get(), MakeShotSequenceHelpersSpawnCameraArgs(), MakeShotSequenceHelpersSpawnAnimationArgs( Animation ) );

        IMovieScenePlayer& Player = TestSequencer.GetPlayer();
        CameraGuid = ShotSequenceHelpers::GetCameraBinding( Player, Shot, MovieSceneSequenceID::Root );
        const TArray<FGuid> AnimationGuids = ShotSequenceHelpers::GetAnimationBindings( Player, Shot, MovieSceneSequenceID::Root );
        if( AnimationGuids.Num() == 1 )
        {
            AnimationGuid = AnimationGuids[0];
        }
    }

    FTestShotSequenceHelpersSpawnedShot( const FTestShotSequenceHelpersSpawnedShot& ) = delete;
    FTestShotSequenceHelpersSpawnedShot& operator=( const FTestShotSequenceHelpersSpawnedShot& ) = delete;

    /** Return what is missing to run a test, or an empty string when the camera and the animation actor are bound and spawned once. */
    FString GetSetupError() const
    {
        if( !bHasAnimation )
        {
            return TEXT( "The animation of the test is not created" );
        }
        if( !CameraGuid.IsValid() )
        {
            return TEXT( "The shot of the test has no camera binding" );
        }
        if( !AnimationGuid.IsValid() )
        {
            return TEXT( "The shot of the test does not have its only animation binding" );
        }
        if( WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num() != 1 )
        {
            return TEXT( "The world of the editor does not hold the only spawned camera of the test" );
        }
        if( WorldScope.GetNewActorsOfClass<AOdysseyAnimationActor>().Num() != 1 )
        {
            return TEXT( "The world of the editor does not hold the only spawned animation actor of the test" );
        }

        return FString();
    }

    /** Return the player the helpers of the sequences take. */
    IMovieScenePlayer& GetPlayer() const
    {
        return TestSequencer.GetPlayer();
    }

    /** Return the only camera spawned in the world of the editor since the fixture exists. */
    ACineCameraActor* GetWorldCamera() const
    {
        return WorldScope.GetNewActorsOfClass<ACineCameraActor>()[0];
    }

    /** Return the only animation actor spawned in the world of the editor since the fixture exists. */
    AOdysseyAnimationActor* GetWorldAnimationActor() const
    {
        return WorldScope.GetNewActorsOfClass<AOdysseyAnimationActor>()[0];
    }

    /** The settings of the Epos tracks editor read by the tools. */
    FTestTracksEditorSettings TracksEditorSettings;

    /** The naming convention naming the created actors. */
    FTestNamingConventionSettings NamingSettings;

    /** The owner of the shot. */
    FTestSequences Sequences;

    /** The owner of the animation displayed by the animation actor. */
    FTestAnimations Animations;

    /** The root shot. */
    UShotSequence* Shot;

    /** The world of the editor, whose new actors are the spawned ones. */
    FTestEditorWorldScope WorldScope;

    /** The viewport at whose view the tools create the camera. */
    FTestLevelViewportClient Viewport;

    /** The Sequencer opened on the shot. */
    FTestSpawningSequencer TestSequencer;

    /** Whether the animation given to the tool creating the animation actor was created. */
    bool bHasAnimation = false;

    /** The binding of the spawnable camera. */
    FGuid CameraGuid;

    /** The binding of the spawnable animation actor. */
    FGuid AnimationGuid;
};

/**
 * A test board playing two shots of 48 frames one after the other, opened in a Sequencer with a spawn register.
 * The first shot holds one spawnable camera and one spawnable animation actor created by the tools of the boards.
 * The time is then moved to the frame 60, inside the second shot: the spawnables of the first shot are not spawned anymore.
 *
 * The animation holds no cell: it was the only kind allowed under a board before the commit 2c604d41d (see FTestSpawningSequencer).
 * The settings read by the tools, the world of the editor and the current viewport are isolated, and restored on destruction.
 * Check GetSetupError() before using it.
 */
struct FTestShotSequenceHelpersUnspawnedShot
{
    FTestShotSequenceHelpersUnspawnedShot()
        : Board( Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset ) )
        , Shot( CreateShotSequenceHelpersSpawnShot( Sequences, ETestSequenceKind::InMemoryAsset ) )
        , OtherShot( CreateShotSequenceHelpersSpawnShot( Sequences, ETestSequenceKind::InMemoryAsset ) )
        , ShotSection( FTestSequences::AddSection( Board, Shot, 0, 48 ) )
        , OtherShotSection( FTestSequences::AddSection( Board, OtherShot, 48, 48 ) )
        , TestSequencer( Board )
    {
        if( !ShotSection || !OtherShotSection )
        {
            return;
        }

        BoardSequenceTools::CreateCameraWithAnimation( TestSequencer.Sequencer.Get(), *ShotSection, FrameToTick( 0 ), MakeShotSequenceHelpersSpawnCameraArgs(), MakeShotSequenceHelpersSpawnAnimationArgs( Animations.CreateWithoutCell() ) );
        TestSequencer.Refresh();

        IMovieScenePlayer& Player = TestSequencer.GetPlayer();
        ShotSequenceID = BoardSequenceHelpers::GetInnerSequence( Player, *ShotSection, MovieSceneSequenceID::Root ).mInnerSequenceId;
        CameraGuid = BoardSequenceHelpers::GetCameraBinding( Player, *ShotSection, MovieSceneSequenceID::Root );
        const TArray<FGuid> AnimationGuids = BoardSequenceHelpers::GetAnimationBindings( Player, *ShotSection, MovieSceneSequenceID::Root );
        if( AnimationGuids.Num() == 1 )
        {
            AnimationGuid = AnimationGuids[0];
        }
        SpawnedCameraCountInShot = WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num();
        SpawnedAnimationActorCountInShot = WorldScope.GetNewActorsOfClass<AOdysseyAnimationActor>().Num();

        // Frame 60 is in the other shot, which plays the frames 48 to 96 of the board
        TestSequencer.GoToFrame( 60 );
    }

    FTestShotSequenceHelpersUnspawnedShot( const FTestShotSequenceHelpersUnspawnedShot& ) = delete;
    FTestShotSequenceHelpersUnspawnedShot& operator=( const FTestShotSequenceHelpersUnspawnedShot& ) = delete;

    /**
     * Return what is missing to run a test, or an empty string when the camera and the animation actor of the first shot are bound,
     * were spawned once while the time was in their shot, and are not in the world anymore.
     */
    FString GetSetupError() const
    {
        if( !ShotSection || !OtherShotSection )
        {
            return TEXT( "The sections of the board of the test are not created" );
        }
        if( ShotSequenceID == MovieSceneSequenceID::Invalid )
        {
            return TEXT( "The shot of the test is not played by the board" );
        }
        if( !CameraGuid.IsValid() )
        {
            return TEXT( "The shot of the test has no camera binding" );
        }
        if( !AnimationGuid.IsValid() )
        {
            return TEXT( "The shot of the test does not have its only animation binding" );
        }
        if( SpawnedCameraCountInShot != 1 )
        {
            return TEXT( "The camera of the test was not spawned once while the time was in its shot" );
        }
        if( SpawnedAnimationActorCountInShot != 1 )
        {
            return TEXT( "The animation actor of the test was not spawned once while the time was in its shot" );
        }
        if( WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num() != 0 )
        {
            return TEXT( "The camera of the test is still in the world of the editor while the time is in the other shot" );
        }
        if( WorldScope.GetNewActorsOfClass<AOdysseyAnimationActor>().Num() != 0 )
        {
            return TEXT( "The animation actor of the test is still in the world of the editor while the time is in the other shot" );
        }

        return FString();
    }

    /** Return the player the helpers of the sequences take. */
    IMovieScenePlayer& GetPlayer() const
    {
        return TestSequencer.GetPlayer();
    }

    /** The settings of the Epos tracks editor read by the tools. */
    FTestTracksEditorSettings TracksEditorSettings;

    /** The naming convention naming the created actors. */
    FTestNamingConventionSettings NamingSettings;

    /** The owner of the board and of the shots. */
    FTestSequences Sequences;

    /** The owner of the animation displayed by the animation actor. */
    FTestAnimations Animations;

    /** The root board. */
    UBoardSequence* Board;

    /** The shot holding the spawnables, played by the frames 0 to 48 of the board. */
    UShotSequence* Shot;

    /** The shot without any binding, played by the frames 48 to 96 of the board. */
    UShotSequence* OtherShot;

    /** The section of the board playing the shot holding the spawnables. */
    UMovieSceneSubSection* ShotSection;

    /** The section of the board playing the other shot. */
    UMovieSceneSubSection* OtherShotSection;

    /** The world of the editor, whose new actors are the spawned ones. */
    FTestEditorWorldScope WorldScope;

    /** The viewport at whose view the tools create the camera. */
    FTestLevelViewportClient Viewport;

    /** The Sequencer opened on the board. */
    FTestSpawningSequencer TestSequencer;

    /** The id, in the Sequencer, of the shot holding the spawnables. */
    FMovieSceneSequenceID ShotSequenceID = MovieSceneSequenceID::Invalid;

    /** The binding of the spawnable camera. */
    FGuid CameraGuid;

    /** The binding of the spawnable animation actor. */
    FGuid AnimationGuid;

    /** The number of cameras spawned in the world of the editor while the time was in the shot holding the spawnables. */
    int32 SpawnedCameraCountInShot = 0;

    /** The number of animation actors spawned in the world of the editor while the time was in the shot holding the spawnables. */
    int32 SpawnedAnimationActorCountInShot = 0;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraBindingIsThePossessableOfTheCameraTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraBindingIsThePossessableOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraBindingIsThePossessableOfTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot();
    AActor* OtherActor = Actors.Spawn<AActor>();
    ACineCameraActor* Camera = Actors.Spawn<ACineCameraActor>();
    if( !OtherActor || !Camera )
    {
        AddError( TEXT( "The actors of the test are not spawned" ) );
        return false;
    }
    PossessShotSequenceHelpersActor( Shot, OtherActor );
    const FGuid CameraGuid = PossessShotSequenceHelpersActor( Shot, Camera );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const FGuid FoundGuid = ShotSequenceHelpers::GetCameraBinding( Player, Shot, MovieSceneSequenceID::Root );

    TestTrue( TEXT( "The camera binding of a shot is the possessable bound to its camera" ), FoundGuid == CameraGuid );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraBindingIsInvalidWithoutCameraTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraBindingIsInvalidWithoutCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraBindingIsInvalidWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot();
    AActor* OtherActor = Actors.Spawn<AActor>();
    if( !OtherActor )
    {
        AddError( TEXT( "The actor of the test is not spawned" ) );
        return false;
    }
    PossessShotSequenceHelpersActor( Shot, OtherActor );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const FGuid FoundGuid = ShotSequenceHelpers::GetCameraBinding( Player, Shot, MovieSceneSequenceID::Root );

    TestFalse( TEXT( "A shot whose only possessable is not bound to a camera has no camera binding" ), FoundGuid.IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraSpawnedIsTheBoundCameraTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraSpawnedIsTheBoundCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraSpawnedIsTheBoundCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot();
    ACineCameraActor* Camera = Actors.Spawn<ACineCameraActor>();
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned" ) );
        return false;
    }
    const FGuid CameraGuid = PossessShotSequenceHelpersActor( Shot, Camera );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ACineCameraActor* FoundCamera = ShotSequenceHelpers::GetCameraSpawned( Player, Shot, MovieSceneSequenceID::Root, CameraGuid );

    TestTrue( TEXT( "The camera of a camera binding is the camera bound to its possessable" ), FoundCamera == Camera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraSpawnedIsNullForAnotherActorTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraSpawnedIsNullForAnotherActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraSpawnedIsNullForAnotherActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot();
    AActor* OtherActor = Actors.Spawn<AActor>();
    if( !OtherActor )
    {
        AddError( TEXT( "The actor of the test is not spawned" ) );
        return false;
    }
    const FGuid OtherGuid = PossessShotSequenceHelpersActor( Shot, OtherActor );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ACineCameraActor* FoundCamera = ShotSequenceHelpers::GetCameraSpawned( Player, Shot, MovieSceneSequenceID::Root, OtherGuid );

    TestTrue( TEXT( "A binding whose actor is not a camera gives no camera" ), FoundCamera == nullptr );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraSpawnedOrTemplateIsTheBoundCameraTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraSpawnedOrTemplateIsTheBoundCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraSpawnedOrTemplateIsTheBoundCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot();
    ACineCameraActor* Camera = Actors.Spawn<ACineCameraActor>();
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned" ) );
        return false;
    }
    const FGuid CameraGuid = PossessShotSequenceHelpersActor( Shot, Camera );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ACineCameraActor* FoundCamera = ShotSequenceHelpers::GetCameraSpawnedOrTemplate( Player, Shot, MovieSceneSequenceID::Root, CameraGuid );

    TestTrue( TEXT( "The camera or template of a possessable is the camera bound to it" ), FoundCamera == Camera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAnimationBindingsAreThePossessablesOfTheAnimationActorsTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AnimationBindingsAreThePossessablesOfTheAnimationActors", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAnimationBindingsAreThePossessablesOfTheAnimationActorsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot();
    ACineCameraActor* Camera = Actors.Spawn<ACineCameraActor>();
    AOdysseyAnimationActor* FirstAnimation = Actors.Spawn<AOdysseyAnimationActor>();
    AActor* OtherActor = Actors.Spawn<AActor>();
    AOdysseyAnimationActor* SecondAnimation = Actors.Spawn<AOdysseyAnimationActor>();
    if( !Camera || !FirstAnimation || !OtherActor || !SecondAnimation )
    {
        AddError( TEXT( "The actors of the test are not spawned" ) );
        return false;
    }
    PossessShotSequenceHelpersActor( Shot, Camera );
    const FGuid FirstGuid = PossessShotSequenceHelpersActor( Shot, FirstAnimation );
    PossessShotSequenceHelpersActor( Shot, OtherActor );
    const FGuid SecondGuid = PossessShotSequenceHelpersActor( Shot, SecondAnimation );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const TArray<FGuid> Bindings = ShotSequenceHelpers::GetAnimationBindings( Player, Shot, MovieSceneSequenceID::Root );

    TestEqual( TEXT( "A shot with 2 animation actors among 4 possessed actors has 2 animation bindings" ), Bindings.Num(), 2 );
    TestTrue( TEXT( "The possessable of the first animation actor is an animation binding" ), Bindings.Contains( FirstGuid ) );
    TestTrue( TEXT( "The possessable of the second animation actor is an animation binding" ), Bindings.Contains( SecondGuid ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAnimationSpawnedIsTheBoundAnimationActorTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AnimationSpawnedIsTheBoundAnimationActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAnimationSpawnedIsTheBoundAnimationActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot();
    AOdysseyAnimationActor* Animation = Actors.Spawn<AOdysseyAnimationActor>();
    if( !Animation )
    {
        AddError( TEXT( "The animation actor of the test is not spawned" ) );
        return false;
    }
    const FGuid AnimationGuid = PossessShotSequenceHelpersActor( Shot, Animation );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const TArray<AOdysseyAnimationActor*> FoundAnimations = ShotSequenceHelpers::GetAnimationSpawned( Player, Shot, MovieSceneSequenceID::Root, AnimationGuid );

    if( TestEqual( TEXT( "An animation binding bound to one actor gives 1 animation actor" ), FoundAnimations.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation actor of an animation binding is the actor bound to its possessable" ), FoundAnimations[0] == Animation );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAnimationSpawnedIsEmptyForAnotherActorTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AnimationSpawnedIsEmptyForAnotherActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAnimationSpawnedIsEmptyForAnotherActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot();
    ACineCameraActor* Camera = Actors.Spawn<ACineCameraActor>();
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned" ) );
        return false;
    }
    const FGuid CameraGuid = PossessShotSequenceHelpersActor( Shot, Camera );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const TArray<AOdysseyAnimationActor*> FoundAnimations = ShotSequenceHelpers::GetAnimationSpawned( Player, Shot, MovieSceneSequenceID::Root, CameraGuid );

    TestEqual( TEXT( "A binding whose actor is not an animation actor gives no animation actor" ), FoundAnimations.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAnimationSpawnedOrTemplateIsTheBoundAnimationActorTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AnimationSpawnedOrTemplateIsTheBoundAnimationActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAnimationSpawnedOrTemplateIsTheBoundAnimationActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot();
    AOdysseyAnimationActor* Animation = Actors.Spawn<AOdysseyAnimationActor>();
    if( !Animation )
    {
        AddError( TEXT( "The animation actor of the test is not spawned" ) );
        return false;
    }
    const FGuid AnimationGuid = PossessShotSequenceHelpersActor( Shot, Animation );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const TArray<AOdysseyAnimationActor*> FoundAnimations = ShotSequenceHelpers::GetAnimationSpawnedOrTemplate( Player, Shot, MovieSceneSequenceID::Root, AnimationGuid );

    if( TestEqual( TEXT( "A possessable bound to one animation actor gives 1 animation actor or template" ), FoundAnimations.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation actor or template of a possessable is the actor bound to it" ), FoundAnimations[0] == Animation );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraTransformTimesAreTheKeysOfTheCameraTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraTransformTimesAreTheKeysOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraTransformTimesAreTheKeysOfTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieSceneSection* TransformSection = AddShotSequenceHelpersCameraWithCut( Shot );
    AddShotSequenceHelpersTransformKey( TransformSection, 0, 2 );
    AddShotSequenceHelpersTransformKey( TransformSection, 0, 5 );

    const TArray<FFrameNumber> Times = ShotSequenceHelpers::GetCameraTransformTimes( Shot );

    TestEqual( TEXT( "The camera transform times are the times of the keys of the camera of the cut, at the frames 2 and 5" ), ShotSequenceHelpersTimesToString( Times ), FString( TEXT( "2000,5000" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraTransformTimesHoldATimeOnceTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraTransformTimesHoldATimeOnce", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraTransformTimesHoldATimeOnceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieSceneSection* TransformSection = AddShotSequenceHelpersCameraWithCut( Shot );
    AddShotSequenceHelpersTransformKey( TransformSection, 0, 3 );
    AddShotSequenceHelpersTransformKey( TransformSection, 4, 3 );

    const TArray<FFrameNumber> Times = ShotSequenceHelpers::GetCameraTransformTimes( Shot );

    TestEqual( TEXT( "A frame keyed on the location and on the rotation of the camera gives one time" ), ShotSequenceHelpersTimesToString( Times ), FString( TEXT( "3000" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraTransformTimesKeepTheEndFrameOfTheCutTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraTransformTimesKeepTheEndFrameOfTheCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraTransformTimesKeepTheEndFrameOfTheCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieSceneSection* TransformSection = AddShotSequenceHelpersCameraWithCut( Shot );
    AddShotSequenceHelpersTransformKey( TransformSection, 0, 10 );

    const TArray<FFrameNumber> Times = ShotSequenceHelpers::GetCameraTransformTimes( Shot );

    TestEqual( TEXT( "A key on the frame 10, the first frame after a camera cut of 10 frames, is kept" ), ShotSequenceHelpersTimesToString( Times ), FString( TEXT( "10000" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraTransformTimesLeaveOutTheKeysOutsideTheCutTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraTransformTimesLeaveOutTheKeysOutsideTheCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraTransformTimesLeaveOutTheKeysOutsideTheCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieSceneSection* TransformSection = AddShotSequenceHelpersCameraWithCut( Shot );
    AddShotSequenceHelpersTransformKey( TransformSection, 0, -1 );
    AddShotSequenceHelpersTransformKey( TransformSection, 0, 5 );
    AddShotSequenceHelpersTransformKey( TransformSection, 0, 11 );

    const TArray<FFrameNumber> Times = ShotSequenceHelpers::GetCameraTransformTimes( Shot );

    TestEqual( TEXT( "Among keys on the frames -1, 5 and 11, a camera cut of 10 frames keeps the one on the frame 5" ), ShotSequenceHelpersTimesToString( Times ), FString( TEXT( "5000" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraTransformTimesGiveTheCutStartWithoutKeyTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraTransformTimesGiveTheCutStartWithoutKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraTransformTimesGiveTheCutStartWithoutKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    AddShotSequenceHelpersCameraWithCut( Shot );

    TOptional<FFrameNumber> DefaultFrame;
    const TArray<FFrameNumber> Times = ShotSequenceHelpers::GetCameraTransformTimes( Shot, &DefaultFrame );

    TestEqual( TEXT( "A camera transform without key gives no time" ), Times.Num(), 0 );
    if( TestTrue( TEXT( "A camera transform without key gives a default frame" ), DefaultFrame.IsSet() ) )
    {
        TestEqual( TEXT( "The default frame is the start of the camera cut" ), DefaultFrame.GetValue().Value, 0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraTransformTimesGiveNoDefaultFrameWithKeysTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraTransformTimesGiveNoDefaultFrameWithKeys", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraTransformTimesGiveNoDefaultFrameWithKeysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieSceneSection* TransformSection = AddShotSequenceHelpersCameraWithCut( Shot );
    AddShotSequenceHelpersTransformKey( TransformSection, 0, 5 );

    TOptional<FFrameNumber> DefaultFrame;
    ShotSequenceHelpers::GetCameraTransformTimes( Shot, &DefaultFrame );

    TestFalse( TEXT( "A camera transform with a key inside the camera cut gives no default frame" ), DefaultFrame.IsSet() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraTransformTimesAreEmptyWithoutCameraCutTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraTransformTimesAreEmptyWithoutCameraCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraTransformTimesAreEmptyWithoutCameraCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FGuid CameraGuid = AddShotSequenceHelpersPossessable( Shot, TEXT( "Camera" ), ACineCameraActor::StaticClass() );
    UMovieSceneSection* TransformSection = AddShotSequenceHelpersTransformSection( Shot, CameraGuid );
    AddShotSequenceHelpersTransformKey( TransformSection, 0, 5 );

    const TArray<FFrameNumber> Times = ShotSequenceHelpers::GetCameraTransformTimes( Shot );

    TestEqual( TEXT( "A shot without camera cut track gives no camera transform time, even with a keyed camera" ), Times.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAttachSectionsAreAllFoundWithoutFrameTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AttachSectionsAreAllFoundWithoutFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAttachSectionsAreAllFoundWithoutFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneTrack* AttachTrack = AddShotSequenceHelpersAttachTrack( Shot, Bindings.AnimationGuid );
    const UMovieSceneSection* FirstSection = AddShotSequenceHelpersSection( AttachTrack, FramesToRange( 0, 10 ) );
    const UMovieSceneSection* SecondSection = AddShotSequenceHelpersSection( AttachTrack, FramesToRange( 10, 20 ) );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateAnimationAttachResult Result = ShotSequenceHelpers::FindAnimationAttachTrackAndSections( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid );

    TestTrue( TEXT( "The attach track of an animation is the one of its binding" ), Result.mTrack.Get() == AttachTrack );
    if( TestEqual( TEXT( "Without frame, the 2 sections of the attach track are found" ), Result.mSections.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first attach section found is the first section of the track" ), Result.mSections[0].Get() == FirstSection );
        TestTrue( TEXT( "The second attach section found is the second section of the track" ), Result.mSections[1].Get() == SecondSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAttachSectionsAreFilteredByFrameTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AttachSectionsAreFilteredByFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAttachSectionsAreFilteredByFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneTrack* AttachTrack = AddShotSequenceHelpersAttachTrack( Shot, Bindings.AnimationGuid );
    AddShotSequenceHelpersSection( AttachTrack, FramesToRange( 0, 10 ) );
    const UMovieSceneSection* SecondSection = AddShotSequenceHelpersSection( AttachTrack, FramesToRange( 10, 20 ) );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateAnimationAttachResult Result = ShotSequenceHelpers::FindAnimationAttachTrackAndSections( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid, FrameToTick( 12 ) );

    if( TestEqual( TEXT( "At the frame 12, 1 of the attach sections [0, 10) and [10, 20) is found" ), Result.mSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The attach section found at the frame 12 is the section [10, 20)" ), Result.mSections[0].Get() == SecondSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAttachTrackOfAnotherBindingIsNotFoundTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AttachTrackOfAnotherBindingIsNotFound", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAttachTrackOfAnotherBindingIsNotFoundTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings AttachedBindings = AddShotSequenceHelpersAnimationBindings( Shot );
    const FTestShotSequenceHelpersAnimationBindings FreeBindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneTrack* AttachTrack = AddShotSequenceHelpersAttachTrack( Shot, AttachedBindings.AnimationGuid );
    AddShotSequenceHelpersSection( AttachTrack, FramesToRange( 0, 10 ) );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateAnimationAttachResult Result = ShotSequenceHelpers::FindAnimationAttachTrackAndSections( Player, Shot, MovieSceneSequenceID::Root, FreeBindings.AnimationGuid );

    TestFalse( TEXT( "An animation without attach track finds no track, even when another animation has one" ), Result.mTrack.IsValid() );
    TestEqual( TEXT( "An animation without attach track finds no section" ), Result.mSections.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersTimelineIsFoundOnTheChildBindingTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.TimelineIsFoundOnTheChildBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersTimelineIsFoundOnTheChildBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneTrack* TimelineTrack = AddShotSequenceHelpersTimelineTrack( Shot, Bindings.ComponentGuid );
    const UMovieSceneSection* FirstSection = AddShotSequenceHelpersSection( TimelineTrack, FramesToRange( 0, 10 ) );
    const UMovieSceneSection* SecondSection = AddShotSequenceHelpersSection( TimelineTrack, FramesToRange( 10, 20 ) );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateTimelineResult Result = ShotSequenceHelpers::FindTimelineTrackAndSections( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid );

    TestTrue( TEXT( "The timeline track of an animation is the one of the binding of its component" ), Result.mTrack.Get() == TimelineTrack );
    if( TestEqual( TEXT( "Without frame, the 2 sections of the timeline track are found" ), Result.mSections.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first timeline section found is the first section of the track" ), Result.mSections[0].Get() == FirstSection );
        TestTrue( TEXT( "The second timeline section found is the second section of the track" ), Result.mSections[1].Get() == SecondSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersTimelineIsFoundOnADeeperChildBindingTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.TimelineIsFoundOnADeeperChildBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersTimelineIsFoundOnADeeperChildBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    const FGuid DeeperGuid = AddShotSequenceHelpersChildPossessable( Shot, TEXT( "DeeperComponent" ), UOdysseyAnimationComponent::StaticClass(), Bindings.ComponentGuid );
    UMovieSceneTrack* TimelineTrack = AddShotSequenceHelpersTimelineTrack( Shot, DeeperGuid );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateTimelineResult Result = ShotSequenceHelpers::FindTimelineTrackAndSections( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid );

    TestTrue( TEXT( "The timeline track of a child of the child of the binding of an animation is found" ), Result.mTrack.Get() == TimelineTrack );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersTimelineSectionsAreFilteredByFrameTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.TimelineSectionsAreFilteredByFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersTimelineSectionsAreFilteredByFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneTrack* TimelineTrack = AddShotSequenceHelpersTimelineTrack( Shot, Bindings.ComponentGuid );
    AddShotSequenceHelpersSection( TimelineTrack, FramesToRange( 0, 10 ) );
    const UMovieSceneSection* SecondSection = AddShotSequenceHelpersSection( TimelineTrack, FramesToRange( 10, 20 ) );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateTimelineResult Result = ShotSequenceHelpers::FindTimelineTrackAndSections( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid, FrameToTick( 12 ) );

    if( TestEqual( TEXT( "At the frame 12, 1 of the timeline sections [0, 10) and [10, 20) is found" ), Result.mSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The timeline section found at the frame 12 is the section [10, 20)" ), Result.mSections[0].Get() == SecondSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersTimelineOfAnotherAnimationIsNotFoundTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.TimelineOfAnotherAnimationIsNotFound", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersTimelineOfAnotherAnimationIsNotFoundTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings BindingsWithTimeline = AddShotSequenceHelpersAnimationBindings( Shot );
    const FTestShotSequenceHelpersAnimationBindings BindingsWithoutTimeline = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneTrack* TimelineTrack = AddShotSequenceHelpersTimelineTrack( Shot, BindingsWithTimeline.ComponentGuid );
    AddShotSequenceHelpersSection( TimelineTrack, FramesToRange( 0, 10 ) );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateTimelineResult Result = ShotSequenceHelpers::FindTimelineTrackAndSections( Player, Shot, MovieSceneSequenceID::Root, BindingsWithoutTimeline.AnimationGuid );

    TestFalse( TEXT( "An animation without timeline track finds no track, even when another animation has one" ), Result.mTrack.IsValid() );
    TestEqual( TEXT( "An animation without timeline track finds no section" ), Result.mSections.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAnimationCutTimesAreSortedOverTheAnimationsTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AnimationCutTimesAreSortedOverTheAnimations", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAnimationCutTimesAreSortedOverTheAnimationsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot();
    AOdysseyAnimationActor* FirstAnimation = Actors.Spawn<AOdysseyAnimationActor>();
    AOdysseyAnimationActor* SecondAnimation = Actors.Spawn<AOdysseyAnimationActor>();
    if( !FirstAnimation || !SecondAnimation )
    {
        AddError( TEXT( "The animation actors of the test are not spawned" ) );
        return false;
    }
    const FGuid FirstGuid = PossessShotSequenceHelpersActor( Shot, FirstAnimation );
    const FGuid FirstComponentGuid = AddShotSequenceHelpersChildPossessable( Shot, TEXT( "FirstComponent" ), UOdysseyAnimationComponent::StaticClass(), FirstGuid );
    const FGuid SecondGuid = PossessShotSequenceHelpersActor( Shot, SecondAnimation );
    const FGuid SecondComponentGuid = AddShotSequenceHelpersChildPossessable( Shot, TEXT( "SecondComponent" ), UOdysseyAnimationComponent::StaticClass(), SecondGuid );
    UOdysseyAnimationTimelineSection* FirstSection = CastChecked<UOdysseyAnimationTimelineSection>( AddShotSequenceHelpersSection( AddShotSequenceHelpersTimelineTrack( Shot, FirstComponentGuid ), FramesToRange( 0, 10 ) ) );
    UOdysseyAnimationTimelineSection* SecondSection = CastChecked<UOdysseyAnimationTimelineSection>( AddShotSequenceHelpersSection( AddShotSequenceHelpersTimelineTrack( Shot, SecondComponentGuid ), FramesToRange( 0, 10 ) ) );
    FirstSection->GetAnimationCutChannel().GetData().AddKey( FrameToTick( 5 ), FOdysseyAnimationCutValue() );
    FirstSection->GetAnimationCutChannel().GetData().AddKey( FrameToTick( 1 ), FOdysseyAnimationCutValue() );
    SecondSection->GetAnimationCutChannel().GetData().AddKey( FrameToTick( 3 ), FOdysseyAnimationCutValue() );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const TArray<FFrameNumber> Times = ShotSequenceHelpers::GetAllAnimationCutTimes( Player, Shot, MovieSceneSequenceID::Root );

    TestEqual( TEXT( "The cuts of an animation at the frames 5 and 1 and of another one at the frame 3 are given in the order of the times" ), ShotSequenceHelpersTimesToString( Times ), FString( TEXT( "1000,3000,5000" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAnimationCutTimesSkipAnAnimationWithoutTimelineTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AnimationCutTimesSkipAnAnimationWithoutTimeline", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAnimationCutTimesSkipAnAnimationWithoutTimelineTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot();
    AOdysseyAnimationActor* AnimationWithoutTimeline = Actors.Spawn<AOdysseyAnimationActor>();
    AOdysseyAnimationActor* AnimationWithTimeline = Actors.Spawn<AOdysseyAnimationActor>();
    if( !AnimationWithoutTimeline || !AnimationWithTimeline )
    {
        AddError( TEXT( "The animation actors of the test are not spawned" ) );
        return false;
    }
    PossessShotSequenceHelpersActor( Shot, AnimationWithoutTimeline );
    const FGuid AnimationGuid = PossessShotSequenceHelpersActor( Shot, AnimationWithTimeline );
    const FGuid ComponentGuid = AddShotSequenceHelpersChildPossessable( Shot, TEXT( "Component" ), UOdysseyAnimationComponent::StaticClass(), AnimationGuid );
    UOdysseyAnimationTimelineSection* Section = CastChecked<UOdysseyAnimationTimelineSection>( AddShotSequenceHelpersSection( AddShotSequenceHelpersTimelineTrack( Shot, ComponentGuid ), FramesToRange( 0, 10 ) ) );
    Section->GetAnimationCutChannel().GetData().AddKey( FrameToTick( 3 ), FOdysseyAnimationCutValue() );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const TArray<FFrameNumber> Times = ShotSequenceHelpers::GetAllAnimationCutTimes( Player, Shot, MovieSceneSequenceID::Root );

    TestEqual( TEXT( "An animation without timeline track adds nothing to the cut at the frame 3 of another animation" ), ShotSequenceHelpersTimesToString( Times ), FString( TEXT( "3000" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersMaterialTrackIsFoundOnTheChildBindingTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.MaterialTrackIsFoundOnTheChildBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersMaterialTrackIsFoundOnTheChildBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneTrack* MaterialTrack = AddShotSequenceHelpersMaterialTrack( Shot, Bindings.ComponentGuid );
    const UMovieSceneSection* FirstSection = AddShotSequenceHelpersMaterialSection( MaterialTrack, FramesToRange( 0, 10 ) );
    const UMovieSceneSection* SecondSection = AddShotSequenceHelpersMaterialSection( MaterialTrack, FramesToRange( 10, 20 ) );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateMaterialParameterResult Result = ShotSequenceHelpers::FindMaterialParameterTrackAndSections( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid );

    TestTrue( TEXT( "The material track of an animation is the one of the binding of its component" ), Result.mTrack.Get() == MaterialTrack );
    if( TestEqual( TEXT( "Without frame, the 2 sections of the material track are found" ), Result.mSections.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first material section found is the first section of the track" ), Result.mSections[0].Get() == FirstSection );
        TestTrue( TEXT( "The second material section found is the second section of the track" ), Result.mSections[1].Get() == SecondSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersMaterialSectionsAreFilteredByFrameTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.MaterialSectionsAreFilteredByFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersMaterialSectionsAreFilteredByFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneTrack* MaterialTrack = AddShotSequenceHelpersMaterialTrack( Shot, Bindings.ComponentGuid );
    AddShotSequenceHelpersMaterialSection( MaterialTrack, FramesToRange( 0, 10 ) );
    const UMovieSceneSection* SecondSection = AddShotSequenceHelpersMaterialSection( MaterialTrack, FramesToRange( 10, 20 ) );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateMaterialParameterResult Result = ShotSequenceHelpers::FindMaterialParameterTrackAndSections( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid, FrameToTick( 12 ) );

    if( TestEqual( TEXT( "At the frame 12, 1 of the material sections [0, 10) and [10, 20) is found" ), Result.mSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The material section found at the frame 12 is the section [10, 20)" ), Result.mSections[0].Get() == SecondSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersFindOrCreateMaterialReusesTheExistingSectionTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.FindOrCreateMaterialReusesTheExistingSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersFindOrCreateMaterialReusesTheExistingSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneTrack* MaterialTrack = AddShotSequenceHelpersMaterialTrack( Shot, Bindings.ComponentGuid );
    const UMovieSceneSection* Section = AddShotSequenceHelpersMaterialSection( MaterialTrack, TRange<FFrameNumber>::All() );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateMaterialParameterResult Result = ShotSequenceHelpers::FindOrCreateMaterialParameterTrackAndSections( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid );

    TestFalse( TEXT( "No material track is said created when the animation has one" ), Result.mTrackCreated );
    TestFalse( TEXT( "No material section is said created when the material track has one" ), Result.mSectionsCreated );
    TestEqual( TEXT( "The material track still has 1 section" ), MaterialTrack->GetAllSections().Num(), 1 );
    if( TestEqual( TEXT( "The existing material section is found" ), Result.mSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The material section found is the existing one" ), Result.mSections[0].Get() == Section );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersFindOrCreateMaterialCreatesAnInfiniteSectionTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.FindOrCreateMaterialCreatesAnInfiniteSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersFindOrCreateMaterialCreatesAnInfiniteSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneTrack* MaterialTrack = AddShotSequenceHelpersMaterialTrack( Shot, Bindings.ComponentGuid );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateMaterialParameterResult Result = ShotSequenceHelpers::FindOrCreateMaterialParameterTrackAndSections( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid );

    TestTrue( TEXT( "A material section is said created when the material track has none" ), Result.mSectionsCreated );
    if( TestEqual( TEXT( "The material track without section gets 1 section" ), MaterialTrack->GetAllSections().Num(), 1 ) )
    {
        const UMovieSceneSection* CreatedSection = MaterialTrack->GetAllSections()[0];
        TestTrue( TEXT( "The created material section has no start and no end" ), CreatedSection->GetRange() == TRange<FFrameNumber>::All() );
        if( TestEqual( TEXT( "The created material section is returned" ), Result.mSections.Num(), 1 ) )
        {
            TestTrue( TEXT( "The material section returned is the one added to the track" ), Result.mSections[0].Get() == CreatedSection );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersFindOrCreateMaterialCreatesNothingOutsideTheFrameTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.FindOrCreateMaterialCreatesNothingOutsideTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersFindOrCreateMaterialCreatesNothingOutsideTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneTrack* MaterialTrack = AddShotSequenceHelpersMaterialTrack( Shot, Bindings.ComponentGuid );
    AddShotSequenceHelpersMaterialSection( MaterialTrack, FramesToRange( 0, 10 ) );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateMaterialParameterResult Result = ShotSequenceHelpers::FindOrCreateMaterialParameterTrackAndSections( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid, FrameToTick( 20 ) );

    TestFalse( TEXT( "No material section is said created at the frame 20 when the track has a section [0, 10)" ), Result.mSectionsCreated );
    TestEqual( TEXT( "The material track keeps its only section" ), MaterialTrack->GetAllSections().Num(), 1 );
    TestEqual( TEXT( "No material section is found at the frame 20" ), Result.mSections.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersOpacityChannelIsTheDrawingOpacityParameterTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.OpacityChannelIsTheDrawingOpacityParameter", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersOpacityChannelIsTheDrawingOpacityParameterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneComponentMaterialParameterSection* Section = AddShotSequenceHelpersMaterialSection( AddShotSequenceHelpersMaterialTrack( Shot, Bindings.ComponentGuid ), TRange<FFrameNumber>::All() );
    AddShotSequenceHelpersScalarKey( Section, TEXT( "OtherParameter" ), 0, 0.25f );
    AddShotSequenceHelpersScalarKey( Section, TEXT( "DrawingOpacity" ), 0, 0.75f );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateParameterChannelResult Result = ShotSequenceHelpers::FindMaterialOpacityChannel( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid, Section );

    if( TestTrue( TEXT( "The opacity channel of a section with a DrawingOpacity parameter is found" ), Result.mChannel != nullptr ) )
    {
        const TArrayView<const FMovieSceneFloatValue> Values = Result.mChannel->GetValues();
        if( TestEqual( TEXT( "The opacity channel found has the only key of the DrawingOpacity parameter" ), Values.Num(), 1 ) )
        {
            TestEqual( TEXT( "The opacity channel found has the value 0.75 of the DrawingOpacity parameter, not the value 0.25 of the other parameter" ), Values[0].Value, 0.75f );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersOpacityChannelIsNotFoundWithoutParameterTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.OpacityChannelIsNotFoundWithoutParameter", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersOpacityChannelIsNotFoundWithoutParameterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneComponentMaterialParameterSection* Section = AddShotSequenceHelpersMaterialSection( AddShotSequenceHelpersMaterialTrack( Shot, Bindings.ComponentGuid ), TRange<FFrameNumber>::All() );
    AddShotSequenceHelpersScalarKey( Section, TEXT( "OtherParameter" ), 0, 0.25f );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateParameterChannelResult Result = ShotSequenceHelpers::FindMaterialOpacityChannel( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid, Section );

    TestTrue( TEXT( "A section whose only parameter is not DrawingOpacity has no opacity channel" ), Result.mChannel == nullptr );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersOpacityChannelIsFoundInALegacySectionTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.OpacityChannelIsFoundInALegacySection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersOpacityChannelIsFoundInALegacySectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneParameterSection* LegacySection = AddShotSequenceHelpersLegacyMaterialSection( AddShotSequenceHelpersMaterialTrack( Shot, Bindings.ComponentGuid ) );
    LegacySection->AddScalarParameterKey( FName( TEXT( "OtherParameter" ) ), FrameToTick( 0 ), 0.25f );
    LegacySection->AddScalarParameterKey( FName( TEXT( "DrawingOpacity" ) ), FrameToTick( 0 ), 0.75f );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateParameterChannelResult Result = ShotSequenceHelpers::FindMaterialOpacityChannel( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid, LegacySection );

    if( TestTrue( TEXT( "The opacity channel of a section of the old kind with a DrawingOpacity parameter is found" ), Result.mChannel != nullptr ) )
    {
        const TArrayView<const FMovieSceneFloatValue> Values = Result.mChannel->GetValues();
        if( TestEqual( TEXT( "The opacity channel found has the only key of the DrawingOpacity parameter" ), Values.Num(), 1 ) )
        {
            TestEqual( TEXT( "The opacity channel found has the value 0.75 of the DrawingOpacity parameter, not the value 0.25 of the other parameter" ), Values[0].Value, 0.75f );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersFindOrCreateOpacityChannelReusesTheExistingChannelTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.FindOrCreateOpacityChannelReusesTheExistingChannel", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersFindOrCreateOpacityChannelReusesTheExistingChannelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneComponentMaterialParameterSection* Section = AddShotSequenceHelpersMaterialSection( AddShotSequenceHelpersMaterialTrack( Shot, Bindings.ComponentGuid ), TRange<FFrameNumber>::All() );
    AddShotSequenceHelpersScalarKey( Section, TEXT( "DrawingOpacity" ), 10, 0.5f );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateParameterChannelResult Result = ShotSequenceHelpers::FindOrCreateMaterialOpacityChannel( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid, Section );

    TestFalse( TEXT( "No opacity channel is said created when the section has a DrawingOpacity parameter" ), Result.mChannelCreated );
    TestEqual( TEXT( "The section still has 1 scalar parameter" ), Section->ScalarParameterInfosAndCurves.Num(), 1 );
    if( TestTrue( TEXT( "The existing opacity channel is returned" ), Result.mChannel != nullptr ) )
    {
        TestEqual( TEXT( "The existing opacity channel keeps its key" ), Result.mChannel->GetNumKeys(), 1 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersFindOrCreateOpacityChannelCreatesAChannelWithoutKeyTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.FindOrCreateOpacityChannelCreatesAChannelWithoutKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersFindOrCreateOpacityChannelCreatesAChannelWithoutKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneComponentMaterialParameterSection* Section = AddShotSequenceHelpersMaterialSection( AddShotSequenceHelpersMaterialTrack( Shot, Bindings.ComponentGuid ), TRange<FFrameNumber>::All() );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateParameterChannelResult Result = ShotSequenceHelpers::FindOrCreateMaterialOpacityChannel( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid, Section );

    TestTrue( TEXT( "An opacity channel is said created when the section has no DrawingOpacity parameter" ), Result.mChannelCreated );
    if( TestTrue( TEXT( "The created opacity channel is returned" ), Result.mChannel != nullptr ) )
    {
        TestEqual( TEXT( "The created opacity channel has no key" ), Result.mChannel->GetNumKeys(), 0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersFindOrCreateOpacityChannelDefaultsToFullOpacityTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.FindOrCreateOpacityChannelDefaultsToFullOpacity", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersFindOrCreateOpacityChannelDefaultsToFullOpacityTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneComponentMaterialParameterSection* Section = AddShotSequenceHelpersMaterialSection( AddShotSequenceHelpersMaterialTrack( Shot, Bindings.ComponentGuid ), TRange<FFrameNumber>::All() );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateParameterChannelResult Result = ShotSequenceHelpers::FindOrCreateMaterialOpacityChannel( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid, Section );

    if( TestTrue( TEXT( "The created opacity channel is returned" ), Result.mChannel != nullptr ) )
    {
        const TOptional<float> DefaultOpacity = Result.mChannel->GetDefault();
        if( TestTrue( TEXT( "The created opacity channel has a default value" ), DefaultOpacity.IsSet() ) )
        {
            TestEqual( TEXT( "The default value of the created opacity channel is the full opacity" ), DefaultOpacity.GetValue(), 1.f );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersFindOrCreateOpacityChannelCreatesInALegacySectionTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.FindOrCreateOpacityChannelCreatesInALegacySection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersFindOrCreateOpacityChannelCreatesInALegacySectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersAnimationBindings Bindings = AddShotSequenceHelpersAnimationBindings( Shot );
    UMovieSceneParameterSection* LegacySection = AddShotSequenceHelpersLegacyMaterialSection( AddShotSequenceHelpersMaterialTrack( Shot, Bindings.ComponentGuid ) );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const ShotSequenceHelpers::FFindOrCreateParameterChannelResult Result = ShotSequenceHelpers::FindOrCreateMaterialOpacityChannel( Player, Shot, MovieSceneSequenceID::Root, Bindings.AnimationGuid, LegacySection );

    TestTrue( TEXT( "An opacity channel is said created when the section of the old kind has no DrawingOpacity parameter" ), Result.mChannelCreated );
    TestEqual( TEXT( "The section of the old kind gets 1 scalar parameter" ), LegacySection->GetScalarParameterNamesAndCurves().Num(), 1 );
    if( TestTrue( TEXT( "The opacity channel created in the section of the old kind is returned" ), Result.mChannel != nullptr ) )
    {
        TestEqual( TEXT( "The opacity channel created in the section of the old kind has no key" ), Result.mChannel->GetNumKeys(), 0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersOpacityKeyIsTheKeyAtTheFrameTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.OpacityKeyIsTheKeyAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersOpacityKeyIsTheKeyAtTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersOpacity Opacity = AddShotSequenceHelpersOpacityKey( Shot, 10, 0.5f );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    FKeyOpacity Key = ShotSequenceHelpers::GetOpacityKey( Player, Shot, MovieSceneSequenceID::Root, FrameToTick( 10 ), Opacity.AnimationGuid );

    float FoundOpacity = 0.f;
    if( TestTrue( TEXT( "The opacity key at the frame 10 of an animation keyed at the frame 10 gives its opacity" ), Key.GetOpacity( FoundOpacity ) ) )
    {
        TestEqual( TEXT( "The opacity of the key at the frame 10 is the value 0.5 of the key" ), FoundOpacity, 0.5f );
    }
    TestTrue( TEXT( "The section of the opacity key is the material section of the animation" ), Key.mSection.Get() == Opacity.Section );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersOpacityKeyDoesNotExistBetweenTheKeysTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.OpacityKeyDoesNotExistBetweenTheKeys", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersOpacityKeyDoesNotExistBetweenTheKeysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersOpacity Opacity = AddShotSequenceHelpersOpacityKey( Shot, 10, 0.5f );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    FKeyOpacity Key = ShotSequenceHelpers::GetOpacityKey( Player, Shot, MovieSceneSequenceID::Root, FrameToTick( 11 ), Opacity.AnimationGuid );

    TestFalse( TEXT( "An animation keyed at the frame 10 has no opacity key at the frame 11" ), Key.Exists() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersOpacityKeyDoesNotExistOutsideThePlaybackRangeTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.OpacityKeyDoesNotExistOutsideThePlaybackRange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersOpacityKeyDoesNotExistOutsideThePlaybackRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersOpacity Opacity = AddShotSequenceHelpersOpacityKey( Shot, 60, 0.5f );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    FKeyOpacity Key = ShotSequenceHelpers::GetOpacityKey( Player, Shot, MovieSceneSequenceID::Root, FrameToTick( 60 ), Opacity.AnimationGuid );

    TestFalse( TEXT( "A key at the frame 60 of a shot of 48 frames gives no opacity key" ), Key.Exists() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersConvertToOpacityKeyGivesTheKeyOfTheChannelTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.ConvertToOpacityKeyGivesTheKeyOfTheChannel", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersConvertToOpacityKeyGivesTheKeyOfTheChannelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersOpacity Opacity = AddShotSequenceHelpersOpacityKey( Shot, 10, 0.5f );
    TArray<FKeyHandle> KeyHandles;
    Opacity.Section->ScalarParameterInfosAndCurves[0].ParameterCurve.GetKeys( TRange<FFrameNumber>::All(), nullptr, &KeyHandles );
    if( KeyHandles.Num() != 1 )
    {
        AddError( TEXT( "The opacity parameter of the test does not have its only key" ) );
        return false;
    }
    const TMovieSceneChannelHandle<FMovieSceneFloatChannel> ChannelHandle = Opacity.Section->GetChannelProxy().MakeHandle<FMovieSceneFloatChannel>( 0 );

    FKeyOpacity Key = ShotSequenceHelpers::ConvertToOpacityKey( Opacity.Section, ChannelHandle, KeyHandles[0] );

    float FoundOpacity = 0.f;
    if( TestTrue( TEXT( "The opacity key made from the handles of a key of a float channel gives its opacity" ), Key.GetOpacity( FoundOpacity ) ) )
    {
        TestEqual( TEXT( "The opacity of the key made from the handles is the value 0.5 of the key" ), FoundOpacity, 0.5f );
    }
    TestTrue( TEXT( "The section of the opacity key made from the handles is the given section" ), Key.mSection.Get() == Opacity.Section );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceKeyOpacityGetOpacityFailsWithoutKeyTest, "Odyssey.Epos.Sequence.KeyOpacity.GetOpacityFailsWithoutKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceKeyOpacityGetOpacityFailsWithoutKeyTest::RunTest( const FString& Parameters )
{
    FKeyOpacity Key;

    float FoundOpacity = 0.75f;
    TestFalse( TEXT( "An opacity key which points to no key gives no opacity" ), Key.GetOpacity( FoundOpacity ) );
    TestEqual( TEXT( "An opacity key which points to no key leaves the given opacity untouched" ), FoundOpacity, 0.75f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceKeyOpacitySetOpacityChangesTheKeyTest, "Odyssey.Epos.Sequence.KeyOpacity.SetOpacityChangesTheKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceKeyOpacitySetOpacityChangesTheKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersOpacity Opacity = AddShotSequenceHelpersOpacityKey( Shot, 10, 0.5f );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;
    FKeyOpacity Key = ShotSequenceHelpers::GetOpacityKey( Player, Shot, MovieSceneSequenceID::Root, FrameToTick( 10 ), Opacity.AnimationGuid );

    Key.SetOpacity( 0.25f );

    const TArrayView<const FMovieSceneFloatValue> Values = Opacity.Section->ScalarParameterInfosAndCurves[0].ParameterCurve.GetValues();
    if( TestEqual( TEXT( "The opacity parameter still has 1 key" ), Values.Num(), 1 ) )
    {
        TestEqual( TEXT( "Setting the opacity of a key to 0.25 gives this value to the key of the opacity parameter" ), Values[0].Value, 0.25f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceKeyOpacitySetOpacityIsClampedTest, "Odyssey.Epos.Sequence.KeyOpacity.SetOpacityIsClamped", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceKeyOpacitySetOpacityIsClampedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FTestShotSequenceHelpersOpacity Opacity = AddShotSequenceHelpersOpacityKey( Shot, 10, 0.5f );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;
    FKeyOpacity Key = ShotSequenceHelpers::GetOpacityKey( Player, Shot, MovieSceneSequenceID::Root, FrameToTick( 10 ), Opacity.AnimationGuid );

    float OpacityAfterTooHigh = 0.5f;
    Key.SetOpacity( 1.5f );
    const bool bHasOpacityAfterTooHigh = Key.GetOpacity( OpacityAfterTooHigh );
    float OpacityAfterTooLow = 0.5f;
    Key.SetOpacity( -0.5f );
    const bool bHasOpacityAfterTooLow = Key.GetOpacity( OpacityAfterTooLow );

    if( TestTrue( TEXT( "The key has an opacity after an opacity of 1.5 is set" ), bHasOpacityAfterTooHigh ) )
    {
        TestEqual( TEXT( "An opacity of 1.5 is stored as the full opacity" ), OpacityAfterTooHigh, 1.f );
    }
    if( TestTrue( TEXT( "The key has an opacity after an opacity of -0.5 is set" ), bHasOpacityAfterTooLow ) )
    {
        TestEqual( TEXT( "An opacity of -0.5 is stored as no opacity" ), OpacityAfterTooLow, 0.f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraTransformSectionsAreTheOnesOfTheBindingTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraTransformSectionsAreTheOnesOfTheBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraTransformSectionsAreTheOnesOfTheBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FGuid CameraGuid = AddShotSequenceHelpersPossessable( Shot, TEXT( "Camera" ), ACineCameraActor::StaticClass() );
    const FGuid OtherGuid = AddShotSequenceHelpersPossessable( Shot, TEXT( "Other" ), AActor::StaticClass() );
    const UMovieSceneSection* CameraSection = AddShotSequenceHelpersTransformSection( Shot, CameraGuid );
    AddShotSequenceHelpersTransformSection( Shot, OtherGuid );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const TArray<UMovieScene3DTransformSection*> Sections = ShotSequenceHelpers::GetCameraTransformSections( Player, Shot, MovieSceneSequenceID::Root, CameraGuid );

    if( TestEqual( TEXT( "A camera binding with one transform section gives 1 section, without the one of another binding" ), Sections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The transform section of a camera binding is the section of its transform track" ), Sections[0] == CameraSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAnimationTransformSectionsAreTheOnesOfTheBindingTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AnimationTransformSectionsAreTheOnesOfTheBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAnimationTransformSectionsAreTheOnesOfTheBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FGuid AnimationGuid = AddShotSequenceHelpersPossessable( Shot, TEXT( "Animation" ), AOdysseyAnimationActor::StaticClass() );
    const FGuid OtherGuid = AddShotSequenceHelpersPossessable( Shot, TEXT( "Other" ), AActor::StaticClass() );
    const UMovieSceneSection* AnimationSection = AddShotSequenceHelpersTransformSection( Shot, AnimationGuid );
    AddShotSequenceHelpersTransformSection( Shot, OtherGuid );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const TArray<UMovieScene3DTransformSection*> Sections = ShotSequenceHelpers::GetAnimationTransformSections( Player, Shot, MovieSceneSequenceID::Root, AnimationGuid );

    if( TestEqual( TEXT( "An animation binding with one transform section gives 1 section, without the one of another binding" ), Sections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The transform section of an animation binding is the section of its transform track" ), Sections[0] == AnimationSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraTransformProxyExposesTheTransformChannelsTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraTransformProxyExposesTheTransformChannels", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraTransformProxyExposesTheTransformChannelsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot();
    ACineCameraActor* Camera = Actors.Spawn<ACineCameraActor>();
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned" ) );
        return false;
    }
    const FGuid CameraGuid = PossessShotSequenceHelpersActor( Shot, Camera );
    UMovieSceneSection* TransformSection = AddShotSequenceHelpersTransformSection( Shot, CameraGuid );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const FChannelProxyBySectionMap Proxies = ShotSequenceHelpers::BuildCameraTransformChannelProxy( Player, Shot, MovieSceneSequenceID::Root );

    TestEqual( TEXT( "A camera with one transform section gives 1 channel proxy" ), Proxies.Num(), 1 );
    const TSharedPtr<FMovieSceneChannelProxy> Proxy = Proxies.FindRef( TWeakObjectPtr<UMovieSceneSection>( TransformSection ) );
    if( TestTrue( TEXT( "The channel proxy of the camera is stored under its transform section" ), Proxy.IsValid() ) )
    {
        const TArrayView<FMovieSceneDoubleChannel*> Channels = Proxy->GetChannels<FMovieSceneDoubleChannel>();
        if( TestEqual( TEXT( "The channel proxy of the camera exposes the 9 channels of the location, the rotation and the scale" ), Channels.Num(), 9 ) )
        {
            TestTrue( TEXT( "The first channel exposed is the first channel of the transform section itself" ), Channels[0] == TransformSection->GetChannelProxy().GetChannel<FMovieSceneDoubleChannel>( 0 ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAnimationsTransformProxyIsStoredByAnimationTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AnimationsTransformProxyIsStoredByAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAnimationsTransformProxyIsStoredByAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot();
    AOdysseyAnimationActor* Animation = Actors.Spawn<AOdysseyAnimationActor>();
    if( !Animation )
    {
        AddError( TEXT( "The animation actor of the test is not spawned" ) );
        return false;
    }
    const FGuid AnimationGuid = PossessShotSequenceHelpersActor( Shot, Animation );
    UMovieSceneSection* TransformSection = AddShotSequenceHelpersTransformSection( Shot, AnimationGuid );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const TMap<FGuid, FChannelProxyBySectionMap> ProxiesByAnimation = ShotSequenceHelpers::BuildAnimationsTransformChannelProxy( Player, Shot, MovieSceneSequenceID::Root );

    TestEqual( TEXT( "A shot with one animation gives the channel proxies of 1 animation" ), ProxiesByAnimation.Num(), 1 );
    const FChannelProxyBySectionMap* Proxies = ProxiesByAnimation.Find( AnimationGuid );
    if( TestTrue( TEXT( "The channel proxies of an animation are stored under its binding" ), Proxies != nullptr ) )
    {
        TestEqual( TEXT( "An animation with one transform section gives 1 channel proxy" ), Proxies->Num(), 1 );
        const TSharedPtr<FMovieSceneChannelProxy> Proxy = Proxies->FindRef( TWeakObjectPtr<UMovieSceneSection>( TransformSection ) );
        if( TestTrue( TEXT( "The channel proxy of the animation is stored under its transform section" ), Proxy.IsValid() ) )
        {
            const TArrayView<FMovieSceneDoubleChannel*> Channels = Proxy->GetChannels<FMovieSceneDoubleChannel>();
            if( TestEqual( TEXT( "The channel proxy of the animation exposes the 9 channels of the location, the rotation and the scale" ), Channels.Num(), 9 ) )
            {
                TestTrue( TEXT( "The first channel exposed is the first channel of the transform section itself" ), Channels[0] == TransformSection->GetChannelProxy().GetChannel<FMovieSceneDoubleChannel>( 0 ) );
            }
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAnimationsTimelineProxyExposesTheCutChannelTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AnimationsTimelineProxyExposesTheCutChannel", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAnimationsTimelineProxyExposesTheCutChannelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot();
    AOdysseyAnimationActor* Animation = Actors.Spawn<AOdysseyAnimationActor>();
    if( !Animation )
    {
        AddError( TEXT( "The animation actor of the test is not spawned" ) );
        return false;
    }
    const FGuid AnimationGuid = PossessShotSequenceHelpersActor( Shot, Animation );
    const FGuid ComponentGuid = AddShotSequenceHelpersChildPossessable( Shot, TEXT( "Component" ), UOdysseyAnimationComponent::StaticClass(), AnimationGuid );
    UOdysseyAnimationTimelineSection* TimelineSection = CastChecked<UOdysseyAnimationTimelineSection>( AddShotSequenceHelpersSection( AddShotSequenceHelpersTimelineTrack( Shot, ComponentGuid ), FramesToRange( 0, 10 ) ) );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const TMap<FGuid, FChannelProxyBySectionMap> ProxiesByAnimation = ShotSequenceHelpers::BuildAnimationsTimelineChannelProxy( Player, Shot, MovieSceneSequenceID::Root );

    const FChannelProxyBySectionMap* Proxies = ProxiesByAnimation.Find( AnimationGuid );
    if( TestTrue( TEXT( "The timeline channel proxies of an animation are stored under its binding" ), Proxies != nullptr ) )
    {
        const TSharedPtr<FMovieSceneChannelProxy> Proxy = Proxies->FindRef( TWeakObjectPtr<UMovieSceneSection>( TimelineSection ) );
        if( TestTrue( TEXT( "The timeline channel proxy of the animation is stored under its timeline section" ), Proxy.IsValid() ) )
        {
            const TArrayView<FOdysseyAnimationCutChannel*> Channels = Proxy->GetChannels<FOdysseyAnimationCutChannel>();
            if( TestEqual( TEXT( "The timeline channel proxy exposes 1 channel" ), Channels.Num(), 1 ) )
            {
                TestTrue( TEXT( "The channel exposed is the channel of the cuts of the timeline section itself" ), Channels[0] == &TimelineSection->GetAnimationCutChannel() );
            }
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAnimationsOpacityProxyExposesOnlyTheDrawingOpacityTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AnimationsOpacityProxyExposesOnlyTheDrawingOpacity", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAnimationsOpacityProxyExposesOnlyTheDrawingOpacityTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot();
    AOdysseyAnimationActor* Animation = Actors.Spawn<AOdysseyAnimationActor>();
    if( !Animation )
    {
        AddError( TEXT( "The animation actor of the test is not spawned" ) );
        return false;
    }
    const FGuid AnimationGuid = PossessShotSequenceHelpersActor( Shot, Animation );
    const FGuid ComponentGuid = AddShotSequenceHelpersChildPossessable( Shot, TEXT( "Component" ), UOdysseyAnimationComponent::StaticClass(), AnimationGuid );
    UMovieSceneComponentMaterialParameterSection* MaterialSection = AddShotSequenceHelpersMaterialSection( AddShotSequenceHelpersMaterialTrack( Shot, ComponentGuid ), TRange<FFrameNumber>::All() );
    AddShotSequenceHelpersScalarKey( MaterialSection, TEXT( "OtherParameter" ), 0, 0.25f );
    AddShotSequenceHelpersScalarKey( MaterialSection, TEXT( "DrawingOpacity" ), 0, 0.75f );
    FTestBareSequencer BareSequencer( Shot );
    IMovieScenePlayer& Player = *BareSequencer.Sequencer;

    const TMap<FGuid, FChannelProxyBySectionMap> ProxiesByAnimation = ShotSequenceHelpers::BuildAnimationsOpacityChannelProxy( Player, Shot, MovieSceneSequenceID::Root );

    const FChannelProxyBySectionMap* Proxies = ProxiesByAnimation.Find( AnimationGuid );
    if( TestTrue( TEXT( "The opacity channel proxies of an animation are stored under its binding" ), Proxies != nullptr ) )
    {
        const TSharedPtr<FMovieSceneChannelProxy> Proxy = Proxies->FindRef( TWeakObjectPtr<UMovieSceneSection>( MaterialSection ) );
        if( TestTrue( TEXT( "The opacity channel proxy of the animation is stored under its material section" ), Proxy.IsValid() ) )
        {
            const TArrayView<FMovieSceneFloatChannel*> Channels = Proxy->GetChannels<FMovieSceneFloatChannel>();
            if( TestEqual( TEXT( "Of the 2 scalar parameters of the material section, the opacity channel proxy exposes 1 channel" ), Channels.Num(), 1 ) )
            {
                TestTrue( TEXT( "The channel exposed is the channel of the DrawingOpacity parameter, the second one of the section" ), Channels[0] == &MaterialSection->ScalarParameterInfosAndCurves[1].ParameterCurve );
            }
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraSpawnedIsTheSpawnedCameraOfASpawnableTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraSpawnedIsTheSpawnedCameraOfASpawnable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraSpawnedIsTheSpawnedCameraOfASpawnableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestShotSequenceHelpersSpawnedShot SpawnedShot;
    const FString SetupError = SpawnedShot.GetSetupError();
    if( !SetupError.IsEmpty() )
    {
        AddError( SetupError );
        return false;
    }

    const ACineCameraActor* FoundCamera = ShotSequenceHelpers::GetCameraSpawned( SpawnedShot.GetPlayer(), SpawnedShot.Shot, MovieSceneSequenceID::Root, SpawnedShot.CameraGuid );

    TestTrue( TEXT( "The camera of a spawnable camera binding is the camera spawned in the world of the editor" ), FoundCamera == SpawnedShot.GetWorldCamera() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraSpawnedOrTemplateIsTheSpawnedCameraOfASpawnableTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraSpawnedOrTemplateIsTheSpawnedCameraOfASpawnable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraSpawnedOrTemplateIsTheSpawnedCameraOfASpawnableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestShotSequenceHelpersSpawnedShot SpawnedShot;
    const FString SetupError = SpawnedShot.GetSetupError();
    if( !SetupError.IsEmpty() )
    {
        AddError( SetupError );
        return false;
    }

    const ACineCameraActor* FoundCamera = ShotSequenceHelpers::GetCameraSpawnedOrTemplate( SpawnedShot.GetPlayer(), SpawnedShot.Shot, MovieSceneSequenceID::Root, SpawnedShot.CameraGuid );

    TestTrue( TEXT( "The camera or template of a spawned spawnable is the camera spawned in the world of the editor, not its template" ), FoundCamera == SpawnedShot.GetWorldCamera() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAnimationSpawnedIsTheSpawnedAnimationActorOfASpawnableTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AnimationSpawnedIsTheSpawnedAnimationActorOfASpawnable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAnimationSpawnedIsTheSpawnedAnimationActorOfASpawnableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestShotSequenceHelpersSpawnedShot SpawnedShot;
    const FString SetupError = SpawnedShot.GetSetupError();
    if( !SetupError.IsEmpty() )
    {
        AddError( SetupError );
        return false;
    }

    const TArray<AOdysseyAnimationActor*> FoundAnimations = ShotSequenceHelpers::GetAnimationSpawned( SpawnedShot.GetPlayer(), SpawnedShot.Shot, MovieSceneSequenceID::Root, SpawnedShot.AnimationGuid );

    if( TestEqual( TEXT( "A spawned spawnable animation binding gives 1 animation actor" ), FoundAnimations.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation actor of a spawnable animation binding is the actor spawned in the world of the editor" ), FoundAnimations[0] == SpawnedShot.GetWorldAnimationActor() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAnimationSpawnedOrTemplateIsTheSpawnedAnimationActorOfASpawnableTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AnimationSpawnedOrTemplateIsTheSpawnedAnimationActorOfASpawnable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAnimationSpawnedOrTemplateIsTheSpawnedAnimationActorOfASpawnableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestShotSequenceHelpersSpawnedShot SpawnedShot;
    const FString SetupError = SpawnedShot.GetSetupError();
    if( !SetupError.IsEmpty() )
    {
        AddError( SetupError );
        return false;
    }

    const TArray<AOdysseyAnimationActor*> FoundAnimations = ShotSequenceHelpers::GetAnimationSpawnedOrTemplate( SpawnedShot.GetPlayer(), SpawnedShot.Shot, MovieSceneSequenceID::Root, SpawnedShot.AnimationGuid );

    if( TestEqual( TEXT( "A spawned spawnable animation binding gives 1 animation actor or template: its template is not added to the spawned actor" ), FoundAnimations.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation actor or template of a spawned spawnable is the actor spawned in the world of the editor" ), FoundAnimations[0] == SpawnedShot.GetWorldAnimationActor() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraSpawnedIsNullForASpawnableNotSpawnedTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraSpawnedIsNullForASpawnableNotSpawned", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraSpawnedIsNullForASpawnableNotSpawnedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestShotSequenceHelpersUnspawnedShot UnspawnedShot;
    const FString SetupError = UnspawnedShot.GetSetupError();
    if( !SetupError.IsEmpty() )
    {
        AddError( SetupError );
        return false;
    }

    const ACineCameraActor* FoundCamera = ShotSequenceHelpers::GetCameraSpawned( UnspawnedShot.GetPlayer(), UnspawnedShot.Shot, UnspawnedShot.ShotSequenceID, UnspawnedShot.CameraGuid );

    TestTrue( TEXT( "A spawnable camera binding gives no camera while the time is outside its shot: its template is not a spawned camera" ), FoundCamera == nullptr );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraSpawnedOrTemplateIsTheTemplateOfASpawnableNotSpawnedTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraSpawnedOrTemplateIsTheTemplateOfASpawnableNotSpawned", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraSpawnedOrTemplateIsTheTemplateOfASpawnableNotSpawnedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestShotSequenceHelpersUnspawnedShot UnspawnedShot;
    const FString SetupError = UnspawnedShot.GetSetupError();
    if( !SetupError.IsEmpty() )
    {
        AddError( SetupError );
        return false;
    }

    const ACineCameraActor* FoundCamera = ShotSequenceHelpers::GetCameraSpawnedOrTemplate( UnspawnedShot.GetPlayer(), UnspawnedShot.Shot, UnspawnedShot.ShotSequenceID, UnspawnedShot.CameraGuid );

    if( TestTrue( TEXT( "A spawnable camera binding gives a camera or template while the time is outside its shot" ), FoundCamera != nullptr ) )
    {
        TestTrue( TEXT( "The camera given for a spawnable which is not spawned is the template stored in its shot" ), FoundCamera->IsIn( UnspawnedShot.Shot ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAnimationSpawnedIsEmptyForASpawnableNotSpawnedTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AnimationSpawnedIsEmptyForASpawnableNotSpawned", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAnimationSpawnedIsEmptyForASpawnableNotSpawnedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestShotSequenceHelpersUnspawnedShot UnspawnedShot;
    const FString SetupError = UnspawnedShot.GetSetupError();
    if( !SetupError.IsEmpty() )
    {
        AddError( SetupError );
        return false;
    }

    const TArray<AOdysseyAnimationActor*> FoundAnimations = ShotSequenceHelpers::GetAnimationSpawned( UnspawnedShot.GetPlayer(), UnspawnedShot.Shot, UnspawnedShot.ShotSequenceID, UnspawnedShot.AnimationGuid );

    TestEqual( TEXT( "A spawnable animation binding gives no animation actor while the time is outside its shot: its template is not a spawned actor" ), FoundAnimations.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAnimationSpawnedOrTemplateIsTheTemplateOfASpawnableNotSpawnedTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AnimationSpawnedOrTemplateIsTheTemplateOfASpawnableNotSpawned", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAnimationSpawnedOrTemplateIsTheTemplateOfASpawnableNotSpawnedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestShotSequenceHelpersUnspawnedShot UnspawnedShot;
    const FString SetupError = UnspawnedShot.GetSetupError();
    if( !SetupError.IsEmpty() )
    {
        AddError( SetupError );
        return false;
    }

    const TArray<AOdysseyAnimationActor*> FoundAnimations = ShotSequenceHelpers::GetAnimationSpawnedOrTemplate( UnspawnedShot.GetPlayer(), UnspawnedShot.Shot, UnspawnedShot.ShotSequenceID, UnspawnedShot.AnimationGuid );

    if( TestEqual( TEXT( "A spawnable animation binding gives 1 animation actor or template while the time is outside its shot" ), FoundAnimations.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation actor given for a spawnable which is not spawned is the template stored in its shot" ), FoundAnimations[0]->IsIn( UnspawnedShot.Shot ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersCameraSpawnedOrTemplateIsNullForTheTemplateOfAnotherActorTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.CameraSpawnedOrTemplateIsNullForTheTemplateOfAnotherActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersCameraSpawnedOrTemplateIsNullForTheTemplateOfAnotherActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestShotSequenceHelpersUnspawnedShot UnspawnedShot;
    const FString SetupError = UnspawnedShot.GetSetupError();
    if( !SetupError.IsEmpty() )
    {
        AddError( SetupError );
        return false;
    }

    const ACineCameraActor* FoundCamera = ShotSequenceHelpers::GetCameraSpawnedOrTemplate( UnspawnedShot.GetPlayer(), UnspawnedShot.Shot, UnspawnedShot.ShotSequenceID, UnspawnedShot.AnimationGuid );

    TestTrue( TEXT( "A spawnable binding whose template is an animation actor gives no camera or template" ), FoundCamera == nullptr );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceShotSequenceHelpersAnimationSpawnedOrTemplateIsEmptyForTheTemplateOfAnotherActorTest, "Odyssey.Epos.Sequence.ShotSequenceHelpers.AnimationSpawnedOrTemplateIsEmptyForTheTemplateOfAnotherActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceShotSequenceHelpersAnimationSpawnedOrTemplateIsEmptyForTheTemplateOfAnotherActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestShotSequenceHelpersUnspawnedShot UnspawnedShot;
    const FString SetupError = UnspawnedShot.GetSetupError();
    if( !SetupError.IsEmpty() )
    {
        AddError( SetupError );
        return false;
    }

    const TArray<AOdysseyAnimationActor*> FoundAnimations = ShotSequenceHelpers::GetAnimationSpawnedOrTemplate( UnspawnedShot.GetPlayer(), UnspawnedShot.Shot, UnspawnedShot.ShotSequenceID, UnspawnedShot.CameraGuid );

    TestEqual( TEXT( "A spawnable binding whose template is a camera gives no animation actor or template" ), FoundAnimations.Num(), 0 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
