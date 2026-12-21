// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the animation asset created by ShotSequenceTools::CreateAnimation and BoardSequenceTools::CreateAnimation when no animation is given to them,
// and of the animation asset copied by ShotSequenceTools::CloneInnerContent for each animation actor of a shot.
//
// Tests of the kind Assets: the tool then creates a real animation asset through the asset tools and the naming convention,
// next to the root sequence; the root sequence is a real shot asset, or a real board asset playing a real shot asset, of the sandbox folder of the module
// (Saved/Automation/Tmp/EposTracksEditorTests), so that the created assets land in it and are deleted with it.
// The Core tests of this category always give their animation to the tool.
//
// The tests cloning the content of a shot are skipped when revision control is enabled in the editor (run them with -SCCProvider=None):
// the asset tools then save the duplicated asset by themselves and ask the provider to add its file,
// a pending change in the workspace of the user which the sandbox does not revert.

#include "Misc/AutomationTest.h"

#include "AssetRegistry/AssetData.h"
#include "Containers/Array.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "ISourceControlModule.h"
#include "Misc/FrameRate.h"
#include "Misc/Guid.h"
#include "MovieSceneSequenceID.h"
#include "Sections/MovieSceneSubSection.h"
#include "UObject/Package.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "Board/BoardSequence.h"
#include "EposSequenceHelpers.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationActor.h"
#include "OdysseyAnimationComponent.h"
#include "OdysseyAnimationTimelineSection.h"
#include "Shot/ShotSequence.h"
#include "Tests/Access/EposTracksEditorTestAccess_ShotSequenceTools.h"
#include "Tests/EposTracksEditorAssetTestUtils.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-005, EPOS-BUG-194: the width of the animation when the view of the camera gives a width with a fraction, or has no height
//   (the view of the test camera gives a whole width, already a multiple of 4);
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-138: the clone of the animations of several timeline sections sharing one animation (the animation actor of these tests has one timeline section);
// - EPOS-BUG-154: the parameter iEmptyDrawings of ShotSequenceTools::CloneInnerContent, which is not used;
// - EPOS-BUG-250: the folder chosen when two folders hold the same number of animations (the shot of these tests has one folder of animations).
// Not tested either:
// - under a board, the folder, the size and the frame rate of the animation asset created by the tools: they are tested on a root shot, the tools
//   of the boards only find the shot and call the tools of the shots. Under a board, only the creation of the asset is tested
//   (BoardCreateAnimationWithoutGivenAnimationCreatesAnAnimationAsset). It needs the commit 2c604d41d: the created animation holds a cell,
//   which crashed the editor run without rendering before it (EPOS-BUG-343, see FTestSpawningSequencer);
// - the clone of the animations of a shot under a board (CinematicBoardTrackTools::CloneSection, BoardSequenceTools::CreateTake): they belong
//   to the tools of the boards and of the takes. The clone is tested here on a root shot, with spawnable actors only;
// - the clone of the camera and of the notes of a shot (ShotSequenceTools::CloneInnerContent): they belong to the tools of the cameras and of the notes.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Create a shot asset of 48 frames without any track in the folder of the test. */
static UShotSequence*
CreateToolsAnimationAssetsShot( FTestStoryboardSandbox& Storyboard )
{
    UShotSequence* Shot = Storyboard.CreateShot( TEXT( "Shot" ) );
    Shot->Resize( FramesToTicks( 48 ) );

    return Shot;
}

/**
 * Empties the history of the actors selected by the user, which the tools keep for the whole session, and gives it back on destruction.
 *
 * The tools select the actors they create, and the customizations of the Epos sequences, active on the test Sequencer,
 * add each selected actor to this history: without this fixture, a test would leave its actors in the history read by the next tests.
 * The history is a protected static member of the tools of the shots: this fixture reaches it through the test access of the tools.
 * It is only emptied and given back: no test reads it.
 *
 * Declare it before the Sequencer of the test.
 */
class FTestToolsAnimationAssetsSelectionHistory
{
public:
    FTestToolsAnimationAssetsSelectionHistory()
        : PreviousHistory( ShotSequenceTools::FTest::GetSelectedHistory() )
    {
        ShotSequenceTools::FTest::ResetSelectedHistory();
    }

    ~FTestToolsAnimationAssetsSelectionHistory()
    {
        ShotSequenceTools::FTest::GetSelectedHistory() = PreviousHistory;
    }

    FTestToolsAnimationAssetsSelectionHistory( const FTestToolsAnimationAssetsSelectionHistory& ) = delete;
    FTestToolsAnimationAssetsSelectionHistory& operator=( const FTestToolsAnimationAssetsSelectionHistory& ) = delete;

private:
    /** The history when the fixture was created. */
    TArray<ShotSequenceTools::FTest::FBindingAndActorClass> PreviousHistory;
};

/**
 * Skip a test cloning the content of a shot when revision control is enabled in the editor, with a warning saying so.
 *
 * The duplication of an asset, called by ShotSequenceTools::CloneInnerContent for each animation, then saves the created asset by itself
 * and asks the revision control provider to add its file: a pending change in the workspace of the user, which the sandbox does not revert.
 * Call it before anything is created.
 *
 * @param Test  The running test, which receives the warning.
 * @return      true if the test must return at once.
 */
static bool
SkipToolsAnimationAssetsTestUnderRevisionControl( FAutomationTestBase& Test )
{
    if( !ISourceControlModule::Get().IsEnabled() )
    {
        return false;
    }

    Test.AddWarning( TEXT( "SKIPPED: revision control is enabled in this editor: the duplication of an asset would save the copy of the animation and add it to revision control. Run the tests with -SCCProvider=None" ) );

    return true;
}

/**
 * A shot asset of 48 frames of the folder of the test, opened as the root sequence of a Sequencer, holding the spawnable camera
 * and the first spawnable animation actor the tools create in it.
 *
 * No animation is given to the tools: they create the asset of the first animation in the private folder of the shot.
 * Once created, the camera gets the test lens (SetTestCameraLens()): horizontal field of view of 90 degrees, aspect ratio of 1.5,
 * so the animations created afterwards do not depend on the camera presets of the project.
 */
struct FTestToolsAnimationAssetsShot
{
    FTestToolsAnimationAssetsShot()
        : Shot( CreateToolsAnimationAssetsShot( Storyboard ) )
        , TestSequencer( Shot )
        , FirstAnimation( nullptr )
        , Camera( nullptr )
    {
        FCameraArgs CameraArgs;
        CameraArgs.mSpawnable = true;
        ShotSequenceTools::CreateCameraWithAnimation( GetSequencer(), CameraArgs, MakeAnimationArgs() );

        const FGuid CameraBinding = ShotSequenceHelpers::GetCameraBinding( GetPlayer(), Shot, MovieSceneSequenceID::Root );
        Camera = ShotSequenceHelpers::GetCameraSpawned( GetPlayer(), Shot, MovieSceneSequenceID::Root, CameraBinding );
        if( Camera )
        {
            SetTestCameraLens( Camera->GetCineCameraComponent() );
        }

        const TArray<UOdysseyAnimation*> ShotAnimations = GetAnimations();
        if( ShotAnimations.Num() == 1 )
        {
            FirstAnimation = ShotAnimations[0];
        }
    }

    FTestToolsAnimationAssetsShot( const FTestToolsAnimationAssetsShot& ) = delete;
    FTestToolsAnimationAssetsShot& operator=( const FTestToolsAnimationAssetsShot& ) = delete;

    /** Return the message of the error raised when the camera or the first animation of the shot is not created. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "The camera of the test shot, or its first animation actor with its animation asset, is not created: the test cannot run" );
    }

    /** Return the arguments creating a spawnable animation actor named by the naming convention, without giving its animation. */
    static FAnimationArgs MakeAnimationArgs()
    {
        FAnimationArgs AnimationArgs;
        AnimationArgs.mSpawnable = true;

        return AnimationArgs;
    }

    /** Return true if the camera and the first animation actor, with its animation, are created. */
    bool IsValid() const
    {
        return Camera && FirstAnimation;
    }

    /** Return the Sequencer playing the shot. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer.Sequencer.Get();
    }

    /** Return the Sequencer as the player the helpers of the sequences take. */
    IMovieScenePlayer& GetPlayer() const
    {
        return TestSequencer.GetPlayer();
    }

    /** Return the animations displayed by the animation actors spawned for the shot. */
    TArray<UOdysseyAnimation*> GetAnimations() const
    {
        TArray<UOdysseyAnimation*> ShotAnimations;

        const TArray<FGuid> AnimationBindings = ShotSequenceHelpers::GetAnimationBindings( GetPlayer(), Shot, MovieSceneSequenceID::Root );
        for( const FGuid& Binding : AnimationBindings )
        {
            const TArray<AOdysseyAnimationActor*> AnimationActors = ShotSequenceHelpers::GetAnimationSpawned( GetPlayer(), Shot, MovieSceneSequenceID::Root, Binding );
            for( AOdysseyAnimationActor* AnimationActor : AnimationActors )
            {
                if( UOdysseyAnimation* Animation = AnimationActor->GetAnimationComponent()->GetAnimation() )
                {
                    ShotAnimations.Add( Animation );
                }
            }
        }

        return ShotAnimations;
    }

    /**
     * Create an animation actor in the shot with ShotSequenceTools::CreateAnimation, at the first frame, without giving its animation.
     *
     * @return  The animation the tool created for the new actor, or null if the shot has not exactly one animation more than the first one.
     */
    UOdysseyAnimation* CreateAnimation()
    {
        ShotSequenceTools::CreateAnimation( GetSequencer(), FrameToTick( 0 ), MakeAnimationArgs() );
        TestSequencer.Refresh();

        TArray<UOdysseyAnimation*> ShotAnimations = GetAnimations();
        ShotAnimations.Remove( FirstAnimation );

        return ShotAnimations.Num() == 1 ? ShotAnimations[0] : nullptr;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;

    /** The shot asset, root sequence of the Sequencer. */
    UShotSequence* Shot;

    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;
    FTestToolsAnimationAssetsSelectionHistory SelectionHistory;
    FTestSpawningSequencer TestSequencer;

    /** The animation asset created by the tools for the first animation actor; null if it is not created. */
    UOdysseyAnimation* FirstAnimation;

    /** The camera of the shot, with the test lens; null if it is not created. */
    ACineCameraActor* Camera;
};

/** Create and save the root board asset of the folder of the test, without any section, and return it. */
static UBoardSequence*
CreateToolsAnimationAssetsRootBoard( FTestStoryboardSandbox& Storyboard )
{
    Storyboard.CreateRoot();

    return Storyboard.Root;
}

/**
 * A board asset of the folder of the test, opened as the root sequence of a Sequencer, whose only section plays, over the frames 0 to 48,
 * a shot asset of 48 frames holding the spawnable camera and the first spawnable animation actor the tools create in it.
 *
 * No animation is given to the tools: they create the asset of the first animation, which holds a cell, in the folder of the test, next to the shot.
 * The board stays the focused sequence, and the time is on its frame 0, inside the section of the shot.
 *
 * An animation holding a cell under a board needs the commit 2c604d41d (see FTestSpawningSequencer).
 */
struct FTestToolsAnimationAssetsBoard
{
    FTestToolsAnimationAssetsBoard()
        : ArrangeSections( EArrangeSections::OnOneRow )
        , Board( CreateToolsAnimationAssetsRootBoard( Storyboard ) )
        , Shot( CreateToolsAnimationAssetsShot( Storyboard ) )
        , ShotSection( FTestStoryboardSandbox::AddSection( Board, Shot, 0, 48 ) )
        , TestSequencer( Board )
        , FirstAnimation( nullptr )
    {
        if( !ShotSection )
        {
            return;
        }

        TestSequencer.GoToFrame( 0 );

        FCameraArgs CameraArgs;
        CameraArgs.mSpawnable = true;
        BoardSequenceTools::CreateCameraWithAnimation( GetSequencer(), *ShotSection, FrameToTick( 0 ), CameraArgs, FTestToolsAnimationAssetsShot::MakeAnimationArgs() );
        TestSequencer.Refresh();

        const TArray<UOdysseyAnimation*> ShotAnimations = GetAnimations();
        if( ShotAnimations.Num() == 1 )
        {
            FirstAnimation = ShotAnimations[0];
        }
    }

    FTestToolsAnimationAssetsBoard( const FTestToolsAnimationAssetsBoard& ) = delete;
    FTestToolsAnimationAssetsBoard& operator=( const FTestToolsAnimationAssetsBoard& ) = delete;

    /** Return the message of the error raised when the section of the shot or the first animation of the shot is not created. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "The section of the shot of the test board, or the first animation actor of the shot with its animation asset, is not created, or the board is not the focused sequence anymore: the test cannot run" );
    }

    /** Return true if the section of the shot and the first animation actor, with its animation, are created, and the board is still the focused sequence. */
    bool IsValid() const
    {
        return ShotSection && FirstAnimation && GetSequencer()->GetFocusedMovieSceneSequence() == Board;
    }

    /** Return the Sequencer playing the board. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer.Sequencer.Get();
    }

    /** Return the Sequencer as the player the helpers of the sequences take. */
    IMovieScenePlayer& GetPlayer() const
    {
        return TestSequencer.GetPlayer();
    }

    /** Return the animations displayed by the animation actors spawned for the shot of the section. */
    TArray<UOdysseyAnimation*> GetAnimations() const
    {
        TArray<UOdysseyAnimation*> ShotAnimations;

        IMovieScenePlayer& Player = GetPlayer();
        const TArray<FGuid> AnimationBindings = BoardSequenceHelpers::GetAnimationBindings( Player, *ShotSection, MovieSceneSequenceID::Root );
        for( const FGuid& Binding : AnimationBindings )
        {
            const TArray<AOdysseyAnimationActor*> AnimationActors = BoardSequenceHelpers::GetAnimationSpawned( Player, *ShotSection, MovieSceneSequenceID::Root, Binding );
            for( AOdysseyAnimationActor* AnimationActor : AnimationActors )
            {
                if( UOdysseyAnimation* Animation = AnimationActor->GetAnimationComponent()->GetAnimation() )
                {
                    ShotAnimations.Add( Animation );
                }
            }
        }

        return ShotAnimations;
    }

    /**
     * Create an animation actor in the shot of the section with BoardSequenceTools::CreateAnimation, at the first frame of the board,
     * without giving its animation.
     *
     * @return  The animation the tool created for the new actor, or null if the shot has not exactly one animation more than the first one.
     */
    UOdysseyAnimation* CreateAnimation()
    {
        BoardSequenceTools::CreateAnimation( GetSequencer(), *ShotSection, FrameToTick( 0 ), FTestToolsAnimationAssetsShot::MakeAnimationArgs() );
        TestSequencer.Refresh();

        TArray<UOdysseyAnimation*> ShotAnimations = GetAnimations();
        ShotAnimations.Remove( FirstAnimation );

        return ShotAnimations.Num() == 1 ? ShotAnimations[0] : nullptr;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;

    /** Declared before the board: a board track reads the setting when it is created. */
    FTestArrangeSectionsSetting ArrangeSections;

    FTestStoryboardSandbox Storyboard;

    /** The board asset, root sequence of the Sequencer. */
    UBoardSequence* Board;

    /** The shot asset played by the section of the board. */
    UShotSequence* Shot;

    /** The section of the board playing the shot over the frames 0 to 48; null if it is not created. */
    UMovieSceneSubSection* ShotSection;

    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;
    FTestToolsAnimationAssetsSelectionHistory SelectionHistory;
    FTestSpawningSequencer TestSequencer;

    /** The animation asset created by the tools for the first animation actor; null if it is not created. */
    UOdysseyAnimation* FirstAnimation;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationAssetsCreateAddsAnAnimationAssetTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.Assets.CreateAnimationWithoutGivenAnimationCreatesAnAnimationAsset", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationAssetsCreateAddsAnAnimationAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationAssetsShot TestShot;
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationAssetsShot::GetNotCreatedMessage() );
        return true;
    }
    if( !TestEqual( TEXT( "The folder of the test holds 1 animation asset before the creation" ), TestShot.Storyboard.FindAssets( UOdysseyAnimation::StaticClass() ).Num(), 1 ) )
    {
        return true;
    }

    const UOdysseyAnimation* CreatedAnimation = TestShot.CreateAnimation();

    TestNotNull( TEXT( "The created animation actor displays a new animation" ), CreatedAnimation );
    TestEqual( TEXT( "The folder of the test holds 2 animation assets once an animation is created" ), TestShot.Storyboard.FindAssets( UOdysseyAnimation::StaticClass() ).Num(), 2 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationAssetsCreatePutsTheAssetWithTheOtherAnimationsTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.Assets.CreateAnimationCreatesItsAssetInTheFolderOfTheAnimationOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationAssetsCreatePutsTheAssetWithTheOtherAnimationsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationAssetsShot TestShot;
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationAssetsShot::GetNotCreatedMessage() );
        return true;
    }

    const UOdysseyAnimation* CreatedAnimation = TestShot.CreateAnimation();

    // The first animation of a root shot is created in its private folder; the next ones go with it
    if( TestNotNull( TEXT( "The created animation actor displays a new animation" ), CreatedAnimation ) )
    {
        TestEqual( TEXT( "The asset of the created animation is in the private folder of the root shot, with the first animation" ), FTestStoryboardSandbox::GetFolderOf( CreatedAnimation ), TestShot.Shot->GetPackage()->GetName() + TEXT( "_Private" ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationAssetsCreateSizesTheAnimationTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.Assets.CreateAnimationSizesTheAnimationFromTheHeightOfTheSettingsAndTheViewOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationAssetsCreateSizesTheAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationAssetsShot TestShot;
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationAssetsShot::GetNotCreatedMessage() );
        return true;
    }
    // The width of the settings is not the one of the view of the camera for this height: it must not be used
    TestShot.TracksEditorSettings.Settings->AnimationSettings.Width = 200;
    TestShot.TracksEditorSettings.Settings->AnimationSettings.Height = 64;

    const UOdysseyAnimation* CreatedAnimation = TestShot.CreateAnimation();

    // The view of the camera has an aspect ratio of 1.5: 64 * 1.5 = 96 pixels wide, already a multiple of 4
    if( TestNotNull( TEXT( "The created animation actor displays a new animation" ), CreatedAnimation ) )
    {
        TestEqual( TEXT( "The height of the created animation is the one of the settings" ), CreatedAnimation->GetHeight(), 64 );
        TestEqual( TEXT( "The width of the created animation gives it the aspect ratio of the view of the camera" ), CreatedAnimation->GetWidth(), 96 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationAssetsCreateGivesTheFrameRateOfTheSettingsTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.Assets.CreateAnimationGivesTheFrameRateOfTheSettingsToTheAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationAssetsCreateGivesTheFrameRateOfTheSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationAssetsShot TestShot;
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationAssetsShot::GetNotCreatedMessage() );
        return true;
    }
    TestShot.TracksEditorSettings.Settings->AnimationSettings.FrameRate = FFrameRate( 12, 1 );

    const UOdysseyAnimation* CreatedAnimation = TestShot.CreateAnimation();

    if( TestNotNull( TEXT( "The created animation actor displays a new animation" ), CreatedAnimation ) )
    {
        TestEqual( TEXT( "The created animation plays 12 images per second, like the settings ask" ), CreatedAnimation->GetFramesPerSecond(), 12.f );
    }

    return true;
}

//---
// CreateAnimation under a board
//
// The tools of the boards find the shot of the section and call the tools of the shots: only the creation of the asset is tested again.
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationAssetsBoardCreateAddsAnAnimationAssetTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.Assets.BoardCreateAnimationWithoutGivenAnimationCreatesAnAnimationAsset", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationAssetsBoardCreateAddsAnAnimationAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationAssetsBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestToolsAnimationAssetsBoard::GetNotCreatedMessage() );
        return true;
    }
    if( !TestEqual( TEXT( "The folder of the test holds 1 animation asset before the creation" ), TestBoard.Storyboard.FindAssets( UOdysseyAnimation::StaticClass() ).Num(), 1 ) )
    {
        return true;
    }

    const UOdysseyAnimation* CreatedAnimation = TestBoard.CreateAnimation();

    TestNotNull( TEXT( "The animation actor created in the shot of the section displays a new animation" ), CreatedAnimation );
    TestEqual( TEXT( "The folder of the test holds 2 animation assets once an animation is created in the shot of the section" ), TestBoard.Storyboard.FindAssets( UOdysseyAnimation::StaticClass() ).Num(), 2 );

    return true;
}

//---
// CloneInnerContent: the clone of the animations of a root shot
//
// The shot holds a spawnable camera and one spawnable animation actor, whose animation asset was created by the tools.
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationAssetsCloneCopiesTheAnimationAssetTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.Assets.CloneInnerContentCreatesACopyOfTheAnimationAssetOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationAssetsCloneCopiesTheAnimationAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsAnimationAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestToolsAnimationAssetsShot TestShot;
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationAssetsShot::GetNotCreatedMessage() );
        return true;
    }
    if( !TestEqual( TEXT( "The folder of the test holds 1 animation asset before the clone" ), TestShot.Storyboard.FindAssets( UOdysseyAnimation::StaticClass() ).Num(), 1 ) )
    {
        return true;
    }

    ShotSequenceTools::FTest::CloneInnerContent( TestShot.GetSequencer(), TestShot.Shot, MovieSceneSequenceID::Root, /* bEmptyDrawings */ false );

    TestEqual( TEXT( "The folder of the test holds 2 animation assets once the content of the shot is cloned" ), TestShot.Storyboard.FindAssets( UOdysseyAnimation::StaticClass() ).Num(), 2 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationAssetsCloneGivesTheCopyToTheActorTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.Assets.CloneInnerContentMakesTheAnimationActorDisplayTheCopyOfItsAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationAssetsCloneGivesTheCopyToTheActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsAnimationAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestToolsAnimationAssetsShot TestShot;
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationAssetsShot::GetNotCreatedMessage() );
        return true;
    }

    ShotSequenceTools::FTest::CloneInnerContent( TestShot.GetSequencer(), TestShot.Shot, MovieSceneSequenceID::Root, /* bEmptyDrawings */ false );
    TestShot.TestSequencer.Refresh();

    const TArray<UOdysseyAnimation*> ShotAnimations = TestShot.GetAnimations();
    if( TestEqual( TEXT( "The shot still has 1 animation actor displaying an animation" ), ShotAnimations.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation actor does not display the original animation anymore" ), ShotAnimations[0] != TestShot.FirstAnimation );
        TestTrue( TEXT( "The animation displayed by the animation actor is an asset of the folder of the test" ), TestShot.Storyboard.IsInFolder( ShotAnimations[0] ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationAssetsCloneGivesTheCopyToTheTimelineTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.Assets.CloneInnerContentMakesTheTimelineSectionPlayTheCopyDisplayedByTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationAssetsCloneGivesTheCopyToTheTimelineTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsAnimationAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestToolsAnimationAssetsShot TestShot;
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationAssetsShot::GetNotCreatedMessage() );
        return true;
    }
    const TArray<FGuid> AnimationBindings = ShotSequenceHelpers::GetAnimationBindings( TestShot.GetPlayer(), TestShot.Shot, MovieSceneSequenceID::Root );
    if( !TestEqual( TEXT( "The shot has 1 animation binding" ), AnimationBindings.Num(), 1 ) )
    {
        return true;
    }
    const TArray<TWeakObjectPtr<UOdysseyAnimationTimelineSection>> TimelineSections = ShotSequenceHelpers::FindTimelineTrackAndSections( TestShot.GetPlayer(), TestShot.Shot, MovieSceneSequenceID::Root, AnimationBindings[0] ).mSections;
    if( !TestEqual( TEXT( "The animation binding has a timeline with 1 section" ), TimelineSections.Num(), 1 )
        || !TestTrue( TEXT( "The section of the timeline is a timeline section" ), TimelineSections[0].IsValid() )
        || !TestTrue( TEXT( "The timeline section plays the original animation before the clone" ), TimelineSections[0]->GetAnimation() == TestShot.FirstAnimation ) )
    {
        return true;
    }

    ShotSequenceTools::FTest::CloneInnerContent( TestShot.GetSequencer(), TestShot.Shot, MovieSceneSequenceID::Root, /* bEmptyDrawings */ false );
    TestShot.TestSequencer.Refresh();

    const TArray<UOdysseyAnimation*> ShotAnimations = TestShot.GetAnimations();
    if( TestEqual( TEXT( "The shot still has 1 animation actor displaying an animation" ), ShotAnimations.Num(), 1 )
        && TestTrue( TEXT( "The timeline section still exists" ), TimelineSections[0].IsValid() ) )
    {
        TestTrue( TEXT( "The timeline section does not play the original animation anymore" ), TimelineSections[0]->GetAnimation() != TestShot.FirstAnimation );
        TestTrue( TEXT( "The timeline section plays the animation displayed by the animation actor" ), TimelineSections[0]->GetAnimation() == ShotAnimations[0] );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
