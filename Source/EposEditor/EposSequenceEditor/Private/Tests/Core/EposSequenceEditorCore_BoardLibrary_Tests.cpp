// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the Blueprint library of the boards (UBoardSequenceEditorBlueprintLibrary, Private/EposSequenceEditorBlueprintLibrary.h):
// what the library adds to the tools it calls. The library keeps the Sequencer of the Epos sequence editor, refuses to work without it
// or without a section of a board, converts the displayed frames it receives to ticks, and converts the takes it returns.
// The tools themselves (BoardSequenceTools, CinematicBoardTrackTools, LighttableTools) are tested in the module EposTracksEditor.
//
// The functions of the library creating assets (CreateRootBoardSequence, InsertBoardSequence, InsertShotSequence, CloneSection, CreateTake,
// CreateCameraWithAnimation, CreateAnimation, ImportImageSequence) are tested in Tests/Assets/EposSequenceEditorAssets_BoardLibrary_Tests.cpp:
// only their refusals, which create nothing, are tested here.

#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "Evaluation/MovieSceneEvaluationTemplateInstance.h"
#include "Evaluation/MovieSceneSequenceHierarchy.h"
#include "GameFramework/Actor.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Internationalization/Text.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneBindingProxy.h"
#include "MovieScenePossessable.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "UObject/Package.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "EposSequenceEditorBlueprintLibrary.h"
#include "EposSequenceHelpers.h"
#include "LayerStack/Layers/LayerImageRaster/OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationActor.h"
#include "OdysseyAnimationComponent.h"
#include "OdysseyAnimationTimelineSection.h"
#include "OdysseyAnimationTimelineTrack.h"
#include "OdysseyLayer.h"
#include "OdysseyLayerCell.h"
#include "OdysseyLayerStack.h"
#include "OdysseyLighttable.h"
#include "Shot/ShotSequence.h"
#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-033: the keys area of an animation shown or hidden in a locked section;
// - EPOS-BUG-055: two Sequencers opened on boards (or on shots) at the same time;
// - EPOS-BUG-064: IsAnimationCollapsed without Sequencer, or for a section which is not a section of a board;
// - EPOS-BUG-065: InsertBoardSequence / InsertShotSequence with an end frame before the start frame;
// - EPOS-BUG-146: a section which is not a section of a board given to the tools of the takes;
// - EPOS-BUG-262: an insertion while the focused sequence is a shot;
// - suspected behavior reported with these tests, which has no id in EposSuspectedBugs.md yet: the take returned by SwitchTake once the switch is done
//   (the take played before the switch, where the documentation of the function says nothing of the returned value).
// Not tested either:
// - the functions taking a section while the focused sequence is a shot: the tools then assert (BoardSequenceTools::RenameBinding)
//   or look for the section under a sequence which does not play it; the library adds no guard of its own;
// - the name of a take which has a sequence (GetDisplayName): it is the display name of the sequence, built by the naming convention;
// - CreateCameraWithAnimation and CreateAnimation without Sequencer or without section: nothing can be observed but the absence of a crash,
//   and a lost guard would create an animation asset outside any test folder;
// - the history of the actors selected by the user (ShotSequenceTools, protected): the tool creating the camera and the animation of the tests
//   of the animation cuts adds its actors to it, and this module has no access to give it back.

// Every frame below is a displayed frame: 1 displayed frame = 1000 ticks.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Leave the Epos libraries without Sequencer for the lifetime of the object, then give them back the Sequencer they had.
 *
 * The libraries keep the last Sequencer opened on a board or on a shot: an editor of an Epos sequence opened in the host editor
 * (restored at startup, for example) gives them one, and the tests of the refusals without Sequencer must not depend on it.
 * Declared first in a test: the Sequencer of the libraries is given back once every other fixture of the test is destroyed.
 *
 * Limits:
 * - it only covers the tests which open no Sequencer themselves. A test which opens a Sequencer on a board to build its state, then closes it
 *   (CreateAnimationCutWithoutSequencerCutsNothing), still requires that no editor of a board is opened in the host editor:
 *   two Sequencers on boards make the customization of the boards assert (EPOS-BUG-055);
 * - only the Sequencer of UEposSequenceEditorBlueprintLibrary is given back: a Sequencer opened by a test also replaces the one
 *   of the library of the naming convention, which is not restored.
 */
struct FTestBoardLibraryCoreNoSequencer
{
    FTestBoardLibraryCoreNoSequencer()
        : PreviousSequencer( GetBlueprintLibraryCurrentSequencer() )
    {
        GetBlueprintLibraryCurrentSequencer().Reset();
    }

    ~FTestBoardLibraryCoreNoSequencer()
    {
        GetBlueprintLibraryCurrentSequencer() = PreviousSequencer;
    }

    FTestBoardLibraryCoreNoSequencer( const FTestBoardLibraryCoreNoSequencer& ) = delete;
    FTestBoardLibraryCoreNoSequencer& operator=( const FTestBoardLibraryCoreNoSequencer& ) = delete;

    /** Take from the libraries the Sequencer a fixture of the test gave them since this object was created. */
    void ForgetSequencer() const
    {
        GetBlueprintLibraryCurrentSequencer().Reset();
    }

    /** The Sequencer the libraries had when the object was created. */
    const TWeakPtr<ISequencer> PreviousSequencer;
};

/** Return whether the Sequencer of the Epos libraries is the given one: without it, a test expecting a refusal would pass without testing anything. */
static bool
IsBoardLibraryCoreSequencer( const ISequencer* Sequencer )
{
    return Sequencer && UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().Get() == Sequencer;
}

/** Return the number of sections of the board track of a test board. */
static int32
CountBoardLibraryCoreSections( const UBoardSequence* Board )
{
    // The sections are read through the base class of the tracks
    const UMovieSceneTrack* BoardTrack = FTestSequences::GetBoardTrack( Board );

    return BoardTrack ? BoardTrack->GetAllSections().Num() : 0;
}

/**
 * A transient test board whose board track holds one section, over the frames 0 to 48, playing a shot of 48 frames without any track.
 *
 * AnimationGuid is the binding the tests of the keys areas give to the library: the section stores the state of the keys area of any binding,
 * so the shot does not hold it.
 * No Sequencer is opened: a test which needs one opens a FTestSpawningSequencer on Board.
 */
struct FTestBoardLibrarySectionBoard
{
    FTestBoardLibrarySectionBoard()
        : AnimationGuid( 0x10, 0x20, 0x30, 0x40 )
    {
        Board = Sequences.CreateBoard();
        Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
        Section = Cast<UMovieSceneCinematicBoardSection>( FTestSequences::AddSection( Board, Shot, 0, 48 ) );
    }

    FTestBoardLibrarySectionBoard( const FTestBoardLibrarySectionBoard& ) = delete;
    FTestBoardLibrarySectionBoard& operator=( const FTestBoardLibrarySectionBoard& ) = delete;

    /** Return the message of the error raised when the section of the board is not created. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "The section of the test board playing the shot is not created: the test cannot run" );
    }

    /** Return the binding of the tests of the keys areas, as the library takes it. */
    FMovieSceneBindingProxy GetAnimationProxy() const
    {
        return FMovieSceneBindingProxy( AnimationGuid, Shot );
    }

    FTestSequences Sequences;

    UBoardSequence* Board = nullptr;
    UShotSequence* Shot = nullptr;

    /** The section of the board playing Shot: [0, 48), or null if it is not created. */
    UMovieSceneCinematicBoardSection* Section = nullptr;

    /** A binding id for the keys areas of the section. */
    FGuid AnimationGuid;
};

/**
 * A transient test board whose board track holds one section, over the frames 0 to 48, playing a shot of 48 frames (FirstShot).
 *
 * The section has a second take, a shot of 24 frames (TakeShot), which it does not play. OtherShot is a shot of 24 frames which is no take of the section.
 * The shots hold no track. No Sequencer is opened: a test which needs one opens a FTestSpawningSequencer on Board.
 */
struct FTestBoardLibraryTakeBoard
{
    FTestBoardLibraryTakeBoard()
    {
        Board = Sequences.CreateBoard();
        FirstShot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
        TakeShot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
        OtherShot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );

        // A section gets a first take when it is created: the sequence it plays
        Section = Cast<UMovieSceneCinematicBoardSection>( FTestSequences::AddSection( Board, FirstShot, 0, 48 ) );
        if( Section )
        {
            Section->AddTake( FBoardSectionTake( TakeShot ) );
        }
    }

    FTestBoardLibraryTakeBoard( const FTestBoardLibraryTakeBoard& ) = delete;
    FTestBoardLibraryTakeBoard& operator=( const FTestBoardLibraryTakeBoard& ) = delete;

    /** Return the message of the error raised when the board of a test is not created. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "The section of the test board, playing the first of its 2 takes, is not created: the test cannot run" );
    }

    /** Return true if the section is created with its 2 takes, and plays the first one. */
    bool IsValid() const
    {
        return Section && Section->GetTakes().Num() == 2 && Section->GetSequence() == FirstShot;
    }

    FTestSequences Sequences;

    UBoardSequence* Board = nullptr;

    /** The shot of 48 frames the section plays: its first take. */
    UShotSequence* FirstShot = nullptr;

    /** The shot of 24 frames which is the second take of the section. */
    UShotSequence* TakeShot = nullptr;

    /** A shot of 24 frames which is not a take of the section. */
    UShotSequence* OtherShot = nullptr;

    /** The section of the board: [0, 48), or null if it is not created. */
    UMovieSceneCinematicBoardSection* Section = nullptr;
};

/**
 * A transient test board whose only section plays, over the frames 0 to 24, a shot holding the bindings of one animation:
 * the binding of an animation actor, bound to no actor, and the binding of its component, whose timeline track plays the animation over the whole shot.
 *
 * The animation has one raster layer (Layer) and no cell, and is displayed by no actor: nothing is rendered when the state of its light table changes.
 * It is created like the lower module creates its animations without cell, as a transient object in a transient package.
 * No Sequencer is opened: the tests of the refusals without Sequencer use it as is, the other ones use FTestBoardLibraryLighttableBoard.
 */
struct FTestBoardLibraryLighttableSection
{
    FTestBoardLibraryLighttableSection()
    {
        const FString PackageName = FString::Printf( TEXT( "/Temp/EposSequenceEditorTests/BoardLibraryAnimation_%s" ), *FGuid::NewGuid().ToString() );
        UPackage* Package = CreatePackage( *PackageName );
        Package->SetFlags( RF_Transient );

        Animation = NewObject<UOdysseyAnimation>( Package, TEXT( "TestAnimation" ), RF_Public | RF_Standalone | RF_Transient | RF_Transactional );
        Animation->Init( 48, 32, EOdysseyAnimationFormat::BGRA8, 24.f );
        UOdysseyLayerStack* LayerStack = Animation->GetLayerStack();
        Layer = LayerStack->AddLayer( UOdysseyAnimationLayerImageRaster::StaticClass() );
        LayerStack->SetCurrentLayer( Layer );

        Board = Sequences.CreateBoard();
        Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );

        UMovieScene* ShotMovieScene = Shot->GetMovieScene();
        AnimationGuid = ShotMovieScene->AddPossessable( FString( TEXT( "Animation" ) ), AOdysseyAnimationActor::StaticClass() );
        const FGuid ComponentGuid = ShotMovieScene->AddPossessable( FString( TEXT( "AnimationComponent" ) ), UOdysseyAnimationComponent::StaticClass() );
        ShotMovieScene->FindPossessable( ComponentGuid )->SetParent( AnimationGuid, ShotMovieScene );

        // The sections are added through the base class of the tracks
        UMovieSceneTrack* TimelineTrack = ShotMovieScene->AddTrack<UOdysseyAnimationTimelineTrack>( ComponentGuid );
        UOdysseyAnimationTimelineSection* TimelineSection = CastChecked<UOdysseyAnimationTimelineSection>( TimelineTrack->CreateNewSection() );
        TimelineSection->SetRange( FramesToRange( 0, 24 ) );
        TimelineSection->SetAnimation( Animation );
        TimelineTrack->AddSection( *TimelineSection );

        ShotSection = FTestSequences::AddSection( Board, Shot, 0, 24 );
    }

    ~FTestBoardLibraryLighttableSection()
    {
        Animation->ClearFlags( RF_Public | RF_Standalone );
        Animation->MarkAsGarbage();
    }

    FTestBoardLibraryLighttableSection( const FTestBoardLibraryLighttableSection& ) = delete;
    FTestBoardLibraryLighttableSection& operator=( const FTestBoardLibraryLighttableSection& ) = delete;

    /** Return the message of the error raised when the section of the board is not created. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "The test board playing a shot with the bindings of an animation is not created: the test cannot run" );
    }

    /** Return whether the animation has its layer and the section of the board playing the shot is created. */
    bool IsCreated() const
    {
        return Layer && ShotSection;
    }

    /** Turn on or off the light table of the layer of the animation, without the tools. */
    void SetLighttableActivated( bool bActivated ) const
    {
        FOdysseyLighttable Lighttable = Layer->GetLighttable();
        Lighttable.bIsActivated = bActivated;
        Layer->SetLighttable( Lighttable );
    }

    /** Return whether the light table of the layer of the animation is on. */
    bool IsLighttableActivated() const
    {
        return Layer->GetLighttable().bIsActivated;
    }

    /** Return the binding of the animation actor of the shot, as the library takes it. */
    FMovieSceneBindingProxy GetAnimationProxy() const
    {
        return FMovieSceneBindingProxy( AnimationGuid, Shot );
    }

    FTestSequences Sequences;

    /** The animation played by the timeline section of the shot: one raster layer, no cell. */
    UOdysseyAnimation* Animation = nullptr;

    /** The layer of the animation, or null if it is not created. */
    UOdysseyLayer* Layer = nullptr;

    UBoardSequence* Board = nullptr;
    UShotSequence* Shot = nullptr;

    /** The section of the board playing Shot: [0, 24), or null if it is not created. */
    UMovieSceneSubSection* ShotSection = nullptr;

    /** The binding of the animation actor of the shot. */
    FGuid AnimationGuid;
};

/**
 * The test board of FTestBoardLibraryLighttableSection, played by a Sequencer opened on the board.
 *
 * The Sequencer and the scope of the world are members of this struct: they are destroyed before the animation and the sequences of the base struct,
 * so the Sequencer is closed before the animation it plays is destroyed.
 */
struct FTestBoardLibraryLighttableBoard : public FTestBoardLibraryLighttableSection
{
    FTestBoardLibraryLighttableBoard()
    {
        if( !ShotSection )
        {
            return;
        }

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Board );
    }

    FTestBoardLibraryLighttableBoard( const FTestBoardLibraryLighttableBoard& ) = delete;
    FTestBoardLibraryLighttableBoard& operator=( const FTestBoardLibraryLighttableBoard& ) = delete;

    /** Return the message of the error raised when the board of a test is not built. */
    static const TCHAR* GetNotBuiltMessage()
    {
        return TEXT( "The test board playing a shot with the bindings of an animation is not built, or its Sequencer is not the one of the Epos libraries: the test cannot run" );
    }

    /**
     * Return whether the animation has its layer, the section is created, the Sequencer is opened with the board focused and its hierarchy compiled
     * with the shot, and it is the Sequencer of the Epos libraries.
     */
    bool IsBuilt() const
    {
        if( !IsCreated() || !TestSequencer.IsValid() || !TestSequencer->Sequencer.IsValid() )
        {
            return false;
        }

        const ISequencer* Sequencer = TestSequencer->Sequencer.Get();
        if( Sequencer->GetFocusedMovieSceneSequence() != Board || !IsBoardLibraryCoreSequencer( Sequencer ) )
        {
            return false;
        }

        // Without compiled hierarchy, the tools find no sequence: a test expecting no change would pass without testing anything
        const FMovieSceneSequenceHierarchy* CompiledHierarchy = TestSequencer->Sequencer->GetEvaluationTemplate().GetHierarchy();

        return CompiledHierarchy && CompiledHierarchy->FindSubData( ShotSection->GetSequenceID() );
    }

    FTestEditorWorldScope WorldScope;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

/**
 * A board played by a Sequencer, whose second shot holds a spawnable camera and one spawnable animation actor created by
 * BoardSequenceTools::CreateCameraWithAnimation:
 *
 *   Board: [0, 24) EmptyShot    [24, 72) Shot
 *
 * The board stays the focused sequence, and the time is on its frame 24, the start of Shot.
 * The animation runs at 24 frames per second, like the sequences, and its timeline section covers the whole shot:
 * the frame N of the animation is the frame N of the shot, which is the frame 24 + N of the board.
 *
 *   Layer: one cell of 10 frames: [0, 9]
 *
 * The cell is set before the animation is given to the tool: the timeline section then starts at the first frame of the animation without offset.
 * The board and its shots are in-memory assets, like the tools of BoardSequenceTools need.
 * It is the copy, for this module, of the fixture of the tests of the animation cuts of the module EposTracksEditor.
 */
struct FTestBoardLibraryAnimationCutBoard
{
    FTestBoardLibraryAnimationCutBoard()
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

        Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
        FTestSequences::AddSection( Board, Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 24 ), 0, 24 );
        Shot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 48 );
        ShotSection = FTestSequences::AddSection( Board, Shot, 24, 48 );
        if( !ShotSection )
        {
            return;
        }

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Board );
        TestSequencer->GoToFrame( 24 );

        FCameraArgs CameraArgs;
        CameraArgs.mSpawnable = true;
        FAnimationArgs AnimationArgs;
        AnimationArgs.mAnimation = Animation;
        AnimationArgs.mSpawnable = true;
        BoardSequenceTools::CreateCameraWithAnimation( TestSequencer->Sequencer.Get(), *ShotSection, FrameToTick( 24 ), CameraArgs, AnimationArgs );
        TestSequencer->Refresh();

        const TArray<FGuid> AnimationBindings = BoardSequenceHelpers::GetAnimationBindings( TestSequencer->GetPlayer(), *ShotSection, MovieSceneSequenceID::Root );
        if( AnimationBindings.Num() == 1 )
        {
            AnimationBinding = AnimationBindings[0];
        }
    }

    FTestBoardLibraryAnimationCutBoard( const FTestBoardLibraryAnimationCutBoard& ) = delete;
    FTestBoardLibraryAnimationCutBoard& operator=( const FTestBoardLibraryAnimationCutBoard& ) = delete;

    /** Return the message of the error raised when the board of a test is not built. */
    static const TCHAR* GetNotBuiltMessage()
    {
        return TEXT( "The test board playing a shot with an animation actor, whose animation holds one cell of 10 frames, is not built: the test cannot run" );
    }

    /** Return whether the board is still the focused sequence, the shot has its animation binding, and Layer its cell of 10 frames. */
    bool IsBuilt() const
    {
        if( !TestSequencer.IsValid() || !AnimationBinding.IsValid() )
        {
            return false;
        }

        if( TestSequencer->Sequencer->GetFocusedMovieSceneSequence() != Board )
        {
            return false;
        }

        const TArray<UOdysseyLayerCell*>& Cells = Layer->GetCells();

        return Cells.Num() == 1 && Cells[0]->GetExposure() == 10;
    }

    /** Return the binding of the animation actor of the shot, as the library takes it. */
    FMovieSceneBindingProxy GetAnimationProxy() const
    {
        return FMovieSceneBindingProxy( AnimationBinding, Shot );
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSequences Sequences;
    FTestAnimations Animations;
    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;

    UOdysseyAnimation* Animation = nullptr;
    UOdysseyLayer* Layer = nullptr;
    UBoardSequence* Board = nullptr;
    UShotSequence* Shot = nullptr;

    /** The section of the board playing Shot: [24, 72), or null if it is not created. */
    UMovieSceneSubSection* ShotSection = nullptr;

    /** The binding of the animation actor of the shot, invalid if it is not created. */
    FGuid AnimationBinding;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// GetRootBoardSequence, GetFocusedBoardSequence
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryGetRootBoardSequenceIsNullWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.GetRootBoardSequenceIsNullWithoutSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryGetRootBoardSequenceIsNullWithoutSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryCoreNoSequencer NoSequencer;

    TestNull( TEXT( "No root board is returned while no Sequencer is opened on an Epos sequence" ), UBoardSequenceEditorBlueprintLibrary::GetRootBoardSequence() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryGetFocusedBoardSequenceIsNullWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.GetFocusedBoardSequenceIsNullWithoutSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryGetFocusedBoardSequenceIsNullWithoutSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryCoreNoSequencer NoSequencer;

    TestNull( TEXT( "No focused board is returned while no Sequencer is opened on an Epos sequence" ), UBoardSequenceEditorBlueprintLibrary::GetFocusedBoardSequence() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryGetRootBoardSequenceIsTheRootBoardWhileItsShotIsFocusedTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.GetRootBoardSequenceIsTheRootBoardWhileShotIsFocusedUnderIt", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryGetRootBoardSequenceIsTheRootBoardWhileItsShotIsFocusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    if( !Hierarchy.FocusSection( 1 ) )
    {
        AddError( TEXT( "The leaf shot of the hierarchy of 2 boards is not focused: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The root board of the library is the board the Sequencer is opened on, while the shot played by its inner board is focused" ), UBoardSequenceEditorBlueprintLibrary::GetRootBoardSequence() == Hierarchy.Boards[0] );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryGetRootBoardSequenceIsNullWhenTheRootIsAShotTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.GetRootBoardSequenceIsNullWhenTheRootSequenceIsShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryGetRootBoardSequenceIsNullWhenTheRootIsAShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    if( !IsBoardLibraryCoreSequencer( TestSequencer.Sequencer.Get() ) )
    {
        AddError( TEXT( "The Sequencer opened on the test shot is not the one of the Epos libraries: the test cannot run" ) );
        return true;
    }

    TestNull( TEXT( "No root board is returned while the Sequencer is opened on a shot" ), UBoardSequenceEditorBlueprintLibrary::GetRootBoardSequence() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryGetFocusedBoardSequenceIsTheFocusedInnerBoardTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.GetFocusedBoardSequenceIsTheBoardFocusedUnderTheRootBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryGetFocusedBoardSequenceIsTheFocusedInnerBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    if( !Hierarchy.FocusSection( 0 ) )
    {
        AddError( TEXT( "The inner board of the hierarchy of 2 boards is not focused: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The focused board of the library is the inner board, once the section of the root board playing it is focused" ), UBoardSequenceEditorBlueprintLibrary::GetFocusedBoardSequence() == Hierarchy.Boards[1] );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryGetFocusedBoardSequenceIsNullWhileAShotIsFocusedTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.GetFocusedBoardSequenceIsNullWhileShotIsFocused", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryGetFocusedBoardSequenceIsNullWhileAShotIsFocusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() || !IsBoardLibraryCoreSequencer( Hierarchy.GetSequencer() ) )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s), or its Sequencer is not the one of the Epos libraries: the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    if( !Hierarchy.FocusSection( 1 ) )
    {
        AddError( TEXT( "The leaf shot of the hierarchy of 2 boards is not focused: the test cannot run" ) );
        return true;
    }

    TestNull( TEXT( "No focused board is returned while the shot played by the inner board is focused" ), UBoardSequenceEditorBlueprintLibrary::GetFocusedBoardSequence() );

    return true;
}

//---
// InsertBoardSequence, InsertShotSequence, CloneSection: the refusals, which create no asset
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryInsertBoardSequenceWithoutSequencerIsNullTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.InsertBoardSequenceWithoutSequencerReturnsNoSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryInsertBoardSequenceWithoutSequencerIsNullTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryCoreNoSequencer NoSequencer;

    TestNull( TEXT( "No section is returned by the insertion of a board over the frames 0 to 48 while no Sequencer is opened" ), UBoardSequenceEditorBlueprintLibrary::InsertBoardSequence( 0, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryInsertShotSequenceWithoutSequencerIsNullTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.InsertShotSequenceWithoutSequencerReturnsNoSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryInsertShotSequenceWithoutSequencerIsNullTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryCoreNoSequencer NoSequencer;

    TestNull( TEXT( "No section is returned by the insertion of a shot over the frames 0 to 48 while no Sequencer is opened" ), UBoardSequenceEditorBlueprintLibrary::InsertShotSequence( 0, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryCloneSectionWithoutSequencerClonesNothingTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.CloneSectionWithoutSequencerClonesNothing", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryCloneSectionWithoutSequencerClonesNothingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryCoreNoSequencer NoSequencer;
    FTestBoardLibrarySectionBoard TestBoard;
    if( !TestBoard.Section )
    {
        AddError( FTestBoardLibrarySectionBoard::GetNotCreatedMessage() );
        return true;
    }

    const UMovieSceneSubSection* ClonedSection = UBoardSequenceEditorBlueprintLibrary::CloneSection( TestBoard.Section, 60 );

    TestNull( TEXT( "No section is returned by the clone of a section while no Sequencer is opened" ), ClonedSection );
    TestEqual( TEXT( "The board still has its only section once its clone is asked while no Sequencer is opened" ), CountBoardLibraryCoreSections( TestBoard.Board ), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryCloneSectionOfNoSectionIsNullTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.CloneSectionOfNoSectionClonesNothing", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryCloneSectionOfNoSectionIsNullTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibrarySectionBoard TestBoard;
    if( !TestBoard.Section )
    {
        AddError( FTestBoardLibrarySectionBoard::GetNotCreatedMessage() );
        return true;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );
    if( !IsBoardLibraryCoreSequencer( TestSequencer.Sequencer.Get() ) )
    {
        AddError( TEXT( "The Sequencer opened on the test board is not the one of the Epos libraries: the test cannot run" ) );
        return true;
    }

    const UMovieSceneSubSection* ClonedSection = UBoardSequenceEditorBlueprintLibrary::CloneSection( nullptr, 60 );

    TestNull( TEXT( "No section is returned by the clone asked without section" ), ClonedSection );
    TestEqual( TEXT( "The focused board still has its only section once a clone is asked without section" ), CountBoardLibraryCoreSections( TestBoard.Board ), 1 );

    return true;
}

//---
// ExpandAnimation, CollapseAnimation, IsAnimationExpanded, IsAnimationCollapsed
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryExpandAnimationShowsTheKeysAreaTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.ExpandAnimationShowsTheKeysAreaOfTheAnimationInTheSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryExpandAnimationShowsTheKeysAreaTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibrarySectionBoard TestBoard;
    if( !TestBoard.Section )
    {
        AddError( FTestBoardLibrarySectionBoard::GetNotCreatedMessage() );
        return true;
    }
    // The keys area of a binding the section does not know yet is shown
    TestBoard.Section->SetAnimationKeysAreaVisibility( TestBoard.AnimationGuid, false );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );

    UBoardSequenceEditorBlueprintLibrary::ExpandAnimation( TestBoard.Section, TestBoard.GetAnimationProxy() );

    TestTrue( TEXT( "The hidden keys area of the animation is shown in the section once the animation is expanded" ), TestBoard.Section->IsAnimationKeysAreaVisible( TestBoard.AnimationGuid ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryCollapseAnimationHidesTheKeysAreaTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.CollapseAnimationHidesTheKeysAreaOfTheAnimationInTheSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryCollapseAnimationHidesTheKeysAreaTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibrarySectionBoard TestBoard;
    if( !TestBoard.Section )
    {
        AddError( FTestBoardLibrarySectionBoard::GetNotCreatedMessage() );
        return true;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );

    // The keys area of a binding the section does not know yet is shown
    UBoardSequenceEditorBlueprintLibrary::CollapseAnimation( TestBoard.Section, TestBoard.GetAnimationProxy() );

    TestFalse( TEXT( "The keys area of the animation is hidden in the section once the animation is collapsed" ), TestBoard.Section->IsAnimationKeysAreaVisible( TestBoard.AnimationGuid ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryIsAnimationExpandedIsFalseForAHiddenKeysAreaTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.IsAnimationExpandedIsFalseForHiddenKeysArea", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryIsAnimationExpandedIsFalseForAHiddenKeysAreaTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibrarySectionBoard TestBoard;
    if( !TestBoard.Section )
    {
        AddError( FTestBoardLibrarySectionBoard::GetNotCreatedMessage() );
        return true;
    }
    TestBoard.Section->SetAnimationKeysAreaVisibility( TestBoard.AnimationGuid, false );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );
    // Without Sequencer the library answers false too: the section must be the one which is read
    if( !IsBoardLibraryCoreSequencer( TestSequencer.Sequencer.Get() ) )
    {
        AddError( TEXT( "The Sequencer opened on the test board is not the one of the Epos libraries: the test cannot run" ) );
        return true;
    }

    TestFalse( TEXT( "The animation whose keys area is hidden in the section is not expanded" ), UBoardSequenceEditorBlueprintLibrary::IsAnimationExpanded( TestBoard.Section, TestBoard.GetAnimationProxy() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryIsAnimationExpandedIsTrueForAShownKeysAreaTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.IsAnimationExpandedIsTrueForShownKeysArea", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryIsAnimationExpandedIsTrueForAShownKeysAreaTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibrarySectionBoard TestBoard;
    if( !TestBoard.Section )
    {
        AddError( FTestBoardLibrarySectionBoard::GetNotCreatedMessage() );
        return true;
    }
    TestBoard.Section->SetAnimationKeysAreaVisibility( TestBoard.AnimationGuid, true );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );

    // Without Sequencer the library answers false: true shows that the section is read
    TestTrue( TEXT( "The animation whose keys area is shown in the section is expanded" ), UBoardSequenceEditorBlueprintLibrary::IsAnimationExpanded( TestBoard.Section, TestBoard.GetAnimationProxy() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryIsAnimationCollapsedIsTrueForAHiddenKeysAreaTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.IsAnimationCollapsedIsTrueForHiddenKeysArea", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryIsAnimationCollapsedIsTrueForAHiddenKeysAreaTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibrarySectionBoard TestBoard;
    if( !TestBoard.Section )
    {
        AddError( FTestBoardLibrarySectionBoard::GetNotCreatedMessage() );
        return true;
    }
    TestBoard.Section->SetAnimationKeysAreaVisibility( TestBoard.AnimationGuid, false );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );
    // Without Sequencer the library answers true too: the section must be the one which is read
    if( !IsBoardLibraryCoreSequencer( TestSequencer.Sequencer.Get() ) )
    {
        AddError( TEXT( "The Sequencer opened on the test board is not the one of the Epos libraries: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The animation whose keys area is hidden in the section is collapsed" ), UBoardSequenceEditorBlueprintLibrary::IsAnimationCollapsed( TestBoard.Section, TestBoard.GetAnimationProxy() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryIsAnimationCollapsedIsFalseForAShownKeysAreaTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.IsAnimationCollapsedIsFalseForShownKeysArea", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryIsAnimationCollapsedIsFalseForAShownKeysAreaTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibrarySectionBoard TestBoard;
    if( !TestBoard.Section )
    {
        AddError( FTestBoardLibrarySectionBoard::GetNotCreatedMessage() );
        return true;
    }
    TestBoard.Section->SetAnimationKeysAreaVisibility( TestBoard.AnimationGuid, true );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );

    TestFalse( TEXT( "The animation whose keys area is shown in the section is not collapsed" ), UBoardSequenceEditorBlueprintLibrary::IsAnimationCollapsed( TestBoard.Section, TestBoard.GetAnimationProxy() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryIsAnimationExpandedIsFalseWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.IsAnimationExpandedIsFalseWithoutSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryIsAnimationExpandedIsFalseWithoutSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryCoreNoSequencer NoSequencer;
    FTestBoardLibrarySectionBoard TestBoard;
    if( !TestBoard.Section )
    {
        AddError( FTestBoardLibrarySectionBoard::GetNotCreatedMessage() );
        return true;
    }
    TestBoard.Section->SetAnimationKeysAreaVisibility( TestBoard.AnimationGuid, true );

    TestFalse( TEXT( "The animation whose keys area is shown in the section is not told expanded while no Sequencer is opened" ), UBoardSequenceEditorBlueprintLibrary::IsAnimationExpanded( TestBoard.Section, TestBoard.GetAnimationProxy() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryCollapseAnimationWithoutSequencerKeepsTheKeysAreaTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.CollapseAnimationWithoutSequencerLeavesTheKeysAreaShown", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryCollapseAnimationWithoutSequencerKeepsTheKeysAreaTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryCoreNoSequencer NoSequencer;
    FTestBoardLibrarySectionBoard TestBoard;
    if( !TestBoard.Section )
    {
        AddError( FTestBoardLibrarySectionBoard::GetNotCreatedMessage() );
        return true;
    }
    TestBoard.Section->SetAnimationKeysAreaVisibility( TestBoard.AnimationGuid, true );

    UBoardSequenceEditorBlueprintLibrary::CollapseAnimation( TestBoard.Section, TestBoard.GetAnimationProxy() );

    TestTrue( TEXT( "The keys area of the animation is still shown in the section once its collapse is asked while no Sequencer is opened" ), TestBoard.Section->IsAnimationKeysAreaVisible( TestBoard.AnimationGuid ) );

    return true;
}

//---
// ActivateLighttable, DeactivateLighttable, GetLighttableState
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryActivateLighttableTurnsOnTheLighttableTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.ActivateLighttableTurnsOnTheLightTableOfTheAnimationOfTheShotOfTheSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryActivateLighttableTurnsOnTheLighttableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryLighttableBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestBoardLibraryLighttableBoard::GetNotBuiltMessage() );
        return true;
    }
    TestBoard.SetLighttableActivated( false );

    UBoardSequenceEditorBlueprintLibrary::ActivateLighttable( TestBoard.ShotSection, TestBoard.GetAnimationProxy() );

    TestTrue( TEXT( "The light table of the layer of the animation of the shot of the section is on once it is activated" ), TestBoard.IsLighttableActivated() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryDeactivateLighttableTurnsOffTheLighttableTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.DeactivateLighttableTurnsOffTheLightTableOfTheAnimationOfTheShotOfTheSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryDeactivateLighttableTurnsOffTheLighttableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryLighttableBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestBoardLibraryLighttableBoard::GetNotBuiltMessage() );
        return true;
    }
    TestBoard.SetLighttableActivated( true );

    UBoardSequenceEditorBlueprintLibrary::DeactivateLighttable( TestBoard.ShotSection, TestBoard.GetAnimationProxy() );

    TestFalse( TEXT( "The light table of the layer of the animation of the shot of the section is off once it is deactivated" ), TestBoard.IsLighttableActivated() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryGetLighttableStateIsOneWhenOnTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.GetLighttableStateIsOneWhenTheLightTableOfTheAnimationIsOn", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryGetLighttableStateIsOneWhenOnTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryLighttableBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestBoardLibraryLighttableBoard::GetNotBuiltMessage() );
        return true;
    }
    TestBoard.SetLighttableActivated( true );

    TestEqual( TEXT( "The state of the light table of an animation whose only layer has its light table on is 1" ), UBoardSequenceEditorBlueprintLibrary::GetLighttableState( TestBoard.ShotSection, TestBoard.GetAnimationProxy() ), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryGetLighttableStateIsZeroWhenOffTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.GetLighttableStateIsZeroWhenTheLightTableOfTheAnimationIsOff", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryGetLighttableStateIsZeroWhenOffTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryLighttableBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestBoardLibraryLighttableBoard::GetNotBuiltMessage() );
        return true;
    }
    TestBoard.SetLighttableActivated( false );

    TestEqual( TEXT( "The state of the light table of an animation whose only layer has its light table off is 0" ), UBoardSequenceEditorBlueprintLibrary::GetLighttableState( TestBoard.ShotSection, TestBoard.GetAnimationProxy() ), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryGetLighttableStateIsUndeterminedWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.GetLighttableStateIsUndeterminedWithoutSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryGetLighttableStateIsUndeterminedWithoutSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryCoreNoSequencer NoSequencer;
    FTestBoardLibraryLighttableSection TestBoard;
    if( !TestBoard.IsCreated() )
    {
        AddError( FTestBoardLibraryLighttableSection::GetNotCreatedMessage() );
        return true;
    }
    TestBoard.SetLighttableActivated( true );

    TestEqual( TEXT( "The state of a light table which is on is -1, undetermined, while no Sequencer is opened" ),UBoardSequenceEditorBlueprintLibrary::GetLighttableState( TestBoard.ShotSection, TestBoard.GetAnimationProxy() ), -1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryGetLighttableStateOfNoSectionIsUndeterminedTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.GetLighttableStateOfNoSectionIsUndetermined", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryGetLighttableStateOfNoSectionIsUndeterminedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryLighttableBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestBoardLibraryLighttableBoard::GetNotBuiltMessage() );
        return true;
    }
    TestBoard.SetLighttableActivated( true );

    TestEqual( TEXT( "The state of a light table asked without section is -1, undetermined" ), UBoardSequenceEditorBlueprintLibrary::GetLighttableState( nullptr, TestBoard.GetAnimationProxy() ), -1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryActivateLighttableWithoutSequencerKeepsItOffTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.ActivateLighttableWithoutSequencerLeavesTheLightTableOff", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryActivateLighttableWithoutSequencerKeepsItOffTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryCoreNoSequencer NoSequencer;
    FTestBoardLibraryLighttableSection TestBoard;
    if( !TestBoard.IsCreated() )
    {
        AddError( FTestBoardLibraryLighttableSection::GetNotCreatedMessage() );
        return true;
    }
    TestBoard.SetLighttableActivated( false );

    UBoardSequenceEditorBlueprintLibrary::ActivateLighttable( TestBoard.ShotSection, TestBoard.GetAnimationProxy() );

    TestFalse( TEXT( "The light table of the layer of the animation is still off once its activation is asked while no Sequencer is opened" ),TestBoard.IsLighttableActivated() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryDeactivateLighttableWithoutSequencerKeepsItOnTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.DeactivateLighttableWithoutSequencerLeavesTheLightTableOn", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryDeactivateLighttableWithoutSequencerKeepsItOnTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryCoreNoSequencer NoSequencer;
    FTestBoardLibraryLighttableSection TestBoard;
    if( !TestBoard.IsCreated() )
    {
        AddError( FTestBoardLibraryLighttableSection::GetNotCreatedMessage() );
        return true;
    }
    TestBoard.SetLighttableActivated( true );

    UBoardSequenceEditorBlueprintLibrary::DeactivateLighttable( TestBoard.ShotSection, TestBoard.GetAnimationProxy() );

    TestTrue( TEXT( "The light table of the layer of the animation is still on once its deactivation is asked while no Sequencer is opened" ),TestBoard.IsLighttableActivated() );

    return true;
}

//---
// RenameBinding
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryRenameBindingRenamesTheBindingOfTheShotTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.RenameBindingGivesTheNewNameToTheBindingOfTheShotOfTheSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryRenameBindingRenamesTheBindingOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 48 );
    UMovieScene* ShotMovieScene = Shot->GetMovieScene();
    const FGuid Binding = ShotMovieScene->AddPossessable( TEXT( "OldName" ), AActor::StaticClass() );
    UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 0, 48 );
    if( !ShotSection )
    {
        AddError( TEXT( "The section of the test board playing the shot is not created: the test cannot run" ) );
        return true;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );

    UBoardSequenceEditorBlueprintLibrary::RenameBinding( ShotSection, FMovieSceneBindingProxy( Binding, Shot ), TEXT( "NewName" ) );

    const FMovieScenePossessable* Possessable = ShotMovieScene->FindPossessable( Binding );
    if( TestNotNull( TEXT( "The renamed binding is still a binding of the shot" ), Possessable ) )
    {
        TestEqual( TEXT( "The binding of the shot played by the section has the new name" ), Possessable->GetName(), FString( TEXT( "NewName" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryRenameBindingWithoutSequencerKeepsTheNameTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.RenameBindingWithoutSequencerKeepsTheNameOfTheBinding", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryRenameBindingWithoutSequencerKeepsTheNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryCoreNoSequencer NoSequencer;
    FTestBoardLibrarySectionBoard TestBoard;
    if( !TestBoard.Section )
    {
        AddError( FTestBoardLibrarySectionBoard::GetNotCreatedMessage() );
        return true;
    }
    UMovieScene* ShotMovieScene = TestBoard.Shot->GetMovieScene();
    const FGuid Binding = ShotMovieScene->AddPossessable( TEXT( "OldName" ), AActor::StaticClass() );

    UBoardSequenceEditorBlueprintLibrary::RenameBinding( TestBoard.Section, FMovieSceneBindingProxy( Binding, TestBoard.Shot ), TEXT( "NewName" ) );

    const FMovieScenePossessable* Possessable = ShotMovieScene->FindPossessable( Binding );
    if( TestNotNull( TEXT( "The binding is still a binding of the shot" ), Possessable ) )
    {
        TestEqual( TEXT( "The binding of the shot keeps its name once its renaming is asked while no Sequencer is opened" ), Possessable->GetName(), FString( TEXT( "OldName" ) ) );
    }

    return true;
}

//---
// CreateAnimationCut
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryCreateAnimationCutCutsTheCellAtTheDisplayedFrameTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.CreateAnimationCutSplitsTheCellAtTheDisplayedFrameOfTheBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryCreateAnimationCutCutsTheCellAtTheDisplayedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryAnimationCutBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestBoardLibraryAnimationCutBoard::GetNotBuiltMessage() );
        return true;
    }

    // The frame is a displayed frame of the board: 28, which is 28000 ticks, inside the section of the shot starting at the frame 24.
    // It is the frame 4 of the shot, inside the cell [0, 9]. Taken as 28 ticks, it would be outside the section, and nothing would be cut
    UBoardSequenceEditorBlueprintLibrary::CreateAnimationCut( TestBoard.ShotSection, TestBoard.GetAnimationProxy(), 28 );
    // The focused board is notified again, now that the animation holds 2 cells
    TestBoard.TestSequencer->Refresh();

    const TArray<UOdysseyLayerCell*>& Cells = TestBoard.Layer->GetCells();
    if( TestEqual( TEXT( "The layer has 2 cells once its cell of 10 frames is cut on the displayed frame 28 of the board" ), Cells.Num(), 2 ) )
    {
        TestEqual( TEXT( "The cell before a cut on the displayed frame 28 of the board lasts the 4 frames of the shot before the cut" ), Cells[0]->GetExposure(), 4 );
        TestEqual( TEXT( "The cell after a cut on the displayed frame 28 of the board lasts the 6 frames left" ), Cells[1]->GetExposure(), 6 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryCreateAnimationCutWithoutSequencerCutsNothingTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.CreateAnimationCutWithoutSequencerCutsNothing", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryCreateAnimationCutWithoutSequencerCutsNothingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryCoreNoSequencer NoSequencer;
    FTestBoardLibraryAnimationCutBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( FTestBoardLibraryAnimationCutBoard::GetNotBuiltMessage() );
        return true;
    }
    TestBoard.TestSequencer->Close();
    NoSequencer.ForgetSequencer();

    UBoardSequenceEditorBlueprintLibrary::CreateAnimationCut( TestBoard.ShotSection, TestBoard.GetAnimationProxy(), 28 );

    TestEqual( TEXT( "The layer still has its only cell once a cut is asked after the Sequencer is closed" ), TestBoard.Layer->GetCells().Num(), 1 );

    return true;
}

//---
// Takes: IsValid, GetDisplayName, the comparison, GetTakes, GetCurrentTake
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryIsValidTellsWhetherTheTakeHasASequenceTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.IsValidTellsWhetherTheTakeHasSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryIsValidTellsWhetherTheTakeHasASequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();

    TestTrue( TEXT( "A take of a shot is valid" ), UBoardSequenceEditorBlueprintLibrary::IsValid( FBoardSectionTake( Shot ) ) );
    TestFalse( TEXT( "A take without sequence is not valid" ), UBoardSequenceEditorBlueprintLibrary::IsValid( FBoardSectionTake() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryDisplayNameOfTakeWithoutSequenceIsEmptyTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.DisplayNameOfTakeWithoutSequenceIsEmpty", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryDisplayNameOfTakeWithoutSequenceIsEmptyTest::RunTest( const FString& Parameters )
{
    const FText DisplayName = UBoardSequenceEditorBlueprintLibrary::GetDisplayName( FBoardSectionTake() );

    TestEqual( TEXT( "The display name of a take without sequence is empty" ), DisplayName.ToString(), FString() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryEqualComparesTheSequencesOfTheTakesTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.EqualComparesTheSequencesOfTheTakes", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryEqualComparesTheSequencesOfTheTakesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* FirstShot = Sequences.CreateShot();
    UShotSequence* SecondShot = Sequences.CreateShot();

    TestTrue( TEXT( "Two takes of the same shot are equal" ), UBoardSequenceEditorBlueprintLibrary::EqualEqual_BoardSectionTakeBoardSectionTake( FBoardSectionTake( FirstShot ), FBoardSectionTake( FirstShot ) ) );
    TestFalse( TEXT( "Two takes of two shots are not equal" ), UBoardSequenceEditorBlueprintLibrary::EqualEqual_BoardSectionTakeBoardSectionTake( FBoardSectionTake( FirstShot ), FBoardSectionTake( SecondShot ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryGetTakesGivesTheTakesOfTheSectionTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.GetTakesGivesTheTakesOfTheSectionInTheirOrder", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryGetTakesGivesTheTakesOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryTakeBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestBoardLibraryTakeBoard::GetNotCreatedMessage() );
        return true;
    }

    // No Sequencer is needed to read the takes
    const TArray<FBoardSectionTake> Takes = UBoardSequenceEditorBlueprintLibrary::GetTakes( TestBoard.Section );

    if( TestEqual( TEXT( "The section created with a shot, then given another take, has 2 takes" ), Takes.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first take is the shot the section was created with" ), Takes[0].GetSequence() == TestBoard.FirstShot );
        TestTrue( TEXT( "The second take is the shot added as a take" ), Takes[1].GetSequence() == TestBoard.TakeShot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryGetTakesOfNoSectionIsEmptyTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.GetTakesOfNoSectionIsEmpty", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryGetTakesOfNoSectionIsEmptyTest::RunTest( const FString& Parameters )
{
    TestEqual( TEXT( "No take is returned for the takes asked without section" ), UBoardSequenceEditorBlueprintLibrary::GetTakes( nullptr ).Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryGetCurrentTakeIsTheTakeOfThePlayedShotTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.GetCurrentTakeIsTheTakeOfTheShotTheSectionPlays", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryGetCurrentTakeIsTheTakeOfThePlayedShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryTakeBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestBoardLibraryTakeBoard::GetNotCreatedMessage() );
        return true;
    }
    // The second take is played, without the tools: the current take is then not the first one of the section
    TestBoard.Section->SetSequence( TestBoard.TakeShot );

    const FBoardSectionTake CurrentTake = UBoardSequenceEditorBlueprintLibrary::GetCurrentTake( TestBoard.Section );

    TestTrue( TEXT( "The current take of a section playing its second take is this second take" ), CurrentTake.GetSequence() == TestBoard.TakeShot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryGetCurrentTakeOfSectionPlayingNoTakeIsNotValidTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.GetCurrentTakeOfSectionPlayingShotWhichIsNoTakeIsNotValid", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryGetCurrentTakeOfSectionPlayingNoTakeIsNotValidTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryTakeBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestBoardLibraryTakeBoard::GetNotCreatedMessage() );
        return true;
    }
    // The section plays a shot which was never added to its takes
    TestBoard.Section->SetSequence( TestBoard.OtherShot );

    const FBoardSectionTake CurrentTake = UBoardSequenceEditorBlueprintLibrary::GetCurrentTake( TestBoard.Section );

    TestNull( TEXT( "The current take of a section playing a shot which is none of its takes has no sequence" ), CurrentTake.GetSequence() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryGetCurrentTakeOfNoSectionIsNotValidTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.GetCurrentTakeOfNoSectionIsNotValid", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryGetCurrentTakeOfNoSectionIsNotValidTest::RunTest( const FString& Parameters )
{
    const FBoardSectionTake CurrentTake = UBoardSequenceEditorBlueprintLibrary::GetCurrentTake( nullptr );

    TestNull( TEXT( "The current take asked without section has no sequence" ), CurrentTake.GetSequence() );

    return true;
}

//---
// SwitchTake, and the refusals of CreateTake, which create no asset
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibrarySwitchTakeMakesTheSectionPlayTheTakeTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.SwitchTakeMakesTheSectionPlayTheShotOfTheGivenTake", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibrarySwitchTakeMakesTheSectionPlayTheTakeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryTakeBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestBoardLibraryTakeBoard::GetNotCreatedMessage() );
        return true;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );

    // The take is given by value: it is not the take object stored by the section
    UBoardSequenceEditorBlueprintLibrary::SwitchTake( TestBoard.Section, FBoardSectionTake( TestBoard.TakeShot ) );

    TestTrue( TEXT( "The section plays the shot of its second take once this take is switched to" ), TestBoard.Section->GetSequence() == TestBoard.TakeShot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibrarySwitchTakeToUnknownTakeReturnsNoValidTakeTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.SwitchTakeToTakeTheSectionDoesNotHoldReturnsTakeWithoutSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibrarySwitchTakeToUnknownTakeReturnsNoValidTakeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryTakeBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestBoardLibraryTakeBoard::GetNotCreatedMessage() );
        return true;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );
    if( !IsBoardLibraryCoreSequencer( TestSequencer.Sequencer.Get() ) )
    {
        AddError( TEXT( "The Sequencer opened on the test board is not the one of the Epos libraries: the test cannot run" ) );
        return true;
    }

    // The tool refuses the take and returns none: the library gives a take without sequence instead
    const FBoardSectionTake ReturnedTake = UBoardSequenceEditorBlueprintLibrary::SwitchTake( TestBoard.Section, FBoardSectionTake( TestBoard.OtherShot ) );

    TestNull( TEXT( "The take returned for a switch to a shot which is no take of the section has no sequence" ), ReturnedTake.GetSequence() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibrarySwitchTakeWithoutSequencerKeepsTheShotTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.SwitchTakeWithoutSequencerKeepsTheShotTheSectionPlays", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibrarySwitchTakeWithoutSequencerKeepsTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryCoreNoSequencer NoSequencer;
    FTestBoardLibraryTakeBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestBoardLibraryTakeBoard::GetNotCreatedMessage() );
        return true;
    }

    const FBoardSectionTake ReturnedTake = UBoardSequenceEditorBlueprintLibrary::SwitchTake( TestBoard.Section, FBoardSectionTake( TestBoard.TakeShot ) );

    TestNull( TEXT( "The take returned for a switch asked while no Sequencer is opened has no sequence" ), ReturnedTake.GetSequence() );
    TestTrue( TEXT( "The section still plays its first shot once a switch is asked while no Sequencer is opened" ), TestBoard.Section->GetSequence() == TestBoard.FirstShot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryCreateTakeWithoutSequencerCreatesNoTakeTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.CreateTakeWithoutSequencerCreatesNoTake", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryCreateTakeWithoutSequencerCreatesNoTakeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryCoreNoSequencer NoSequencer;
    FTestBoardLibraryTakeBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestBoardLibraryTakeBoard::GetNotCreatedMessage() );
        return true;
    }

    const FBoardSectionTake CreatedTake = UBoardSequenceEditorBlueprintLibrary::CreateTake( TestBoard.Section );

    TestNull( TEXT( "The take returned for a creation asked while no Sequencer is opened has no sequence" ), CreatedTake.GetSequence() );
    TestEqual( TEXT( "The section still has its 2 takes once a creation is asked while no Sequencer is opened" ), TestBoard.Section->GetTakes().Num(), 2 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorBoardLibraryCreateTakeOfNoSectionReturnsNoValidTakeTest, "Odyssey.Epos.SequenceEditor.BoardLibrary.CreateTakeOfNoSectionReturnsTakeWithoutSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorBoardLibraryCreateTakeOfNoSectionReturnsNoValidTakeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardLibraryTakeBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestBoardLibraryTakeBoard::GetNotCreatedMessage() );
        return true;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );
    if( !IsBoardLibraryCoreSequencer( TestSequencer.Sequencer.Get() ) )
    {
        AddError( TEXT( "The Sequencer opened on the test board is not the one of the Epos libraries: the test cannot run" ) );
        return true;
    }

    const FBoardSectionTake CreatedTake = UBoardSequenceEditorBlueprintLibrary::CreateTake( nullptr );

    TestNull( TEXT( "The take returned for a creation asked without section has no sequence" ), CreatedTake.GetSequence() );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
