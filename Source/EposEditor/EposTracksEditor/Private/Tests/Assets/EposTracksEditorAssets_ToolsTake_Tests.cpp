// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "AssetToolsModule.h"
#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "Editor.h"
#include "Engine/Level.h"
#include "IAssetTools.h"
#include "ISequencer.h"
#include "ISourceControlModule.h"
#include "LevelEditorSubsystem.h"
#include "Math/Range.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameRate.h"
#include "Modules/ModuleManager.h"
#include "MovieScene.h"
#include "MovieSceneBinding.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "Templates/UniquePtr.h"
#include "UObject/Package.h"

#include "ArrangeSectionsType.h"
#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "EposSequenceHelpers.h"
#include "LayerStack/Layers/LayerImageRaster/OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationFactory.h"
#include "OdysseyAnimationTimelineSection.h"
#include "OdysseyLayer.h"
#include "OdysseyLayerStack.h"
#include "SequenceNameElements.h"
#include "Shot/ShotSequence.h"
#include "Tests/Access/EposTracksEditorTestAccess_ShotSequenceTools.h"
#include "Tests/EposTracksEditorAssetTestUtils.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Tests of the take created for a section of a board (BoardSequenceTools::CreateTake, Private/Tools/EposSequenceTools_Take.cpp).
//
// Tests of the kind Assets: the tool duplicates the shot of the section as a real asset, through the asset tools, in the folder of the shot.
// The board and the shot are then real assets of the sandbox folder of the module (Saved/Automation/Tmp/EposTracksEditorTests),
// so that the asset of the take lands in it, can be saved, and is deleted with it.
// The refusal in a locked level creates no asset, but is tested here too: if the refusal is lost, the asset the tool then creates lands in the sandbox.
// The take switched without any asset (BoardSequenceTools::SwitchTake) is tested in Tests/Core/EposTracksEditorCore_ToolsTake_Tests.cpp.
//
// The tests creating a take are skipped when revision control is enabled in the editor (run them with -SCCProvider=None):
// the asset tools then save the duplicated asset by themselves and ask the provider to add its file,
// a pending change in the workspace of the user which the sandbox does not revert.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-038: the take index of a take created when the section already holds several takes (only the first created take is tested here);
// - EPOS-BUG-039, EPOS-BUG-146: a section which is not a board section, and the duplication of the shot which fails;
// - EPOS-BUG-138: the animations cloned for a take whose shot holds several timeline sections playing the same animation
//   (only a shot holding one animation in one timeline section is tested here);
// - EPOS-BUG-193 (fixed by the commit cb63ab42c, now tested in EposTracksEditorCore_BoardSequenceHelpers_Tests.cpp): a Sequencer opened on a board whose shot holds a timeline section without animation.
// Not tested either:
// - the camera and the notes cloned for the take, and what the clone of an animation gives to its actor and to its asset: they belong to the clone
//   of the content of a shot (ShotSequenceTools::CloneInnerContent, see Tests/Assets/EposTracksEditorAssets_ToolsBoard_Tests.cpp).
//   Only the wiring is tested here, with one animation holding a cell: allowed under a board, in the editor run without rendering,
//   since the commit 2c604d41d (EPOS-BUG-343, see FTestSpawningSequencer);
// - the camera piloted again once the take is created: the camera of these tests is ejected before the take is created
//   (under a board the spawn register of the tests is not the one of the Epos sequence editor);
// - the refusal while an animation of the shot is opened in an editor: telling the editor that an asset is opened
//   (UAssetEditorSubsystem::NotifyAssetOpened) changes the list of the recent assets of the user;
// - the section selected in the Sequencer once the take is created: the selection of a Sequencer without window is not verified.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * The storyboard of the tests of the created takes: the root board of the sandbox, saved, whose board track holds one section
 * over the frames 0 to 30, playing a shot asset of 30 frames without any track.
 *
 * The name elements of the shot are the ones of a first shot named by the naming convention of the tests
 * (see FTestNamingConventionSettings): shot index 8, take index 3.
 */
struct FAssetsToolsTakeTestStoryboard
{
    explicit FAssetsToolsTakeTestStoryboard( FTestStoryboardSandbox& Storyboard )
    {
        Storyboard.CreateRoot();

        Shot = Storyboard.CreateShot( TEXT( "Shot" ) );
        Shot->Resize( FramesToTicks( 30 ) );
        Shot->NameElements.Index = 8;
        Shot->NameElements.TakeIndex = 3;

        Section = Cast<UMovieSceneCinematicBoardSection>( FTestStoryboardSandbox::AddSection( Storyboard.Root, Shot, 0, 30 ) );
    }

    /** Return the message of the error raised when the storyboard of a test is not created. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "The section playing the shot of the test storyboard is not created: the test cannot run" );
    }

    /** Return true if the section playing the shot is created. */
    bool IsValid() const
    {
        return Section != nullptr;
    }

    /** The shot asset of 30 frames the section plays. */
    UShotSequence* Shot = nullptr;

    /** The section of the root board playing the shot, or null if it is not created. */
    UMovieSceneCinematicBoardSection* Section = nullptr;
};

/**
 * Skip a test creating a take when revision control is enabled in the editor, with a warning saying so.
 *
 * IAssetTools::DuplicateAsset, called by BoardSequenceTools::CreateTake, then saves the created asset by itself
 * and asks the revision control provider to add its file: a pending change in the workspace of the user, which the sandbox does not revert.
 * Call it before anything is created.
 *
 * @param Test The running test, which receives the warning.
 * @return true if the test must return at once.
 */
inline bool SkipAssetsToolsTakeTestUnderRevisionControl( FAutomationTestBase& Test )
{
    if( !ISourceControlModule::Get().IsEnabled() )
    {
        return false;
    }

    Test.AddWarning( TEXT( "SKIPPED: revision control is enabled in this editor: IAssetTools::DuplicateAsset would save the created take and add it to revision control. Run the tests with -SCCProvider=None" ) );

    return true;
}

/** Locks the current level of the editor, and gives it back its state on destruction. */
struct FAssetsToolsTakeLockedLevel
{
    FAssetsToolsTakeLockedLevel()
        : Level( GEditor->GetEditorSubsystem<ULevelEditorSubsystem>()->GetCurrentLevel() )
        , bWasLocked( Level && Level->bLocked )
    {
        if( Level )
        {
            Level->bLocked = true;
        }
    }

    ~FAssetsToolsTakeLockedLevel()
    {
        if( Level )
        {
            Level->bLocked = bWasLocked;
        }
    }

    FAssetsToolsTakeLockedLevel( const FAssetsToolsTakeLockedLevel& ) = delete;
    FAssetsToolsTakeLockedLevel& operator=( const FAssetsToolsTakeLockedLevel& ) = delete;

    /** The current level of the editor, or null if there is none. */
    ULevel* Level;

private:
    /** Whether the level was locked when the fixture was created. */
    bool bWasLocked;
};

/**
 * Empties the history of the actors selected by the user, which the tools keep for the whole session, and gives it back on destruction.
 *
 * The tools select the actors they create, and the customizations of the Epos sequences, active on the test Sequencer,
 * add each selected actor to this history: without this fixture, a test would leave its actors in the history read by the next tests.
 * It is only emptied and given back: no test of this file reads it.
 *
 * Declare it before the Sequencer of the test.
 */
struct FAssetsToolsTakeSelectedHistory
{
    FAssetsToolsTakeSelectedHistory()
        : PreviousHistory( ShotSequenceTools::FTest::GetSelectedHistory() )
    {
        ShotSequenceTools::FTest::ResetSelectedHistory();
    }

    ~FAssetsToolsTakeSelectedHistory()
    {
        ShotSequenceTools::FTest::GetSelectedHistory() = PreviousHistory;
    }

    FAssetsToolsTakeSelectedHistory( const FAssetsToolsTakeSelectedHistory& ) = delete;
    FAssetsToolsTakeSelectedHistory& operator=( const FAssetsToolsTakeSelectedHistory& ) = delete;

private:
    /** The history when the fixture was created. */
    TArray<ShotSequenceTools::FTest::FBindingAndActorClass> PreviousHistory;
};

/**
 * The storyboard of the test of the content cloned for a created take: the root board of the sandbox, saved, opened in a Sequencer,
 * whose board track holds one section over the frames 0 to 48, playing a shot asset of 48 frames.
 *
 * The shot holds the spawnable camera and the spawnable animation actor the tools create in it. The animation of the actor is an asset
 * of the folder of the test, holding one layer with one cell, created like the tools create it and given to them:
 * the clone of an asset needs a real asset (the transient animations of FTestAnimations cannot be cloned), and the naming convention
 * puts the clone next to the animations already played, so inside the folder of the test.
 *
 * The board stays the focused sequence, and the time is on its frame 0, the start of the shot: the camera and the animation actor are spawned.
 * The camera, which the tools pilot when they create it, is ejected: no camera is piloted when the take is created.
 *
 * The animation holds a cell under a board: it needs the commit 2c604d41d (see FTestSpawningSequencer).
 *
 * The name elements of the shot are the ones of a first shot named by the naming convention of the tests
 * (see FTestNamingConventionSettings): shot index 8, take index 3.
 */
struct FAssetsToolsTakeTestStoryboardWithAnimation
{
    FAssetsToolsTakeTestStoryboardWithAnimation()
        : ArrangeSections( EArrangeSections::OnOneRow )
    {
        Storyboard.CreateRoot();

        Shot = Storyboard.CreateShot( TEXT( "Shot" ) );
        Shot->Resize( FramesToTicks( 48 ) );
        Shot->NameElements.Index = 8;
        Shot->NameElements.TakeIndex = 3;

        Section = Cast<UMovieSceneCinematicBoardSection>( FTestStoryboardSandbox::AddSection( Storyboard.Root, Shot, 0, 48 ) );
        if( !Section )
        {
            return;
        }

        Animation = CreateAnimationAsset( Storyboard.GetFolder() );
        if( !Animation )
        {
            // Without animation, the tool would create an animation asset by itself
            return;
        }

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Storyboard.Root );
        TestSequencer->GoToFrame( 0 );

        FCameraArgs CameraArgs;
        CameraArgs.mSpawnable = true;
        FAnimationArgs AnimationArgs;
        AnimationArgs.mAnimation = Animation;
        AnimationArgs.mSpawnable = true;
        BoardSequenceTools::CreateCameraWithAnimation( GetSequencer(), *Section, FrameToTick( 0 ), CameraArgs, AnimationArgs );
        TestSequencer->Refresh();

        BoardSequenceTools::EjectCamera( GetSequencer(), *Section, FrameToTick( 0 ) );
    }

    FAssetsToolsTakeTestStoryboardWithAnimation( const FAssetsToolsTakeTestStoryboardWithAnimation& ) = delete;
    FAssetsToolsTakeTestStoryboardWithAnimation& operator=( const FAssetsToolsTakeTestStoryboardWithAnimation& ) = delete;

    /** Return the message of the error raised when the storyboard of a test is not built. */
    static const TCHAR* GetNotBuiltMessage()
    {
        return TEXT( "The shot of the test storyboard, with its animation actor playing the animation asset of the test under the focused root board, is not built: the test cannot run" );
    }

    /**
     * Return the animation played by the only timeline section of a sequence, whatever binding holds it,
     * or null if the sequence has not exactly one timeline section.
     *
     * The sections are read in the movie scene: the sequence does not have to be played by the Sequencer.
     */
    static UOdysseyAnimation* GetTimelineAnimation( const UMovieSceneSequence* Sequence )
    {
        const UMovieScene* MovieScene = Sequence ? Sequence->GetMovieScene() : nullptr;
        if( !MovieScene )
        {
            return nullptr;
        }

        TArray<const UOdysseyAnimationTimelineSection*> TimelineSections;
        const TArray<FMovieSceneBinding>& Bindings = MovieScene->GetBindings();
        for( const FMovieSceneBinding& Binding : Bindings )
        {
            const TArray<UMovieSceneTrack*>& Tracks = Binding.GetTracks();
            for( const UMovieSceneTrack* Track : Tracks )
            {
                const TArray<UMovieSceneSection*>& TrackSections = Track->GetAllSections();
                for( const UMovieSceneSection* TrackSection : TrackSections )
                {
                    if( const UOdysseyAnimationTimelineSection* TimelineSection = Cast<UOdysseyAnimationTimelineSection>( TrackSection ) )
                    {
                        TimelineSections.Add( TimelineSection );
                    }
                }
            }
        }

        return TimelineSections.Num() == 1 ? TimelineSections[0]->GetAnimation() : nullptr;
    }

    /**
     * Return whether the root board is still the focused sequence, the shot has its only animation binding, whose only timeline section
     * plays the animation asset of the test, the animation holds its cell, and no camera is piloted.
     */
    bool IsBuilt() const
    {
        if( !TestSequencer.IsValid() || !Section || !Animation )
        {
            return false;
        }

        if( GetSequencer()->GetFocusedMovieSceneSequence() != Storyboard.Root )
        {
            return false;
        }

        if( BoardSequenceHelpers::GetAnimationBindings( TestSequencer->GetPlayer(), *Section, MovieSceneSequenceID::Root ).Num() != 1 )
        {
            return false;
        }

        const UOdysseyLayer* Layer = Animation->GetLayerStack()->GetCurrentLayer();
        if( !Layer || Layer->GetCells().Num() != 1 )
        {
            return false;
        }

        // A piloted camera is ejected then piloted again by the tool: not the case of these tests
        if( BoardSequenceTools::IsPilotingCamera( GetSequencer(), *Section ) )
        {
            return false;
        }

        // Without it, the take would have no animation to clone: a test would pass without testing anything
        return GetTimelineAnimation( Shot ) == Animation;
    }

    /** Return the Sequencer playing the root board, as the tools take it. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer->Sequencer.Get();
    }

private:
    /**
     * Create an animation asset like the tools do (ProjectAssetTools::CreateAnimation): 48 x 32 pixels, 24 frames per second,
     * one raster layer holding one cell, no background layer, not saved.
     *
     * @param Folder    The folder of the new asset.
     * @return          The animation, or null if it is not created.
     */
    static UOdysseyAnimation* CreateAnimationAsset( const FString& Folder )
    {
        UOdysseyAnimationFactory* AnimationFactory = NewObject<UOdysseyAnimationFactory>();
        AnimationFactory->Width = 48;
        AnimationFactory->Height = 32;
        AnimationFactory->Format = EOdysseyAnimationFormat::BGRA8;
        AnimationFactory->FrameRate = FFrameRate( 24, 1 );
        AnimationFactory->DefaultLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
        AnimationFactory->LayerBackgroundColor.Reset();

        IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>( TEXT( "AssetTools" ) ).Get();

        return Cast<UOdysseyAnimation>( AssetTools.CreateAsset( FTestAssetSandbox::UniqueName( TEXT( "Animation" ) ), Folder, UOdysseyAnimation::StaticClass(), AnimationFactory ) );
    }

public:
    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestArrangeSectionsSetting ArrangeSections;
    FTestStoryboardSandbox Storyboard;
    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;
    FAssetsToolsTakeSelectedHistory SelectedHistory;

    /** The shot asset of 48 frames the section plays. */
    UShotSequence* Shot = nullptr;

    /** The section of the root board playing the shot: [0, 48), or null if it is not created. */
    UMovieSceneCinematicBoardSection* Section = nullptr;

    /** The animation asset played by the timeline section of the animation actor of the shot, or null if it is not created. */
    UOdysseyAnimation* Animation = nullptr;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreateTakeReturnsTakeOfNewShotTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.CreateTakeReturnsTakePlayingNewShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreateTakeReturnsTakeOfNewShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipAssetsToolsTakeTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FAssetsToolsTakeTestStoryboard TestStoryboard( Storyboard );
    if( !TestStoryboard.IsValid() )
    {
        AddError( FAssetsToolsTakeTestStoryboard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const FBoardSectionTake* Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *TestStoryboard.Section );

    if( TestNotNull( TEXT( "A take is returned for a section playing a shot" ), Take ) )
    {
        TestNotNull( TEXT( "The sequence of the created take is a shot" ), Cast<UShotSequence>( Take->GetSequence() ) );
        TestTrue( TEXT( "The sequence of the created take is not the shot the section played" ), Take->GetSequence() != TestStoryboard.Shot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreateTakeCreatesAssetNextToTheShotTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.CreateTakeCreatesItsAssetInTheFolderOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreateTakeCreatesAssetNextToTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipAssetsToolsTakeTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FAssetsToolsTakeTestStoryboard TestStoryboard( Storyboard );
    if( !TestStoryboard.IsValid() )
    {
        AddError( FAssetsToolsTakeTestStoryboard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const FBoardSectionTake* Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *TestStoryboard.Section );

    if( TestNotNull( TEXT( "A take is returned for a section playing a shot" ), Take ) )
    {
        const UMovieSceneSequence* TakeSequence = Take->GetSequence();
        TestEqual( TEXT( "The asset of the created take is in the folder of the shot" ), FTestStoryboardSandbox::GetFolderOf( TakeSequence ), FString( TEXT( "/Automation/EposTracksEditorTests" ) ) );
        TestTrue( TEXT( "The asset of the created take is known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( TakeSequence ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreateTakeAddsTheTakeToTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.CreateTakeAddsTheTakeAfterTheTakesOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreateTakeAddsTheTakeToTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipAssetsToolsTakeTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FAssetsToolsTakeTestStoryboard TestStoryboard( Storyboard );
    if( !TestStoryboard.IsValid() )
    {
        AddError( FAssetsToolsTakeTestStoryboard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const FBoardSectionTake* Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *TestStoryboard.Section );

    // The section had 1 take: the shot it was created with
    const TArray<FBoardSectionTake> Takes = TestStoryboard.Section->GetTakes();
    if( TestNotNull( TEXT( "A take is returned for a section playing a shot" ), Take ) && TestEqual( TEXT( "The section has 2 takes once a take is created" ), Takes.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first take of the section is still the shot it played" ), Takes[0].GetSequence() == TestStoryboard.Shot );
        TestTrue( TEXT( "The second take of the section is the created take" ), Takes[1].GetSequence() == Take->GetSequence() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreateTakeMakesTheSectionPlayTheTakeTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.CreateTakeMakesTheSectionPlayTheCreatedTake", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreateTakeMakesTheSectionPlayTheTakeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipAssetsToolsTakeTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FAssetsToolsTakeTestStoryboard TestStoryboard( Storyboard );
    if( !TestStoryboard.IsValid() )
    {
        AddError( FAssetsToolsTakeTestStoryboard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const FBoardSectionTake* Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *TestStoryboard.Section );

    if( TestNotNull( TEXT( "A take is returned for a section playing a shot" ), Take ) )
    {
        TestTrue( TEXT( "The section plays the sequence of the created take" ), TestStoryboard.Section->GetSequence() == Take->GetSequence() );
        TestTrue( TEXT( "The section does not play its first shot anymore" ), TestStoryboard.Section->GetSequence() != TestStoryboard.Shot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreatedTakeHasThePlaybackRangeOfTheShotTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.CreatedTakeHasThePlaybackRangeOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreatedTakeHasThePlaybackRangeOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipAssetsToolsTakeTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FAssetsToolsTakeTestStoryboard TestStoryboard( Storyboard );
    if( !TestStoryboard.IsValid() )
    {
        AddError( FAssetsToolsTakeTestStoryboard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const FBoardSectionTake* Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *TestStoryboard.Section );

    // The take is a duplicate of the shot, which plays the frames 0 to 30
    if( TestNotNull( TEXT( "A take is returned for a section playing a shot" ), Take ) )
    {
        const UMovieSceneSequence* TakeSequence = Take->GetSequence();
        const UMovieScene* TakeMovieScene = TakeSequence ? TakeSequence->GetMovieScene() : nullptr;
        if( TestNotNull( TEXT( "The sequence of the created take has a movie scene" ), TakeMovieScene ) )
        {
            TestTrue( TEXT( "The created take plays the frames 0 to 30, like the shot it is created from" ), TakeMovieScene->GetPlaybackRange() == FramesToRange( 0, 30 ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreatedTakeGetsTheNextTakeIndexTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.FirstCreatedTakeGetsTheTakeIndexFollowingTheOneOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreatedTakeGetsTheNextTakeIndexTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipAssetsToolsTakeTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FAssetsToolsTakeTestStoryboard TestStoryboard( Storyboard );
    if( !TestStoryboard.IsValid() )
    {
        AddError( FAssetsToolsTakeTestStoryboard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const FBoardSectionTake* Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *TestStoryboard.Section );

    // The only take of the section, the shot, has the take index 3; the take indexes of the naming convention go by steps of 2
    const UShotSequence* TakeShot = Take ? Cast<UShotSequence>( Take->GetSequence() ) : nullptr;
    if( TestNotNull( TEXT( "A take playing a shot is returned for a section playing a shot" ), TakeShot ) )
    {
        TestEqual( TEXT( "The take index of the first created take is the one of the shot plus the step of the naming convention" ), TakeShot->NameElements.TakeIndex, 5 );
        TestEqual( TEXT( "The take index of the shot the take is created from is unchanged" ), TestStoryboard.Shot->NameElements.TakeIndex, 3 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreatedTakeIsSavedInTheSandboxTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.CreatedTakeIsSavedInTheFolderOfTheTest", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreatedTakeIsSavedInTheSandboxTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipAssetsToolsTakeTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FAssetsToolsTakeTestStoryboard TestStoryboard( Storyboard );
    if( !TestStoryboard.IsValid() )
    {
        AddError( FAssetsToolsTakeTestStoryboard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    const FBoardSectionTake* Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *TestStoryboard.Section );
    if( !TestNotNull( TEXT( "A take is returned for a section playing a shot" ), Take ) )
    {
        return true;
    }
    const UMovieSceneSequence* TakeSequence = Take->GetSequence();
    TestFalse( TEXT( "The created take has no file before it is saved" ), FTestStoryboardSandbox::IsOnDisk( TakeSequence ) );

    const bool bSaved = Storyboard.Save();

    TestTrue( TEXT( "The modified assets of the test are saved" ), bSaved );
    TestTrue( TEXT( "The created take is in the folder of the test" ), Storyboard.IsInFolder( TakeSequence ) );
    TestTrue( TEXT( "The created take has a file once saved" ), FTestStoryboardSandbox::IsOnDisk( TakeSequence ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreateTakeRefusesLockedLevelTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.CreateTakeInLockedLevelCreatesNoTake", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreateTakeRefusesLockedLevelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // No skip under revision control here: the tool refuses before it duplicates the shot
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    FAssetsToolsTakeTestStoryboard TestStoryboard( Storyboard );
    if( !TestStoryboard.IsValid() )
    {
        AddError( FAssetsToolsTakeTestStoryboard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    const FBoardSectionTake* Take = nullptr;

    {
        FAssetsToolsTakeLockedLevel LockedLevel;
        if( !LockedLevel.Level )
        {
            AddError( TEXT( "The editor has no current level to lock: the test cannot run" ) );
            return false;
        }

        Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *TestStoryboard.Section );
    }

    // The folder of the test holds 1 shot: the one the section plays
    TestNull( TEXT( "No take is returned while the current level is locked" ), Take );
    TestEqual( TEXT( "The section still has 1 take while the current level is locked" ), TestStoryboard.Section->GetTakes().Num(), 1 );
    TestTrue( TEXT( "The section still plays its shot while the current level is locked" ), TestStoryboard.Section->GetSequence() == TestStoryboard.Shot );
    TestEqual( TEXT( "The folder of the test holds no other shot than the one of the section while the current level is locked" ), Storyboard.FindAssets( UShotSequence::StaticClass() ).Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreateTakeClonesTheAnimationOfTheShotTest, "Odyssey.Epos.TracksEditor.ToolsTake.Assets.CreateTakeGivesTheTakeACopyOfTheAnimationOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreateTakeClonesTheAnimationOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipAssetsToolsTakeTestUnderRevisionControl( *this ) )
    {
        return true;
    }
    FAssetsToolsTakeTestStoryboardWithAnimation TestStoryboard;
    if( !TestStoryboard.IsBuilt() )
    {
        AddError( FAssetsToolsTakeTestStoryboardWithAnimation::GetNotBuiltMessage() );
        return false;
    }

    const FBoardSectionTake* Take = BoardSequenceTools::CreateTake( TestStoryboard.GetSequencer(), *TestStoryboard.Section );

    // The take is a duplicate of the shot, whose timeline section first plays the animation of the shot: the tool then clones this animation for the take
    if( TestNotNull( TEXT( "A take is returned for a section playing a shot holding an animation" ), Take ) )
    {
        const UOdysseyAnimation* TakeAnimation = FAssetsToolsTakeTestStoryboardWithAnimation::GetTimelineAnimation( Take->GetSequence() );
        if( TestNotNull( TEXT( "The timeline section of the created take plays an animation" ), TakeAnimation ) )
        {
            TestTrue( TEXT( "The animation played by the created take is not the animation of the shot it is created from" ), TakeAnimation != TestStoryboard.Animation );
        }
        TestTrue( TEXT( "The shot the take is created from still plays its own animation" ), FAssetsToolsTakeTestStoryboardWithAnimation::GetTimelineAnimation( TestStoryboard.Shot ) == TestStoryboard.Animation );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
