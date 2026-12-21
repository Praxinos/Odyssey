// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneDoubleChannel.h"
#include "CineCameraActor.h"
#include "Containers/Array.h"
#include "Containers/ArrayView.h"
#include "Containers/UnrealString.h"
#include "Engine/EngineTypes.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/Actor.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "KeyParams.h"
#include "KeyframeTrackEditor.h"
#include "LevelEditorViewport.h"
#include "Math/Range.h"
#include "Math/Rotator.h"
#include "Math/Vector.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameTime.h"
#include "Misc/Guid.h"
#include "Misc/Optional.h"
#include "Misc/QualifiedFrameTime.h"
#include "MovieScene.h"
#include "MovieSceneBinding.h"
#include "MovieScenePossessable.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieScene3DTransformSection.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/SharedPointer.h"
#include "Templates/SubclassOf.h"
#include "Templates/UniquePtr.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "TransformData.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "Board/BoardSequence.h"
#include "EposSequenceHelpers.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationActor.h"
#include "OdysseyAnimationComponent.h"
#include "Shot/ShotSequence.h"
#include "Tests/Access/EposTracksEditorTestAccess_CppOnly.h"
#include "Tests/Access/EposTracksEditorTestAccess_ShotSequenceTools.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Tests of the tools of Private/Tools/EposSequenceTools.cpp: the focused sequence checks, the ejection of the viewport,
// the renaming of a binding, the history of the selected actors, the order of the bindings, the smallest tilt refusing the move of an actor in front of a camera,
// the channels of the transform section of an actor moved, scaled or fitted in front of a camera with a Sequencer,
// the temporary focus of an inner sequence, the unwinding of a rotation, and the keys generated for a transform and added to a section.
//
// The private and protected members of the tools, and the functions which exist only in their .cpp, are reached through Tests/Access.
//
// Tested in other files, not here:
// - BoardSequenceTools::UpdateViewRange: Core/EposTracksEditorCore_ToolsBoard_Tests.cpp;
// - CanMoveAndScaleActor (but the tilt), MoveAndScaleActor and FitActorToCameraView without Sequencer: Core/EposTracksEditorCore_ToolsAnimation_Tests.cpp.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-004: the scale given by the scaling component of an actor fitted to the view of a camera (the actors fitted here have no scaling component);
// - EPOS-BUG-141: the order of bindings which are not in the movie scene anymore;
// - EPOS-BUG-149: the history of the selected actors kept after its Sequencer is closed (each test here starts from an empty history, given back at its end);
// - EPOS-BUG-150: the sequence given to the lookup of the animation preferred by the history (the tests of the preferred animation do not depend on it);
// - EPOS-BUG-273: the section marked as modified by AddKeysToSection (the tests only read the keys and the default values);
// - EPOS-BUG-293: the history of an actor selected in a board which is not the root (the board of the history tests is the root);
// - EPOS-BUG-294: GetTransformKeys with a section which is not a transform section.
//
// Not tested either:
// - the UpdateChannel of a property: private, without any public caller in this file;
// - the key group mode given back to the Sequencer by the UpdateChannel of a transform: changing it saves the settings of the Sequencer,
//   so the tests of the channels start in the key group mode the tool sets (no change, nothing saved).

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** The value read for a channel without default value: no test expects it. */
static constexpr double ToolsCommonCoreUnsetDefault = -123456789.;

/**
 * Empties the history of the actors selected by the user, which the tools keep for the whole session, and gives it back on destruction.
 *
 * The history is a protected static member of the tools of the shots: this fixture reaches it through the test access of these tools.
 * A test reads it with ShotSequenceTools::FTest::GetSelectedHistory().
 *
 * Declare it before the Sequencer of the test.
 */
class FTestToolsCommonCoreSelectionHistory
{
public:
    FTestToolsCommonCoreSelectionHistory()
        : PreviousHistory( ShotSequenceTools::FTest::GetSelectedHistory() )
    {
        ShotSequenceTools::FTest::ResetSelectedHistory();
    }

    ~FTestToolsCommonCoreSelectionHistory()
    {
        ShotSequenceTools::FTest::GetSelectedHistory() = PreviousHistory;
    }

    FTestToolsCommonCoreSelectionHistory( const FTestToolsCommonCoreSelectionHistory& ) = delete;
    FTestToolsCommonCoreSelectionHistory& operator=( const FTestToolsCommonCoreSelectionHistory& ) = delete;

    /**
     * Empty the history again.
     *
     * To call once the content of a test is created: the customizations of the Epos sequences, active on the test Sequencer,
     * add to the history the actors the tools select, and the actors they guess when the time changes.
     */
    void Reset()
    {
        ShotSequenceTools::FTest::ResetSelectedHistory();
    }

private:
    /** The history when the fixture was created. */
    TArray<ShotSequenceTools::FTest::FBindingAndActorClass> PreviousHistory;
};

/** Create a test shot of 48 frames without any track. */
static UShotSequence*
CreateToolsCommonCoreShot( FTestSequences& Sequences, ETestSequenceKind Kind = ETestSequenceKind::Transient )
{
    UShotSequence* Shot = Sequences.CreateShot( Kind );
    Shot->Resize( FramesToTicks( 48 ) );

    return Shot;
}

/** Return the arguments creating a spawnable camera named by the naming convention. */
static FCameraArgs
MakeToolsCommonCoreCameraArgs()
{
    FCameraArgs CameraArgs;
    CameraArgs.mSpawnable = true;

    return CameraArgs;
}

/** Return the arguments creating a spawnable animation actor with a name, displaying an animation of the test. */
static FAnimationArgs
MakeToolsCommonCoreAnimationArgs( UOdysseyAnimation* Animation, const TCHAR* Name )
{
    FAnimationArgs AnimationArgs;
    AnimationArgs.mName = Name;
    AnimationArgs.mAnimation = Animation;
    AnimationArgs.mSpawnable = true;

    return AnimationArgs;
}

/** Return true if an object is one of the objects a player finds for a binding of its root sequence. */
static bool
IsToolsCommonCoreObjectBound( IMovieScenePlayer& Player, const FGuid& Binding, const UObject* Object )
{
    const TArrayView<TWeakObjectPtr<>> BoundObjects = Player.FindBoundObjects( Binding, MovieSceneSequenceID::Root );
    for( const TWeakObjectPtr<>& BoundObject : BoundObjects )
    {
        if( BoundObject.Get() == Object )
        {
            return true;
        }
    }

    return false;
}

/**
 * Return the default values of three channels in a row of a transform section.
 *
 * @param TransformSection      The transform section.
 * @param FirstChannelIndex     The first channel: 0 for the location (X, Y, Z), 3 for the rotation (roll, pitch, yaw), 6 for the scale (X, Y, Z).
 * @return                      The three default values; ToolsCommonCoreUnsetDefault for a channel without default value.
 */
static FVector
GetToolsCommonCoreChannelDefaults( UMovieSceneSection* TransformSection, int32 FirstChannelIndex )
{
    FMovieSceneChannelProxy& ChannelProxy = TransformSection->GetChannelProxy();

    FVector Defaults( ToolsCommonCoreUnsetDefault );
    for( int32 Axis = 0; Axis < 3; ++Axis )
    {
        const FMovieSceneDoubleChannel* Channel = ChannelProxy.GetChannel<FMovieSceneDoubleChannel>( FirstChannelIndex + Axis );
        if( Channel )
        {
            Defaults[Axis] = Channel->GetDefault().Get( ToolsCommonCoreUnsetDefault );
        }
    }

    return Defaults;
}

/**
 * A root shot of 48 frames possessing an actor which has a transform track, opened in a Sequencer, with a test camera bound to no sequence.
 *
 * The camera is at (10, 20, 30) and looks along the X axis, with the test lens: at a distance D, its view is 2 * D wide and 2 * D / 1.5 high.
 * The actor is on the axis of the camera, 100 units in front of it, at (110, 20, 30), its up vector along the X axis, with the scale (2, 3, 4).
 * The transform section of the actor has no key and the default values of a new section: location (0, 0, 0), rotation (0, 0, 0), scale (1, 1, 1).
 *
 * The Sequencer keys by group, the mode the tool updating the channels sets itself: the tool then changes no setting, and saves none.
 * A fixture whose Sequencer does not key by group is not valid: its test must stop before calling the tool, which would save the settings of the user.
 */
struct FTestToolsCommonCoreBoundActor
{
    FTestToolsCommonCoreBoundActor()
        : Shot( CreateToolsCommonCoreShot( Sequences ) )
    {
        Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
        Actor = Actors.Spawn<AStaticMeshActor>();
        if( !Camera || !Actor )
        {
            return;
        }
        Actor->SetMobility( EComponentMobility::Movable );

        UMovieScene* MovieScene = Shot->GetMovieScene();
        Binding = MovieScene->AddPossessable( TEXT( "Actor" ), Actor->GetClass() );
        Shot->BindPossessableObject( Binding, *Actor, Actor->GetWorld() );

        UMovieSceneTrack* TransformTrack = MovieScene->AddTrack<UMovieScene3DTransformTrack>( Binding );
        if( !TransformTrack )
        {
            return;
        }
        TransformSection = TransformTrack->CreateNewSection();
        TransformSection->SetRange( TRange<FFrameNumber>::All() );
        TransformTrack->AddSection( *TransformSection );

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Shot );
        bKeysByGroup = FTestSpawningSequencer::SetSetting( TEXT( "KeyGroupMode" ), TEXT( "KeyGroup" ) );

        // The evaluation made when the Sequencer opens gives to the actor the default values of its transform section: the actor is placed afterwards
        Actor->SetActorLocationAndRotation( FVector( 110., 20., 30. ), FRotator( -90., 0., 0. ) );
        Actor->SetActorScale3D( FVector( 2., 3., 4. ) );

        bIsActorBound = IsToolsCommonCoreObjectBound( TestSequencer->GetPlayer(), Binding, Actor );
    }

    FTestToolsCommonCoreBoundActor( const FTestToolsCommonCoreBoundActor& ) = delete;
    FTestToolsCommonCoreBoundActor& operator=( const FTestToolsCommonCoreBoundActor& ) = delete;

    /** Return the message of the error raised when the shot of a test is not built. */
    static const TCHAR* GetNotBuiltMessage()
    {
        return TEXT( "The actors of the test are not spawned, the Sequencer does not find the actor possessed by the shot, or its setting \"KeyGroupMode\" does not accept \"KeyGroup\": the test cannot run" );
    }

    /** Return true if the actors are spawned, the Sequencer finds the actor for its binding, and it keys by group. */
    bool IsValid() const
    {
        return Camera && Actor && TransformSection && bIsActorBound && bKeysByGroup;
    }

    /** Owns the shot. */
    FTestSequences Sequences;

    /** The root shot. */
    UShotSequence* Shot = nullptr;

    /** Keeps the world of the editor as it is before the test. */
    FTestEditorWorldScope WorldScope;

    /** Owns the camera and the actor. */
    FTestEditorActors Actors;

    /** The camera, or null if it is not spawned. */
    ACineCameraActor* Camera = nullptr;

    /** The actor possessed by the shot, or null if it is not spawned. */
    AStaticMeshActor* Actor = nullptr;

    /** The binding of the actor in the shot. */
    FGuid Binding;

    /** The section of the transform track of the actor, or null if it is not created. */
    UMovieSceneSection* TransformSection = nullptr;

    /** Whether the Sequencer finds the actor for its binding. */
    bool bIsActorBound = false;

    /** Whether the Sequencer keys by group: the setting is accepted by the settings of the Sequencers of the fixture. */
    bool bKeysByGroup = false;

    /** The Sequencer opened on the shot: destroyed first. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

/**
 * A root shot of 48 frames opened in a Sequencer, holding a camera and two animations created by the tools, with an empty history of the selected actors.
 *
 * The first animation created is named "Animation B", the second one "Animation A": the order of their names is not the order of their creation.
 */
struct FTestToolsCommonCoreShotWithAnimations
{
    FTestToolsCommonCoreShotWithAnimations()
        : Shot( CreateToolsCommonCoreShot( Sequences ) )
        , TestSequencer( Shot )
    {
        UOdysseyAnimation* AnimationOfB = Animations.Create();
        UOdysseyAnimation* AnimationOfA = Animations.Create();
        if( !AnimationOfB || !AnimationOfA )
        {
            return;
        }

        ISequencer* Sequencer = TestSequencer.Sequencer.Get();
        ShotSequenceTools::CreateCameraWithAnimation( Sequencer, MakeToolsCommonCoreCameraArgs(), MakeToolsCommonCoreAnimationArgs( AnimationOfB, TEXT( "Animation B" ) ) );
        ShotSequenceTools::CreateAnimation( Sequencer, FrameToTick( 0 ), MakeToolsCommonCoreAnimationArgs( AnimationOfA, TEXT( "Animation A" ) ) );

        IMovieScenePlayer& Player = TestSequencer.GetPlayer();
        const FGuid CameraBinding = ShotSequenceHelpers::GetCameraBinding( Player, Shot, MovieSceneSequenceID::Root );
        Camera = ShotSequenceHelpers::GetCameraSpawned( Player, Shot, MovieSceneSequenceID::Root, CameraBinding );
        AnimationA = FindAnimationActor( AnimationOfA, AnimationABinding );
        AnimationB = FindAnimationActor( AnimationOfB, AnimationBBinding );

        // The history only holds what the test adds to it
        SelectionHistory.Reset();
    }

    FTestToolsCommonCoreShotWithAnimations( const FTestToolsCommonCoreShotWithAnimations& ) = delete;
    FTestToolsCommonCoreShotWithAnimations& operator=( const FTestToolsCommonCoreShotWithAnimations& ) = delete;

    /** Return the message of the error raised when the content of the shot of a test is not created. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "The camera or one of the two animations of the test shot is not created or not spawned: the test cannot run" );
    }

    /** Return true if the camera and the two animations are spawned. */
    bool IsValid() const
    {
        return Camera && AnimationA && AnimationB;
    }

private:
    /**
     * Return the only spawned animation actor of the shot displaying an animation, or null if there is none.
     *
     * @param Animation     The displayed animation.
     * @param OutBinding    The binding of the returned actor in the shot; unchanged if there is none.
     */
    AOdysseyAnimationActor* FindAnimationActor( const UOdysseyAnimation* Animation, FGuid& OutBinding )
    {
        IMovieScenePlayer& Player = TestSequencer.GetPlayer();
        const TArray<FGuid> AnimationBindings = ShotSequenceHelpers::GetAnimationBindings( Player, Shot, MovieSceneSequenceID::Root );
        for( const FGuid& AnimationBinding : AnimationBindings )
        {
            const TArray<AOdysseyAnimationActor*> AnimationActors = ShotSequenceHelpers::GetAnimationSpawned( Player, Shot, MovieSceneSequenceID::Root, AnimationBinding );
            if( AnimationActors.Num() == 1 && AnimationActors[0]->GetAnimationComponent()->GetAnimation() == Animation )
            {
                OutBinding = AnimationBinding;

                return AnimationActors[0];
            }
        }

        return nullptr;
    }

public:
    /** Known settings of the created cameras and animations. */
    FTestTracksEditorSettings TracksEditorSettings;

    /** Known names of the created cameras. */
    FTestNamingConventionSettings NamingSettings;

    /** Empty history of the selected actors. */
    FTestToolsCommonCoreSelectionHistory SelectionHistory;

    /** Owns the shot. */
    FTestSequences Sequences;

    /** Owns the animations displayed by the animation actors. */
    FTestAnimations Animations;

    /** The root shot. */
    UShotSequence* Shot = nullptr;

    /** Keeps the world of the editor as it is before the test. */
    FTestEditorWorldScope WorldScope;

    /** The viewport the camera is created from. */
    FTestLevelViewportClient Viewport;

    /** The Sequencer opened on the shot: destroyed first. */
    FTestSpawningSequencer TestSequencer;

    /** The spawned camera of the shot, or null. */
    ACineCameraActor* Camera = nullptr;

    /** The spawned animation actor named "Animation A", created last, or null. */
    AOdysseyAnimationActor* AnimationA = nullptr;

    /** The spawned animation actor named "Animation B", created first, or null. */
    AOdysseyAnimationActor* AnimationB = nullptr;

    /** The binding of "Animation A" in the shot. */
    FGuid AnimationABinding;

    /** The binding of "Animation B" in the shot. */
    FGuid AnimationBBinding;
};

/**
 * A root board opened in a Sequencer, playing one shot over its frames 0 to 48, with an empty history of the selected actors.
 *
 * The shot holds a camera and an animation created by the tools. The animation has no cell: see FTestSpawningSequencer.
 */
struct FTestToolsCommonCoreBoardWithAnimation
{
    FTestToolsCommonCoreBoardWithAnimation()
        : Board( Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset ) )
        , Shot( CreateToolsCommonCoreShot( Sequences, ETestSequenceKind::InMemoryAsset ) )
        , ShotSection( FTestSequences::AddSection( Board, Shot, 0, 48 ) )
        , TestSequencer( Board )
    {
        UOdysseyAnimation* AnimationWithoutCell = Animations.CreateWithoutCell();
        if( !ShotSection || !AnimationWithoutCell )
        {
            return;
        }

        BoardSequenceTools::CreateCameraWithAnimation( TestSequencer.Sequencer.Get(), *ShotSection, FrameToTick( 0 ), MakeToolsCommonCoreCameraArgs(), MakeToolsCommonCoreAnimationArgs( AnimationWithoutCell, TEXT( "Animation" ) ) );
        TestSequencer.Refresh();

        IMovieScenePlayer& Player = TestSequencer.GetPlayer();
        const FGuid CameraBinding = BoardSequenceHelpers::GetCameraBinding( Player, *ShotSection, MovieSceneSequenceID::Root );
        Camera = BoardSequenceHelpers::GetCameraSpawned( Player, *ShotSection, MovieSceneSequenceID::Root, CameraBinding );

        const TArray<FGuid> AnimationBindings = BoardSequenceHelpers::GetAnimationBindings( Player, *ShotSection, MovieSceneSequenceID::Root );
        if( AnimationBindings.Num() == 1 )
        {
            const TArray<AOdysseyAnimationActor*> AnimationActors = BoardSequenceHelpers::GetAnimationSpawned( Player, *ShotSection, MovieSceneSequenceID::Root, AnimationBindings[0] );
            Animation = AnimationActors.Num() == 1 ? AnimationActors[0] : nullptr;
        }

        // The history only holds what the test adds to it
        SelectionHistory.Reset();
    }

    FTestToolsCommonCoreBoardWithAnimation( const FTestToolsCommonCoreBoardWithAnimation& ) = delete;
    FTestToolsCommonCoreBoardWithAnimation& operator=( const FTestToolsCommonCoreBoardWithAnimation& ) = delete;

    /** Return the message of the error raised when the content of the board of a test is not created. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "The section, the camera or the animation of the test board is not created or not spawned: the test cannot run" );
    }

    /** Return true if the camera and the animation of the shot are spawned. */
    bool IsValid() const
    {
        return ShotSection && Camera && Animation;
    }

    /** Known settings of the created cameras and animations. */
    FTestTracksEditorSettings TracksEditorSettings;

    /** Known names of the created cameras. */
    FTestNamingConventionSettings NamingSettings;

    /** Empty history of the selected actors. */
    FTestToolsCommonCoreSelectionHistory SelectionHistory;

    /** Owns the board and the shot. */
    FTestSequences Sequences;

    /** Owns the animation displayed by the animation actor. */
    FTestAnimations Animations;

    /** The root board. */
    UBoardSequence* Board = nullptr;

    /** The shot played by the board. */
    UShotSequence* Shot = nullptr;

    /** The section of the board playing the shot over the frames 0 to 48, or null if it is not created. */
    UMovieSceneSubSection* ShotSection = nullptr;

    /** Keeps the world of the editor as it is before the test. */
    FTestEditorWorldScope WorldScope;

    /** The viewport the camera is created from. */
    FTestLevelViewportClient Viewport;

    /** The Sequencer opened on the board: destroyed first. */
    FTestSpawningSequencer TestSequencer;

    /** The spawned camera of the shot, or null. */
    ACineCameraActor* Camera = nullptr;

    /** The spawned animation actor of the shot, or null. */
    AOdysseyAnimationActor* Animation = nullptr;
};

/** Return an entry of the history of the selected actors, for an actor of the class AActor. */
static ShotSequenceTools::FTest::FBindingAndActorClass
MakeToolsCommonCoreHistoryEntry( const FGuid& Binding, FMovieSceneSequenceID SequenceID )
{
    ShotSequenceTools::FTest::FBindingAndActorClass Entry;
    Entry.Guid = Binding;
    Entry.SequenceId = SequenceID;
    Entry.ActorClass = AActor::StaticClass();

    return Entry;
}

/** The message of the error raised when the hierarchy of boards of a test of the temporary focus is not built. */
static const TCHAR* const ToolsCommonCoreHierarchyNotBuiltMessage = TEXT( "The hierarchy of the test boards is not built, or the Sequencer does not find a section from the id of its sequence: the test cannot run" );

/**
 * Return true if a hierarchy of test boards is built and its Sequencer finds, from the id of its sequence,
 * the section playing the nested board and the section playing the nested shot.
 *
 * The temporary focus of an inner sequence asserts on a section the Sequencer does not find: a test stops before, with an error.
 */
static bool
IsToolsCommonCoreHierarchyFound( const FTestBoardHierarchy& Hierarchy )
{
    if( !Hierarchy.IsBuilt() )
    {
        return false;
    }

    ISequencer* Sequencer = Hierarchy.GetSequencer();

    return Sequencer->FindSubSection( Hierarchy.GetNestedBoardID() ) == Hierarchy.NestedBoardSection && Sequencer->FindSubSection( Hierarchy.GetNestedShotID() ) == Hierarchy.NestedShotSection;
}

/**
 * A root shot of 48 frames whose only binding has a transform track, opened in a Sequencer keying in a given mode.
 *
 * The binding possesses no actor: the tools generating the keys and adding them only read the section and the settings of the Sequencer.
 * The transform section has no key, every channel enabled, and the default values of a new section: location (0, 0, 0), rotation (0, 0, 0), scale (1, 1, 1).
 * Its channels are, in this order: location X, Y, Z (0 to 2), rotation roll, pitch, yaw (3 to 5), scale X, Y, Z (6 to 8).
 *
 * The other settings of the Sequencer are the ones of FTestSpawningSequencer: auto key, auto set track defaults.
 * A test changes one with FTestSpawningSequencer::SetSetting(), which saves nothing.
 */
struct FTestToolsCommonCoreTransformSection
{
    explicit FTestToolsCommonCoreTransformSection( EKeyGroupMode InKeyGroupMode = EKeyGroupMode::KeyAll )
        : Shot( CreateToolsCommonCoreShot( Sequences ) )
        , KeyGroupMode( InKeyGroupMode )
    {
        UMovieScene* MovieScene = Shot->GetMovieScene();
        const FGuid Binding = MovieScene->AddPossessable( TEXT( "Actor" ), AActor::StaticClass() );
        UMovieSceneTrack* TransformTrack = MovieScene->AddTrack<UMovieScene3DTransformTrack>( Binding );
        if( !TransformTrack )
        {
            return;
        }
        TransformSection = Cast<UMovieScene3DTransformSection>( TransformTrack->CreateNewSection() );
        if( !TransformSection )
        {
            return;
        }
        TransformSection->SetRange( TRange<FFrameNumber>::All() );
        TransformTrack->AddSection( *TransformSection );

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Shot );
        bHasKeyGroupMode = FTestSpawningSequencer::SetSetting( TEXT( "KeyGroupMode" ), GetKeyGroupModeName( KeyGroupMode ) );
    }

    FTestToolsCommonCoreTransformSection( const FTestToolsCommonCoreTransformSection& ) = delete;
    FTestToolsCommonCoreTransformSection& operator=( const FTestToolsCommonCoreTransformSection& ) = delete;

    /** Return the message of the error raised when the section of a test is not built. */
    static const TCHAR* GetNotBuiltMessage()
    {
        return TEXT( "The transform section of the test is not created, or its Sequencer does not key in the mode of the test: the test cannot run" );
    }

    /** Return the value of the setting "KeyGroupMode" of a Sequencer for a mode. */
    static const TCHAR* GetKeyGroupModeName( EKeyGroupMode Mode )
    {
        switch( Mode )
        {
            case EKeyGroupMode::KeyChanged:
                return TEXT( "KeyChanged" );
            case EKeyGroupMode::KeyGroup:
                return TEXT( "KeyGroup" );
            default:
                return TEXT( "KeyAll" );
        }
    }

    /** Return true if the transform section is created and the Sequencer keys in the mode asked. */
    bool IsValid() const
    {
        return TransformSection && TestSequencer.IsValid() && bHasKeyGroupMode && TestSequencer->Sequencer->GetKeyGroupMode() == KeyGroupMode;
    }

    /** Return the Sequencer, as the tools take it. Only for a valid fixture. */
    ISequencer& GetSequencer() const
    {
        return *TestSequencer->Sequencer;
    }

    /** Owns the shot. */
    FTestSequences Sequences;

    /** The root shot. */
    UShotSequence* Shot = nullptr;

    /** The mode the Sequencer keys in. */
    EKeyGroupMode KeyGroupMode;

    /** Keeps the world of the editor as it is before the test. */
    FTestEditorWorldScope WorldScope;

    /** The transform section of the binding of the shot, or null if it is not created. */
    UMovieScene3DTransformSection* TransformSection = nullptr;

    /** Whether the settings of the Sequencers of the fixture accept the mode. */
    bool bHasKeyGroupMode = false;

    /** The Sequencer opened on the shot: destroyed first. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

/**
 * Add to a section, on the frame 10, a key for each generated key which asks for one, whatever the settings of a Sequencer.
 *
 * It is what the engine does with generated keys once it has decided to key: it shows which channels the generated keys ask to key, and with which value.
 */
static void
AddToolsCommonCoreGeneratedKeys( UMovieSceneSection* Section, const FGeneratedTrackKeys& GeneratedKeys )
{
    FMovieSceneChannelProxy& ChannelProxy = Section->GetChannelProxy();

    bool bSectionModified = false;
    for( const FMovieSceneChannelValueSetter& GeneratedKey : GeneratedKeys )
    {
        GeneratedKey->ApplyDeferred( Section, bSectionModified, ChannelProxy, FrameToTick( 10 ), EMovieSceneKeyInterpolation::Linear, true, true );
    }
}

/**
 * Return the number of keys of each one of the 9 channels of a transform section, as 9 characters:
 * location X, Y, Z, rotation roll, pitch, yaw, scale X, Y, Z. "100000000" is a section whose only key is on the location X.
 */
static FString
GetToolsCommonCoreKeyCounts( UMovieSceneSection* TransformSection )
{
    FMovieSceneChannelProxy& ChannelProxy = TransformSection->GetChannelProxy();

    FString KeyCounts;
    for( int32 ChannelIndex = 0; ChannelIndex < 9; ++ChannelIndex )
    {
        const FMovieSceneDoubleChannel* Channel = ChannelProxy.GetChannel<FMovieSceneDoubleChannel>( ChannelIndex );
        if( Channel )
        {
            KeyCounts.AppendInt( Channel->GetNumKeys() );
        }
        else
        {
            KeyCounts.AppendChar( TEXT( '?' ) );
        }
    }

    return KeyCounts;
}

/**
 * Give the time and the value of the only key of a channel of a transform section.
 *
 * @param TransformSection  The transform section.
 * @param ChannelIndex      The channel: 0 to 2 for the location, 3 to 5 for the rotation (roll, pitch, yaw), 6 to 8 for the scale.
 * @param OutTime           The time of the key; unchanged if the channel has not exactly one key.
 * @param OutValue          The value of the key; unchanged if the channel has not exactly one key.
 * @return                  Whether the channel has exactly one key.
 */
static bool
GetToolsCommonCoreOnlyKey( UMovieSceneSection* TransformSection, int32 ChannelIndex, FFrameNumber& OutTime, double& OutValue )
{
    const FMovieSceneDoubleChannel* Channel = TransformSection->GetChannelProxy().GetChannel<FMovieSceneDoubleChannel>( ChannelIndex );
    if( !Channel || Channel->GetNumKeys() != 1 )
    {
        return false;
    }

    OutTime = Channel->GetTimes()[0];
    OutValue = Channel->GetValues()[0].Value;

    return true;
}

/**
 * Add a constant key to the location X of a transform section, without any tool.
 *
 * @return  Whether the key is added.
 */
static bool
AddToolsCommonCoreLocationXKey( UMovieSceneSection* TransformSection, int32 Frame, double Value )
{
    FMovieSceneDoubleChannel* Channel = TransformSection->GetChannelProxy().GetChannel<FMovieSceneDoubleChannel>( 0 );
    if( !Channel )
    {
        return false;
    }
    Channel->AddConstantKey( FrameToTick( Frame ), Value );

    return Channel->GetNumKeys() == 1;
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// IsFocusedSequenceSameAs
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonRootBoardIsNotFocusedOnceItsShotIsFocusedTest, "Odyssey.Epos.TracksEditor.ToolsCommon.IsFocusedSequenceSameAsIsFalseForTheRootBoardOnceItsShotIsFocused", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonRootBoardIsNotFocusedOnceItsShotIsFocusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* Shot = CreateToolsCommonCoreShot( Sequences, ETestSequenceKind::InMemoryAsset );
    UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 0, 48 );
    if( !TestNotNull( TEXT( "The section of the shot is created" ), ShotSection ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );
    if( !TestTrue( TEXT( "The shot of the section is the focused sequence once focused" ), TestSequencer.Focus( *ShotSection ) ) )
    {
        return false;
    }

    TestFalse( TEXT( "The root board is not the focused sequence once its shot is focused" ), IsFocusedSequenceSameAs( TestSequencer.Sequencer.Get(), Board ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonShotIsFocusedOnceFocusedTest, "Odyssey.Epos.TracksEditor.ToolsCommon.IsFocusedSequenceSameAsIsTrueForTheShotOnceFocused", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonShotIsFocusedOnceFocusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* Shot = CreateToolsCommonCoreShot( Sequences, ETestSequenceKind::InMemoryAsset );
    UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 0, 48 );
    if( !TestNotNull( TEXT( "The section of the shot is created" ), ShotSection ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );

    TestSequencer.Sequencer->FocusSequenceInstance( *ShotSection );

    TestTrue( TEXT( "The shot of a section of the root board is the focused sequence once its section is focused" ), IsFocusedSequenceSameAs( TestSequencer.Sequencer.Get(), Shot ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonSectionOfFocusedBoardIsInFocusedSequenceTest, "Odyssey.Epos.TracksEditor.ToolsCommon.IsFocusedSequenceSameAsIsTrueForASectionOfTheFocusedBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonSectionOfFocusedBoardIsInFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* Shot = CreateToolsCommonCoreShot( Sequences, ETestSequenceKind::InMemoryAsset );
    const UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 0, 48 );
    if( !TestNotNull( TEXT( "The section of the shot is created" ), ShotSection ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );

    TestTrue( TEXT( "The focused sequence is the one holding a section of the focused board" ), IsFocusedSequenceSameAs( TestSequencer.Sequencer.Get(), *ShotSection ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonSectionIsNotInFocusedSequenceOnceItsShotIsFocusedTest, "Odyssey.Epos.TracksEditor.ToolsCommon.IsFocusedSequenceSameAsIsFalseForASectionOnceItsShotIsFocused", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonSectionIsNotInFocusedSequenceOnceItsShotIsFocusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* Shot = CreateToolsCommonCoreShot( Sequences, ETestSequenceKind::InMemoryAsset );
    UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 0, 48 );
    if( !TestNotNull( TEXT( "The section of the shot is created" ), ShotSection ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );
    if( !TestTrue( TEXT( "The shot of the section is the focused sequence once focused" ), TestSequencer.Focus( *ShotSection ) ) )
    {
        return false;
    }

    // The case of the commands of a board section still asked while its shot is the focused sequence
    TestFalse( TEXT( "The focused sequence is not the one holding the section once the shot of the section is focused" ), IsFocusedSequenceSameAs( TestSequencer.Sequencer.Get(), *ShotSection ) );

    return true;
}

//---
// EjectAnyActor
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonEjectAnyActorUnlocksTheViewportTest, "Odyssey.Epos.TracksEditor.ToolsCommon.EjectAnyActorUnlocksTheActorLockedToTheCurrentViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonEjectAnyActorUnlocksTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) )
    {
        return false;
    }
    FTestLevelViewportClient Viewport;
    Viewport.Client->SetActorLock( Camera );
    if( !TestTrue( TEXT( "The camera is locked to the viewport before the ejection" ), Viewport.Client->IsAnyActorLocked() ) )
    {
        return false;
    }

    EjectAnyActor();

    TestFalse( TEXT( "No actor is locked to the current viewport once ejected" ), Viewport.Client->IsAnyActorLocked() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonEjectAnyActorGivesBackTheFieldOfViewTest, "Odyssey.Epos.TracksEditor.ToolsCommon.EjectAnyActorGivesBackItsFieldOfViewToTheCurrentViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonEjectAnyActorGivesBackTheFieldOfViewTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) )
    {
        return false;
    }
    // The own field of view of the viewport is 60 degrees
    FTestLevelViewportClient Viewport( FVector( 100., 200., 300. ), FRotator( 0., 90., 0. ), 60.f );
    Viewport.Client->SetActorLock( Camera );
    // Like a viewport showing the view of the camera it is locked to
    Viewport.Client->ViewFOV = 35.f;

    EjectAnyActor();

    TestEqual( TEXT( "The view of the ejected viewport has the own field of view of the viewport" ), Viewport.Client->ViewFOV, 60.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonEjectAnyActorNeedsCinematicControlTest, "Odyssey.Epos.TracksEditor.ToolsCommon.EjectAnyActorKeepsTheLockOfAViewportWithoutCinematicControl", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonEjectAnyActorNeedsCinematicControlTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) )
    {
        return false;
    }
    FTestLevelViewportClient Viewport;
    Viewport.Client->SetAllowCinematicControl( false );
    Viewport.Client->SetActorLock( Camera );

    EjectAnyActor();

    TestTrue( TEXT( "The camera stays locked to a viewport which does not allow the cinematic control" ), Viewport.Client->IsAnyActorLocked() );

    // The viewport client is destroyed without any locked actor
    Viewport.Client->SetActorLock( nullptr );

    return true;
}

//---
// ShotSequenceTools::RenameBinding, BoardSequenceTools::RenameBinding
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonRenameBindingRenamesThePossessableTest, "Odyssey.Epos.TracksEditor.ToolsCommon.RenameBindingGivesTheNewNameToTheBindingOfTheFocusedShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonRenameBindingRenamesThePossessableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateToolsCommonCoreShot( Sequences );
    UMovieScene* MovieScene = Shot->GetMovieScene();
    const FGuid Binding = MovieScene->AddPossessable( TEXT( "OldName" ), AActor::StaticClass() );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    ShotSequenceTools::RenameBinding( TestSequencer.Sequencer.Get(), Binding, TEXT( "NewName" ) );

    const FMovieScenePossessable* Possessable = MovieScene->FindPossessable( Binding );
    if( TestNotNull( TEXT( "The renamed binding is still a binding of the shot" ), Possessable ) )
    {
        TestEqual( TEXT( "The binding of the focused shot has the new name" ), Possessable->GetName(), FString( TEXT( "NewName" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonRenameBindingRenamesTheBoundActorTest, "Odyssey.Epos.TracksEditor.ToolsCommon.RenameBindingGivesTheNewNameToTheLabelOfTheBoundActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonRenameBindingRenamesTheBoundActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateToolsCommonCoreShot( Sequences );
    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The actor of the test is spawned" ), Actor ) )
    {
        return false;
    }
    const FGuid Binding = Shot->GetMovieScene()->AddPossessable( TEXT( "OldName" ), Actor->GetClass() );
    Shot->BindPossessableObject( Binding, *Actor, Actor->GetWorld() );
    FTestSpawningSequencer TestSequencer( Shot );
    if( !IsToolsCommonCoreObjectBound( TestSequencer.GetPlayer(), Binding, Actor ) )
    {
        AddError( TEXT( "The Sequencer does not find the actor possessed by the shot: the test cannot run" ) );
        return false;
    }

    ShotSequenceTools::RenameBinding( TestSequencer.Sequencer.Get(), Binding, TEXT( "NewName" ) );

    TestEqual( TEXT( "The actor bound to the renamed binding has the new name as label" ), Actor->GetActorLabel(), FString( TEXT( "NewName" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonRenameBindingKeepsTheOtherBindingTest, "Odyssey.Epos.TracksEditor.ToolsCommon.RenameBindingOfAnUnknownBindingKeepsTheNamesOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonRenameBindingKeepsTheOtherBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateToolsCommonCoreShot( Sequences );
    UMovieScene* MovieScene = Shot->GetMovieScene();
    const FGuid Binding = MovieScene->AddPossessable( TEXT( "OldName" ), AActor::StaticClass() );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    ShotSequenceTools::RenameBinding( TestSequencer.Sequencer.Get(), FGuid::NewGuid(), TEXT( "NewName" ) );

    const FMovieScenePossessable* Possessable = MovieScene->FindPossessable( Binding );
    if( TestNotNull( TEXT( "The binding of the shot is still there" ), Possessable ) )
    {
        TestEqual( TEXT( "The only binding of the shot keeps its name when the binding to rename is not one of the shot" ), Possessable->GetName(), FString( TEXT( "OldName" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonBoardRenameBindingRenamesInTheShotOfTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsCommon.RenameBindingOfBoardSectionGivesTheNewNameToTheBindingOfTheShotOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonBoardRenameBindingRenamesInTheShotOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* Shot = CreateToolsCommonCoreShot( Sequences, ETestSequenceKind::InMemoryAsset );
    UMovieScene* ShotMovieScene = Shot->GetMovieScene();
    const FGuid Binding = ShotMovieScene->AddPossessable( TEXT( "OldName" ), AActor::StaticClass() );
    const UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 0, 48 );
    if( !TestNotNull( TEXT( "The section of the shot is created" ), ShotSection ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );

    BoardSequenceTools::RenameBinding( TestSequencer.Sequencer.Get(), *ShotSection, Binding, TEXT( "NewName" ) );

    const FMovieScenePossessable* Possessable = ShotMovieScene->FindPossessable( Binding );
    if( TestNotNull( TEXT( "The renamed binding is still a binding of the shot" ), Possessable ) )
    {
        TestEqual( TEXT( "The binding of the shot played by the section has the new name" ), Possessable->GetName(), FString( TEXT( "NewName" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonBoardRenameBindingIgnoresAnInnerBoardTest, "Odyssey.Epos.TracksEditor.ToolsCommon.RenameBindingOfBoardSectionKeepsTheNamesOfAnInnerBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonBoardRenameBindingIgnoresAnInnerBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* RootBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UBoardSequence* InnerBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* Shot = CreateToolsCommonCoreShot( Sequences, ETestSequenceKind::InMemoryAsset );
    UMovieScene* InnerBoardMovieScene = InnerBoard->GetMovieScene();
    const FGuid Binding = InnerBoardMovieScene->AddPossessable( TEXT( "OldName" ), AActor::StaticClass() );
    FTestSequences::AddSection( InnerBoard, Shot, 0, 48 );
    const UMovieSceneSubSection* InnerBoardSection = FTestSequences::AddSection( RootBoard, InnerBoard, 0, 48 );
    if( !TestNotNull( TEXT( "The section of the inner board is created" ), InnerBoardSection ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( RootBoard );

    BoardSequenceTools::RenameBinding( TestSequencer.Sequencer.Get(), *InnerBoardSection, Binding, TEXT( "NewName" ) );

    const FMovieScenePossessable* Possessable = InnerBoardMovieScene->FindPossessable( Binding );
    if( TestNotNull( TEXT( "The binding of the inner board is still there" ), Possessable ) )
    {
        TestEqual( TEXT( "The binding of a board played by the section keeps its name: only the bindings of a shot are renamed" ), Possessable->GetName(), FString( TEXT( "OldName" ) ) );
    }

    return true;
}

//---
// ShotSequenceTools::GuessActorToSelect, AddSelectedActorToHistory (and their board variants)
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonGuessWithoutHistoryIsFirstAnimationByNameTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GuessActorToSelectWithoutHistoryIsTheFirstAnimationInNameOrder", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonGuessWithoutHistoryIsFirstAnimationByNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreShotWithAnimations Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreShotWithAnimations::GetNotCreatedMessage() );
        return false;
    }

    const AActor* GuessedActor = ShotSequenceTools::GuessActorToSelect( Fixture.TestSequencer.Sequencer.Get(), FrameToTick( 0 ) );

    TestTrue( TEXT( "Without any selected actor in the history, the actor to select is the animation \"Animation A\", created after \"Animation B\"" ), GuessedActor == Fixture.AnimationA );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonGuessIsTheAnimationSelectedLastTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GuessActorToSelectIsTheAnimationSelectedLast", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonGuessIsTheAnimationSelectedLastTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreShotWithAnimations Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreShotWithAnimations::GetNotCreatedMessage() );
        return false;
    }
    ISequencer* Sequencer = Fixture.TestSequencer.Sequencer.Get();
    ShotSequenceTools::AddSelectedActorToHistory( Sequencer, Fixture.AnimationA );
    ShotSequenceTools::AddSelectedActorToHistory( Sequencer, Fixture.AnimationB );

    const AActor* GuessedActor = ShotSequenceTools::GuessActorToSelect( Sequencer, FrameToTick( 0 ) );

    TestTrue( TEXT( "The actor to select is \"Animation B\", selected after \"Animation A\"" ), GuessedActor == Fixture.AnimationB );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonGuessIsTheCameraSelectedLastTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GuessActorToSelectIsTheCameraWhenTheCameraIsSelectedLast", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonGuessIsTheCameraSelectedLastTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreShotWithAnimations Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreShotWithAnimations::GetNotCreatedMessage() );
        return false;
    }
    ISequencer* Sequencer = Fixture.TestSequencer.Sequencer.Get();
    ShotSequenceTools::AddSelectedActorToHistory( Sequencer, Fixture.AnimationB );
    ShotSequenceTools::AddSelectedActorToHistory( Sequencer, Fixture.Camera );

    const AActor* GuessedActor = ShotSequenceTools::GuessActorToSelect( Sequencer, FrameToTick( 0 ) );

    TestTrue( TEXT( "The actor to select is the camera of the shot, selected after an animation" ), GuessedActor == Fixture.Camera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonGuessIsTheAnimationSelectedAfterTheCameraTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GuessActorToSelectIsTheAnimationSelectedAfterTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonGuessIsTheAnimationSelectedAfterTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreShotWithAnimations Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreShotWithAnimations::GetNotCreatedMessage() );
        return false;
    }
    ISequencer* Sequencer = Fixture.TestSequencer.Sequencer.Get();
    ShotSequenceTools::AddSelectedActorToHistory( Sequencer, Fixture.Camera );
    ShotSequenceTools::AddSelectedActorToHistory( Sequencer, Fixture.AnimationB );

    const AActor* GuessedActor = ShotSequenceTools::GuessActorToSelect( Sequencer, FrameToTick( 0 ) );

    TestTrue( TEXT( "The actor to select is \"Animation B\", selected after the camera" ), GuessedActor == Fixture.AnimationB );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonGuessInShotWithoutAnimationIsNullTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GuessActorToSelectIsNullInAShotWithoutAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonGuessInShotWithoutAnimationIsNullTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreSelectionHistory SelectionHistory;
    FTestSequences Sequences;
    UShotSequence* Shot = CreateToolsCommonCoreShot( Sequences );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    TestNull( TEXT( "No actor is to select in a shot which has no animation, without any selected actor in the history" ), ShotSequenceTools::GuessActorToSelect( TestSequencer.Sequencer.Get(), FrameToTick( 0 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonBoardGuessIsTheAnimationOfTheShotAtTheFrameTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GuessActorToSelectOfBoardIsTheAnimationOfTheShotAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonBoardGuessIsTheAnimationOfTheShotAtTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreBoardWithAnimation Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreBoardWithAnimation::GetNotCreatedMessage() );
        return false;
    }

    // Frame 10 is in the shot, which plays the frames 0 to 48 of the board
    const AActor* GuessedActor = BoardSequenceTools::GuessActorToSelect( Fixture.TestSequencer.Sequencer.Get(), FrameToTick( 10 ) );

    TestTrue( TEXT( "Without any selected actor in the history, the actor to select in a board is the animation of the shot played at the frame" ), GuessedActor == Fixture.Animation );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonBoardGuessIsTheCameraSelectedLastTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GuessActorToSelectOfBoardIsTheCameraOfTheShotWhenACameraIsSelectedLast", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonBoardGuessIsTheCameraSelectedLastTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreBoardWithAnimation Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreBoardWithAnimation::GetNotCreatedMessage() );
        return false;
    }
    ISequencer* Sequencer = Fixture.TestSequencer.Sequencer.Get();
    BoardSequenceTools::AddSelectedActorToHistory( Sequencer, Fixture.Camera );

    // Frame 10 is in the shot, which plays the frames 0 to 48 of the board
    const AActor* GuessedActor = BoardSequenceTools::GuessActorToSelect( Sequencer, FrameToTick( 10 ) );

    TestTrue( TEXT( "The actor to select in a board is the camera of the shot played at the frame, once a camera of the board is selected" ), GuessedActor == Fixture.Camera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonBoardGuessOutsideTheShotsIsNullTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GuessActorToSelectOfBoardIsNullWhenNoShotIsAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonBoardGuessOutsideTheShotsIsNullTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreBoardWithAnimation Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreBoardWithAnimation::GetNotCreatedMessage() );
        return false;
    }

    // Frame 100 is after the only shot, which plays the frames 0 to 48 of the board
    TestNull( TEXT( "No actor is to select in a board at a frame where no shot is played" ), BoardSequenceTools::GuessActorToSelect( Fixture.TestSequencer.Sequencer.Get(), FrameToTick( 100 ) ) );

    return true;
}

//---
// The history of the selected actors, read through the test access (ShotSequenceTools::FTest::GetSelectedHistory)
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonHistoryIgnoresANullActorTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddSelectedActorToHistoryIgnoresANullActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonHistoryIgnoresANullActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreSelectionHistory SelectionHistory;
    FTestSequences Sequences;
    UShotSequence* Shot = CreateToolsCommonCoreShot( Sequences );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    SelectionHistory.Reset();

    ShotSequenceTools::AddSelectedActorToHistory( TestSequencer.Sequencer.Get(), nullptr );

    TestEqual( TEXT( "The history emptied by the test is still empty once a null actor is added to it" ), ShotSequenceTools::FTest::GetSelectedHistory().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonHistoryIgnoresAnActorWithoutBindingTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddSelectedActorToHistoryIgnoresAnActorWithoutBindingInTheFocusedShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonHistoryIgnoresAnActorWithoutBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreSelectionHistory SelectionHistory;
    FTestSequences Sequences;
    UShotSequence* Shot = CreateToolsCommonCoreShot( Sequences );
    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The actor of the test is spawned" ), Actor ) )
    {
        return false;
    }
    FTestSpawningSequencer TestSequencer( Shot );
    SelectionHistory.Reset();

    ShotSequenceTools::AddSelectedActorToHistory( TestSequencer.Sequencer.Get(), Actor );

    TestEqual( TEXT( "The history emptied by the test is still empty once an actor which the focused shot does not bind is added to it" ), ShotSequenceTools::FTest::GetSelectedHistory().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonHistoryRecordsTheBindingOfTheActorTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddSelectedActorToHistoryRecordsTheBindingOfTheActorInTheFocusedShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonHistoryRecordsTheBindingOfTheActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreShotWithAnimations Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreShotWithAnimations::GetNotCreatedMessage() );
        return false;
    }

    ShotSequenceTools::AddSelectedActorToHistory( Fixture.TestSequencer.Sequencer.Get(), Fixture.AnimationB );

    const TArray<ShotSequenceTools::FTest::FBindingAndActorClass>& History = ShotSequenceTools::FTest::GetSelectedHistory();
    if( TestEqual( TEXT( "The history emptied by the test holds one entry once an actor of the focused shot is added to it" ), History.Num(), 1 ) )
    {
        TestTrue( TEXT( "The entry holds the binding of \"Animation B\" in the shot" ), History[0].Guid == Fixture.AnimationBBinding );
        TestTrue( TEXT( "The entry holds the id of the focused shot, which is the root sequence" ), History[0].SequenceId == MovieSceneSequenceID::Root );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonHistoryMovesAnActorSelectedAgainLastTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddSelectedActorToHistoryMovesLastTheEntryOfAnActorSelectedAgain", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonHistoryMovesAnActorSelectedAgainLastTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreShotWithAnimations Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreShotWithAnimations::GetNotCreatedMessage() );
        return false;
    }
    ISequencer* Sequencer = Fixture.TestSequencer.Sequencer.Get();
    ShotSequenceTools::AddSelectedActorToHistory( Sequencer, Fixture.AnimationA );
    ShotSequenceTools::AddSelectedActorToHistory( Sequencer, Fixture.AnimationB );

    ShotSequenceTools::AddSelectedActorToHistory( Sequencer, Fixture.AnimationA );

    const TArray<ShotSequenceTools::FTest::FBindingAndActorClass>& History = ShotSequenceTools::FTest::GetSelectedHistory();
    if( TestEqual( TEXT( "The history holds one entry for each one of the 2 actors selected, the first one selected twice" ), History.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first entry is the one of \"Animation B\"" ), History[0].Guid == Fixture.AnimationBBinding );
        TestTrue( TEXT( "The last entry is the one of \"Animation A\", selected again after \"Animation B\"" ), History[1].Guid == Fixture.AnimationABinding );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonBoardHistoryRecordsTheSequenceOfTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddSelectedActorToHistoryOfBoardRecordsTheSequenceOfTheSectionSpawningTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonBoardHistoryRecordsTheSequenceOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreBoardWithAnimation Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreBoardWithAnimation::GetNotCreatedMessage() );
        return false;
    }
    ISequencer* Sequencer = Fixture.TestSequencer.Sequencer.Get();

    BoardSequenceTools::AddSelectedActorToHistory( Sequencer, Fixture.Camera );

    const TArray<ShotSequenceTools::FTest::FBindingAndActorClass>& History = ShotSequenceTools::FTest::GetSelectedHistory();
    if( TestEqual( TEXT( "The history emptied by the test holds one entry once the camera of the only shot of the focused board is added to it" ), History.Num(), 1 ) )
    {
        TestTrue( TEXT( "The id of the sequence of the entry is the one of the shot played by the section of the board" ), Sequencer->FindSubSection( History[0].SequenceId ) == Fixture.ShotSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonGuessRecordsTheDefaultAnimationTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GuessActorToSelectWithoutHistoryRecordsTheGuessedAnimationInTheHistory", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonGuessRecordsTheDefaultAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreShotWithAnimations Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreShotWithAnimations::GetNotCreatedMessage() );
        return false;
    }

    ShotSequenceTools::GuessActorToSelect( Fixture.TestSequencer.Sequencer.Get(), FrameToTick( 0 ) );

    const TArray<ShotSequenceTools::FTest::FBindingAndActorClass>& History = ShotSequenceTools::FTest::GetSelectedHistory();
    if( TestEqual( TEXT( "The history emptied by the test holds one entry once an actor to select is guessed" ), History.Num(), 1 ) )
    {
        TestTrue( TEXT( "The entry is the one of \"Animation A\", the first animation in name order" ), History[0].Guid == Fixture.AnimationABinding );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonGuessRemovesTheInvalidEntriesTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GuessActorToSelectRemovesFromTheHistoryTheEntriesWithoutBindingOrSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonGuessRemovesTheInvalidEntriesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreShotWithAnimations Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreShotWithAnimations::GetNotCreatedMessage() );
        return false;
    }
    ISequencer* Sequencer = Fixture.TestSequencer.Sequencer.Get();
    TArray<ShotSequenceTools::FTest::FBindingAndActorClass>& History = ShotSequenceTools::FTest::GetSelectedHistory();
    // An entry whose binding is not valid, the entry of a selected animation, then an entry whose sequence is not valid
    History.Add( MakeToolsCommonCoreHistoryEntry( FGuid(), MovieSceneSequenceID::Root ) );
    ShotSequenceTools::AddSelectedActorToHistory( Sequencer, Fixture.AnimationB );
    History.Add( MakeToolsCommonCoreHistoryEntry( FGuid::NewGuid(), MovieSceneSequenceID::Invalid ) );
    if( History.Num() != 3 )
    {
        AddError( TEXT( "The history does not hold the 3 entries of the test: the test cannot run" ) );
        return false;
    }

    // The guessed actor is "Animation B", already in the history: guessing adds no entry
    ShotSequenceTools::GuessActorToSelect( Sequencer, FrameToTick( 0 ) );

    if( TestEqual( TEXT( "Only one of the 3 entries is left in the history once an actor to select is guessed" ), History.Num(), 1 ) )
    {
        TestTrue( TEXT( "The entry left is the one of \"Animation B\": the entry without binding and the entry without sequence are removed" ), History[0].Guid == Fixture.AnimationBBinding );
    }

    return true;
}

//---
// ShotSequenceTools::SortBindings
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonSortBindingsWithoutOrderSortsByNameTest, "Odyssey.Epos.TracksEditor.ToolsCommon.SortBindingsWithoutSortingOrderSortsByName", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonSortBindingsWithoutOrderSortsByNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieScene* MovieScene = Shot->GetMovieScene();
    const FGuid BindingB = MovieScene->AddPossessable( TEXT( "B" ), AActor::StaticClass() );
    const FGuid BindingA = MovieScene->AddPossessable( TEXT( "A" ), AActor::StaticClass() );
    const FGuid BindingC = MovieScene->AddPossessable( TEXT( "C" ), AActor::StaticClass() );
    const TArray<FGuid> Bindings = { BindingB, BindingA, BindingC };

    TArray<FGuid> OrderedBindings;
    ShotSequenceTools::SortBindings( Bindings, MovieScene, &OrderedBindings );

    if( TestEqual( TEXT( "The 3 bindings given are the 3 bindings ordered" ), OrderedBindings.Num(), 3 ) )
    {
        TestTrue( TEXT( "The binding named \"A\" is the first one" ), OrderedBindings[0] == BindingA );
        TestTrue( TEXT( "The binding named \"B\" is the second one" ), OrderedBindings[1] == BindingB );
        TestTrue( TEXT( "The binding named \"C\" is the third one" ), OrderedBindings[2] == BindingC );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonSortBindingsFollowsTheSortingOrdersTest, "Odyssey.Epos.TracksEditor.ToolsCommon.SortBindingsFollowsTheSortingOrdersOfTheBindings", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonSortBindingsFollowsTheSortingOrdersTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieScene* MovieScene = Shot->GetMovieScene();
    const FGuid BindingA = MovieScene->AddPossessable( TEXT( "A" ), AActor::StaticClass() );
    const FGuid BindingB = MovieScene->AddPossessable( TEXT( "B" ), AActor::StaticClass() );
    // Like bindings reordered by the user in the Sequencer: "B" is put above "A"
    MovieScene->FindBinding( BindingA )->SetSortingOrder( 2 );
    MovieScene->FindBinding( BindingB )->SetSortingOrder( 1 );
    const TArray<FGuid> Bindings = { BindingA, BindingB };

    TArray<FGuid> OrderedBindings;
    ShotSequenceTools::SortBindings( Bindings, MovieScene, &OrderedBindings );

    if( TestEqual( TEXT( "The 2 bindings given are the 2 bindings ordered" ), OrderedBindings.Num(), 2 ) )
    {
        TestTrue( TEXT( "The binding \"B\", of sorting order 1, is the first one" ), OrderedBindings[0] == BindingB );
        TestTrue( TEXT( "The binding \"A\", of sorting order 2, is the second one" ), OrderedBindings[1] == BindingA );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonSortBindingsWithOneOrderSortsByNameTest, "Odyssey.Epos.TracksEditor.ToolsCommon.SortBindingsSortsByNameWhenOneOfTheBindingsHasNoSortingOrder", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonSortBindingsWithOneOrderSortsByNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieScene* MovieScene = Shot->GetMovieScene();
    const FGuid BindingA = MovieScene->AddPossessable( TEXT( "A" ), AActor::StaticClass() );
    const FGuid BindingB = MovieScene->AddPossessable( TEXT( "B" ), AActor::StaticClass() );
    // "B" keeps the sorting order of a binding never reordered (-1), lower than the one of "A"
    MovieScene->FindBinding( BindingA )->SetSortingOrder( 5 );
    const TArray<FGuid> Bindings = { BindingB, BindingA };

    TArray<FGuid> OrderedBindings;
    ShotSequenceTools::SortBindings( Bindings, MovieScene, &OrderedBindings );

    if( TestEqual( TEXT( "The 2 bindings given are the 2 bindings ordered" ), OrderedBindings.Num(), 2 ) )
    {
        TestTrue( TEXT( "The binding named \"A\" is the first one, whatever its sorting order" ), OrderedBindings[0] == BindingA );
        TestTrue( TEXT( "The binding named \"B\", which has no sorting order, is the second one" ), OrderedBindings[1] == BindingB );
    }

    return true;
}

//---
// ShotSequenceTools::CanMoveAndScaleActor
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonCanMoveAndScaleActorTiltedTest, "Odyssey.Epos.TracksEditor.ToolsCommon.CanMoveAndScaleActorIsFalseForAnActorTiltedByHalfADegree", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonCanMoveAndScaleActorTiltedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    // The camera looks along the X axis
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !Camera || !Actor )
    {
        AddError( TEXT( "The camera or the actor of the test is not spawned: the test cannot run" ) );
        return false;
    }
    Actor->SetMobility( EComponentMobility::Movable );
    // On the axis of the camera, 100 units in front of it; with a pitch of -90 degrees the up vector of the actor would be along this axis:
    // it is 0.5 degree away from it, more than the 0.1 degree accepted
    Actor->SetActorLocationAndRotation( FVector( 110., 20., 30. ), FRotator( -89.5, 0., 0. ) );

    TestFalse( TEXT( "An actor on the axis of the camera whose up vector is 0.5 degree away from this axis cannot be moved and scaled" ), ShotSequenceTools::CanMoveAndScaleActor( Actor, Camera ) );

    return true;
}

//---
// ShotSequenceTools::MoveAndScaleActor and FitActorToCameraView, with a Sequencer: the channels of the transform section of the actor
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonMoveAndScaleActorStoresTheLocationTest, "Odyssey.Epos.TracksEditor.ToolsCommon.MoveAndScaleActorStoresTheNewLocationInTheTransformSectionOfTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonMoveAndScaleActorStoresTheLocationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreBoundActor Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreBoundActor::GetNotBuiltMessage() );
        return false;
    }

    ShotSequenceTools::MoveAndScaleActor( Fixture.Actor, Fixture.Camera, 250.f, EScaleActor::kNo, Fixture.TestSequencer->Sequencer );

    TestEqual( TEXT( "The default location of the transform section is the location of the actor in the world, 250 units in front of the camera located at (10, 20, 30)" ), GetToolsCommonCoreChannelDefaults( Fixture.TransformSection, 0 ), FVector( 260., 20., 30. ), 0.01f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonMoveAndScaleActorStoresTheRelativeLocationTest, "Odyssey.Epos.TracksEditor.ToolsCommon.MoveAndScaleActorStoresTheLocationRelativeToTheCameraForAnActorAttachedToIt", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonMoveAndScaleActorStoresTheRelativeLocationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreBoundActor Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreBoundActor::GetNotBuiltMessage() );
        return false;
    }
    if( !Fixture.Actor->AttachToActor( Fixture.Camera, FAttachmentTransformRules::KeepWorldTransform ) )
    {
        AddError( TEXT( "The actor is not attached to the camera: the test cannot run" ) );
        return false;
    }

    ShotSequenceTools::MoveAndScaleActor( Fixture.Actor, Fixture.Camera, 250.f, EScaleActor::kNo, Fixture.TestSequencer->Sequencer );

    TestEqual( TEXT( "The default location of the transform section of an actor attached to the camera is its location seen from the camera: 250 units in front of it" ), GetToolsCommonCoreChannelDefaults( Fixture.TransformSection, 0 ), FVector( 250., 0., 0. ), 0.01f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonMoveAndScaleActorStoresTheScaleTest, "Odyssey.Epos.TracksEditor.ToolsCommon.MoveAndScaleActorWithRelativeScaleStoresTheNewScaleInTheTransformSectionOfTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonMoveAndScaleActorStoresTheScaleTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreBoundActor Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreBoundActor::GetNotBuiltMessage() );
        return false;
    }

    ShotSequenceTools::MoveAndScaleActor( Fixture.Actor, Fixture.Camera, 250.f, EScaleActor::kRelativeScale, Fixture.TestSequencer->Sequencer );

    // From 100 to 250 units, the view of the camera is 2.5 times wider and higher
    TestEqual( TEXT( "The default scale of the transform section is the scale (2, 3, 4) of the actor multiplied by 2.5 in width and in height" ), GetToolsCommonCoreChannelDefaults( Fixture.TransformSection, 6 ), FVector( 5., 7.5, 4. ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonMoveAndScaleActorWithoutScaleKeepsTheScaleChannelsTest, "Odyssey.Epos.TracksEditor.ToolsCommon.MoveAndScaleActorWithoutScaleKeepsTheScaleOfTheTransformSectionOfTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonMoveAndScaleActorWithoutScaleKeepsTheScaleChannelsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreBoundActor Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreBoundActor::GetNotBuiltMessage() );
        return false;
    }

    ShotSequenceTools::MoveAndScaleActor( Fixture.Actor, Fixture.Camera, 250.f, EScaleActor::kNo, Fixture.TestSequencer->Sequencer );

    TestEqual( TEXT( "The default scale (1, 1, 1) of the transform section is kept when the actor, of scale (2, 3, 4), is moved without scale" ), GetToolsCommonCoreChannelDefaults( Fixture.TransformSection, 6 ), FVector( 1., 1., 1. ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonMoveAndScaleActorKeepsTheRotationChannelsTest, "Odyssey.Epos.TracksEditor.ToolsCommon.MoveAndScaleActorKeepsTheRotationOfTheTransformSectionOfTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonMoveAndScaleActorKeepsTheRotationChannelsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreBoundActor Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreBoundActor::GetNotBuiltMessage() );
        return false;
    }

    ShotSequenceTools::MoveAndScaleActor( Fixture.Actor, Fixture.Camera, 250.f, EScaleActor::kRelativeScale, Fixture.TestSequencer->Sequencer );

    TestEqual( TEXT( "The default rotation (0, 0, 0) of the transform section is kept when the actor, of pitch -90, is moved and scaled" ), GetToolsCommonCoreChannelDefaults( Fixture.TransformSection, 3 ), FVector( 0., 0., 0. ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonFitActorToCameraViewStoresTheScaleTest, "Odyssey.Epos.TracksEditor.ToolsCommon.FitActorToCameraViewStoresTheNewScaleInTheTransformSectionOfTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonFitActorToCameraViewStoresTheScaleTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreBoundActor Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreBoundActor::GetNotBuiltMessage() );
        return false;
    }

    ShotSequenceTools::FitActorToCameraView( Fixture.Actor, Fixture.Camera, Fixture.TestSequencer->Sequencer );

    // Field of view of 90 degrees and aspect ratio of 1.5: at 100 units, the view is 2 * 100 wide and 200 / 1.5 high
    TestEqual( TEXT( "The default scale of the transform section is the size of the view of the camera at the 100 units of the actor" ), GetToolsCommonCoreChannelDefaults( Fixture.TransformSection, 6 ), FVector( 200., 133.3333, 1. ), 0.01f );

    return true;
}

//---
// ShotSequenceTools::cTemporarySwitchInner
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonTemporarySwitchInnerFocusesTheInnerSequenceTest, "Odyssey.Epos.TracksEditor.ToolsCommon.TemporarySwitchInnerFocusesTheInnerSequenceDuringItsScope", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonTemporarySwitchInnerFocusesTheInnerSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The Epos customizations of the Sequencer clean the history of the selected actors when the time changes: it is given back at the end
    FTestToolsCommonCoreSelectionHistory SelectionHistory;
    FTestBoardHierarchy Fixture;
    if( !IsToolsCommonCoreHierarchyFound( Fixture ) )
    {
        AddError( ToolsCommonCoreHierarchyNotBuiltMessage );
        return false;
    }
    ISequencer* Sequencer = Fixture.GetSequencer();

    const UMovieSceneSequence* SequenceFocusedInScope = nullptr;
    {
        const ShotSequenceTools::FTest::FTemporarySwitchInner SwitchInner( *Sequencer, Fixture.GetNestedBoardID() );
        SequenceFocusedInScope = Sequencer->GetFocusedMovieSceneSequence();
    }

    TestTrue( TEXT( "The inner board is the focused sequence during the scope of a switch to it from the root board" ), SequenceFocusedInScope == Fixture.NestedBoard );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonTemporarySwitchInnerGivesTheRootFocusBackTest, "Odyssey.Epos.TracksEditor.ToolsCommon.TemporarySwitchInnerGivesTheFocusBackToTheRootSequenceAtTheEndOfItsScope", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonTemporarySwitchInnerGivesTheRootFocusBackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The Epos customizations of the Sequencer clean the history of the selected actors when the time changes: it is given back at the end
    FTestToolsCommonCoreSelectionHistory SelectionHistory;
    FTestBoardHierarchy Fixture;
    if( !IsToolsCommonCoreHierarchyFound( Fixture ) )
    {
        AddError( ToolsCommonCoreHierarchyNotBuiltMessage );
        return false;
    }
    ISequencer* Sequencer = Fixture.GetSequencer();

    const UMovieSceneSequence* SequenceFocusedInScope = nullptr;
    {
        const ShotSequenceTools::FTest::FTemporarySwitchInner SwitchInner( *Sequencer, Fixture.GetNestedBoardID() );
        SequenceFocusedInScope = Sequencer->GetFocusedMovieSceneSequence();
    }
    if( SequenceFocusedInScope != Fixture.NestedBoard )
    {
        AddError( TEXT( "The inner board is not focused during the scope of the switch: the test cannot run" ) );
        return false;
    }

    TestTrue( TEXT( "The root board, focused before the switch to the inner board, is the focused sequence again after the scope of the switch" ), Sequencer->GetFocusedMovieSceneSequence() == Fixture.RootBoard );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonTemporarySwitchInnerGivesTheInnerBoardFocusBackTest, "Odyssey.Epos.TracksEditor.ToolsCommon.TemporarySwitchInnerGivesTheFocusBackToAnInnerBoardAtTheEndOfItsScope", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonTemporarySwitchInnerGivesTheInnerBoardFocusBackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The Epos customizations of the Sequencer clean the history of the selected actors when the time changes: it is given back at the end
    FTestToolsCommonCoreSelectionHistory SelectionHistory;
    FTestBoardHierarchy Fixture;
    if( !IsToolsCommonCoreHierarchyFound( Fixture ) )
    {
        AddError( ToolsCommonCoreHierarchyNotBuiltMessage );
        return false;
    }
    ISequencer* Sequencer = Fixture.GetSequencer();
    // Like a double click on the section of the root board playing the inner board
    Sequencer->FocusSequenceInstance( *Fixture.NestedBoardSection );
    Sequencer->ForceEvaluate();
    if( Sequencer->GetFocusedMovieSceneSequence() != Fixture.NestedBoard )
    {
        AddError( TEXT( "The inner board is not the focused sequence once its section is focused: the test cannot run" ) );
        return false;
    }

    const UMovieSceneSequence* SequenceFocusedInScope = nullptr;
    {
        const ShotSequenceTools::FTest::FTemporarySwitchInner SwitchInner( *Sequencer, Fixture.GetNestedShotID() );
        SequenceFocusedInScope = Sequencer->GetFocusedMovieSceneSequence();
    }
    if( SequenceFocusedInScope != Fixture.NestedShot )
    {
        AddError( TEXT( "The shot of the inner board is not focused during the scope of the switch: the test cannot run" ) );
        return false;
    }

    TestTrue( TEXT( "The inner board, focused before the switch to its shot, is the focused sequence again after the scope of the switch" ), Sequencer->GetFocusedMovieSceneSequence() == Fixture.NestedBoard );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonTemporarySwitchInnerToTheFocusedSequenceTest, "Odyssey.Epos.TracksEditor.ToolsCommon.TemporarySwitchInnerToTheFocusedRootSequenceKeepsItFocused", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonTemporarySwitchInnerToTheFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The Epos customizations of the Sequencer clean the history of the selected actors when the time changes: it is given back at the end
    FTestToolsCommonCoreSelectionHistory SelectionHistory;
    FTestBoardHierarchy Fixture;
    if( !IsToolsCommonCoreHierarchyFound( Fixture ) )
    {
        AddError( ToolsCommonCoreHierarchyNotBuiltMessage );
        return false;
    }
    ISequencer* Sequencer = Fixture.GetSequencer();

    // The root sequence is played by no section: a switch to it has no section to focus
    const UMovieSceneSequence* SequenceFocusedInScope = nullptr;
    {
        const ShotSequenceTools::FTest::FTemporarySwitchInner SwitchInner( *Sequencer, MovieSceneSequenceID::Root );
        SequenceFocusedInScope = Sequencer->GetFocusedMovieSceneSequence();
    }

    TestTrue( TEXT( "The root board stays the focused sequence during the scope of a switch to the root sequence, already focused" ), SequenceFocusedInScope == Fixture.RootBoard );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonTemporarySwitchInnerGivesTheGlobalTimeBackTest, "Odyssey.Epos.TracksEditor.ToolsCommon.TemporarySwitchInnerGivesTheGlobalTimeBackAtTheEndOfItsScope", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonTemporarySwitchInnerGivesTheGlobalTimeBackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The Epos customizations of the Sequencer clean the history of the selected actors when the time changes: it is given back at the end
    FTestToolsCommonCoreSelectionHistory SelectionHistory;
    FTestBoardHierarchy Fixture;
    if( !IsToolsCommonCoreHierarchyFound( Fixture ) )
    {
        AddError( ToolsCommonCoreHierarchyNotBuiltMessage );
        return false;
    }
    ISequencer* Sequencer = Fixture.GetSequencer();
    // The root board is focused: its frame 10 is the global time
    Sequencer->SetLocalTime( FFrameTime( FrameToTick( 10 ) ) );
    Sequencer->ForceEvaluate();

    FFrameNumber GlobalTimeInScope;
    {
        const ShotSequenceTools::FTest::FTemporarySwitchInner SwitchInner( *Sequencer, Fixture.GetNestedBoardID() );
        // Like a tool moving the time while the inner sequence is focused; the frame 20 is inside the section playing the inner board, [0, 24)
        Sequencer->SetGlobalTime( FFrameTime( FrameToTick( 20 ) ) );
        GlobalTimeInScope = Sequencer->GetGlobalTime().Time.GetFrame();
    }
    if( GlobalTimeInScope != FrameToTick( 20 ) )
    {
        AddError( TEXT( "The global time is not moved to the frame 20 during the scope of the switch: the test cannot run" ) );
        return false;
    }

    TestEqual( TEXT( "The global time, on the frame 10 before the switch and moved to the frame 20 during its scope, is on the frame 10 again after the scope (1000 ticks per frame)" ), Sequencer->GetGlobalTime().Time.GetFrame().Value, 10000 );

    return true;
}

//---
// UnwindChannel and UnwindRotator of EposSequenceTools.cpp
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonUnwindChannelBringsAValueDownTest, "Odyssey.Epos.TracksEditor.ToolsCommon.UnwindChannelBringsDownByATurnAnAngleMoreThanHalfATurnAboveThePreviousOne", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonUnwindChannelBringsAValueDownTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    TestEqual( TEXT( "The angle 350, 340 degrees above the previous angle 10, is unwound to -10" ), CallUnwindChannel( 10.f, 350.f ), -10.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonUnwindChannelBringsAValueUpTest, "Odyssey.Epos.TracksEditor.ToolsCommon.UnwindChannelBringsUpByATurnAnAngleMoreThanHalfATurnBelowThePreviousOne", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonUnwindChannelBringsAValueUpTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    TestEqual( TEXT( "The angle -170, 340 degrees below the previous angle 170, is unwound to 190" ), CallUnwindChannel( 170.f, -170.f ), 190.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonUnwindChannelKeepsAValueHalfATurnAwayTest, "Odyssey.Epos.TracksEditor.ToolsCommon.UnwindChannelKeepsAnAngleHalfATurnAwayFromThePreviousOne", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonUnwindChannelKeepsAValueHalfATurnAwayTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    TestEqual( TEXT( "The angle 180, exactly half a turn above the previous angle 0, is kept" ), CallUnwindChannel( 0.f, 180.f ), 180.f );
    TestEqual( TEXT( "The angle -180, exactly half a turn below the previous angle 0, is kept" ), CallUnwindChannel( 0.f, -180.f ), -180.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonUnwindChannelRemovesSeveralTurnsTest, "Odyssey.Epos.TracksEditor.ToolsCommon.UnwindChannelRemovesEveryTurnBetweenAnAngleAndThePreviousOne", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonUnwindChannelRemovesSeveralTurnsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    TestEqual( TEXT( "The angle 725, two turns and 5 degrees above the previous angle 0, is unwound to 5" ), CallUnwindChannel( 0.f, 725.f ), 5.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonUnwindRotatorUnwindsEachAxisTest, "Odyssey.Epos.TracksEditor.ToolsCommon.UnwindRotatorUnwindsEachAxisFromThePreviousAngleOfTheSameAxis", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonUnwindRotatorUnwindsEachAxisTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // Pitch, yaw, roll
    const FRotator PreviousRotator( 10., 170., -170. );
    const FRotator NewRotator( 350., -170., 170. );

    const FRotator UnwoundRotator = CallUnwindRotator( PreviousRotator, NewRotator );

    // Each axis is compared alone: two rotators a turn apart on an axis are equal for FRotator
    TestEqual( TEXT( "The pitch 350, after the pitch 10, is unwound to -10" ), UnwoundRotator.Pitch, -10. );
    TestEqual( TEXT( "The yaw -170, after the yaw 170, is unwound to 190" ), UnwoundRotator.Yaw, 190. );
    TestEqual( TEXT( "The roll 170, after the roll -170, is unwound to -190" ), UnwoundRotator.Roll, -190. );

    return true;
}

//---
// ShotSequenceTools::GetTransformKeys: the channels the generated keys ask to key, and their values
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonGetTransformKeysKeysTheChangedChannelTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GetTransformKeysKeysOnlyTheChannelChangedSinceThePreviousTransformWhenTheSequencerKeysTheChangedChannels", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonGetTransformKeysKeysTheChangedChannelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture( EKeyGroupMode::KeyChanged );
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    const TOptional<FTransformData> PreviousTransform( FTransformData( FVector( 1., 2., 3. ), FRotator::ZeroRotator, FVector::OneVector ) );
    // Only the location X differs
    const FTransformData NewTransform( FVector( 5., 2., 3. ), FRotator::ZeroRotator, FVector::OneVector );

    FGeneratedTrackKeys GeneratedKeys;
    ShotSequenceTools::FTest::GetTransformKeys( Fixture.GetSequencer(), PreviousTransform, NewTransform, EMovieSceneTransformChannel::AllTransform, nullptr, Fixture.TransformSection, GeneratedKeys );

    AddToolsCommonCoreGeneratedKeys( Fixture.TransformSection, GeneratedKeys );
    TestEqual( TEXT( "Only the location X, the only channel changed since the previous transform, is keyed" ), GetToolsCommonCoreKeyCounts( Fixture.TransformSection ), FString( TEXT( "100000000" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonGetTransformKeysKeysTheGroupOfTheChangedChannelTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GetTransformKeysKeysTheGroupOfTheChannelChangedSinceThePreviousTransformWhenTheSequencerKeysByGroup", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonGetTransformKeysKeysTheGroupOfTheChangedChannelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture( EKeyGroupMode::KeyGroup );
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    const TOptional<FTransformData> PreviousTransform( FTransformData( FVector( 1., 2., 3. ), FRotator::ZeroRotator, FVector::OneVector ) );
    // Only the location X differs
    const FTransformData NewTransform( FVector( 5., 2., 3. ), FRotator::ZeroRotator, FVector::OneVector );

    FGeneratedTrackKeys GeneratedKeys;
    ShotSequenceTools::FTest::GetTransformKeys( Fixture.GetSequencer(), PreviousTransform, NewTransform, EMovieSceneTransformChannel::AllTransform, nullptr, Fixture.TransformSection, GeneratedKeys );

    AddToolsCommonCoreGeneratedKeys( Fixture.TransformSection, GeneratedKeys );
    TestEqual( TEXT( "The 3 channels of the location are keyed when only the location X is changed since the previous transform; the rotation and the scale are not" ), GetToolsCommonCoreKeyCounts( Fixture.TransformSection ), FString( TEXT( "111000000" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonGetTransformKeysKeysEveryChannelTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GetTransformKeysKeysEveryChannelWhenTheSequencerKeysAllTheChannels", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonGetTransformKeysKeysEveryChannelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture( EKeyGroupMode::KeyAll );
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    // The new transform is the previous one, and only the location X is asked
    const FTransformData NewTransform( FVector( 1., 2., 3. ), FRotator::ZeroRotator, FVector::OneVector );
    const TOptional<FTransformData> PreviousTransform( NewTransform );

    FGeneratedTrackKeys GeneratedKeys;
    ShotSequenceTools::FTest::GetTransformKeys( Fixture.GetSequencer(), PreviousTransform, NewTransform, EMovieSceneTransformChannel::TranslationX, nullptr, Fixture.TransformSection, GeneratedKeys );

    AddToolsCommonCoreGeneratedKeys( Fixture.TransformSection, GeneratedKeys );
    TestEqual( TEXT( "The 9 channels are keyed, whatever the channel asked and the previous transform" ), GetToolsCommonCoreKeyCounts( Fixture.TransformSection ), FString( TEXT( "111111111" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonGetTransformKeysWithoutPreviousTransformKeysTheAskedChannelsTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GetTransformKeysWithoutPreviousTransformKeysEachChannelAsked", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonGetTransformKeysWithoutPreviousTransformKeysTheAskedChannelsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture( EKeyGroupMode::KeyChanged );
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    const FTransformData NewTransform( FVector( 1., 2., 3. ), FRotator::ZeroRotator, FVector::OneVector );

    FGeneratedTrackKeys GeneratedKeys;
    ShotSequenceTools::FTest::GetTransformKeys( Fixture.GetSequencer(), TOptional<FTransformData>(), NewTransform, EMovieSceneTransformChannel::TranslationY | EMovieSceneTransformChannel::ScaleZ, nullptr, Fixture.TransformSection, GeneratedKeys );

    AddToolsCommonCoreGeneratedKeys( Fixture.TransformSection, GeneratedKeys );
    TestEqual( TEXT( "The location Y and the scale Z, the 2 channels asked, are the only ones keyed" ), GetToolsCommonCoreKeyCounts( Fixture.TransformSection ), FString( TEXT( "010000001" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonGetTransformKeysNeverKeysAMaskedChannelTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GetTransformKeysNeverKeysAChannelDisabledInTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonGetTransformKeysNeverKeysAMaskedChannelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture( EKeyGroupMode::KeyAll );
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    // Only the location and the scale X are enabled in the section
    Fixture.TransformSection->SetMask( EMovieSceneTransformChannel::Translation | EMovieSceneTransformChannel::ScaleX );
    const FTransformData NewTransform( FVector( 1., 2., 3. ), FRotator::ZeroRotator, FVector::OneVector );

    FGeneratedTrackKeys GeneratedKeys;
    ShotSequenceTools::FTest::GetTransformKeys( Fixture.GetSequencer(), TOptional<FTransformData>(), NewTransform, EMovieSceneTransformChannel::AllTransform, nullptr, Fixture.TransformSection, GeneratedKeys );

    AddToolsCommonCoreGeneratedKeys( Fixture.TransformSection, GeneratedKeys );
    TestEqual( TEXT( "The location and the scale X, the only channels enabled in the section, are the only ones keyed by a Sequencer keying all the channels" ), GetToolsCommonCoreKeyCounts( Fixture.TransformSection ), FString( TEXT( "111000100" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonGetTransformKeysUnwindsTheRotationTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GetTransformKeysUnwindsTheRotationFromThePreviousTransform", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonGetTransformKeysUnwindsTheRotationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture( EKeyGroupMode::KeyChanged );
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    // Pitch, yaw, roll: the yaw goes from 170 to -170, 20 degrees further through the half turn
    const TOptional<FTransformData> PreviousTransform( FTransformData( FVector::ZeroVector, FRotator( 0., 170., 0. ), FVector::OneVector ) );
    const FTransformData NewTransform( FVector::ZeroVector, FRotator( 0., -170., 0. ), FVector::OneVector );

    FGeneratedTrackKeys GeneratedKeys;
    ShotSequenceTools::FTest::GetTransformKeys( Fixture.GetSequencer(), PreviousTransform, NewTransform, EMovieSceneTransformChannel::AllTransform, nullptr, Fixture.TransformSection, GeneratedKeys );

    AddToolsCommonCoreGeneratedKeys( Fixture.TransformSection, GeneratedKeys );
    FFrameNumber YawKeyTime;
    double YawKeyValue = 0.;
    // The yaw is the channel 5
    if( TestTrue( TEXT( "The yaw, changed since the previous transform, is keyed" ), GetToolsCommonCoreOnlyKey( Fixture.TransformSection, 5, YawKeyTime, YawKeyValue ) ) )
    {
        TestEqual( TEXT( "The key of the yaw -170, after the yaw 170, has the value 190: the shortest way from the previous yaw" ), YawKeyValue, 190. );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonGetTransformKeysIgnoresAFullTurnTest, "Odyssey.Epos.TracksEditor.ToolsCommon.GetTransformKeysDoesNotKeyARotationOneTurnAwayFromThePreviousTransform", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonGetTransformKeysIgnoresAFullTurnTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture( EKeyGroupMode::KeyChanged );
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    // Pitch, yaw, roll: the yaw 370 is the yaw 10 after one more turn
    const TOptional<FTransformData> PreviousTransform( FTransformData( FVector::ZeroVector, FRotator( 0., 10., 0. ), FVector::OneVector ) );
    const FTransformData NewTransform( FVector::ZeroVector, FRotator( 0., 370., 0. ), FVector::OneVector );

    FGeneratedTrackKeys GeneratedKeys;
    ShotSequenceTools::FTest::GetTransformKeys( Fixture.GetSequencer(), PreviousTransform, NewTransform, EMovieSceneTransformChannel::AllTransform, nullptr, Fixture.TransformSection, GeneratedKeys );

    AddToolsCommonCoreGeneratedKeys( Fixture.TransformSection, GeneratedKeys );
    TestEqual( TEXT( "No channel is keyed when the only difference with the previous transform is a yaw one turn further" ), GetToolsCommonCoreKeyCounts( Fixture.TransformSection ), FString( TEXT( "000000000" ) ) );

    return true;
}

//---
// ShotSequenceTools::AddKeysToSection
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonAddKeysToSectionForcedKeyTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddKeysToSectionWithAForcedManualKeyAddsTheKeyAtTheTimeOnAChannelWithoutKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonAddKeysToSectionForcedKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    // A key of value 5 for the location X, the channel 0
    FGeneratedTrackKeys Keys;
    Keys.Add( FMovieSceneChannelValueSetter::Create<FMovieSceneDoubleChannel>( 0, 5., true ) );

    ShotSequenceTools::FTest::AddKeysToSection( Fixture.GetSequencer(), Fixture.TransformSection, FrameToTick( 10 ), Keys, ESequencerKeyMode::ManualKeyForced, EKeyFrameTrackEditorSetDefault::DoNotSetDefault );

    FFrameNumber KeyTime;
    double KeyValue = 0.;
    if( TestTrue( TEXT( "The location X, which had no key, has one key" ), GetToolsCommonCoreOnlyKey( Fixture.TransformSection, 0, KeyTime, KeyValue ) ) )
    {
        TestEqual( TEXT( "The key is on the frame 10 (1000 ticks per frame)" ), KeyTime.Value, 10000 );
        TestEqual( TEXT( "The key has the value 5" ), KeyValue, 5. );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonAddKeysToSectionReturnsTrueTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddKeysToSectionIsTrueWhenAKeyIsAdded", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonAddKeysToSectionReturnsTrueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    // One key which asks to be added, for the location X, before one which does not, for the location Y:
    // the result must be kept over the keys which follow the added one
    FGeneratedTrackKeys Keys;
    Keys.Add( FMovieSceneChannelValueSetter::Create<FMovieSceneDoubleChannel>( 0, 5., true ) );
    Keys.Add( FMovieSceneChannelValueSetter::Create<FMovieSceneDoubleChannel>( 1, 5., false ) );

    TestTrue( TEXT( "A key is said to be added when one of the 2 keys given is forced on its channel" ), ShotSequenceTools::FTest::AddKeysToSection( Fixture.GetSequencer(), Fixture.TransformSection, FrameToTick( 10 ), Keys, ESequencerKeyMode::ManualKeyForced, EKeyFrameTrackEditorSetDefault::DoNotSetDefault ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonAddKeysToSectionReturnsFalseTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddKeysToSectionIsFalseWhenNoKeyIsAdded", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonAddKeysToSectionReturnsFalseTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture;
    if( !Fixture.IsValid() )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    // A key which does not ask to be added
    FGeneratedTrackKeys Keys;
    Keys.Add( FMovieSceneChannelValueSetter::Create<FMovieSceneDoubleChannel>( 0, 5., false ) );

    TestFalse( TEXT( "No key is said to be added when the only key given does not ask to be added, even forced" ), ShotSequenceTools::FTest::AddKeysToSection( Fixture.GetSequencer(), Fixture.TransformSection, FrameToTick( 10 ), Keys, ESequencerKeyMode::ManualKeyForced, EKeyFrameTrackEditorSetDefault::DoNotSetDefault ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonAddKeysToSectionAutoKeyOnEmptyChannelTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddKeysToSectionWithAnAutoKeyAddsNoKeyOnAChannelWithoutKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonAddKeysToSectionAutoKeyOnEmptyChannelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture;
    if( !Fixture.IsValid() || Fixture.GetSequencer().GetAutoChangeMode() != EAutoChangeMode::AutoKey )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    FGeneratedTrackKeys Keys;
    Keys.Add( FMovieSceneChannelValueSetter::Create<FMovieSceneDoubleChannel>( 0, 5., true ) );

    ShotSequenceTools::FTest::AddKeysToSection( Fixture.GetSequencer(), Fixture.TransformSection, FrameToTick( 10 ), Keys, ESequencerKeyMode::AutoKey, EKeyFrameTrackEditorSetDefault::DoNotSetDefault );

    TestEqual( TEXT( "The location X, which had no key, still has none: a Sequencer which only auto keys starts no animation" ), GetToolsCommonCoreKeyCounts( Fixture.TransformSection ), FString( TEXT( "000000000" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonAddKeysToSectionAutoKeyAndTrackOnEmptyChannelTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddKeysToSectionWithAnAutoKeyAddsTheKeyOnAChannelWithoutKeyWhenTheSequencerAutoKeysAndAutoTracks", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonAddKeysToSectionAutoKeyAndTrackOnEmptyChannelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture;
    if( !Fixture.IsValid() || !FTestSpawningSequencer::SetSetting( TEXT( "AutoChangeMode" ), TEXT( "All" ) ) || Fixture.GetSequencer().GetAutoChangeMode() != EAutoChangeMode::All )
    {
        AddError( TEXT( "The transform section of the test is not created, or its Sequencer does not accept the auto change mode \"All\": the test cannot run" ) );
        return false;
    }
    FGeneratedTrackKeys Keys;
    Keys.Add( FMovieSceneChannelValueSetter::Create<FMovieSceneDoubleChannel>( 0, 5., true ) );

    ShotSequenceTools::FTest::AddKeysToSection( Fixture.GetSequencer(), Fixture.TransformSection, FrameToTick( 10 ), Keys, ESequencerKeyMode::AutoKey, EKeyFrameTrackEditorSetDefault::DoNotSetDefault );

    TestEqual( TEXT( "The location X, which had no key, has one key" ), GetToolsCommonCoreKeyCounts( Fixture.TransformSection ), FString( TEXT( "100000000" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonAddKeysToSectionAutoKeyOnKeyedChannelTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddKeysToSectionWithAnAutoKeyAddsTheKeyOnAChannelAlreadyKeyed", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonAddKeysToSectionAutoKeyOnKeyedChannelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture;
    if( !Fixture.IsValid() || Fixture.GetSequencer().GetAutoChangeMode() != EAutoChangeMode::AutoKey || !AddToolsCommonCoreLocationXKey( Fixture.TransformSection, 0, 1. ) )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    FGeneratedTrackKeys Keys;
    Keys.Add( FMovieSceneChannelValueSetter::Create<FMovieSceneDoubleChannel>( 0, 5., true ) );

    ShotSequenceTools::FTest::AddKeysToSection( Fixture.GetSequencer(), Fixture.TransformSection, FrameToTick( 10 ), Keys, ESequencerKeyMode::AutoKey, EKeyFrameTrackEditorSetDefault::DoNotSetDefault );

    TestEqual( TEXT( "The location X, which had a key on the frame 0, has 2 keys once a key is added on the frame 10 by a Sequencer which auto keys" ), GetToolsCommonCoreKeyCounts( Fixture.TransformSection ), FString( TEXT( "200000000" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonAddKeysToSectionAutoKeyWithoutAutoChangeTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddKeysToSectionWithAnAutoKeyAddsNoKeyWhenTheSequencerDoesNotAutoKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonAddKeysToSectionAutoKeyWithoutAutoChangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture;
    if( !Fixture.IsValid() || !FTestSpawningSequencer::SetSetting( TEXT( "AutoChangeMode" ), TEXT( "None" ) ) || Fixture.GetSequencer().GetAutoChangeMode() != EAutoChangeMode::None || !AddToolsCommonCoreLocationXKey( Fixture.TransformSection, 0, 1. ) )
    {
        AddError( TEXT( "The transform section of the test is not created, or its Sequencer does not accept the auto change mode \"None\": the test cannot run" ) );
        return false;
    }
    FGeneratedTrackKeys Keys;
    Keys.Add( FMovieSceneChannelValueSetter::Create<FMovieSceneDoubleChannel>( 0, 5., true ) );

    ShotSequenceTools::FTest::AddKeysToSection( Fixture.GetSequencer(), Fixture.TransformSection, FrameToTick( 10 ), Keys, ESequencerKeyMode::AutoKey, EKeyFrameTrackEditorSetDefault::DoNotSetDefault );

    TestEqual( TEXT( "The location X, which had a key on the frame 0, still has only this key: the Sequencer creates nothing when a value changes" ), GetToolsCommonCoreKeyCounts( Fixture.TransformSection ), FString( TEXT( "100000000" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonAddKeysToSectionManualKeyOfUnchangedValueTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddKeysToSectionWithAManualKeyAddsNoKeyForAnUnchangedValueWhenTheSequencerKeysTheChangedChannels", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonAddKeysToSectionManualKeyOfUnchangedValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture( EKeyGroupMode::KeyChanged );
    if( !Fixture.IsValid() || !AddToolsCommonCoreLocationXKey( Fixture.TransformSection, 0, 5. ) )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    // The value the location X already has on the frame 10: the one of its only key
    FGeneratedTrackKeys Keys;
    Keys.Add( FMovieSceneChannelValueSetter::Create<FMovieSceneDoubleChannel>( 0, 5., true ) );

    ShotSequenceTools::FTest::AddKeysToSection( Fixture.GetSequencer(), Fixture.TransformSection, FrameToTick( 10 ), Keys, ESequencerKeyMode::ManualKey, EKeyFrameTrackEditorSetDefault::DoNotSetDefault );

    TestEqual( TEXT( "The location X, whose only key has the value 5, still has only this key once a manual key of value 5 is asked on the frame 10" ), GetToolsCommonCoreKeyCounts( Fixture.TransformSection ), FString( TEXT( "100000000" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonAddKeysToSectionManualKeyOfUnchangedValueKeyAllTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddKeysToSectionWithAManualKeyAddsTheKeyOfAnUnchangedValueWhenTheSequencerKeysAllTheChannels", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonAddKeysToSectionManualKeyOfUnchangedValueKeyAllTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture( EKeyGroupMode::KeyAll );
    if( !Fixture.IsValid() || !AddToolsCommonCoreLocationXKey( Fixture.TransformSection, 0, 5. ) )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    // The value the location X already has on the frame 10: the one of its only key
    FGeneratedTrackKeys Keys;
    Keys.Add( FMovieSceneChannelValueSetter::Create<FMovieSceneDoubleChannel>( 0, 5., true ) );

    ShotSequenceTools::FTest::AddKeysToSection( Fixture.GetSequencer(), Fixture.TransformSection, FrameToTick( 10 ), Keys, ESequencerKeyMode::ManualKey, EKeyFrameTrackEditorSetDefault::DoNotSetDefault );

    TestEqual( TEXT( "The location X, whose only key has the value 5, has 2 keys once a manual key of value 5 is asked on the frame 10" ), GetToolsCommonCoreKeyCounts( Fixture.TransformSection ), FString( TEXT( "200000000" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonAddKeysToSectionSetsTheDefaultTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddKeysToSectionGivesTheValueAsDefaultToAChannelWithoutKeyWhenTheSequencerSetsTheTrackDefaults", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonAddKeysToSectionSetsTheDefaultTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture;
    if( !Fixture.IsValid() || !Fixture.GetSequencer().GetAutoSetTrackDefaults() )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    // A value for the location X, which does not ask for a key
    FGeneratedTrackKeys Keys;
    Keys.Add( FMovieSceneChannelValueSetter::Create<FMovieSceneDoubleChannel>( 0, 5., false ) );

    ShotSequenceTools::FTest::AddKeysToSection( Fixture.GetSequencer(), Fixture.TransformSection, FrameToTick( 10 ), Keys, ESequencerKeyMode::AutoKey, EKeyFrameTrackEditorSetDefault::SetDefault );

    TestEqual( TEXT( "The default location (0, 0, 0) of the section gets the value 5 for X" ), GetToolsCommonCoreChannelDefaults( Fixture.TransformSection, 0 ), FVector( 5., 0., 0. ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonAddKeysToSectionKeepsTheDefaultWithoutAutoSetTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddKeysToSectionKeepsTheDefaultOfTheChannelWhenTheSequencerDoesNotSetTheTrackDefaults", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonAddKeysToSectionKeepsTheDefaultWithoutAutoSetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture;
    if( !Fixture.IsValid() || !FTestSpawningSequencer::SetSetting( TEXT( "bAutoSetTrackDefaults" ), TEXT( "false" ) ) || Fixture.GetSequencer().GetAutoSetTrackDefaults() )
    {
        AddError( TEXT( "The transform section of the test is not created, or its Sequencer still sets the track defaults: the test cannot run" ) );
        return false;
    }
    // A value for the location X, which does not ask for a key
    FGeneratedTrackKeys Keys;
    Keys.Add( FMovieSceneChannelValueSetter::Create<FMovieSceneDoubleChannel>( 0, 5., false ) );

    ShotSequenceTools::FTest::AddKeysToSection( Fixture.GetSequencer(), Fixture.TransformSection, FrameToTick( 10 ), Keys, ESequencerKeyMode::AutoKey, EKeyFrameTrackEditorSetDefault::SetDefault );

    TestEqual( TEXT( "The default location (0, 0, 0) of the section is kept" ), GetToolsCommonCoreChannelDefaults( Fixture.TransformSection, 0 ), FVector( 0., 0., 0. ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonAddKeysToSectionKeepsTheDefaultWhenNotAskedTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddKeysToSectionKeepsTheDefaultOfTheChannelWhenNoDefaultIsAsked", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonAddKeysToSectionKeepsTheDefaultWhenNotAskedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture;
    if( !Fixture.IsValid() || !Fixture.GetSequencer().GetAutoSetTrackDefaults() )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    // A value for the location X, which does not ask for a key
    FGeneratedTrackKeys Keys;
    Keys.Add( FMovieSceneChannelValueSetter::Create<FMovieSceneDoubleChannel>( 0, 5., false ) );

    ShotSequenceTools::FTest::AddKeysToSection( Fixture.GetSequencer(), Fixture.TransformSection, FrameToTick( 10 ), Keys, ESequencerKeyMode::AutoKey, EKeyFrameTrackEditorSetDefault::DoNotSetDefault );

    TestEqual( TEXT( "The default location (0, 0, 0) of the section is kept by a Sequencer which sets the track defaults" ), GetToolsCommonCoreChannelDefaults( Fixture.TransformSection, 0 ), FVector( 0., 0., 0. ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonAddKeysToSectionSetsTheDefaultBeforeTheKeyTest, "Odyssey.Epos.TracksEditor.ToolsCommon.AddKeysToSectionGivesTheValueAsDefaultToTheChannelBeforeAddingItsFirstKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonAddKeysToSectionSetsTheDefaultBeforeTheKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonCoreTransformSection Fixture;
    if( !Fixture.IsValid() || !Fixture.GetSequencer().GetAutoSetTrackDefaults() )
    {
        AddError( FTestToolsCommonCoreTransformSection::GetNotBuiltMessage() );
        return false;
    }
    FGeneratedTrackKeys Keys;
    Keys.Add( FMovieSceneChannelValueSetter::Create<FMovieSceneDoubleChannel>( 0, 5., true ) );

    ShotSequenceTools::FTest::AddKeysToSection( Fixture.GetSequencer(), Fixture.TransformSection, FrameToTick( 10 ), Keys, ESequencerKeyMode::ManualKeyForced, EKeyFrameTrackEditorSetDefault::SetDefault );

    // A channel which has a key gets no default anymore: the default is given first
    TestEqual( TEXT( "The default location (0, 0, 0) of the section gets the value 5 for X, although the location X gets its first key in the same call" ), GetToolsCommonCoreChannelDefaults( Fixture.TransformSection, 0 ), FVector( 5., 0., 0. ), 0.001f );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
