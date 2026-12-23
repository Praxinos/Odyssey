// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "Channels/MovieSceneChannelHandle.h"
#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneFloatChannel.h"
#include "Containers/Array.h"
#include "Containers/ArrayView.h"
#include "Containers/UnrealString.h"
#include "Curves/KeyHandle.h"
#include "Delegates/IDelegateInstance.h"
#include "Evaluation/MovieSceneEvaluationTemplateInstance.h"
#include "Evaluation/MovieSceneSequenceHierarchy.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Materials/MaterialParameters.h"
#include "Math/Range.h"
#include "Math/UnrealMathUtility.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieScenePossessable.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneComponentMaterialParameterSection.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "Templates/UniquePtr.h"
#include "Tracks/MovieSceneMaterialTrack.h"
#include "UObject/NameTypes.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "ArrangeSectionsType.h"
#include "Board/BoardSequence.h"
#include "EposSequenceHelpers.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationActor.h"
#include "OdysseyAnimationComponent.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Tests of the opacity tools of BoardSequenceTools and ShotSequenceTools (Private/Tools/EposSequenceTools_Opacity.cpp):
// CanCreateOpacity, CreateOpacity, DeleteOpacity, SetOpacity.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-015: the creation of the material track of a binding without any resolved object (except in the test of the spawned animation,
//   the animations of these tests already have their material track and its section);
// - EPOS-BUG-145: DeleteOpacity and SetOpacity when one of the given keys is not valid (every key given here is valid);
// - EPOS-BUG-148: the overload of BoardSequenceTools::CreateOpacity taking a time instead of a section, over a section playing a board
//   (it is only tested over a section playing a shot);
// - EPOS-BUG-193 (fixed by the commit cb63ab42c, now tested in EposTracksEditorCore_BoardSequenceHelpers_Tests.cpp): a Sequencer opened on a board whose shot holds a timeline section without animation (the animations of the shots of the board
//   are bindings without actor and without timeline track);
// - EPOS-BUG-214: DeleteOpacity and SetOpacity with a channel which is not a float channel;
// - EPOS-BUG-217: the creation of the opacity parameter in a material section with an end (the material sections of these tests have no end).
// Not tested either:
// - a frame outside the playback range of the shot: an existing key is not seen there (ShotSequenceHelpers::GetOpacityKey), so CanCreateOpacity
//   answers true and CreateOpacity adds a second key on the same frame; reported as a new suspected bug;
// - BoardSequenceTools::CreateOpacity for a section playing a board: without the test of the tool, the editor would crash (EPOS-BUG-015),
//   and with it nothing can be observed; the same rule is tested on CanCreateOpacity, DeleteOpacity and SetOpacity;
// - DeleteOpacity and SetOpacity without any key: nothing can be observed without the transactions (no transaction is opened);
// - the clamp of SetOpacity and the search of the opacity key: tested with FKeyOpacity and ShotSequenceHelpers::GetOpacityKey
//   in EposTracksEditorCore_ShotSequenceHelpers_Tests.cpp;
// - the undo of the tools: see EposTracksEditorUndo_ToolsOpacity_Tests.cpp.

// Every frame below is a displayed frame: 1 displayed frame = 1000 ticks. The keys are written "tick=opacity in percent".

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Name of the scalar parameter of the material of an animation holding its opacity. */
static const TCHAR* const ToolsOpacityParameterName = TEXT( "DrawingOpacity" );

/** An animation of a test shot whose opacity can be keyed. */
struct FTestToolsOpacityAnimation
{
    /** The binding of the animation actor: the one given to the tools. */
    FGuid AnimationGuid;

    /** The section without end of the material track of the component of the animation, or null if it is not created. It holds the opacity parameter once keyed. */
    UMovieSceneComponentMaterialParameterSection* Section = nullptr;
};

/**
 * Add an animation to a test shot: the binding of an animation actor, the binding of its component as a child,
 * and a material track on the component with one section without end and without any parameter.
 *
 * The bindings are bound to no object: no actor is spawned.
 *
 * @param Shot  The test shot.
 * @param Name  The name of the binding of the animation actor, unique in the shot.
 */
static FTestToolsOpacityAnimation
AddToolsOpacityAnimation( UShotSequence* Shot, const TCHAR* Name )
{
    UMovieScene* MovieScene = Shot->GetMovieScene();

    FTestToolsOpacityAnimation Animation;
    Animation.AnimationGuid = MovieScene->AddPossessable( FString( Name ), AOdysseyAnimationActor::StaticClass() );

    const FGuid ComponentGuid = MovieScene->AddPossessable( FString( Name ) + TEXT( "Component" ), UOdysseyAnimationComponent::StaticClass() );
    MovieScene->FindPossessable( ComponentGuid )->SetParent( Animation.AnimationGuid, MovieScene );

    UMovieSceneTrack* MaterialTrack = MovieScene->AddTrack<UMovieSceneComponentMaterialTrack>( ComponentGuid );
    UMovieSceneSection* Section = MaterialTrack ? MaterialTrack->CreateNewSection() : nullptr;
    if( Section )
    {
        Section->SetRange( TRange<FFrameNumber>::All() );
        MaterialTrack->AddSection( *Section );
    }
    Animation.Section = Cast<UMovieSceneComponentMaterialParameterSection>( Section );

    return Animation;
}

/** Add an opacity key to the material section of an animation of a test shot, without the tools: the opacity parameter is created if needed. */
static void
AddToolsOpacityKey( UMovieSceneComponentMaterialParameterSection* Section, int32 Frame, float Opacity )
{
    Section->AddScalarParameterKey( FMaterialParameterInfo( ToolsOpacityParameterName ), FrameToTick( Frame ), Opacity, FString(), FString() );
}

/**
 * Return the opacity keys of a material section, in the order of their times, as "tick=opacity in percent" separated by commas.
 *
 * The text is empty when the section has no opacity parameter, or when the parameter has no key.
 */
static FString
ToolsOpacityKeysToString( const UMovieSceneComponentMaterialParameterSection* Section )
{
    TArray<FString> Keys;
    for( const FScalarMaterialParameterInfoAndCurve& Parameter : Section->ScalarParameterInfosAndCurves )
    {
        if( Parameter.ParameterInfo.Name != FName( ToolsOpacityParameterName ) )
        {
            continue;
        }

        const TArrayView<const FFrameNumber> Times = Parameter.ParameterCurve.GetTimes();
        const TArrayView<const FMovieSceneFloatValue> Values = Parameter.ParameterCurve.GetValues();
        for( int32 KeyIndex = 0; KeyIndex < Times.Num(); ++KeyIndex )
        {
            Keys.Add( FString::Printf( TEXT( "%d=%d" ), Times[KeyIndex].Value, FMath::RoundToInt( Values[KeyIndex].Value * 100.f ) ) );
        }
    }

    return FString::Join( Keys, TEXT( "," ) );
}

/** Return the handle of the opacity key of a material section at a frame, invalid if the section does not have exactly one opacity key there. */
static FKeyHandle
FindToolsOpacityKeyHandle( UMovieSceneComponentMaterialParameterSection* Section, int32 Frame )
{
    for( FScalarMaterialParameterInfoAndCurve& Parameter : Section->ScalarParameterInfosAndCurves )
    {
        if( Parameter.ParameterInfo.Name != FName( ToolsOpacityParameterName ) )
        {
            continue;
        }

        TArray<FKeyHandle> KeyHandles;
        Parameter.ParameterCurve.GetKeys( TRange<FFrameNumber>( FrameToTick( Frame ) ), nullptr, &KeyHandles );

        return KeyHandles.Num() == 1 ? KeyHandles[0] : FKeyHandle::Invalid();
    }

    return FKeyHandle::Invalid();
}

/** The opacity keys given to DeleteOpacity and SetOpacity, like the keys selected in the section of a board: a section, a channel and a key handle by key. */
struct FTestToolsOpacityKeys
{
    /**
     * Add the opacity key of a material section at a frame.
     *
     * The opacity parameter must be the only scalar parameter of the section: its channel is then the first float channel of the section.
     */
    void Add( UMovieSceneComponentMaterialParameterSection* Section, int32 Frame )
    {
        const FMovieSceneChannelHandle ChannelHandle = Section->GetChannelProxy().MakeHandle<FMovieSceneFloatChannel>( 0 );

        Sections.Emplace( Section );
        ChannelHandles.Add( ChannelHandle );
        KeyHandles.Add( FindToolsOpacityKeyHandle( Section, Frame ) );
    }

    /** Return whether every key added exists, with its channel. */
    bool IsValid() const
    {
        for( const FMovieSceneChannelHandle& ChannelHandle : ChannelHandles )
        {
            if( !ChannelHandle.Get() )
            {
                return false;
            }
        }

        return !KeyHandles.Contains( FKeyHandle::Invalid() );
    }

    /** Return the message of the error raised when a key of a test is not found. */
    static const TCHAR* GetNotValidMessage()
    {
        return TEXT( "An opacity key of the test, or its channel, is not found: the test cannot run" );
    }

    /** The section of each key. */
    TArray<TWeakObjectPtr<UMovieSceneSection>> Sections;

    /** The channel of each key. */
    TArray<FMovieSceneChannelHandle> ChannelHandles;

    /** The handle of each key. */
    TArray<FKeyHandle> KeyHandles;
};

/** Records the kinds of data changes a Sequencer is notified of, while it exists. Declare it after the fixture owning the Sequencer. */
struct FTestToolsOpacityNotifications
{
    explicit FTestToolsOpacityNotifications( ISequencer* InSequencer )
        : Sequencer( InSequencer )
    {
        Handle = Sequencer->OnMovieSceneDataChanged().AddLambda( [this]( EMovieSceneDataChangeType DataChangeType ) { Received.Add( DataChangeType ); } );
    }

    ~FTestToolsOpacityNotifications()
    {
        Sequencer->OnMovieSceneDataChanged().Remove( Handle );
    }

    FTestToolsOpacityNotifications( const FTestToolsOpacityNotifications& ) = delete;
    FTestToolsOpacityNotifications& operator=( const FTestToolsOpacityNotifications& ) = delete;

    /** The kinds of the changes notified since the creation, in their order. */
    TArray<EMovieSceneDataChangeType> Received;

private:
    ISequencer* Sequencer;
    FDelegateHandle Handle;
};

/**
 * A test shot of 48 frames played alone by a Sequencer, with two animations whose opacity can be keyed.
 *
 * The animations are bindings without actor: nothing is spawned. The transactions opened by the tools are forgotten on destruction.
 */
struct FTestToolsOpacityShot
{
    FTestToolsOpacityShot()
    {
        Shot = Sequences.CreateShot();
        Shot->GetMovieScene()->SetPlaybackRange( FramesToRange( 0, 48 ) );
        First = AddToolsOpacityAnimation( Shot, TEXT( "FirstAnimation" ) );
        Second = AddToolsOpacityAnimation( Shot, TEXT( "SecondAnimation" ) );

        BareSequencer = MakeUnique<FTestBareSequencer>( Shot );
    }

    FTestToolsOpacityShot( const FTestToolsOpacityShot& ) = delete;
    FTestToolsOpacityShot& operator=( const FTestToolsOpacityShot& ) = delete;

    /** Return the message of the error raised when the shot of a test is not built. */
    static const TCHAR* GetNotBuiltMessage()
    {
        return TEXT( "The material sections of the animations of the test shot are not created, or its Sequencer is not opened: the test cannot run" );
    }

    /** Return whether the material sections of both animations are created and the Sequencer is opened. */
    bool IsBuilt() const
    {
        return First.Section && Second.Section && BareSequencer.IsValid() && BareSequencer->Sequencer.IsValid();
    }

    /** Return the Sequencer playing the shot. */
    ISequencer* GetSequencer() const
    {
        return BareSequencer->Sequencer.Get();
    }

    FTestSequences Sequences;

    /** Forgets the transactions opened by the tools: destroyed after the Sequencer and before the sequences. */
    FTestEditorWorldScope WorldScope;

    /** The shot: its playback range is the frames 0 to 48. */
    UShotSequence* Shot = nullptr;

    /** The first animation of the shot. */
    FTestToolsOpacityAnimation First;

    /** The second animation of the shot. */
    FTestToolsOpacityAnimation Second;

    /** Declared last: the Sequencer is closed before the transactions are forgotten and the sequences are destroyed. */
    TUniquePtr<FTestBareSequencer> BareSequencer;
};

/**
 * A hierarchy of test sequences played by a Sequencer opened on RootBoard:
 *
 *   RootBoard:   [0, 24) NestedBoard    [24, 48) Shot
 *   NestedBoard: [0, 24) NestedShot
 *
 * Every shot lasts 24 frames. Shot holds two animations whose opacity can be keyed: the frame F of Shot is the frame 24 + F of RootBoard.
 * The animations are bindings without actor: nothing is spawned. The transactions opened by the tools are forgotten on destruction.
 *
 * No sequence is an asset: adding a section resizes no parent board.
 */
struct FTestToolsOpacityBoard
{
    FTestToolsOpacityBoard()
        : ArrangeSections( EArrangeSections::OnOneRow )
    {
        NestedShot = Sequences.CreateShot();
        NestedShot->Resize( FramesToTicks( 24 ) );
        Shot = Sequences.CreateShot();
        Shot->Resize( FramesToTicks( 24 ) );
        First = AddToolsOpacityAnimation( Shot, TEXT( "FirstAnimation" ) );
        Second = AddToolsOpacityAnimation( Shot, TEXT( "SecondAnimation" ) );

        NestedBoard = Sequences.CreateBoard();
        NestedShotSection = FTestSequences::AddSection( NestedBoard, NestedShot, 0, 24 );

        RootBoard = Sequences.CreateBoard();
        NestedBoardSection = FTestSequences::AddSection( RootBoard, NestedBoard, 0, 24 );
        ShotSection = FTestSequences::AddSection( RootBoard, Shot, 24, 24 );

        BareSequencer = MakeUnique<FTestBareSequencer>( RootBoard );
        BareSequencer->Sequencer->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::MovieSceneStructureItemsChanged );
        BareSequencer->Sequencer->ForceEvaluate();
    }

    FTestToolsOpacityBoard( const FTestToolsOpacityBoard& ) = delete;
    FTestToolsOpacityBoard& operator=( const FTestToolsOpacityBoard& ) = delete;

    /** Return the message of the error raised when the hierarchy of a test is not built. */
    static const TCHAR* GetNotBuiltMessage()
    {
        return TEXT( "The sections of the test boards or the material sections of the animations are not created, or the hierarchy is not compiled: the test cannot run" );
    }

    /** Return whether the sections are created, the material sections of both animations are created, and the hierarchy of the Sequencer is compiled with the 3 played sequences. */
    bool IsBuilt() const
    {
        if( !NestedShotSection || !NestedBoardSection || !ShotSection || !First.Section || !Second.Section )
        {
            return false;
        }

        if( !BareSequencer.IsValid() || !BareSequencer->Sequencer.IsValid() )
        {
            return false;
        }

        // Without compiled hierarchy, the tools find no inner sequence: a test expecting nothing would pass without testing anything
        const FMovieSceneSequenceHierarchy* CompiledHierarchy = BareSequencer->Sequencer->GetEvaluationTemplate().GetHierarchy();
        const FMovieSceneSequenceID NestedBoardID = NestedBoardSection->GetSequenceID();

        return CompiledHierarchy
               && CompiledHierarchy->FindSubData( NestedBoardID )
               && CompiledHierarchy->FindSubData( ShotSection->GetSequenceID() )
               && CompiledHierarchy->FindSubData( NestedShotSection->GetSequenceID().AccumulateParentID( NestedBoardID ) );
    }

    /** Return the Sequencer playing the hierarchy: its focused sequence is RootBoard. */
    ISequencer* GetSequencer() const
    {
        return BareSequencer->Sequencer.Get();
    }

    FTestArrangeSectionsSetting ArrangeSections;
    FTestSequences Sequences;

    /** Forgets the transactions opened by the tools: destroyed after the Sequencer and before the sequences. */
    FTestEditorWorldScope WorldScope;

    UBoardSequence* RootBoard = nullptr;
    UBoardSequence* NestedBoard = nullptr;
    UShotSequence* Shot = nullptr;
    UShotSequence* NestedShot = nullptr;

    /** The section of RootBoard playing NestedBoard over the frames 0 to 24. */
    UMovieSceneSubSection* NestedBoardSection = nullptr;

    /** The section of RootBoard playing Shot over the frames 24 to 48. */
    UMovieSceneSubSection* ShotSection = nullptr;

    /** The section of NestedBoard playing NestedShot over the frames 0 to 24. */
    UMovieSceneSubSection* NestedShotSection = nullptr;

    /** The first animation of Shot. */
    FTestToolsOpacityAnimation First;

    /** The second animation of Shot. */
    FTestToolsOpacityAnimation Second;

    /** Declared last: the Sequencer is closed before the transactions are forgotten and the sequences are destroyed. */
    TUniquePtr<FTestBareSequencer> BareSequencer;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityShotCanCreateOpacityIsTrueOnAFrameWithoutKeyTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.ShotCanCreateOpacityIsTrueOnAFrameWithoutKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityShotCanCreateOpacityIsTrueOnAFrameWithoutKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }
    AddToolsOpacityKey( TestShot.First.Section, 10, 0.5f );

    const bool bCanCreate = ShotSequenceTools::CanCreateOpacity( TestShot.GetSequencer(), FrameToTick( 11 ), TestShot.First.AnimationGuid );

    TestTrue( TEXT( "An opacity key can be created at the frame 11 of an animation keyed at the frame 10" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityShotCanCreateOpacityIsFalseOnAKeyedFrameTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.ShotCanCreateOpacityIsFalseOnAKeyedFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityShotCanCreateOpacityIsFalseOnAKeyedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }
    AddToolsOpacityKey( TestShot.First.Section, 10, 0.5f );

    const bool bCanCreate = ShotSequenceTools::CanCreateOpacity( TestShot.GetSequencer(), FrameToTick( 10 ), TestShot.First.AnimationGuid );

    TestFalse( TEXT( "No opacity key can be created at the frame 10 of an animation already keyed at the frame 10" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityShotCreateOpacityAddsAKeyAtTheFrameTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.ShotCreateOpacityAddsAKeyAtTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityShotCreateOpacityAddsAKeyAtTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }

    ShotSequenceTools::CreateOpacity( TestShot.GetSequencer(), FrameToTick( 10 ), TestShot.First.AnimationGuid, 0.5f );

    TestEqual( TEXT( "An opacity of 0.5 created at the frame 10 of an animation without opacity is its only key: 50 percent at the tick 10000" ), ToolsOpacityKeysToString( TestShot.First.Section ), FString( TEXT( "10000=50" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityShotCreateOpacityIsClampedTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.ShotCreateOpacityIsClamped", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityShotCreateOpacityIsClampedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }

    ShotSequenceTools::CreateOpacity( TestShot.GetSequencer(), FrameToTick( 10 ), TestShot.First.AnimationGuid, 1.5f );
    ShotSequenceTools::CreateOpacity( TestShot.GetSequencer(), FrameToTick( 20 ), TestShot.First.AnimationGuid, -0.5f );

    TestEqual( TEXT( "An opacity of 1.5 created at the frame 10 is a key of 100 percent, and an opacity of -0.5 created at the frame 20 is a key of 0 percent" ), ToolsOpacityKeysToString( TestShot.First.Section ), FString( TEXT( "10000=100,20000=0" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityShotCreateOpacityKeepsTheKeyOfAKeyedFrameTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.ShotCreateOpacityKeepsTheKeyOfAKeyedFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityShotCreateOpacityKeepsTheKeyOfAKeyedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }
    AddToolsOpacityKey( TestShot.First.Section, 10, 0.25f );

    ShotSequenceTools::CreateOpacity( TestShot.GetSequencer(), FrameToTick( 10 ), TestShot.First.AnimationGuid, 0.75f );

    TestEqual( TEXT( "An opacity of 0.75 created at the frame 10 of an animation keyed at 0.25 at the frame 10 leaves its only key of 25 percent" ), ToolsOpacityKeysToString( TestShot.First.Section ), FString( TEXT( "10000=25" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityShotCreateOpacityKeysTheAnimationsWithoutKeyTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.ShotCreateOpacityKeysTheAnimationsWithoutKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityShotCreateOpacityKeysTheAnimationsWithoutKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }
    AddToolsOpacityKey( TestShot.First.Section, 10, 0.25f );

    // The animation already keyed at the frame comes first: the tool goes on with the next one
    const TArray<FGuid> AnimationBindings = { TestShot.First.AnimationGuid, TestShot.Second.AnimationGuid };
    ShotSequenceTools::CreateOpacity( TestShot.GetSequencer(), FrameToTick( 10 ), AnimationBindings, 0.75f );

    TestEqual( TEXT( "An opacity of 0.75 created at the frame 10 for an animation keyed there and an animation without key gives a key of 75 percent to the second one" ), ToolsOpacityKeysToString( TestShot.Second.Section ), FString( TEXT( "10000=75" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityShotCreateOpacityCreatingTheParameterNotifiesAStructureChangeTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.ShotCreateOpacityCreatingTheParameterNotifiesAStructureChange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityShotCreateOpacityCreatingTheParameterNotifiesAStructureChangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }
    FTestToolsOpacityNotifications Notifications( TestShot.GetSequencer() );

    // The material section of the animation has no opacity parameter yet: the tool creates it
    ShotSequenceTools::CreateOpacity( TestShot.GetSequencer(), FrameToTick( 10 ), TestShot.First.AnimationGuid, 0.5f );

    TestTrue( TEXT( "The Sequencer is notified of an added structure item when the first opacity key of an animation creates its opacity parameter" ), Notifications.Received.Contains( EMovieSceneDataChangeType::MovieSceneStructureItemAdded ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityShotCreateOpacityInAnExistingParameterNotifiesAValueChangeTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.ShotCreateOpacityInAnExistingParameterNotifiesAValueChange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityShotCreateOpacityInAnExistingParameterNotifiesAValueChangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }
    AddToolsOpacityKey( TestShot.First.Section, 20, 0.5f );
    FTestToolsOpacityNotifications Notifications( TestShot.GetSequencer() );

    ShotSequenceTools::CreateOpacity( TestShot.GetSequencer(), FrameToTick( 10 ), TestShot.First.AnimationGuid, 0.5f );

    TestTrue( TEXT( "The Sequencer is notified of a changed track value when an opacity key is added to an existing opacity parameter" ), Notifications.Received.Contains( EMovieSceneDataChangeType::TrackValueChanged ) );
    TestFalse( TEXT( "The Sequencer is not notified of an added structure item when an opacity key is added to an existing opacity parameter" ), Notifications.Received.Contains( EMovieSceneDataChangeType::MovieSceneStructureItemAdded ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityShotCreateOpacityCreatesTheMaterialTrackOfASpawnedAnimationTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.ShotCreateOpacityCreatesTheMaterialTrackOfASpawnedAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityShotCreateOpacityCreatesTheMaterialTrackOfASpawnedAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 48 ) );
    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;
    FTestSpawningSequencer TestSequencer( Shot );

    // The animation actor created by the tools has no material track: only its component is bound, for its timeline
    FCameraArgs CameraArgs;
    CameraArgs.mSpawnable = true;
    FAnimationArgs AnimationArgs;
    AnimationArgs.mAnimation = Animations.Create();
    AnimationArgs.mSpawnable = true;
    ShotSequenceTools::CreateCameraWithAnimation( TestSequencer.Sequencer.Get(), CameraArgs, AnimationArgs );
    const TArray<FGuid> AnimationBindings = ShotSequenceHelpers::GetAnimationBindings( TestSequencer.GetPlayer(), Shot, MovieSceneSequenceID::Root );
    if( AnimationBindings.Num() != 1 )
    {
        AddError( TEXT( "The test shot does not have its only animation: the test cannot run" ) );
        return false;
    }
    const ShotSequenceHelpers::FFindOrCreateMaterialParameterResult MaterialBefore = ShotSequenceHelpers::FindMaterialParameterTrackAndSections( TestSequencer.GetPlayer(), Shot, MovieSceneSequenceID::Root, AnimationBindings[0] );
    if( MaterialBefore.mTrack.IsValid() )
    {
        AddError( TEXT( "The animation created by the tools already has a material track: the test cannot show its creation" ) );
        return false;
    }

    ShotSequenceTools::CreateOpacity( TestSequencer.Sequencer.Get(), FrameToTick( 10 ), AnimationBindings[0], 0.5f );

    const ShotSequenceHelpers::FFindOrCreateMaterialParameterResult Material = ShotSequenceHelpers::FindMaterialParameterTrackAndSections( TestSequencer.GetPlayer(), Shot, MovieSceneSequenceID::Root, AnimationBindings[0] );
    if( TestEqual( TEXT( "The first opacity key of a spawned animation without material track creates a material track with 1 section" ), Material.mSections.Num(), 1 ) )
    {
        const UMovieSceneComponentMaterialParameterSection* Section = Cast<UMovieSceneComponentMaterialParameterSection>( Material.mSections[0].Get() );
        if( TestNotNull( TEXT( "The section of the created material track is a material parameter section" ), Section ) )
        {
            TestEqual( TEXT( "The section of the created material track holds the opacity key of 50 percent at the tick 10000" ), ToolsOpacityKeysToString( Section ), FString( TEXT( "10000=50" ) ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityShotDeleteOpacityRemovesTheGivenKeysTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.ShotDeleteOpacityRemovesTheGivenKeys", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityShotDeleteOpacityRemovesTheGivenKeysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }
    AddToolsOpacityKey( TestShot.First.Section, 10, 0.5f );
    AddToolsOpacityKey( TestShot.First.Section, 20, 0.5f );
    AddToolsOpacityKey( TestShot.First.Section, 30, 0.5f );
    FTestToolsOpacityKeys Keys;
    Keys.Add( TestShot.First.Section, 10 );
    Keys.Add( TestShot.First.Section, 30 );
    if( !Keys.IsValid() )
    {
        AddError( FTestToolsOpacityKeys::GetNotValidMessage() );
        return false;
    }

    ShotSequenceTools::DeleteOpacity( TestShot.GetSequencer(), Keys.Sections, Keys.ChannelHandles, Keys.KeyHandles );

    TestEqual( TEXT( "Deleting the opacity keys of the frames 10 and 30 of an animation keyed at the frames 10, 20 and 30 leaves the key of the tick 20000" ), ToolsOpacityKeysToString( TestShot.First.Section ), FString( TEXT( "20000=50" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityShotDeleteOpacityNotifiesAValueChangeTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.ShotDeleteOpacityNotifiesAValueChange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityShotDeleteOpacityNotifiesAValueChangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }
    AddToolsOpacityKey( TestShot.First.Section, 10, 0.5f );
    FTestToolsOpacityKeys Keys;
    Keys.Add( TestShot.First.Section, 10 );
    if( !Keys.IsValid() )
    {
        AddError( FTestToolsOpacityKeys::GetNotValidMessage() );
        return false;
    }
    FTestToolsOpacityNotifications Notifications( TestShot.GetSequencer() );

    ShotSequenceTools::DeleteOpacity( TestShot.GetSequencer(), Keys.Sections, Keys.ChannelHandles, Keys.KeyHandles );

    TestTrue( TEXT( "The Sequencer is notified of a changed track value when an opacity key is deleted" ), Notifications.Received.Contains( EMovieSceneDataChangeType::TrackValueChanged ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityShotSetOpacityChangesTheGivenKeysTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.ShotSetOpacityChangesTheGivenKeys", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityShotSetOpacityChangesTheGivenKeysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }
    AddToolsOpacityKey( TestShot.First.Section, 10, 0.25f );
    AddToolsOpacityKey( TestShot.First.Section, 20, 0.25f );
    AddToolsOpacityKey( TestShot.First.Section, 30, 0.25f );
    FTestToolsOpacityKeys Keys;
    Keys.Add( TestShot.First.Section, 10 );
    Keys.Add( TestShot.First.Section, 30 );
    if( !Keys.IsValid() )
    {
        AddError( FTestToolsOpacityKeys::GetNotValidMessage() );
        return false;
    }

    ShotSequenceTools::SetOpacity( TestShot.GetSequencer(), Keys.Sections, Keys.ChannelHandles, Keys.KeyHandles, 0.75f );

    TestEqual( TEXT( "Setting to 0.75 the opacity keys of the frames 10 and 30 of an animation keyed at 0.25 at the frames 10, 20 and 30 changes these two keys only" ), ToolsOpacityKeysToString( TestShot.First.Section ), FString( TEXT( "10000=75,20000=25,30000=75" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityShotSetOpacityNotifiesAValueChangeTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.ShotSetOpacityNotifiesAValueChange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityShotSetOpacityNotifiesAValueChangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }
    AddToolsOpacityKey( TestShot.First.Section, 10, 0.25f );
    FTestToolsOpacityKeys Keys;
    Keys.Add( TestShot.First.Section, 10 );
    if( !Keys.IsValid() )
    {
        AddError( FTestToolsOpacityKeys::GetNotValidMessage() );
        return false;
    }
    FTestToolsOpacityNotifications Notifications( TestShot.GetSequencer() );

    ShotSequenceTools::SetOpacity( TestShot.GetSequencer(), Keys.Sections, Keys.ChannelHandles, Keys.KeyHandles, 0.75f );

    TestTrue( TEXT( "The Sequencer is notified of a changed track value when the value of an opacity key is set" ), Notifications.Received.Contains( EMovieSceneDataChangeType::TrackValueChanged ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardCanCreateOpacityIsTrueOnAFrameOfTheSectionWithoutKeyTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardCanCreateOpacityIsTrueOnAFrameOfTheSectionWithoutKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardCanCreateOpacityIsTrueOnAFrameOfTheSectionWithoutKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }

    // The frame 30 is in the section of the shot: [24, 48)
    const bool bCanCreate = BoardSequenceTools::CanCreateOpacity( TestBoard.GetSequencer(), *TestBoard.ShotSection, FrameToTick( 30 ), TestBoard.First.AnimationGuid );

    TestTrue( TEXT( "An opacity key can be created at a frame of the section of a shot whose animation has no opacity key" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardCanCreateOpacityIsFalseOnTheBoardFrameOfAKeyTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardCanCreateOpacityIsFalseOnTheBoardFrameOfAKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardCanCreateOpacityIsFalseOnTheBoardFrameOfAKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }
    AddToolsOpacityKey( TestBoard.First.Section, 6, 0.5f );

    // The frame 6 of the shot is the frame 30 of the board: the section of the shot starts at the frame 24
    const bool bCanCreate = BoardSequenceTools::CanCreateOpacity( TestBoard.GetSequencer(), *TestBoard.ShotSection, FrameToTick( 30 ), TestBoard.First.AnimationGuid );

    TestFalse( TEXT( "No opacity key can be created at the frame 30 of the board when the animation is keyed at the frame 6 of its shot, played from the frame 24" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardCanCreateOpacityIsFalseOutsideTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardCanCreateOpacityIsFalseOutsideTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardCanCreateOpacityIsFalseOutsideTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }

    // The frame 10 is before the section of the shot: [24, 48)
    const bool bCanCreate = BoardSequenceTools::CanCreateOpacity( TestBoard.GetSequencer(), *TestBoard.ShotSection, FrameToTick( 10 ), TestBoard.First.AnimationGuid );

    TestFalse( TEXT( "No opacity key can be created for the section of a shot at a frame of the board outside this section" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardCanCreateOpacityIsFalseForASectionPlayingABoardTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardCanCreateOpacityIsFalseForASectionPlayingABoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardCanCreateOpacityIsFalseForASectionPlayingABoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }

    // The frame 10 is in the section of the nested board: [0, 24)
    const bool bCanCreate = BoardSequenceTools::CanCreateOpacity( TestBoard.GetSequencer(), *TestBoard.NestedBoardSection, FrameToTick( 10 ), TestBoard.First.AnimationGuid );

    TestFalse( TEXT( "No opacity key can be created for a section playing a board" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardCanCreateOpacityIsFalseForASectionOfAnotherBoardTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardCanCreateOpacityIsFalseForASectionOfAnotherBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardCanCreateOpacityIsFalseForASectionOfAnotherBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }

    // The section belongs to the nested board, and the focused sequence is the root board
    const bool bCanCreate = BoardSequenceTools::CanCreateOpacity( TestBoard.GetSequencer(), *TestBoard.NestedShotSection, FrameToTick( 10 ), TestBoard.First.AnimationGuid );

    TestFalse( TEXT( "No opacity key can be created for a section which is not a section of the focused board" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardCanCreateOpacityIsTrueWhenOneAnimationHasNoKeyTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardCanCreateOpacityIsTrueWhenOneAnimationHasNoKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardCanCreateOpacityIsTrueWhenOneAnimationHasNoKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }
    AddToolsOpacityKey( TestBoard.Second.Section, 6, 0.5f );

    // The animation already keyed at the frame comes last: its answer does not replace the one of the first animation
    const TArray<FGuid> AnimationBindings = { TestBoard.First.AnimationGuid, TestBoard.Second.AnimationGuid };
    const bool bCanCreate = BoardSequenceTools::CanCreateOpacity( TestBoard.GetSequencer(), *TestBoard.ShotSection, FrameToTick( 30 ), AnimationBindings );

    TestTrue( TEXT( "An opacity key can be created for an animation without key and an animation keyed at the frame" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardCanCreateOpacityAtFrameIsTrueOnAFrameWithoutKeyTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardCanCreateOpacityAtFrameIsTrueOnAFrameWithoutKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardCanCreateOpacityAtFrameIsTrueOnAFrameWithoutKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }

    // The frame 30 of the focused board is in the section of the shot: [24, 48)
    const bool bCanCreate = BoardSequenceTools::CanCreateOpacity( TestBoard.GetSequencer(), FrameToTick( 30 ), TestBoard.First.AnimationGuid );

    TestTrue( TEXT( "An opacity key can be created at a frame of the focused board over a shot whose animation has no opacity key" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardCanCreateOpacityAtFrameIsFalseOnTheBoardFrameOfAKeyTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardCanCreateOpacityAtFrameIsFalseOnTheBoardFrameOfAKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardCanCreateOpacityAtFrameIsFalseOnTheBoardFrameOfAKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }
    AddToolsOpacityKey( TestBoard.First.Section, 6, 0.5f );

    // The frame 6 of the shot is the frame 30 of the board: the section of the shot starts at the frame 24
    const bool bCanCreate = BoardSequenceTools::CanCreateOpacity( TestBoard.GetSequencer(), FrameToTick( 30 ), TestBoard.First.AnimationGuid );

    TestFalse( TEXT( "No opacity key can be created at the frame 30 of the focused board when the animation of the shot under this frame is keyed at its frame 6" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardCanCreateOpacityAtFrameIsFalseOutsideEverySectionTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardCanCreateOpacityAtFrameIsFalseOutsideEverySection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardCanCreateOpacityAtFrameIsFalseOutsideEverySectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }

    // The last section of the board ends at the frame 48
    const bool bCanCreate = BoardSequenceTools::CanCreateOpacity( TestBoard.GetSequencer(), FrameToTick( 60 ), TestBoard.First.AnimationGuid );

    TestFalse( TEXT( "No opacity key can be created at a frame of the focused board which is in none of its sections" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardCanCreateOpacityAtFrameIsFalseOverASectionPlayingABoardTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardCanCreateOpacityAtFrameIsFalseOverASectionPlayingABoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardCanCreateOpacityAtFrameIsFalseOverASectionPlayingABoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }

    // The frame 10 of the focused board is in the section of the nested board: [0, 24)
    const bool bCanCreate = BoardSequenceTools::CanCreateOpacity( TestBoard.GetSequencer(), FrameToTick( 10 ), TestBoard.First.AnimationGuid );

    TestFalse( TEXT( "No opacity key can be created at a frame of the focused board over a section playing a board" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardCreateOpacityKeysTheShotAtTheInnerFrameTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardCreateOpacityKeysTheShotAtTheInnerFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardCreateOpacityKeysTheShotAtTheInnerFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }

    BoardSequenceTools::CreateOpacity( TestBoard.GetSequencer(), *TestBoard.ShotSection, FrameToTick( 30 ), TestBoard.First.AnimationGuid, 0.5f );

    // The frame 30 of the board is 6 frames after the start of the section [24, 48), and the shot starts at the frame 0: 6 frames = 6000 ticks
    TestEqual( TEXT( "An opacity of 0.5 created at the frame 30 of the board, for the section of a shot starting at the frame 24, is a key of 50 percent at the tick 6000 of the shot" ), ToolsOpacityKeysToString( TestBoard.First.Section ), FString( TEXT( "6000=50" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardCreateOpacityDoesNothingOutsideTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardCreateOpacityDoesNothingOutsideTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardCreateOpacityDoesNothingOutsideTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }

    // The frame 10 is before the section of the shot: [24, 48)
    BoardSequenceTools::CreateOpacity( TestBoard.GetSequencer(), *TestBoard.ShotSection, FrameToTick( 10 ), TestBoard.First.AnimationGuid, 0.5f );

    TestEqual( TEXT( "An opacity created for the section of a shot at a frame of the board outside this section gives no opacity key to the animation" ), ToolsOpacityKeysToString( TestBoard.First.Section ), FString() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardCreateOpacityAtFrameKeysTheShotUnderTheFrameTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardCreateOpacityAtFrameKeysTheShotUnderTheFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardCreateOpacityAtFrameKeysTheShotUnderTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }

    BoardSequenceTools::CreateOpacity( TestBoard.GetSequencer(), FrameToTick( 30 ), TestBoard.First.AnimationGuid, 0.5f );

    // The frame 30 of the focused board is in the section of the shot [24, 48), 6 frames after its start: 6 frames = 6000 ticks
    TestEqual( TEXT( "An opacity of 0.5 created at the frame 30 of the focused board is a key of 50 percent at the tick 6000 of the shot played from the frame 24" ), ToolsOpacityKeysToString( TestBoard.First.Section ), FString( TEXT( "6000=50" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardDeleteOpacityRemovesTheKeyOfTheShotTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardDeleteOpacityRemovesTheKeyOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardDeleteOpacityRemovesTheKeyOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }
    AddToolsOpacityKey( TestBoard.First.Section, 6, 0.5f );
    AddToolsOpacityKey( TestBoard.First.Section, 12, 0.5f );
    FTestToolsOpacityKeys Keys;
    Keys.Add( TestBoard.First.Section, 6 );
    if( !Keys.IsValid() )
    {
        AddError( FTestToolsOpacityKeys::GetNotValidMessage() );
        return false;
    }

    BoardSequenceTools::DeleteOpacity( TestBoard.GetSequencer(), *TestBoard.ShotSection, Keys.Sections, Keys.ChannelHandles, Keys.KeyHandles );

    TestEqual( TEXT( "Deleting, for the section of the shot, the opacity key of the frame 6 of an animation keyed at the frames 6 and 12 leaves the key of the tick 12000" ), ToolsOpacityKeysToString( TestBoard.First.Section ), FString( TEXT( "12000=50" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardDeleteOpacityDoesNothingForASectionPlayingABoardTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardDeleteOpacityDoesNothingForASectionPlayingABoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardDeleteOpacityDoesNothingForASectionPlayingABoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }
    AddToolsOpacityKey( TestBoard.First.Section, 6, 0.5f );
    FTestToolsOpacityKeys Keys;
    Keys.Add( TestBoard.First.Section, 6 );
    if( !Keys.IsValid() )
    {
        AddError( FTestToolsOpacityKeys::GetNotValidMessage() );
        return false;
    }

    BoardSequenceTools::DeleteOpacity( TestBoard.GetSequencer(), *TestBoard.NestedBoardSection, Keys.Sections, Keys.ChannelHandles, Keys.KeyHandles );

    TestEqual( TEXT( "Deleting an opacity key for a section playing a board leaves the key" ), ToolsOpacityKeysToString( TestBoard.First.Section ), FString( TEXT( "6000=50" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardSetOpacityChangesTheKeyOfTheShotTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardSetOpacityChangesTheKeyOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardSetOpacityChangesTheKeyOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }
    AddToolsOpacityKey( TestBoard.First.Section, 6, 0.25f );
    FTestToolsOpacityKeys Keys;
    Keys.Add( TestBoard.First.Section, 6 );
    if( !Keys.IsValid() )
    {
        AddError( FTestToolsOpacityKeys::GetNotValidMessage() );
        return false;
    }

    BoardSequenceTools::SetOpacity( TestBoard.GetSequencer(), *TestBoard.ShotSection, Keys.Sections, Keys.ChannelHandles, Keys.KeyHandles, 0.75f );

    TestEqual( TEXT( "Setting to 0.75, for the section of the shot, the opacity key of 0.25 of the frame 6 of its animation makes it a key of 75 percent" ), ToolsOpacityKeysToString( TestBoard.First.Section ), FString( TEXT( "6000=75" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityBoardSetOpacityDoesNothingForASectionPlayingABoardTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.BoardSetOpacityDoesNothingForASectionPlayingABoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityBoardSetOpacityDoesNothingForASectionPlayingABoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsOpacityBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestToolsOpacityBoard::GetNotBuiltMessage() );
        return false;
    }
    AddToolsOpacityKey( TestBoard.First.Section, 6, 0.25f );
    FTestToolsOpacityKeys Keys;
    Keys.Add( TestBoard.First.Section, 6 );
    if( !Keys.IsValid() )
    {
        AddError( FTestToolsOpacityKeys::GetNotValidMessage() );
        return false;
    }

    BoardSequenceTools::SetOpacity( TestBoard.GetSequencer(), *TestBoard.NestedBoardSection, Keys.Sections, Keys.ChannelHandles, Keys.KeyHandles, 0.75f );

    TestEqual( TEXT( "Setting the value of an opacity key for a section playing a board leaves its value of 25 percent" ), ToolsOpacityKeysToString( TestBoard.First.Section ), FString( TEXT( "6000=25" ) ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
