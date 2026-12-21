// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the tools of the board track which create assets (Private/Tools/EposSequenceTools_Board.cpp):
// the creation of a board, the insertion of a board or of a shot in the focused board, the clone of a section,
// and the clone of the content of a shot (ShotSequenceTools::CloneInnerContent and CloneInnerAnimation, private: reached through ShotSequenceTools::FTest).
//
// Tests of the kind Assets: these tools create real assets (boards, shots) through the asset tools and the naming convention,
// next to the root sequence. The root sequence is then a real asset of the sandbox folder of the module
// (Saved/Automation/Tmp/EposTracksEditorTests), so that the created assets land in it and are deleted with it.
// The tests of the clone refused for a section playing a board or in a locked level are here too:
// if the refusal is lost, the asset the tool then creates lands in the sandbox folder.
//
// The tests cloning a section or the content of a shot are skipped when revision control is enabled in the editor (run them with -SCCProvider=None):
// the asset tools then save the duplicated asset by themselves and ask the provider to add its file,
// a pending change in the workspace of the user which the sandbox does not revert.
//
// The tools of the board track which create no asset are tested in Core/EposTracksEditorCore_ToolsBoard_Tests.cpp.

#include "CineCameraActor.h"
#include "Containers/Array.h"
#include "Editor.h"
#include "Engine/Level.h"
#include "Evaluation/MovieSceneSectionParameters.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "ISourceControlModule.h"
#include "LevelEditorSubsystem.h"
#include "LevelUtils.h"
#include "Math/Range.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameRate.h"
#include "Misc/FrameTime.h"
#include "Misc/Guid.h"
#include "Misc/QualifiedFrameTime.h"
#include "MovieScene.h"
#include "MovieSceneCommonHelpers.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "UObject/Package.h"
#include "Variants/MovieSceneTimeWarpVariant.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "EposSequenceHelpers.h"
#include "NoteTrack/MovieSceneNoteSection.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationActor.h"
#include "OdysseyAnimationComponent.h"
#include "OdysseyAnimationTimelineSection.h"
#include "SequenceNameElements.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Tests/Access/EposTracksEditorTestAccess_ShotSequenceTools.h"
#include "Tests/EposTracksEditorAssetTestUtils.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"
#include "Tools/ResourceAssetTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-043: an insertion while the focused sequence is a shot, or under a root sequence which is not a board;
// - EPOS-BUG-138: the clone of the animations of several timeline sections sharing one animation;
// - EPOS-BUG-147: an insertion in a read-only board;
// - EPOS-BUG-154: the parameter iEmptyDrawings of CinematicBoardTrackTools::CloneSection, which is not used;
// - EPOS-BUG-193 (fixed by the commit cb63ab42c, now tested in EposTracksEditorCore_BoardSequenceHelpers_Tests.cpp): a Sequencer opened on a board whose shot holds a timeline section without animation (the shots inserted here are empty);
// - EPOS-BUG-251: the name given to the camera of a shot opened as the root sequence, so the label of the camera after the clone of the content;
// - EPOS-BUG-258: the clone of the content of a shot without camera, which clones neither its animations nor its notes.
//
// Not tested either:
// - the details of the clone of the content of a shot UNDER A BOARD (through CinematicBoardTrackTools::CloneSection): they are tested on a shot opened
//   as the root sequence. Under a board, only the call is tested, by one test whose cloned shot holds a camera and an animation asset created by the tools:
//   CloneSectionGivesACopyOfTheAnimationToTheTimelineSectionOfTheClonedShot. It needs the commit 2c604d41d: before it, an animation holding a cell
//   under a board crashed the editor run without rendering (EPOS-BUG-343, see FTestSpawningSequencer). The shots cloned by the other tests of CloneSection are empty;
// - the clone of the content of a shot whose camera or animation actor is possessed (actors of the level duplicated and bound again):
//   the duplication of actors and the replacement of a binding are not proven to run without a window;
// - the label and the folder of the cloned animation actor: with spawnables the actor stays the same and keeps its label;
// - the frame rates of the created sequences: they come from the settings of the Epos sequence editor (UEposSequenceEditorSettings),
//   which this module cannot reach. The ranges of the sections asserted here are in ticks of the root board of the test, so they do not depend on them.
//   The only test reading the playback range of a created shot is skipped when the shot does not use 24000 ticks per second:
//   the tool copies the number of ticks of the section without converting it (reported as a suspected bug, not asserted);
// - an insertion while the focused sequence is not an Epos sequence (a level sequence): a test Sequencer opened on a level sequence is not proven;
// - the undo of an insertion or of a clone: see Undo/EposTracksEditorUndo_ToolsBoard_Tests.cpp.

// Every range below is given in displayed frames of the root board of the test: 1 displayed frame = 1000 ticks.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * Skip a test cloning a section when revision control is enabled in the editor, with a warning saying so.
 *
 * IAssetTools::DuplicateAsset, called by CinematicBoardTrackTools::CloneSection, then saves the created asset by itself
 * and asks the revision control provider to add its file: a pending change in the workspace of the user, which the sandbox does not revert.
 * Call it before anything is created.
 *
 * @param Test The running test, which receives the warning.
 * @return true if the test must return at once.
 */
static bool
SkipToolsBoardAssetsTestUnderRevisionControl( FAutomationTestBase& Test )
{
    if( !ISourceControlModule::Get().IsEnabled() )
    {
        return false;
    }

    Test.AddWarning( TEXT( "SKIPPED: revision control is enabled in this editor: IAssetTools::DuplicateAsset would save the cloned shot and add it to revision control. Run the tests with -SCCProvider=None" ) );

    return true;
}

/**
 * Locks the current level of the editor, the one the tools read, and gives it back its previous state on destruction.
 *
 * The level is not modified otherwise: its package is not marked as modified.
 */
struct FToolsBoardAssetsLockedLevel
{
    FToolsBoardAssetsLockedLevel()
        : Level( GEditor->GetEditorSubsystem<ULevelEditorSubsystem>()->GetCurrentLevel() )
        , bWasLocked( Level && Level->bLocked )
    {
        if( Level )
        {
            Level->bLocked = true;
        }
    }

    ~FToolsBoardAssetsLockedLevel()
    {
        if( Level )
        {
            Level->bLocked = bWasLocked;
        }
    }

    FToolsBoardAssetsLockedLevel( const FToolsBoardAssetsLockedLevel& ) = delete;
    FToolsBoardAssetsLockedLevel& operator=( const FToolsBoardAssetsLockedLevel& ) = delete;

    /** The current level of the editor, or null if there is none. */
    ULevel* Level;

private:
    /** Whether the level was locked when the fixture was created. */
    bool bWasLocked;
};

/** Return the number of sections of the board track of a board, 0 if the board has no board track. */
static int32
CountToolsBoardAssetsSections( const UBoardSequence* Board )
{
    // The sections are read through the base class of the tracks
    const UMovieSceneTrack* BoardTrack = FTestSequences::GetBoardTrack( Board );

    return BoardTrack ? BoardTrack->GetAllSections().Num() : 0;
}

/**
 * Insert a shot over the frames 0 to 48 of the focused board, which must be empty, and return its section.
 *
 * The shot is empty: no camera, no animation, no note.
 */
static UMovieSceneCinematicBoardSection*
InsertToolsBoardAssetsShotToClone( FTestSpawningSequencer& TestSequencer )
{
    return Cast<UMovieSceneCinematicBoardSection>( CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) ) );
}

/**
 * Return the animation played by the only timeline section of the only animation actor of the shot played by a section of the root board.
 *
 * @param Player    The Sequencer playing the root board, as the player the helpers of the sequences take.
 * @param Section   A section of the board track of the root board, playing a shot.
 * @return          The animation, or null if the shot has not exactly one animation actor with exactly one timeline section.
 */
static UOdysseyAnimation*
GetToolsBoardAssetsTimelineAnimation( IMovieScenePlayer& Player, const UMovieSceneSubSection& Section )
{
    const TArray<FGuid> AnimationBindings = BoardSequenceHelpers::GetAnimationBindings( Player, Section, MovieSceneSequenceID::Root );
    if( AnimationBindings.Num() != 1 )
    {
        return nullptr;
    }

    const BoardSequenceHelpers::FInnerSequenceResult InnerSequence = BoardSequenceHelpers::GetInnerSequence( Player, Section, MovieSceneSequenceID::Root );
    const ShotSequenceHelpers::FFindOrCreateTimelineResult Result = ShotSequenceHelpers::FindTimelineTrackAndSections( Player, InnerSequence.mInnerSequence, InnerSequence.mInnerSequenceId, AnimationBindings[0] );
    if( Result.mSections.Num() != 1 || !Result.mSections[0].IsValid() )
    {
        return nullptr;
    }

    return Result.mSections[0]->GetAnimation();
}

/**
 * Empties the history of the actors selected by the user, which the tools keep for the whole session, and gives it back on destruction.
 *
 * The tools select the actors they create, and the customizations of the Epos sequences, active on the test Sequencer,
 * add each selected actor to this history: without this fixture, a test would leave its actors in the history read by the next tests.
 * It is only emptied and given back: no test of this file reads it.
 *
 * Declare it before the Sequencer of the test.
 */
struct FToolsBoardAssetsSelectedHistory
{
    FToolsBoardAssetsSelectedHistory()
        : PreviousHistory( ShotSequenceTools::FTest::GetSelectedHistory() )
    {
        ShotSequenceTools::FTest::ResetSelectedHistory();
    }

    ~FToolsBoardAssetsSelectedHistory()
    {
        ShotSequenceTools::FTest::GetSelectedHistory() = PreviousHistory;
    }

    FToolsBoardAssetsSelectedHistory( const FToolsBoardAssetsSelectedHistory& ) = delete;
    FToolsBoardAssetsSelectedHistory& operator=( const FToolsBoardAssetsSelectedHistory& ) = delete;

private:
    /** The history when the fixture was created. */
    TArray<ShotSequenceTools::FTest::FBindingAndActorClass> PreviousHistory;
};

/**
 * A shot asset of 48 frames of the folder of the test, opened as the ROOT sequence of a Sequencer, holding the spawnable camera the tools create in it
 * and, when asked, the spawnable animation actor the tools create with the camera.
 *
 * No animation is given to the tools: they create the asset of the animation, with its first cell, in the folder of the test.
 * The clone of an asset needs a real asset: the transient animations of FTestAnimations cannot be cloned.
 * The shot is the root sequence, not a shot under a board: before the commit 2c604d41d, an animation holding a cell was only allowed there (see FTestSpawningSequencer).
 */
struct FToolsBoardAssetsShotWithContent
{
    /**
     * @param bWithAnimation    Whether an animation actor, with its animation asset, is created with the camera.
     */
    explicit FToolsBoardAssetsShotWithContent( bool bWithAnimation )
        : Shot( Storyboard.CreateShot( TEXT( "Shot" ) ) )
        , TestSequencer( Shot )
        , bHasAnimation( bWithAnimation )
    {
        Shot->Resize( FramesToTicks( 48 ) );

        FCameraArgs CameraArgs;
        CameraArgs.mSpawnable = true;
        if( bWithAnimation )
        {
            FAnimationArgs AnimationArgs;
            AnimationArgs.mSpawnable = true;
            ShotSequenceTools::CreateCameraWithAnimation( GetSequencer(), CameraArgs, AnimationArgs );
        }
        else
        {
            ShotSequenceTools::FTest::CreateCamera( *TestSequencer.Sequencer, Shot, MovieSceneSequenceID::Root, CameraArgs, nullptr );
        }

        CameraBinding = ShotSequenceHelpers::GetCameraBinding( GetPlayer(), Shot, MovieSceneSequenceID::Root );

        const TArray<FGuid> AnimationBindings = ShotSequenceHelpers::GetAnimationBindings( GetPlayer(), Shot, MovieSceneSequenceID::Root );
        if( AnimationBindings.Num() == 1 )
        {
            AnimationBinding = AnimationBindings[0];
        }
    }

    FToolsBoardAssetsShotWithContent( const FToolsBoardAssetsShotWithContent& ) = delete;
    FToolsBoardAssetsShotWithContent& operator=( const FToolsBoardAssetsShotWithContent& ) = delete;

    /** Return the message of the error raised when the content of the shot of a test is not created. */
    static const TCHAR* GetNotBuiltMessage()
    {
        return TEXT( "The camera of the test shot, or its animation actor with its timeline section and its animation asset, is not created: the test cannot run" );
    }

    /** Return whether the camera is created and spawned and, when an animation is asked, whether its timeline section plays an animation. */
    bool IsBuilt() const
    {
        if( !GetCamera() )
        {
            return false;
        }

        return !bHasAnimation || GetTimelineAnimation() != nullptr;
    }

    /** Return the Sequencer playing the shot, as the tools take it. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer.Sequencer.Get();
    }

    /** Return the Sequencer as the player the helpers of the sequences take. */
    IMovieScenePlayer& GetPlayer() const
    {
        return TestSequencer.GetPlayer();
    }

    /** Return the camera spawned for the shot, or null. */
    ACineCameraActor* GetCamera() const
    {
        return ShotSequenceHelpers::GetCameraSpawned( GetPlayer(), Shot, MovieSceneSequenceID::Root, CameraBinding );
    }

    /** Return the animation played by the only timeline section of the animation actor, or null if it has not exactly one timeline section. */
    UOdysseyAnimation* GetTimelineAnimation() const
    {
        if( !AnimationBinding.IsValid() )
        {
            return nullptr;
        }

        const ShotSequenceHelpers::FFindOrCreateTimelineResult Result = ShotSequenceHelpers::FindTimelineTrackAndSections( GetPlayer(), Shot, MovieSceneSequenceID::Root, AnimationBinding );
        if( Result.mSections.Num() != 1 || !Result.mSections[0].IsValid() )
        {
            return nullptr;
        }

        return Result.mSections[0]->GetAnimation();
    }

    /** Return the animation displayed by the only animation actor spawned for the shot, or null if not exactly one is spawned. */
    UOdysseyAnimation* GetDisplayedAnimation() const
    {
        if( !AnimationBinding.IsValid() )
        {
            return nullptr;
        }

        const TArray<AOdysseyAnimationActor*> AnimationActors = ShotSequenceHelpers::GetAnimationSpawned( GetPlayer(), Shot, MovieSceneSequenceID::Root, AnimationBinding );

        return AnimationActors.Num() == 1 ? AnimationActors[0]->GetAnimationComponent()->GetAnimation() : nullptr;
    }

    /** Return the animation held by the object template of the binding of the animation actor, the one a newly spawned actor starts with, or null. */
    UOdysseyAnimation* GetTemplateAnimation() const
    {
        if( !AnimationBinding.IsValid() )
        {
            return nullptr;
        }

        const AOdysseyAnimationActor* Template = Cast<AOdysseyAnimationActor>( MovieSceneHelpers::GetObjectTemplate( Shot, AnimationBinding, GetSequencer()->GetSharedPlaybackState(), 0 ) );

        return Template ? Template->GetAnimationComponent()->GetAnimation() : nullptr;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;

    /** The shot asset, root sequence of the Sequencer. */
    UShotSequence* Shot;

    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;
    FToolsBoardAssetsSelectedHistory SelectedHistory;
    FTestSpawningSequencer TestSequencer;

    /** The binding of the camera of the shot, invalid if it is not created. */
    FGuid CameraBinding;

    /** The binding of the animation actor of the shot, invalid if it is not created. */
    FGuid AnimationBinding;

private:
    /** Whether an animation actor was asked with the camera. */
    bool bHasAnimation;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCreateBoardCreatesTheAssetAtTheAskedPathTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CreateBoardCreatesTheAssetAtTheAskedPath", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCreateBoardCreatesTheAssetAtTheAskedPathTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;

    const UBoardSequence* Board = BoardSequenceTools::CreateBoard( Storyboard.GetFolder(), TEXT( "CreatedBoard" ) );

    if( TestNotNull( TEXT( "The board is created" ), Board ) )
    {
        TestEqual( TEXT( "The package of the created board has the asked path and name" ), Board->GetPackage()->GetName(), FString( TEXT( "/Automation/EposTracksEditorTests/CreatedBoard" ) ) );
        TestTrue( TEXT( "The created board is known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( Board ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCreateBoardCopiesTheGlobalElementsTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CreateBoardCopiesTheGlobalElementsOfTheNamingConvention", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCreateBoardCopiesTheGlobalElementsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;

    const UBoardSequence* Board = BoardSequenceTools::CreateBoard( Storyboard.GetFolder(), TEXT( "CreatedBoard" ) );

    if( TestNotNull( TEXT( "The board is created" ), Board ) )
    {
        const FBoardNameElements& NameElements = Board->NameElements;
        TestEqual( TEXT( "The studio name of the created board is the one of the naming convention" ), NameElements.StudioName, FString( TEXT( "GlobalStudio" ) ) );
        TestEqual( TEXT( "The studio acronym of the created board is the one of the naming convention" ), NameElements.StudioAcronym, FString( TEXT( "GS" ) ) );
        TestEqual( TEXT( "The license name of the created board is the one of the naming convention" ), NameElements.LicenseName, FString( TEXT( "GlobalLicense" ) ) );
        TestEqual( TEXT( "The license acronym of the created board is the one of the naming convention" ), NameElements.LicenseAcronym, FString( TEXT( "GL" ) ) );
        TestEqual( TEXT( "The production name of the created board is the one of the naming convention" ), NameElements.ProductionName, FString( TEXT( "GlobalProduction" ) ) );
        TestEqual( TEXT( "The production acronym of the created board is the one of the naming convention" ), NameElements.ProductionAcronym, FString( TEXT( "GP" ) ) );
        TestTrue( TEXT( "The created board is a serie like the naming convention says" ), NameElements.IsSerie );
        TestEqual( TEXT( "The season of the created board is the one of the naming convention" ), NameElements.Season, 4 );
        TestEqual( TEXT( "The episode of the created board is the one of the naming convention" ), NameElements.Episode, 6 );
        TestEqual( TEXT( "The part of the created board is the one of the naming convention" ), NameElements.Part, FString( TEXT( "GlobalPart" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCreateBoardCopiesTheInitialsTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CreateBoardCopiesTheInitialsOfTheUser", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCreateBoardCopiesTheInitialsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;

    const UBoardSequence* Board = BoardSequenceTools::CreateBoard( Storyboard.GetFolder(), TEXT( "CreatedBoard" ) );

    if( TestNotNull( TEXT( "The board is created" ), Board ) )
    {
        TestEqual( TEXT( "The initials of the created board are the ones of the user of the naming convention" ), Board->NameElements.Initials, FString( TEXT( "TU" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotCreatesAShotAssetTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotCreatesAShotAssetInThePrivateFolderOfTheRootBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotCreatesAShotAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* ShotSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    if( TestNotNull( TEXT( "A section is inserted in the root board" ), ShotSection ) )
    {
        const UMovieSceneSequence* InsertedSequence = ShotSection->GetSequence();
        TestNotNull( TEXT( "The inserted section plays a shot" ), Cast<UShotSequence>( InsertedSequence ) );
        TestEqual( TEXT( "The asset of the inserted shot is in the private folder of the root board" ), FTestStoryboardSandbox::GetFolderOf( InsertedSequence ), Storyboard.GetPrivateFolder() );
        TestTrue( TEXT( "The asset of the inserted shot is known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( InsertedSequence ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotGivesTheAskedDurationTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotGivesTheAskedDurationToTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotGivesTheAskedDurationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* ShotSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    if( TestNotNull( TEXT( "A section is inserted in the root board" ), ShotSection ) )
    {
        TestTrue( TEXT( "The section inserted at the frame 0 for 48 frames covers the frames [0, 48)" ), ShotSection->GetTrueRange() == FramesToRange( 0, 48 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotInEmptyBoardTakesTheBoardDurationTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotWithoutDurationInAnEmptyBoardTakesTheDurationOfTheBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotInEmptyBoardTakesTheBoardDurationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    // The root board, which has no section, plays the frames [0, 72)
    Storyboard.Root->Resize( FramesToTicks( 72 ) );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* ShotSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ) );

    if( TestNotNull( TEXT( "A section is inserted in the root board" ), ShotSection ) )
    {
        TestTrue( TEXT( "The first section inserted without duration in a board of 72 frames covers the frames [0, 72)" ), ShotSection->GetTrueRange() == FramesToRange( 0, 72 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotTakesTheDurationOfTheSectionAtTheTimeTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotWithoutDurationTakesTheDurationOfTheSectionAtTheTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotTakesTheDurationOfTheSectionAtTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    // The frame 10 is in the first half of the first section, which covers the frames [0, 48): the new section takes its place
    const UMovieSceneSubSection* SecondSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 10 ) );

    if( TestNotNull( TEXT( "A second section is inserted in the root board" ), SecondSection ) )
    {
        TestTrue( TEXT( "The section inserted without duration at a time of a section of 48 frames lasts 48 frames: it covers the frames [0, 48)" ), SecondSection->GetTrueRange() == FramesToRange( 0, 48 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotShiftsTheSectionAtTheTimeTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotInTheFirstHalfOfASectionShiftsThatSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotShiftsTheSectionAtTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    const UMovieSceneSubSection* FirstSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );
    if( !TestNotNull( TEXT( "A first section is inserted in the root board" ), FirstSection ) )
    {
        return false;
    }

    // The frame 10 is in the first half of the first section, which covers the frames [0, 48): the new section of 24 frames takes its place
    CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 10 ), FramesToTicks( 24 ) );

    TestTrue( TEXT( "The section covering the frames [0, 48) covers the frames [24, 72) once a section of 24 frames is inserted in its first half" ), FirstSection->GetTrueRange() == FramesToRange( 24, 72 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotGivesTheSectionDurationToTheShotTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotGivesTheDurationOfTheSectionToTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotGivesTheSectionDurationToTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* ShotSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    if( TestNotNull( TEXT( "A section is inserted in the root board" ), ShotSection ) && TestNotNull( TEXT( "The inserted section plays a sequence" ), ShotSection->GetSequence() ) )
    {
        // The tick resolution of a created shot comes from the settings of the Epos sequence editor, which this module cannot guard
        const UMovieScene* ShotMovieScene = ShotSection->GetSequence()->GetMovieScene();
        if( ShotMovieScene->GetTickResolution() != TestTickRate )
        {
            AddWarning( TEXT( "SKIPPED: the shots created by the Epos sequence editor settings do not use 24000 ticks per second" ) );
            return true;
        }

        // 48 frames of the root board are 2 seconds: 48000 ticks of a shot of 24000 ticks per second
        const TRange<FFrameNumber> ShotRange = ShotMovieScene->GetPlaybackRange();
        TestTrue( TEXT( "The shot of a section of 2 seconds plays the ticks [0, 48000), 2 seconds at 24000 ticks per second" ), ShotRange == TRange<FFrameNumber>( FFrameNumber( 0 ), FFrameNumber( 48000 ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotStoresTheNameElementsTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotStoresTheNameElementsOfTheNamingConvention", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotStoresTheNameElementsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* ShotSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    const UShotSequence* InsertedShot = ShotSection ? Cast<UShotSequence>( ShotSection->GetSequence() ) : nullptr;
    if( TestNotNull( TEXT( "A section playing a shot is inserted in the root board" ), InsertedShot ) )
    {
        // No sequence of the storyboard has name elements: the ones of the settings are taken. The shots are numbered from 8, their takes from 3
        const FShotNameElements& NameElements = InsertedShot->NameElements;
        TestEqual( TEXT( "The index of the first inserted shot is the first shot index of the naming convention" ), NameElements.Index, 8 );
        TestEqual( TEXT( "The take index of the first inserted shot is the first take index of the naming convention" ), NameElements.TakeIndex, 3 );
        TestEqual( TEXT( "The studio name of the inserted shot is the one of the naming convention" ), NameElements.StudioName, FString( TEXT( "GlobalStudio" ) ) );
        TestEqual( TEXT( "The initials of the inserted shot are the ones of the user of the naming convention" ), NameElements.Initials, FString( TEXT( "TU" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotResizesTheBoardTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotResizesTheBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotResizesTheBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    // The root board, which has no section, plays the frames [0, 12)
    Storyboard.Root->Resize( FramesToTicks( 12 ) );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    TestTrue( TEXT( "The board of 12 frames plays the frames [0, 48) once a section of 48 frames is inserted in it" ), Storyboard.Root->GetMovieScene()->GetPlaybackRange() == FramesToRange( 0, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotInInnerBoardResizesItsSectionTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotInAnInnerBoardResizesTheSectionOfTheInnerBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotInInnerBoardResizesItsSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    UBoardSequence* InnerBoard = Storyboard.CreateBoard( TEXT( "Inner" ) );
    InnerBoard->Resize( FramesToTicks( 48 ) );
    UMovieSceneSubSection* InnerSection = FTestStoryboardSandbox::AddSection( Storyboard.Root, InnerBoard, 0, 48 );
    if( !TestNotNull( TEXT( "The section of the inner board is created" ), InnerSection ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    if( !TestTrue( TEXT( "The inner board is the focused sequence once its section is focused" ), TestSequencer.Focus( *InnerSection ) ) )
    {
        return false;
    }

    CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 72 ) );

    TestTrue( TEXT( "The section of the inner board covers the frames [0, 72) of the root board once a shot of 72 frames is inserted in the empty inner board" ), InnerSection->GetTrueRange() == FramesToRange( 0, 72 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotMovesTheTimeTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotMovesTheTimeToTheStartOfTheNewSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotMovesTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    // The frame 60 is after the first section, which covers the frames [0, 48): the new section follows it, from the frame 48
    CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 60 ), FramesToTicks( 24 ) );

    const FFrameTime LocalTime = TestSequencer.Sequencer->GetLocalTime().Time;
    TestEqual( TEXT( "The time is at the tick 48000, the frame 48 where the new section starts, once the section is inserted" ), LocalTime.FrameNumber.Value, 48000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertShotCreatesTheBoardTrackTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertShotCreatesTheBoardTrackOfABoardWithoutOne", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertShotCreatesTheBoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    UMovieSceneCinematicBoardTrack* PreviousBoardTrack = FTestSequences::GetBoardTrack( Storyboard.Root );
    if( PreviousBoardTrack )
    {
        Storyboard.Root->GetMovieScene()->RemoveTrack( *PreviousBoardTrack );
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* ShotSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    TestNotNull( TEXT( "A section is inserted in a root board which had no board track" ), ShotSection );
    TestNotNull( TEXT( "The root board which had no board track has one once a shot is inserted" ), FTestSequences::GetBoardTrack( Storyboard.Root ) );
    TestEqual( TEXT( "The board track created by the insertion holds 1 section" ), CountToolsBoardAssetsSections( Storyboard.Root ), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertBoardCreatesABoardAssetTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertBoardCreatesABoardAssetInThePrivateFolderOfTheRootBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertBoardCreatesABoardAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* BoardSection = CinematicBoardTrackTools::InsertBoard( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    if( TestNotNull( TEXT( "A section is inserted in the root board" ), BoardSection ) )
    {
        const UMovieSceneSequence* InsertedSequence = BoardSection->GetSequence();
        TestNotNull( TEXT( "The inserted section plays a board" ), Cast<UBoardSequence>( InsertedSequence ) );
        TestEqual( TEXT( "The asset of the inserted board is in the private folder of the root board" ), FTestStoryboardSandbox::GetFolderOf( InsertedSequence ), Storyboard.GetPrivateFolder() );
        TestTrue( TEXT( "The asset of the inserted board is known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( InsertedSequence ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsInsertBoardStoresTheNameElementsTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.InsertBoardStoresTheNameElementsOfTheNamingConvention", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsInsertBoardStoresTheNameElementsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* BoardSection = CinematicBoardTrackTools::InsertBoard( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );

    const UBoardSequence* InsertedBoard = BoardSection ? Cast<UBoardSequence>( BoardSection->GetSequence() ) : nullptr;
    if( TestNotNull( TEXT( "A section playing a board is inserted in the root board" ), InsertedBoard ) )
    {
        // No sequence of the storyboard has name elements: the ones of the settings are taken. The boards are numbered from 7
        const FBoardNameElements& NameElements = InsertedBoard->NameElements;
        TestEqual( TEXT( "The index of the first inserted board is the first board index of the naming convention" ), NameElements.Index, 7 );
        TestEqual( TEXT( "The studio name of the inserted board is the one of the naming convention" ), NameElements.StudioName, FString( TEXT( "GlobalStudio" ) ) );
        TestEqual( TEXT( "The initials of the inserted board are the ones of the user of the naming convention" ), NameElements.Initials, FString( TEXT( "TU" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionOfBoardIsNullTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionOfASectionPlayingABoardCreatesNothing", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionOfBoardIsNullTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    UBoardSequence* InnerBoard = Storyboard.CreateBoard( TEXT( "Inner" ) );
    InnerBoard->Resize( FramesToTicks( 48 ) );
    UMovieSceneCinematicBoardSection* InnerSection = Cast<UMovieSceneCinematicBoardSection>( FTestStoryboardSandbox::AddSection( Storyboard.Root, InnerBoard, 0, 48 ) );
    if( !TestNotNull( TEXT( "The section of the inner board is created" ), InnerSection ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), InnerSection, FrameToTick( 60 ), false );

    TestNull( TEXT( "No section is returned by the clone of a section which plays a board" ), ClonedSection );
    TestEqual( TEXT( "The focused board, which had 1 section, still has 1 section" ), CountToolsBoardAssetsSections( Storyboard.Root ), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionInLockedLevelIsNullTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionCreatesNothingWhenTheCurrentLevelIsLocked", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionInLockedLevelIsNullTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    UMovieSceneCinematicBoardSection* ShotSection = InsertToolsBoardAssetsShotToClone( TestSequencer );
    if( !TestNotNull( TEXT( "The section to clone is inserted in the root board" ), ShotSection ) )
    {
        return false;
    }
    TestSequencer.Refresh();
    const FToolsBoardAssetsLockedLevel LockedLevel;
    if( !LockedLevel.Level )
    {
        AddError( TEXT( "The editor has no current level to lock: the test cannot run" ) );
        return false;
    }
    if( !TestTrue( TEXT( "The current level of the editor is locked" ), FLevelUtils::IsLevelLocked( LockedLevel.Level ) ) )
    {
        return false;
    }

    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), ShotSection, FrameToTick( 60 ), false );

    TestNull( TEXT( "No section is returned by a clone asked while the current level is locked" ), ClonedSection );
    TestEqual( TEXT( "The focused board, which had 1 section, still has 1 section" ), CountToolsBoardAssetsSections( Storyboard.Root ), 1 );
    TestEqual( TEXT( "The folder of the test still holds 1 shot asset, the shot of the section to clone" ), Storyboard.FindAssets( UShotSequence::StaticClass() ).Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionDuplicatesTheShotTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionDuplicatesTheShotInANewAsset", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionDuplicatesTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    UMovieSceneCinematicBoardSection* ShotSection = InsertToolsBoardAssetsShotToClone( TestSequencer );
    if( !TestNotNull( TEXT( "The section to clone is inserted in the root board" ), ShotSection ) )
    {
        return false;
    }
    TestSequencer.Refresh();

    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), ShotSection, FrameToTick( 60 ), false );

    if( TestNotNull( TEXT( "A section is returned by the clone of a section playing a shot" ), ClonedSection ) )
    {
        const UMovieSceneSequence* ClonedSequence = ClonedSection->GetSequence();
        TestNotNull( TEXT( "The cloned section plays a shot" ), Cast<UShotSequence>( ClonedSequence ) );
        TestTrue( TEXT( "The shot of the cloned section is not the shot of the section it is cloned from" ), ClonedSequence != ShotSection->GetSequence() );
        TestEqual( TEXT( "The asset of the cloned shot is in the private folder of the root board" ), FTestStoryboardSandbox::GetFolderOf( ClonedSequence ), Storyboard.GetPrivateFolder() );
        TestTrue( TEXT( "The asset of the cloned shot is known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( ClonedSequence ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionTakesTheDurationOfTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionGivesTheDurationOfTheClonedSectionToTheNewSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionTakesTheDurationOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    UMovieSceneCinematicBoardSection* ShotSection = InsertToolsBoardAssetsShotToClone( TestSequencer );
    if( !TestNotNull( TEXT( "The section to clone is inserted in the root board" ), ShotSection ) )
    {
        return false;
    }
    TestSequencer.Refresh();

    // The frame 60 is after the section to clone, which covers the frames [0, 48): the new section follows it, from the frame 48
    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), ShotSection, FrameToTick( 60 ), false );

    if( TestNotNull( TEXT( "A section is returned by the clone of a section playing a shot" ), ClonedSection ) )
    {
        TestTrue( TEXT( "The clone of a section of 48 frames, asked after it, covers the frames [48, 96)" ), ClonedSection->GetTrueRange() == FramesToRange( 48, 96 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionGivesTheNextShotIndexTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionGivesTheNextShotIndexToTheClone", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionGivesTheNextShotIndexTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    UMovieSceneCinematicBoardSection* ShotSection = InsertToolsBoardAssetsShotToClone( TestSequencer );
    if( !TestNotNull( TEXT( "The section to clone is inserted in the root board" ), ShotSection ) )
    {
        return false;
    }
    TestSequencer.Refresh();

    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), ShotSection, FrameToTick( 60 ), false );

    const UShotSequence* ClonedShot = ClonedSection ? Cast<UShotSequence>( ClonedSection->GetSequence() ) : nullptr;
    if( TestNotNull( TEXT( "A section playing a shot is returned by the clone" ), ClonedShot ) )
    {
        // The shot to clone is the first one, of index 8; the shots are numbered by steps of 6
        TestEqual( TEXT( "The index of the clone of the shot of index 8 is the next shot index of the naming convention" ), ClonedShot->NameElements.Index, 14 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionCopiesTheStartOffsetTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionCopiesTheStartOffsetOfTheClonedSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionCopiesTheStartOffsetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    UMovieSceneCinematicBoardSection* ShotSection = InsertToolsBoardAssetsShotToClone( TestSequencer );
    if( !TestNotNull( TEXT( "The section to clone is inserted in the root board" ), ShotSection ) )
    {
        return false;
    }
    ShotSection->Parameters.StartFrameOffset = FFrameNumber( 5000 );
    TestSequencer.Refresh();

    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), ShotSection, FrameToTick( 60 ), false );

    if( TestNotNull( TEXT( "A section is returned by the clone of a section playing a shot" ), ClonedSection ) )
    {
        TestEqual( TEXT( "The clone of a section starting its shot at the tick 5000 starts its shot at the tick 5000" ), ClonedSection->Parameters.StartFrameOffset.Value, 5000 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionCopiesTheTimeScaleTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionCopiesTheTimeScaleOfTheClonedSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionCopiesTheTimeScaleTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    UMovieSceneCinematicBoardSection* ShotSection = InsertToolsBoardAssetsShotToClone( TestSequencer );
    if( !TestNotNull( TEXT( "The section to clone is inserted in the root board" ), ShotSection ) )
    {
        return false;
    }
    ShotSection->Parameters.TimeScale = 2.0;
    TestSequencer.Refresh();

    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), ShotSection, FrameToTick( 60 ), false );

    if( TestNotNull( TEXT( "A section is returned by the clone of a section playing a shot" ), ClonedSection ) )
    {
        TestTrue( TEXT( "The clone of a section playing its shot at the rate 2 plays its shot at the rate 2" ), ClonedSection->Parameters.TimeScale == FMovieSceneTimeWarpVariant( 2.0 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionCopiesThePreRollTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionCopiesThePreRollOfTheClonedSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionCopiesThePreRollTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    UMovieSceneCinematicBoardSection* ShotSection = InsertToolsBoardAssetsShotToClone( TestSequencer );
    if( !TestNotNull( TEXT( "The section to clone is inserted in the root board" ), ShotSection ) )
    {
        return false;
    }
    ShotSection->SetPreRollFrames( 12000 );
    TestSequencer.Refresh();

    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), ShotSection, FrameToTick( 60 ), false );

    if( TestNotNull( TEXT( "A section is returned by the clone of a section playing a shot" ), ClonedSection ) )
    {
        TestEqual( TEXT( "The clone of a section with a pre-roll of 12000 ticks has a pre-roll of 12000 ticks" ), ClonedSection->GetPreRollFrames(), 12000 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneSectionClonesTheAnimationOfTheShotTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneSectionGivesACopyOfTheAnimationToTheTimelineSectionOfTheClonedShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneSectionClonesTheAnimationOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;
    FToolsBoardAssetsSelectedHistory SelectedHistory;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );
    UMovieSceneCinematicBoardSection* ShotSection = InsertToolsBoardAssetsShotToClone( TestSequencer );
    if( !TestNotNull( TEXT( "The section to clone is inserted in the root board" ), ShotSection ) )
    {
        return false;
    }
    TestSequencer.Refresh();

    // No animation is given: the tool creates the asset of the animation, with its first cell, in the folder of the test.
    // The clone of an asset needs a real asset, and the animation holds a cell under a board: it needs the commit 2c604d41d (see FTestSpawningSequencer)
    FCameraArgs CameraArgs;
    CameraArgs.mSpawnable = true;
    FAnimationArgs AnimationArgs;
    AnimationArgs.mSpawnable = true;
    BoardSequenceTools::CreateCameraWithAnimation( TestSequencer.Sequencer.Get(), *ShotSection, FrameToTick( 0 ), CameraArgs, AnimationArgs );
    TestSequencer.Refresh();

    const UOdysseyAnimation* OriginalAnimation = GetToolsBoardAssetsTimelineAnimation( TestSequencer.GetPlayer(), *ShotSection );
    if( !FTestStoryboardSandbox::IsInRegistry( OriginalAnimation ) )
    {
        AddError( TEXT( "The animation actor of the shot to clone, with its timeline section and its animation asset, is not created: the test cannot run" ) );
        return false;
    }

    // The clone of the animations themselves is tested through CloneInnerAnimation: only the clone of the content of the new shot is tested here
    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), ShotSection, FrameToTick( 60 ), false );

    if( TestNotNull( TEXT( "A section is returned by the clone of a section playing a shot with an animation" ), ClonedSection ) )
    {
        TestSequencer.Refresh();

        const UOdysseyAnimation* ClonedAnimation = GetToolsBoardAssetsTimelineAnimation( TestSequencer.GetPlayer(), *ClonedSection );
        if( TestNotNull( TEXT( "The timeline section of the animation actor of the cloned shot plays an animation" ), ClonedAnimation ) )
        {
            TestTrue( TEXT( "The timeline section of the cloned shot plays another animation than the one of the shot it is cloned from" ), ClonedAnimation != OriginalAnimation );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneInnerAnimationClonesTheTimelineAnimationTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneInnerAnimationGivesACopyOfTheAnimationToTheTimelineSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneInnerAnimationClonesTheTimelineAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FToolsBoardAssetsShotWithContent TestShot( /* bWithAnimation */ true );
    if( !TestShot.IsBuilt() )
    {
        AddError( FToolsBoardAssetsShotWithContent::GetNotBuiltMessage() );
        return false;
    }
    const UOdysseyAnimation* OriginalAnimation = TestShot.GetTimelineAnimation();

    ShotSequenceTools::FTest::CloneInnerAnimation( TestShot.GetSequencer(), TestShot.Shot, MovieSceneSequenceID::Root, TestShot.Shot->GetMovieScene(), TestShot.AnimationBinding, /* bIsSpawnable */ true, TestShot.GetCamera(), /* bAttachAnimationToCamera */ false );

    const UOdysseyAnimation* ClonedAnimation = TestShot.GetTimelineAnimation();
    if( TestNotNull( TEXT( "The timeline section of the animation actor still plays an animation once the animation is cloned" ), ClonedAnimation ) )
    {
        TestTrue( TEXT( "The timeline section plays another animation than the one it played before the clone" ), ClonedAnimation != OriginalAnimation );
        TestTrue( TEXT( "The animation played by the timeline section after the clone is an asset known by the asset registry" ), FTestStoryboardSandbox::IsInRegistry( ClonedAnimation ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneInnerAnimationDisplaysTheCopyTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneInnerAnimationMakesTheAnimationActorDisplayTheCopyOfTheAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneInnerAnimationDisplaysTheCopyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FToolsBoardAssetsShotWithContent TestShot( /* bWithAnimation */ true );
    const UOdysseyAnimation* OriginalAnimation = TestShot.IsBuilt() ? TestShot.GetDisplayedAnimation() : nullptr;
    if( !OriginalAnimation )
    {
        AddError( FToolsBoardAssetsShotWithContent::GetNotBuiltMessage() );
        return false;
    }

    ShotSequenceTools::FTest::CloneInnerAnimation( TestShot.GetSequencer(), TestShot.Shot, MovieSceneSequenceID::Root, TestShot.Shot->GetMovieScene(), TestShot.AnimationBinding, /* bIsSpawnable */ true, TestShot.GetCamera(), /* bAttachAnimationToCamera */ false );

    // Read before any evaluation of the Sequencer: an evaluation gives the animation of the timeline section to the actor, whatever the clone gave it
    const UOdysseyAnimation* DisplayedAnimation = TestShot.GetDisplayedAnimation();
    if( TestNotNull( TEXT( "The animation actor spawned for the shot still displays an animation once the animation is cloned" ), DisplayedAnimation ) )
    {
        TestTrue( TEXT( "The animation actor displays another animation than the one it displayed before the clone, before any evaluation of the Sequencer" ), DisplayedAnimation != OriginalAnimation );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneInnerAnimationUpdatesTheTemplateTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneInnerAnimationGivesACopyOfTheAnimationToTheTemplateOfTheSpawnableActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneInnerAnimationUpdatesTheTemplateTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FToolsBoardAssetsShotWithContent TestShot( /* bWithAnimation */ true );
    const UOdysseyAnimation* OriginalAnimation = TestShot.IsBuilt() ? TestShot.GetTemplateAnimation() : nullptr;
    if( !OriginalAnimation )
    {
        AddError( TEXT( "The content of the test shot is not created, or the object template of its animation actor holds no animation: the test cannot run" ) );
        return false;
    }

    ShotSequenceTools::FTest::CloneInnerAnimation( TestShot.GetSequencer(), TestShot.Shot, MovieSceneSequenceID::Root, TestShot.Shot->GetMovieScene(), TestShot.AnimationBinding, /* bIsSpawnable */ true, TestShot.GetCamera(), /* bAttachAnimationToCamera */ false );

    const UOdysseyAnimation* TemplateAnimation = TestShot.GetTemplateAnimation();
    if( TestNotNull( TEXT( "The object template of the spawnable animation actor still holds an animation once the animation is cloned" ), TemplateAnimation ) )
    {
        TestTrue( TEXT( "The object template of the spawnable animation actor holds another animation than the one it held before the clone" ), TemplateAnimation != OriginalAnimation );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneInnerContentClonesTheAnimationTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneInnerContentClonesTheAnimationOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneInnerContentClonesTheAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FToolsBoardAssetsShotWithContent TestShot( /* bWithAnimation */ true );
    if( !TestShot.IsBuilt() )
    {
        AddError( FToolsBoardAssetsShotWithContent::GetNotBuiltMessage() );
        return false;
    }
    const UOdysseyAnimation* OriginalAnimation = TestShot.GetTimelineAnimation();

    // The clone of the animations themselves is tested through CloneInnerAnimation: only its call for the animation of the shot is tested here
    ShotSequenceTools::FTest::CloneInnerContent( TestShot.GetSequencer(), TestShot.Shot, MovieSceneSequenceID::Root, /* bEmptyDrawings */ false );

    const UOdysseyAnimation* ClonedAnimation = TestShot.GetTimelineAnimation();
    if( TestNotNull( TEXT( "The timeline section of the animation actor still plays an animation once the content of the shot is cloned" ), ClonedAnimation ) )
    {
        TestTrue( TEXT( "The timeline section plays another animation than the one it played before the clone of the content of the shot" ), ClonedAnimation != OriginalAnimation );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardAssetsCloneInnerContentClonesTheNoteTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Assets.CloneInnerContentGivesACopyOfTheNoteToTheNoteSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardAssetsCloneInnerContentClonesTheNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipToolsBoardAssetsTestUnderRevisionControl( *this ) )
    {
        return true;
    }

    FToolsBoardAssetsShotWithContent TestShot( /* bWithAnimation */ false );
    if( !TestShot.IsBuilt() )
    {
        AddError( FToolsBoardAssetsShotWithContent::GetNotBuiltMessage() );
        return false;
    }
    // The note is a real asset: the transient note of AddTestNote() cannot be cloned
    UStoryNote* Note = ProjectAssetTools::CreateNote( *TestShot.TestSequencer.Sequencer, TestShot.Shot, MovieSceneSequenceID::Root );
    UMovieSceneNoteTrack* NoteTrack = TestShot.Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    const UMovieSceneNoteSection* NoteSection = Note && NoteTrack ? Cast<UMovieSceneNoteSection>( NoteTrack->AddNewNote( Note, FrameToTick( 0 ), FramesToTicks( 48 ) ) ) : nullptr;
    if( !NoteSection )
    {
        AddError( TEXT( "The note asset of the test shot, or its note section, is not created: the test cannot run" ) );
        return false;
    }
    TestShot.TestSequencer.Refresh();

    // The copy of the note itself is tested with ProjectAssetTools::CloneNote: only its use for the note section of the shot is tested here
    ShotSequenceTools::FTest::CloneInnerContent( TestShot.GetSequencer(), TestShot.Shot, MovieSceneSequenceID::Root, /* bEmptyDrawings */ false );

    const UStoryNote* ClonedNote = NoteSection->GetNote();
    if( TestNotNull( TEXT( "The note section still holds a note once the content of the shot is cloned" ), ClonedNote ) )
    {
        TestTrue( TEXT( "The note section holds another note than the one it held before the clone of the content of the shot" ), ClonedNote != Note );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
