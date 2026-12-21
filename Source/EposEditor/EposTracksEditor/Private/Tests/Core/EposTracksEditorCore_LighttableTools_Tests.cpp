// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "Evaluation/MovieSceneEvaluationTemplateInstance.h"
#include "Evaluation/MovieSceneSequenceHierarchy.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieScenePossessable.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "Templates/UniquePtr.h"

#include "ArrangeSectionsType.h"
#include "Board/BoardSequence.h"
#include "LayerStack/Layers/LayerImageRaster/OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationActor.h"
#include "OdysseyAnimationComponent.h"
#include "OdysseyAnimationTimelineSection.h"
#include "OdysseyAnimationTimelineTrack.h"
#include "OdysseyLayer.h"
#include "OdysseyLayerStack.h"
#include "OdysseyLighttable.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/LighttableTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Tests of LighttableTools (Tools/LighttableTools.h).
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-140: GetState when a timeline section has no animation;
// - EPOS-BUG-016: an animation whose binding is a child of a binding which is not a possessable, or which has two children holding a timeline
//   (every animation of these tests is a possessable with one component holding the timeline);
// - EPOS-BUG-193 (fixed by the commit cb63ab42c, now tested in EposTracksEditorCore_BoardSequenceHelpers_Tests.cpp): a Sequencer opened on a board whose shot holds a timeline section without animation (the sections without animation are in a root shot here).
// Not tested either:
// - IsOn and IsOff when a timeline section has no animation: same early return as EPOS-BUG-140;
// - Deactivate( ISequencer* ) on a root shot without sub-sequence: the hierarchy of the Sequencer is then null, and is used without check;
// - Deactivate( ISequencer* ) with a null Sequencer: it does nothing, there is nothing to observe;
// - Deactivate with a sequence which is not an Epos sequence: it asserts.
//
// The animations of these tests have no cell and are displayed by no actor: nothing is rendered when the state of a light table changes.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** The binding of an animation of a test shot, and the timeline track of its component. */
struct FTestLighttableToolsBinding
{
    /** The binding of the animation actor. */
    FGuid AnimationGuid;

    /** The timeline track of the binding of the component of the animation actor, without section. */
    UMovieSceneTrack* TimelineTrack = nullptr;
};

/**
 * Create an animation without cell holding raster layers.
 *
 * @param Animations    The fixture destroying the animation at the end of the test.
 * @param LayerCount    The number of layers of the animation, at least 1.
 * @return              The animation.
 */
static UOdysseyAnimation*
CreateLighttableToolsAnimation( FTestAnimations& Animations, int32 LayerCount = 1 )
{
    UOdysseyAnimation* Animation = Animations.CreateWithoutCell();
    UOdysseyLayerStack* LayerStack = Animation->GetLayerStack();

    // The animation is created with one layer
    for( int32 LayerIndex = 1; LayerIndex < LayerCount; ++LayerIndex )
    {
        LayerStack->AddLayer( UOdysseyAnimationLayerImageRaster::StaticClass() );
    }

    return Animation;
}

/**
 * Turn on or off the light table of each layer of a test animation, without the tools.
 *
 * @param Test          The running test: it fails if the animation does not have one layer per given state.
 * @param Animation     The animation.
 * @param bStates       Whether the light table is on, for each layer, in the order of the layers of the layer stack.
 */
static void
SetLighttableToolsStates( FAutomationTestBase& Test, const UOdysseyAnimation* Animation, const TArray<bool>& bStates )
{
    const TArray<UOdysseyLayer*> Layers = Animation->GetLayerStack()->GetLayers();
    if( Layers.Num() != bStates.Num() )
    {
        Test.AddError( FString::Printf( TEXT( "The test animation has %d layers instead of %d" ), Layers.Num(), bStates.Num() ) );
        return;
    }

    for( int32 LayerIndex = 0; LayerIndex < Layers.Num(); ++LayerIndex )
    {
        FOdysseyLighttable Lighttable = Layers[LayerIndex]->GetLighttable();
        Lighttable.bIsActivated = bStates[LayerIndex];
        Layers[LayerIndex]->SetLighttable( Lighttable );
    }
}

/** Return the states of the light tables of the layers of an animation, "on" or "off" separated by commas, in the order of the layers of the layer stack. */
static FString
LighttableToolsStatesToString( const UOdysseyAnimation* Animation )
{
    const TArray<UOdysseyLayer*> Layers = Animation->GetLayerStack()->GetLayers();

    return FString::JoinBy( Layers, TEXT( "," ), []( const UOdysseyLayer* Layer ) { return FString( Layer->GetLighttable().bIsActivated ? TEXT( "on" ) : TEXT( "off" ) ); } );
}

/** Add to a test shot the bindings of an animation, bound to no actor, and the timeline track of its component. */
static FTestLighttableToolsBinding
AddLighttableToolsBinding( UShotSequence* Shot )
{
    UMovieScene* MovieScene = Shot->GetMovieScene();

    FTestLighttableToolsBinding Binding;
    Binding.AnimationGuid = MovieScene->AddPossessable( FString( TEXT( "Animation" ) ), AOdysseyAnimationActor::StaticClass() );

    const FGuid ComponentGuid = MovieScene->AddPossessable( FString( TEXT( "AnimationComponent" ) ), UOdysseyAnimationComponent::StaticClass() );
    MovieScene->FindPossessable( ComponentGuid )->SetParent( Binding.AnimationGuid, MovieScene );

    Binding.TimelineTrack = MovieScene->AddTrack<UOdysseyAnimationTimelineTrack>( ComponentGuid );

    return Binding;
}

/**
 * Add a section to a timeline track.
 *
 * @param TimelineTrack     The timeline track.
 * @param StartFrame        The first displayed frame of the section.
 * @param EndFrame          The displayed frame following the last one of the section.
 * @param Animation         The animation played by the section, or null for a section without animation.
 */
static void
AddLighttableToolsSection( UMovieSceneTrack* TimelineTrack, int32 StartFrame, int32 EndFrame, UOdysseyAnimation* Animation )
{
    UOdysseyAnimationTimelineSection* Section = CastChecked<UOdysseyAnimationTimelineSection>( TimelineTrack->CreateNewSection() );
    Section->SetRange( FramesToRange( StartFrame, EndFrame ) );
    if( Animation )
    {
        Section->SetAnimation( Animation );
    }
    TimelineTrack->AddSection( *Section );
}

/** Add to a test shot the bindings of an animation, bound to no actor, whose timeline plays an animation over the frames 0 to 24, and return the binding of the animation actor. */
static FGuid
AddLighttableToolsAnimation( UShotSequence* Shot, UOdysseyAnimation* Animation )
{
    const FTestLighttableToolsBinding Binding = AddLighttableToolsBinding( Shot );
    AddLighttableToolsSection( Binding.TimelineTrack, 0, 24, Animation );

    return Binding.AnimationGuid;
}

/**
 * A hierarchy of test sequences played by a Sequencer:
 *
 *   RootBoard:     [0, 24) FirstShot    [24, 48) SecondShot    [48, 72) NestedBoard
 *   NestedBoard:   [0, 24) NestedShot
 *   UnplayedBoard: [0, 24) UnplayedShot
 *
 * UnplayedBoard is not played by the Sequencer. Every shot lasts 24 frames and has one animation, of one layer, played by a timeline section over the whole shot.
 * The bindings of the animations are bound to no actor.
 *
 * No sequence is an asset: adding a section resizes no parent board.
 */
struct FTestLighttableToolsBoard
{
    FTestLighttableToolsBoard()
        : ArrangeSections( EArrangeSections::OnOneRow )
    {
        FirstShot = CreateShot( FirstAnimation, FirstAnimationGuid );
        SecondShot = CreateShot( SecondAnimation, SecondAnimationGuid );
        NestedShot = CreateShot( NestedAnimation, NestedAnimationGuid );
        UnplayedShot = CreateShot( UnplayedAnimation, UnplayedAnimationGuid );

        NestedBoard = Sequences.CreateBoard();
        NestedShotSection = FTestSequences::AddSection( NestedBoard, NestedShot, 0, 24 );

        UnplayedBoard = Sequences.CreateBoard();
        UnplayedShotSection = FTestSequences::AddSection( UnplayedBoard, UnplayedShot, 0, 24 );

        RootBoard = Sequences.CreateBoard();
        FirstShotSection = FTestSequences::AddSection( RootBoard, FirstShot, 0, 24 );
        SecondShotSection = FTestSequences::AddSection( RootBoard, SecondShot, 24, 24 );
        NestedBoardSection = FTestSequences::AddSection( RootBoard, NestedBoard, 48, 24 );

        BareSequencer = MakeUnique<FTestBareSequencer>( RootBoard );
        if( BareSequencer->Sequencer.IsValid() )
        {
            // Compiles the hierarchy of the played sequences
            BareSequencer->Sequencer->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::MovieSceneStructureItemsChanged );
            BareSequencer->Sequencer->ForceEvaluate();
        }
    }

    FTestLighttableToolsBoard( const FTestLighttableToolsBoard& ) = delete;
    FTestLighttableToolsBoard& operator=( const FTestLighttableToolsBoard& ) = delete;

    /** Return whether the sections are created, the Sequencer is opened, and its hierarchy is compiled with the 4 played sequences. */
    bool IsBuilt() const
    {
        if( !FirstShotSection || !SecondShotSection || !NestedBoardSection || !NestedShotSection || !UnplayedShotSection )
        {
            return false;
        }

        if( !BareSequencer.IsValid() || !BareSequencer->Sequencer.IsValid() )
        {
            return false;
        }

        // Without compiled hierarchy, the tools find no sequence, or assert
        const FMovieSceneSequenceHierarchy* CompiledHierarchy = BareSequencer->Sequencer->GetEvaluationTemplate().GetHierarchy();
        if( !CompiledHierarchy )
        {
            return false;
        }

        // The engine gives a sequence played by the root the id of its section, and combines it with the id of the section of its parent for a deeper one
        const FMovieSceneSequenceID NestedBoardID = NestedBoardSection->GetSequenceID();
        const FMovieSceneSequenceID NestedShotID = NestedShotSection->GetSequenceID().AccumulateParentID( NestedBoardID );

        return CompiledHierarchy->FindSubData( FirstShotSection->GetSequenceID() )
            && CompiledHierarchy->FindSubData( SecondShotSection->GetSequenceID() )
            && CompiledHierarchy->FindSubData( NestedBoardID )
            && CompiledHierarchy->FindSubData( NestedShotID );
    }

    /** Return the Sequencer playing the root board. */
    ISequencer* GetSequencer() const
    {
        return BareSequencer->Sequencer.Get();
    }

private:
    /** Create a test shot of 24 frames with one animation of one layer, played by a timeline section over the whole shot. */
    UShotSequence* CreateShot( UOdysseyAnimation*& OutAnimation, FGuid& OutAnimationGuid )
    {
        UShotSequence* Shot = Sequences.CreateShot();
        Shot->Resize( FramesToTicks( 24 ) );

        OutAnimation = CreateLighttableToolsAnimation( Animations );
        OutAnimationGuid = AddLighttableToolsAnimation( Shot, OutAnimation );

        return Shot;
    }

public:
    FTestArrangeSectionsSetting ArrangeSections;
    FTestSequences Sequences;
    FTestAnimations Animations;

    UBoardSequence* RootBoard = nullptr;
    UBoardSequence* NestedBoard = nullptr;
    UBoardSequence* UnplayedBoard = nullptr;
    UShotSequence* FirstShot = nullptr;
    UShotSequence* SecondShot = nullptr;
    UShotSequence* NestedShot = nullptr;
    UShotSequence* UnplayedShot = nullptr;

    UMovieSceneSubSection* FirstShotSection = nullptr;
    UMovieSceneSubSection* SecondShotSection = nullptr;
    UMovieSceneSubSection* NestedBoardSection = nullptr;
    UMovieSceneSubSection* NestedShotSection = nullptr;
    UMovieSceneSubSection* UnplayedShotSection = nullptr;

    UOdysseyAnimation* FirstAnimation = nullptr;
    UOdysseyAnimation* SecondAnimation = nullptr;
    UOdysseyAnimation* NestedAnimation = nullptr;
    UOdysseyAnimation* UnplayedAnimation = nullptr;

    FGuid FirstAnimationGuid;
    FGuid SecondAnimationGuid;
    FGuid NestedAnimationGuid;
    FGuid UnplayedAnimationGuid;

    /** Declared last: the Sequencer is closed before the animations and the sequences are destroyed. */
    TUniquePtr<FTestBareSequencer> BareSequencer;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsActivateTurnsOnEveryLayerTest, "Odyssey.Epos.TracksEditor.LighttableTools.ActivateTurnsOnEveryLayerOfTheAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsActivateTurnsOnEveryLayerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* Animation = CreateLighttableToolsAnimation( Animations, 2 );
    SetLighttableToolsStates( *this, Animation, { false, false } );
    const FGuid AnimationGuid = AddLighttableToolsAnimation( Shot, Animation );
    FTestBareSequencer BareSequencer( Shot );

    LighttableTools::Activate( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, AnimationGuid );

    TestEqual( TEXT( "The light tables of the 2 layers of the activated animation are on" ), LighttableToolsStatesToString( Animation ), FString( TEXT( "on,on" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsActivateTurnsOnEverySectionTest, "Odyssey.Epos.TracksEditor.LighttableTools.ActivateTurnsOnTheAnimationsOfEverySection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsActivateTurnsOnEverySectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* FirstAnimation = CreateLighttableToolsAnimation( Animations );
    UOdysseyAnimation* SecondAnimation = CreateLighttableToolsAnimation( Animations );
    SetLighttableToolsStates( *this, FirstAnimation, { false } );
    SetLighttableToolsStates( *this, SecondAnimation, { false } );
    const FTestLighttableToolsBinding Binding = AddLighttableToolsBinding( Shot );
    AddLighttableToolsSection( Binding.TimelineTrack, 0, 10, FirstAnimation );
    AddLighttableToolsSection( Binding.TimelineTrack, 10, 20, SecondAnimation );
    FTestBareSequencer BareSequencer( Shot );

    LighttableTools::Activate( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, Binding.AnimationGuid );

    TestEqual( TEXT( "The light table of the animation of the first timeline section is on" ), LighttableToolsStatesToString( FirstAnimation ), FString( TEXT( "on" ) ) );
    TestEqual( TEXT( "The light table of the animation of the second timeline section is on" ), LighttableToolsStatesToString( SecondAnimation ), FString( TEXT( "on" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsActivateLeavesOtherBindingsOffTest, "Odyssey.Epos.TracksEditor.LighttableTools.ActivateLeavesTheAnimationsOfTheOtherBindingsOff", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsActivateLeavesOtherBindingsOffTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* ActivatedAnimation = CreateLighttableToolsAnimation( Animations );
    UOdysseyAnimation* OtherAnimation = CreateLighttableToolsAnimation( Animations );
    SetLighttableToolsStates( *this, ActivatedAnimation, { false } );
    SetLighttableToolsStates( *this, OtherAnimation, { false } );
    const FGuid ActivatedGuid = AddLighttableToolsAnimation( Shot, ActivatedAnimation );
    AddLighttableToolsAnimation( Shot, OtherAnimation );
    FTestBareSequencer BareSequencer( Shot );

    LighttableTools::Activate( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, ActivatedGuid );

    TestEqual( TEXT( "The light table of the animation of another binding of the shot stays off" ), LighttableToolsStatesToString( OtherAnimation ), FString( TEXT( "off" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsActivateKeepsOtherSettingsTest, "Odyssey.Epos.TracksEditor.LighttableTools.ActivateKeepsTheOtherSettingsOfTheLightTable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsActivateKeepsOtherSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* Animation = CreateLighttableToolsAnimation( Animations );
    const TArray<UOdysseyLayer*> Layers = Animation->GetLayerStack()->GetLayers();
    if( !TestEqual( TEXT( "The test animation has 1 layer" ), Layers.Num(), 1 ) )
    {
        return true;
    }

    // A new light table is displayed under its layer
    FOdysseyLighttable Lighttable = Layers[0]->GetLighttable();
    Lighttable.bIsActivated = false;
    Lighttable.DisplayPosition = EOdysseyLighttableDisplayPosition::AboveLayer;
    Layers[0]->SetLighttable( Lighttable );
    const FGuid AnimationGuid = AddLighttableToolsAnimation( Shot, Animation );
    FTestBareSequencer BareSequencer( Shot );

    LighttableTools::Activate( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, AnimationGuid );

    TestTrue( TEXT( "The activated light table is still displayed above its layer" ), Layers[0]->GetLighttable().DisplayPosition == EOdysseyLighttableDisplayPosition::AboveLayer );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsActivateSkipsSectionWithoutAnimationTest, "Odyssey.Epos.TracksEditor.LighttableTools.ActivateSkipsASectionWithoutAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsActivateSkipsSectionWithoutAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* Animation = CreateLighttableToolsAnimation( Animations );
    SetLighttableToolsStates( *this, Animation, { false } );
    const FTestLighttableToolsBinding Binding = AddLighttableToolsBinding( Shot );
    AddLighttableToolsSection( Binding.TimelineTrack, 0, 10, nullptr );
    AddLighttableToolsSection( Binding.TimelineTrack, 10, 20, Animation );
    FTestBareSequencer BareSequencer( Shot );

    LighttableTools::Activate( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, Binding.AnimationGuid );

    TestEqual( TEXT( "The light table of the animation of the section following a section without animation is on" ), LighttableToolsStatesToString( Animation ), FString( TEXT( "on" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsDeactivateTurnsOffEveryLayerTest, "Odyssey.Epos.TracksEditor.LighttableTools.DeactivateTurnsOffEveryLayerOfTheAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsDeactivateTurnsOffEveryLayerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* Animation = CreateLighttableToolsAnimation( Animations, 2 );
    SetLighttableToolsStates( *this, Animation, { true, true } );
    const FGuid AnimationGuid = AddLighttableToolsAnimation( Shot, Animation );
    FTestBareSequencer BareSequencer( Shot );

    LighttableTools::Deactivate( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, AnimationGuid );

    TestEqual( TEXT( "The light tables of the 2 layers of the deactivated animation are off" ), LighttableToolsStatesToString( Animation ), FString( TEXT( "off,off" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsDeactivateTurnsOffEverySectionTest, "Odyssey.Epos.TracksEditor.LighttableTools.DeactivateTurnsOffTheAnimationsOfEverySection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsDeactivateTurnsOffEverySectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* FirstAnimation = CreateLighttableToolsAnimation( Animations );
    UOdysseyAnimation* SecondAnimation = CreateLighttableToolsAnimation( Animations );
    SetLighttableToolsStates( *this, FirstAnimation, { true } );
    SetLighttableToolsStates( *this, SecondAnimation, { true } );
    const FTestLighttableToolsBinding Binding = AddLighttableToolsBinding( Shot );
    AddLighttableToolsSection( Binding.TimelineTrack, 0, 10, FirstAnimation );
    AddLighttableToolsSection( Binding.TimelineTrack, 10, 20, SecondAnimation );
    FTestBareSequencer BareSequencer( Shot );

    LighttableTools::Deactivate( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, Binding.AnimationGuid );

    TestEqual( TEXT( "The light table of the animation of the first timeline section is off" ), LighttableToolsStatesToString( FirstAnimation ), FString( TEXT( "off" ) ) );
    TestEqual( TEXT( "The light table of the animation of the second timeline section is off" ), LighttableToolsStatesToString( SecondAnimation ), FString( TEXT( "off" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsDeactivateLeavesOtherBindingsOnTest, "Odyssey.Epos.TracksEditor.LighttableTools.DeactivateLeavesTheAnimationsOfTheOtherBindingsOn", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsDeactivateLeavesOtherBindingsOnTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* DeactivatedAnimation = CreateLighttableToolsAnimation( Animations );
    UOdysseyAnimation* OtherAnimation = CreateLighttableToolsAnimation( Animations );
    SetLighttableToolsStates( *this, DeactivatedAnimation, { true } );
    SetLighttableToolsStates( *this, OtherAnimation, { true } );
    const FGuid DeactivatedGuid = AddLighttableToolsAnimation( Shot, DeactivatedAnimation );
    AddLighttableToolsAnimation( Shot, OtherAnimation );
    FTestBareSequencer BareSequencer( Shot );

    LighttableTools::Deactivate( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, DeactivatedGuid );

    TestEqual( TEXT( "The light table of the animation of another binding of the shot stays on" ), LighttableToolsStatesToString( OtherAnimation ), FString( TEXT( "on" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsDeactivateKeepsOtherSettingsTest, "Odyssey.Epos.TracksEditor.LighttableTools.DeactivateKeepsTheOtherSettingsOfTheLightTable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsDeactivateKeepsOtherSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* Animation = CreateLighttableToolsAnimation( Animations );
    const TArray<UOdysseyLayer*> Layers = Animation->GetLayerStack()->GetLayers();
    if( !TestEqual( TEXT( "The test animation has 1 layer" ), Layers.Num(), 1 ) )
    {
        return true;
    }

    // A new light table is displayed under its layer
    FOdysseyLighttable Lighttable = Layers[0]->GetLighttable();
    Lighttable.bIsActivated = true;
    Lighttable.DisplayPosition = EOdysseyLighttableDisplayPosition::AboveLayer;
    Layers[0]->SetLighttable( Lighttable );
    const FGuid AnimationGuid = AddLighttableToolsAnimation( Shot, Animation );
    FTestBareSequencer BareSequencer( Shot );

    LighttableTools::Deactivate( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, AnimationGuid );

    TestTrue( TEXT( "The deactivated light table is still displayed above its layer" ), Layers[0]->GetLighttable().DisplayPosition == EOdysseyLighttableDisplayPosition::AboveLayer );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsDeactivateSkipsSectionWithoutAnimationTest, "Odyssey.Epos.TracksEditor.LighttableTools.DeactivateSkipsASectionWithoutAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsDeactivateSkipsSectionWithoutAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* Animation = CreateLighttableToolsAnimation( Animations );
    SetLighttableToolsStates( *this, Animation, { true } );
    const FTestLighttableToolsBinding Binding = AddLighttableToolsBinding( Shot );
    AddLighttableToolsSection( Binding.TimelineTrack, 0, 10, nullptr );
    AddLighttableToolsSection( Binding.TimelineTrack, 10, 20, Animation );
    FTestBareSequencer BareSequencer( Shot );

    LighttableTools::Deactivate( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, Binding.AnimationGuid );

    TestEqual( TEXT( "The light table of the animation of the section following a section without animation is off" ), LighttableToolsStatesToString( Animation ), FString( TEXT( "off" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsGetStateIsOneWhenEveryLayerIsOnTest, "Odyssey.Epos.TracksEditor.LighttableTools.GetStateIsOneWhenEveryLayerIsOn", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsGetStateIsOneWhenEveryLayerIsOnTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* Animation = CreateLighttableToolsAnimation( Animations, 2 );
    SetLighttableToolsStates( *this, Animation, { true, true } );
    const FGuid AnimationGuid = AddLighttableToolsAnimation( Shot, Animation );
    FTestBareSequencer BareSequencer( Shot );

    const int32 State = LighttableTools::GetState( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, AnimationGuid );

    TestEqual( TEXT( "The state of an animation whose 2 light tables are on is 1" ), State, 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsGetStateIsZeroWhenEveryLayerIsOffTest, "Odyssey.Epos.TracksEditor.LighttableTools.GetStateIsZeroWhenEveryLayerIsOff", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsGetStateIsZeroWhenEveryLayerIsOffTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* Animation = CreateLighttableToolsAnimation( Animations, 2 );
    SetLighttableToolsStates( *this, Animation, { false, false } );
    const FGuid AnimationGuid = AddLighttableToolsAnimation( Shot, Animation );
    FTestBareSequencer BareSequencer( Shot );

    const int32 State = LighttableTools::GetState( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, AnimationGuid );

    TestEqual( TEXT( "The state of an animation whose 2 light tables are off is 0" ), State, 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsGetStateIsMinusOneWhenLayersDifferTest, "Odyssey.Epos.TracksEditor.LighttableTools.GetStateIsMinusOneWhenTheLayersDiffer", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsGetStateIsMinusOneWhenLayersDifferTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* Animation = CreateLighttableToolsAnimation( Animations, 2 );
    SetLighttableToolsStates( *this, Animation, { true, false } );
    const FGuid AnimationGuid = AddLighttableToolsAnimation( Shot, Animation );
    FTestBareSequencer BareSequencer( Shot );

    const int32 State = LighttableTools::GetState( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, AnimationGuid );

    TestEqual( TEXT( "The state of an animation with one light table on and one off is -1" ), State, -1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsGetStateIsMinusOneWhenSectionsDifferTest, "Odyssey.Epos.TracksEditor.LighttableTools.GetStateIsMinusOneWhenTheAnimationsOfTheSectionsDiffer", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsGetStateIsMinusOneWhenSectionsDifferTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* FirstAnimation = CreateLighttableToolsAnimation( Animations );
    UOdysseyAnimation* SecondAnimation = CreateLighttableToolsAnimation( Animations );
    SetLighttableToolsStates( *this, FirstAnimation, { true } );
    SetLighttableToolsStates( *this, SecondAnimation, { false } );
    const FTestLighttableToolsBinding Binding = AddLighttableToolsBinding( Shot );
    AddLighttableToolsSection( Binding.TimelineTrack, 0, 10, FirstAnimation );
    AddLighttableToolsSection( Binding.TimelineTrack, 10, 20, SecondAnimation );
    FTestBareSequencer BareSequencer( Shot );

    const int32 State = LighttableTools::GetState( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, Binding.AnimationGuid );

    TestEqual( TEXT( "The state of a timeline whose first animation is on and second animation is off is -1" ), State, -1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsGetStateIsMinusOneWithoutTimelineTest, "Odyssey.Epos.TracksEditor.LighttableTools.GetStateIsMinusOneWithoutTimeline", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsGetStateIsMinusOneWithoutTimelineTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FGuid AnimationGuid = Shot->GetMovieScene()->AddPossessable( FString( TEXT( "Animation" ) ), AOdysseyAnimationActor::StaticClass() );
    FTestBareSequencer BareSequencer( Shot );

    const int32 State = LighttableTools::GetState( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, AnimationGuid );

    TestEqual( TEXT( "The state of a binding without timeline is -1" ), State, -1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsGetStateReadsTheBindingTest, "Odyssey.Epos.TracksEditor.LighttableTools.GetStateReadsOnlyTheAnimationOfTheBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsGetStateReadsTheBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* OnAnimation = CreateLighttableToolsAnimation( Animations );
    UOdysseyAnimation* OffAnimation = CreateLighttableToolsAnimation( Animations );
    SetLighttableToolsStates( *this, OnAnimation, { true } );
    SetLighttableToolsStates( *this, OffAnimation, { false } );
    AddLighttableToolsAnimation( Shot, OnAnimation );
    const FGuid OffGuid = AddLighttableToolsAnimation( Shot, OffAnimation );
    FTestBareSequencer BareSequencer( Shot );

    const int32 State = LighttableTools::GetState( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, OffGuid );

    TestEqual( TEXT( "The state of the binding whose animation is off is 0 while the animation of another binding is on" ), State, 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsIsOnIsTrueWhenOneLayerIsOnTest, "Odyssey.Epos.TracksEditor.LighttableTools.IsOnIsTrueWhenOneLayerIsOn", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsIsOnIsTrueWhenOneLayerIsOnTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* Animation = CreateLighttableToolsAnimation( Animations, 2 );
    // The layer which is on is the last one read
    SetLighttableToolsStates( *this, Animation, { false, true } );
    const FGuid AnimationGuid = AddLighttableToolsAnimation( Shot, Animation );
    FTestBareSequencer BareSequencer( Shot );

    TestTrue( TEXT( "An animation with one light table off and one on is on" ), LighttableTools::IsOn( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, AnimationGuid ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsIsOnIsFalseWhenEveryLayerIsOffTest, "Odyssey.Epos.TracksEditor.LighttableTools.IsOnIsFalseWhenEveryLayerIsOff", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsIsOnIsFalseWhenEveryLayerIsOffTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* Animation = CreateLighttableToolsAnimation( Animations, 2 );
    SetLighttableToolsStates( *this, Animation, { false, false } );
    const FGuid AnimationGuid = AddLighttableToolsAnimation( Shot, Animation );
    FTestBareSequencer BareSequencer( Shot );

    TestFalse( TEXT( "An animation whose 2 light tables are off is not on" ), LighttableTools::IsOn( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, AnimationGuid ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsIsOnReadsEverySectionTest, "Odyssey.Epos.TracksEditor.LighttableTools.IsOnIsTrueWhenTheAnimationOfTheLastSectionIsOn", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsIsOnReadsEverySectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* FirstAnimation = CreateLighttableToolsAnimation( Animations );
    UOdysseyAnimation* SecondAnimation = CreateLighttableToolsAnimation( Animations );
    SetLighttableToolsStates( *this, FirstAnimation, { false } );
    SetLighttableToolsStates( *this, SecondAnimation, { true } );
    const FTestLighttableToolsBinding Binding = AddLighttableToolsBinding( Shot );
    AddLighttableToolsSection( Binding.TimelineTrack, 0, 10, FirstAnimation );
    AddLighttableToolsSection( Binding.TimelineTrack, 10, 20, SecondAnimation );
    FTestBareSequencer BareSequencer( Shot );

    TestTrue( TEXT( "A timeline whose first animation is off and second animation is on is on" ), LighttableTools::IsOn( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, Binding.AnimationGuid ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsIsOnIsFalseWithoutTimelineTest, "Odyssey.Epos.TracksEditor.LighttableTools.IsOnIsFalseWithoutTimeline", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsIsOnIsFalseWithoutTimelineTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const FGuid AnimationGuid = Shot->GetMovieScene()->AddPossessable( FString( TEXT( "Animation" ) ), AOdysseyAnimationActor::StaticClass() );
    FTestBareSequencer BareSequencer( Shot );

    TestFalse( TEXT( "A binding without timeline is not on" ), LighttableTools::IsOn( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, AnimationGuid ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsIsOffIsTrueWhenEveryLayerIsOffTest, "Odyssey.Epos.TracksEditor.LighttableTools.IsOffIsTrueWhenEveryLayerIsOff", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsIsOffIsTrueWhenEveryLayerIsOffTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* Animation = CreateLighttableToolsAnimation( Animations, 2 );
    SetLighttableToolsStates( *this, Animation, { false, false } );
    const FGuid AnimationGuid = AddLighttableToolsAnimation( Shot, Animation );
    FTestBareSequencer BareSequencer( Shot );

    TestTrue( TEXT( "An animation whose 2 light tables are off is off" ), LighttableTools::IsOff( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, AnimationGuid ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsIsOffIsFalseWhenOneLayerIsOnTest, "Odyssey.Epos.TracksEditor.LighttableTools.IsOffIsFalseWhenOneLayerIsOn", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsIsOffIsFalseWhenOneLayerIsOnTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* Animation = CreateLighttableToolsAnimation( Animations, 2 );
    SetLighttableToolsStates( *this, Animation, { false, true } );
    const FGuid AnimationGuid = AddLighttableToolsAnimation( Shot, Animation );
    FTestBareSequencer BareSequencer( Shot );

    TestFalse( TEXT( "An animation with one light table off and one on is not off" ), LighttableTools::IsOff( *BareSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, AnimationGuid ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsActivateInRootShotTest, "Odyssey.Epos.TracksEditor.LighttableTools.ActivateOfBindingTurnsOnTheAnimationOfTheRootShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsActivateInRootShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* Animation = CreateLighttableToolsAnimation( Animations );
    SetLighttableToolsStates( *this, Animation, { false } );
    const FGuid AnimationGuid = AddLighttableToolsAnimation( Shot, Animation );
    FTestBareSequencer BareSequencer( Shot );

    LighttableTools::Activate( BareSequencer.Sequencer.Get(), AnimationGuid );

    TestEqual( TEXT( "The light table of the animation of the shot opened in the Sequencer is on" ), LighttableToolsStatesToString( Animation ), FString( TEXT( "on" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsDeactivateInRootShotTest, "Odyssey.Epos.TracksEditor.LighttableTools.DeactivateOfBindingTurnsOffTheAnimationOfTheRootShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsDeactivateInRootShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* Animation = CreateLighttableToolsAnimation( Animations );
    SetLighttableToolsStates( *this, Animation, { true } );
    const FGuid AnimationGuid = AddLighttableToolsAnimation( Shot, Animation );
    FTestBareSequencer BareSequencer( Shot );

    LighttableTools::Deactivate( BareSequencer.Sequencer.Get(), AnimationGuid );

    TestEqual( TEXT( "The light table of the animation of the shot opened in the Sequencer is off" ), LighttableToolsStatesToString( Animation ), FString( TEXT( "off" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsGetStateInRootShotTest, "Odyssey.Epos.TracksEditor.LighttableTools.GetStateOfBindingReadsTheAnimationOfTheRootShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsGetStateInRootShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestAnimations Animations;
    UShotSequence* Shot = Sequences.CreateShot();
    UOdysseyAnimation* Animation = CreateLighttableToolsAnimation( Animations );
    SetLighttableToolsStates( *this, Animation, { true } );
    const FGuid AnimationGuid = AddLighttableToolsAnimation( Shot, Animation );
    FTestBareSequencer BareSequencer( Shot );

    const int32 State = LighttableTools::GetState( BareSequencer.Sequencer.Get(), AnimationGuid );

    TestEqual( TEXT( "The state of the animation of the shot opened in the Sequencer, whose light table is on, is 1" ), State, 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsActivateInFocusedShotTest, "Odyssey.Epos.TracksEditor.LighttableTools.ActivateOfBindingTurnsOnTheAnimationOfTheShotFocusedInABoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsActivateInFocusedShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestLighttableToolsBoard Board;
    if( !TestTrue( TEXT( "The board of the test is built" ), Board.IsBuilt() ) )
    {
        return true;
    }

    SetLighttableToolsStates( *this, Board.FirstAnimation, { false } );
    ISequencer* Sequencer = Board.GetSequencer();
    Sequencer->FocusSequenceInstance( *Board.FirstShotSection );
    Sequencer->ForceEvaluate();
    if( !TestTrue( TEXT( "The first shot is the focused sequence once its section is focused" ), Sequencer->GetFocusedMovieSceneSequence() == Board.FirstShot ) )
    {
        return true;
    }

    // The binding is one of the focused shot: the root board has no binding
    LighttableTools::Activate( Sequencer, Board.FirstAnimationGuid );

    TestEqual( TEXT( "The light table of the animation of the focused shot is on" ), LighttableToolsStatesToString( Board.FirstAnimation ), FString( TEXT( "on" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsActivateInSectionTest, "Odyssey.Epos.TracksEditor.LighttableTools.ActivateInSectionTurnsOnTheAnimationOfTheShotOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsActivateInSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestLighttableToolsBoard Board;
    if( !TestTrue( TEXT( "The board of the test is built" ), Board.IsBuilt() ) )
    {
        return true;
    }

    SetLighttableToolsStates( *this, Board.SecondAnimation, { false } );

    LighttableTools::Activate( Board.GetSequencer(), *Board.SecondShotSection, Board.SecondAnimationGuid );

    TestEqual( TEXT( "The light table of the animation of the shot of the second section of the board is on" ), LighttableToolsStatesToString( Board.SecondAnimation ), FString( TEXT( "on" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsDeactivateInSectionTest, "Odyssey.Epos.TracksEditor.LighttableTools.DeactivateInSectionTurnsOffTheAnimationOfTheShotOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsDeactivateInSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestLighttableToolsBoard Board;
    if( !TestTrue( TEXT( "The board of the test is built" ), Board.IsBuilt() ) )
    {
        return true;
    }

    SetLighttableToolsStates( *this, Board.SecondAnimation, { true } );

    LighttableTools::Deactivate( Board.GetSequencer(), *Board.SecondShotSection, Board.SecondAnimationGuid );

    TestEqual( TEXT( "The light table of the animation of the shot of the second section of the board is off" ), LighttableToolsStatesToString( Board.SecondAnimation ), FString( TEXT( "off" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsGetStateInSectionTest, "Odyssey.Epos.TracksEditor.LighttableTools.GetStateInSectionReadsTheAnimationOfTheShotOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsGetStateInSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestLighttableToolsBoard Board;
    if( !TestTrue( TEXT( "The board of the test is built" ), Board.IsBuilt() ) )
    {
        return true;
    }

    SetLighttableToolsStates( *this, Board.SecondAnimation, { true } );

    const int32 State = LighttableTools::GetState( Board.GetSequencer(), *Board.SecondShotSection, Board.SecondAnimationGuid );

    TestEqual( TEXT( "The state of the animation of the shot of the second section of the board, whose light table is on, is 1" ), State, 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsGetStateInUnplayedSectionTest, "Odyssey.Epos.TracksEditor.LighttableTools.GetStateInSectionIsMinusOneWhenTheSectionIsNotPlayed", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsGetStateInUnplayedSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestLighttableToolsBoard Board;
    if( !TestTrue( TEXT( "The board of the test is built" ), Board.IsBuilt() ) )
    {
        return true;
    }

    // The state of this animation is 1 when its shot is asked directly
    SetLighttableToolsStates( *this, Board.UnplayedAnimation, { true } );

    const int32 State = LighttableTools::GetState( Board.GetSequencer(), *Board.UnplayedShotSection, Board.UnplayedAnimationGuid );

    TestEqual( TEXT( "The state asked through a section of a board the Sequencer does not play is -1" ), State, -1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsActivateInUnplayedSectionTest, "Odyssey.Epos.TracksEditor.LighttableTools.ActivateInSectionDoesNothingWhenTheSectionIsNotPlayed", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsActivateInUnplayedSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestLighttableToolsBoard Board;
    if( !TestTrue( TEXT( "The board of the test is built" ), Board.IsBuilt() ) )
    {
        return true;
    }

    SetLighttableToolsStates( *this, Board.UnplayedAnimation, { false } );

    LighttableTools::Activate( Board.GetSequencer(), *Board.UnplayedShotSection, Board.UnplayedAnimationGuid );

    TestEqual( TEXT( "The light table of the animation of a shot of a board the Sequencer does not play stays off" ), LighttableToolsStatesToString( Board.UnplayedAnimation ), FString( TEXT( "off" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsDeactivateInUnplayedSectionTest, "Odyssey.Epos.TracksEditor.LighttableTools.DeactivateInSectionDoesNothingWhenTheSectionIsNotPlayed", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsDeactivateInUnplayedSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestLighttableToolsBoard Board;
    if( !TestTrue( TEXT( "The board of the test is built" ), Board.IsBuilt() ) )
    {
        return true;
    }

    SetLighttableToolsStates( *this, Board.UnplayedAnimation, { true } );

    LighttableTools::Deactivate( Board.GetSequencer(), *Board.UnplayedShotSection, Board.UnplayedAnimationGuid );

    TestEqual( TEXT( "The light table of the animation of a shot of a board the Sequencer does not play stays on" ), LighttableToolsStatesToString( Board.UnplayedAnimation ), FString( TEXT( "on" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsDeactivateAllInBoardTest, "Odyssey.Epos.TracksEditor.LighttableTools.DeactivateAllTurnsOffTheAnimationsOfEveryShotOfTheBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsDeactivateAllInBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestLighttableToolsBoard Board;
    if( !TestTrue( TEXT( "The board of the test is built" ), Board.IsBuilt() ) )
    {
        return true;
    }

    SetLighttableToolsStates( *this, Board.FirstAnimation, { true } );
    SetLighttableToolsStates( *this, Board.SecondAnimation, { true } );

    LighttableTools::Deactivate( Board.GetSequencer() );

    TestEqual( TEXT( "The light table of the animation of the first shot of the board is off" ), LighttableToolsStatesToString( Board.FirstAnimation ), FString( TEXT( "off" ) ) );
    TestEqual( TEXT( "The light table of the animation of the second shot of the board is off" ), LighttableToolsStatesToString( Board.SecondAnimation ), FString( TEXT( "off" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorLighttableToolsDeactivateAllInNestedBoardTest, "Odyssey.Epos.TracksEditor.LighttableTools.DeactivateAllTurnsOffTheAnimationOfTheShotOfANestedBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorLighttableToolsDeactivateAllInNestedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestLighttableToolsBoard Board;
    if( !TestTrue( TEXT( "The board of the test is built" ), Board.IsBuilt() ) )
    {
        return true;
    }

    SetLighttableToolsStates( *this, Board.NestedAnimation, { true } );

    LighttableTools::Deactivate( Board.GetSequencer() );

    TestEqual( TEXT( "The light table of the animation of the shot of the board played by the root board is off" ), LighttableToolsStatesToString( Board.NestedAnimation ), FString( TEXT( "off" ) ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
