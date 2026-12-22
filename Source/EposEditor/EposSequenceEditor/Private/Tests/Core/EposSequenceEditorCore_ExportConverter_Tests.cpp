// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "CineCameraSettings.h"
#include "Evaluation/MovieSceneSequenceTransform.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Math/IntPoint.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "Misc/Optional.h"
#include "MovieScene.h"
#include "MovieSceneMarkedFrame.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/SharedPointer.h"
#include "Templates/Tuple.h"
#include "Templates/UniquePtr.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

#include "Board/BoardSequence.h"
#include "EposSequenceHelpers.h"
#include "Export/ExportConverter.h"
#include "Export/ExportGlobalSettings.h"
#include "Export/ExportStruct.h"
#include "Export/ImageSequence/ExportImageSequenceNamingFormatter.h"
#include "Export/ImageSequence/ExportImageSequenceSettings.h"
#include "Export/ImageSequence/PanelThumbnail.h"
#include "OdysseyAnimation.h"
#include "OdysseyLayer.h"
#include "OdysseyLayerCell.h"
#include "OdysseyLayerStack.h"
#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "Tests/Access/EposSequenceEditorTestAccess_ExportConverter.h"
#include "Tests/Access/EposSequenceEditorTestAccess_ExportImageSequenceNamingFormatter.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-088: two shots giving a panel on the same frame of the root (the mark of one shot attached to the panel of another one, or an assert);
// - EPOS-BUG-089: a mark, a first frame or an animation cut outside the range of the shot shown by its board section;
// - EPOS-BUG-090: a converter created on a Sequencer which does not exist anymore;
// - EPOS-BUG-091, EPOS-BUG-092: the file names written by the exporter (which also renders: not run without rendering);
// - EPOS-BUG-093: two camera cuts holding the frame of a panel;
// - EPOS-BUG-095: a panel whose sequence was destroyed;
// - EPOS-BUG-103: aspect ratios used by as many cameras, and ratios which differ by a rounding;
// - EPOS-BUG-213: the order of the cuts of two animations cut on the same frame.
// Not tested either, suspected and not yet listed in this document (no id yet):
// - the shot keywords of the name of a panel when the shot is opened as the root sequence (ExportImageSequenceNamingFormatter.cpp:172-175):
//   they are left as literal text ("{shot-index}") even when the shot has valid name elements;
// - the shot found for a panel whose shot has no camera cut (ExportImageSequenceNamingFormatter.cpp:125-146): no shot is found, so its shot keywords stay as literal text.
// Not tested either: the shot or the board section found under a root which is not an Epos sequence (no fixture plays a board under a Level Sequence),
// and the sequence found when the root board plays a shot directly at the panel frame (EPOS-BUG-430, EPOS-BUG-434).
//
// Not tested either: UExportImageSequenceUISettings::GetThumbnailScaleMultiplier() and SetThumbnailScaleMultiplier(). The setter saves the configuration file
// of the user (SaveConfig), and the multiplier is only used by the export dialog (SImageSequenceExportDialog), which is not driven.
//
// The private steps of FExportConverter and the private lookups of FExportImageSequenceNamingFormatter
// are reached through their nested class FTest (Tests/Access/EposSequenceEditorTestAccess_*.h).

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** Return the settings asking for the given kinds of panels. */
static FExportMarkSettings
MakeExportConverterTestMarkSettings( bool bAnimationCuts, bool bMarks, bool bFirstFrameOfShot )
{
    FExportMarkSettings MarkSettings;
    MarkSettings.AnimationCuts = bAnimationCuts;
    MarkSettings.Marks = bMarks;
    MarkSettings.FirstFrameOfShot = bFirstFrameOfShot;

    return MarkSettings;
}

/**
 * Convert the sequences played by a Sequencer to export panels.
 *
 * @param Sequencer     The Sequencer playing the root sequence.
 * @param SequenceID    The sequence whose shots give the panels, in the hierarchy of the Sequencer.
 * @param MarkSettings  The kinds of panels asked.
 * @return              The panels the converter gives.
 */
static TArray<FExportPanel>
ConvertExportConverterTestPanels( const TSharedPtr<ISequencer>& Sequencer, FMovieSceneSequenceID SequenceID, const FExportMarkSettings& MarkSettings )
{
    FExportStruct Struct;
    FExportConverter Converter( Sequencer, SequenceID, &MarkSettings, &Struct );

    return Struct.Panels;
}

/**
 * Add a Sequencer mark to a test shot.
 *
 * @param Shot      The shot receiving the mark.
 * @param Frame     The displayed frame of the shot the mark is on.
 * @param Label     The label of the mark.
 */
static void
AddExportConverterTestMark( UShotSequence& Shot, int32 Frame, const TCHAR* Label )
{
    FMovieSceneMarkedFrame Mark( FrameToTick( Frame ) );
    Mark.Label = Label;
    Shot.GetMovieScene()->AddMarkedFrame( Mark );
}

/**
 * Give to a test shot a camera of the world of the editor and a camera cut showing it over the whole shot.
 *
 * The camera has the test lens (SetTestCameraLens()) with the given sensor: its aspect ratio is SensorWidth / SensorHeight.
 *
 * @param Actors        The fixture destroying the camera at the end of the test.
 * @param Shot          The shot receiving the binding of the camera and the camera cut.
 * @param SensorWidth   The width of the sensor of the camera, in millimeters.
 * @param SensorHeight  The height of the sensor of the camera, in millimeters.
 * @return              The section of the camera cut, or null if the camera or the section is not created.
 */
static UMovieSceneSingleCameraCutSection*
AddExportConverterTestCameraCut( FTestEditorActors& Actors, UShotSequence& Shot, float SensorWidth, float SensorHeight )
{
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        return nullptr;
    }

    FCameraFilmbackSettings Filmback;
    Filmback.SensorWidth = SensorWidth;
    Filmback.SensorHeight = SensorHeight;
    Camera->GetCineCameraComponent()->SetFilmback( Filmback );

    return AddTestSingleCameraCut( Shot, PossessTestActor( Shot, *Camera ) );
}

/**
 * Return an export panel made by hand.
 *
 * @param RootFrame     The displayed frame of the root sequence the panel is on.
 * @param Sequence      The shot the panel comes from.
 * @param SequenceID    The shot, in the hierarchy of the Sequencer.
 */
static FExportPanel
MakeExportConverterTestPanel( int32 RootFrame, UMovieSceneSequence* Sequence, FMovieSceneSequenceID SequenceID )
{
    FExportPanel Panel;
    Panel.GlobalFrame = FrameToTick( RootFrame );
    Panel.mSequence = Sequence;
    Panel.mSequenceId = SequenceID;

    return Panel;
}

/**
 * Format the name of the image of an export panel.
 *
 * @param Sequencer     The Sequencer playing the root sequence.
 * @param Panel         The panel to name.
 * @param PanelIndex    The index of the panel in the list of the panels, from 0.
 * @param Options       The options of the export as an image sequence.
 * @param Pattern       The pattern to format.
 * @param OutName       The formatted name, untouched when the name is not formatted.
 * @return              Whether the name is formatted.
 */
static bool
FormatExportConverterTestName( const TSharedPtr<ISequencer>& Sequencer, const FExportPanel& Panel, int32 PanelIndex, const FExportImageSequenceOptions& Options, const FString& Pattern, FString& OutName )
{
    FExportImageSequenceNamingFormatter Formatter( Sequencer, &Panel, PanelIndex, &Options );

    return Formatter.FormatName( Pattern, OutName );
}

/**
 * A board played by a Sequencer (FTestSpawningSequencer), whose second shot holds a spawnable camera and a spawnable animation actor
 * created by BoardSequenceTools::CreateCameraWithAnimation:
 *
 *   Board: [0, 24) EmptyShot    [24, 72) Shot
 *
 * The board stays the focused sequence, and the time is on its frame 24, the start of Shot.
 * The animation runs at 24 frames per second, like the sequences, and its timeline section covers the whole shot: [0, 48) of the shot.
 * The frame N of the animation is the frame N of the shot, which is the frame 24 + N of the board.
 *
 *   Layer: one cell of 10 frames: [0, 9]
 *
 * So the animation has a cut on the frame 0 of the shot (frame 24 of the board) and on the frame 10 of the shot (frame 34 of the board).
 * The cell is set before the animation is given to the tool: the timeline section then starts at the first frame of the animation without offset.
 *
 * The board and its shots are in-memory assets, like the tools of BoardSequenceTools need. The tool opens transactions, forgotten when the fixture is destroyed.
 * It is the copy, for this module, of the fixture FTestAnimationCutBoard of the tests of the module EposTracksEditor.
 */
struct FTestExportConverterCutBoard
{
    FTestExportConverterCutBoard()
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
        EmptyShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 24 );
        Shot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 48 );
        FTestSequences::AddSection( Board, EmptyShot, 0, 24 );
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

    FTestExportConverterCutBoard( const FTestExportConverterCutBoard& ) = delete;
    FTestExportConverterCutBoard& operator=( const FTestExportConverterCutBoard& ) = delete;

    /**
     * Return whether the board is still the focused sequence, the shot has its animation binding,
     * and the timeline of the animation its 2 cuts, on the frames 0 and 10 of the shot.
     */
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

        // Read through the helpers of the sequences, not through the converter under test: without these cuts, a test expecting no panel would pass without testing anything
        const TArray<FFrameNumber> CutTimes = BoardSequenceHelpers::GetAllAnimationCutTimes( TestSequencer->GetPlayer(), Board, MovieSceneSequenceID::Root, FrameToTick( 30 ) );

        return CutTimes.Num() == 2 && CutTimes[0] == FrameToTick( 0 ) && CutTimes[1] == FrameToTick( 10 );
    }

    /** Convert the board to export panels, from its root. */
    TArray<FExportPanel> Convert( const FExportMarkSettings& MarkSettings ) const
    {
        return ConvertExportConverterTestPanels( TestSequencer->Sequencer, MovieSceneSequenceID::Root, MarkSettings );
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

    /** The shot played by the board over its frames [0, 24): it holds nothing. */
    UShotSequence* EmptyShot = nullptr;

    /** The shot played by the board over its frames [24, 72): it holds the camera and the animation actor. */
    UShotSequence* Shot = nullptr;

    /** The section of the board playing Shot, or null if it is not created. */
    UMovieSceneSubSection* ShotSection = nullptr;

    /** The binding of the animation actor of Shot, invalid if it is not created. */
    FGuid AnimationBinding;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// FExportConverter: marks and first frames of the shots

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterNoPanelWithoutMarkSettingTest, "Odyssey.Epos.SequenceEditor.ExportConverter.NoPanelWithoutMarkSetting", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterNoPanelWithoutMarkSettingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    AddExportConverterTestMark( *Hierarchy.LeafShot, 5, TEXT( "LeafMark" ) );
    Hierarchy.TestSequencer->Refresh();

    const TArray<FExportPanel> Panels = ConvertExportConverterTestPanels( Hierarchy.TestSequencer->Sequencer, MovieSceneSequenceID::Root, MakeExportConverterTestMarkSettings( false, false, false ) );

    TestEqual( TEXT( "Two shots, one of them with a mark, give no panel when no kind of panel is asked" ), Panels.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterMarkOfShotGivesPanelAtItsFrameOfTheRootTest, "Odyssey.Epos.SequenceEditor.ExportConverter.MarkOfShotGivesPanelAtItsFrameOfTheRoot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterMarkOfShotGivesPanelAtItsFrameOfTheRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // The side shot is played by the root board from its frame 24: its frame 3 is the frame 27 of the root board
    AddExportConverterTestMark( *Hierarchy.SideShot, 3, TEXT( "SideMark" ) );
    Hierarchy.TestSequencer->Refresh();

    const TArray<FExportPanel> Panels = ConvertExportConverterTestPanels( Hierarchy.TestSequencer->Sequencer, MovieSceneSequenceID::Root, MakeExportConverterTestMarkSettings( false, true, false ) );

    if( !TestEqual( TEXT( "One mark in the side shot gives 1 panel when only the marks are asked" ), Panels.Num(), 1 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The panel of the mark on the frame 3 of the side shot is on the frame 27 of the root board" ), Panels[0].GlobalFrame.Value, FramesToTicks( 27 ) );
    TestTrue( TEXT( "The sequence of the panel of the mark is the side shot" ), Panels[0].mSequence == Hierarchy.SideShot );
    TestTrue( TEXT( "The sequence id of the panel of the mark is the one of the side shot in the hierarchy" ), Panels[0].mSequenceId == Hierarchy.SideShotSection->GetSequenceID() );
    TestFalse( TEXT( "The panel of the mark holds no animation cut" ), Panels[0].mSourceAnimationCut.IsSet() );
    if( TestTrue( TEXT( "The panel of the mark holds its mark" ), Panels[0].mSourceMark.IsSet() ) )
    {
        TestEqual( TEXT( "The mark held by the panel is on the frame 3 of the side shot" ), Panels[0].mSourceMark.GetValue().mMark.GetStartFrame().Value, FramesToTicks( 3 ) );
        TestEqual( TEXT( "The mark held by the panel has the label of the mark of the side shot" ), Panels[0].mSourceMark.GetValue().mMark.Label, FString( TEXT( "SideMark" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterFirstFrameOfShotGivesPanelAtTheStartOfEachShotTest, "Odyssey.Epos.SequenceEditor.ExportConverter.FirstFrameOfShotGivesPanelAtTheStartOfEachShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterFirstFrameOfShotGivesPanelAtTheStartOfEachShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    const TArray<FExportPanel> Panels = ConvertExportConverterTestPanels( Hierarchy.TestSequencer->Sequencer, MovieSceneSequenceID::Root, MakeExportConverterTestMarkSettings( false, false, true ) );

    if( !TestEqual( TEXT( "The leaf shot and the side shot give 2 panels when only the first frame of the shots is asked" ), Panels.Num(), 2 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The first panel is on the frame 0 of the root board, where the leaf shot starts" ), Panels[0].GlobalFrame.Value, FramesToTicks( 0 ) );
    TestTrue( TEXT( "The sequence of the first panel is the leaf shot" ), Panels[0].mSequence == Hierarchy.LeafShot );
    TestTrue( TEXT( "The sequence id of the first panel is the one of the leaf shot, played by the board played by the root board" ), Panels[0].mSequenceId == Hierarchy.GetSequenceID( 1 ) );
    TestFalse( TEXT( "The panel of the first frame of the leaf shot holds no mark" ), Panels[0].mSourceMark.IsSet() );
    TestFalse( TEXT( "The panel of the first frame of the leaf shot holds no animation cut" ), Panels[0].mSourceAnimationCut.IsSet() );

    TestEqual( TEXT( "The second panel is on the frame 24 of the root board, where the side shot starts" ), Panels[1].GlobalFrame.Value, FramesToTicks( 24 ) );
    TestTrue( TEXT( "The sequence of the second panel is the side shot" ), Panels[1].mSequence == Hierarchy.SideShot );
    TestTrue( TEXT( "The sequence id of the second panel is the one of the side shot in the hierarchy" ), Panels[1].mSequenceId == Hierarchy.SideShotSection->GetSequenceID() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterPanelsAreSortedByFrameOfTheRootTest, "Odyssey.Epos.SequenceEditor.ExportConverter.PanelsAreSortedByFrameOfTheRoot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterPanelsAreSortedByFrameOfTheRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // The marks of a shot are converted before its first frame: without the sort, the mark on the frame 5 would come before the first frame 0
    AddExportConverterTestMark( *Hierarchy.LeafShot, 5, TEXT( "LeafMark" ) );
    Hierarchy.TestSequencer->Refresh();

    const TArray<FExportPanel> Panels = ConvertExportConverterTestPanels( Hierarchy.TestSequencer->Sequencer, MovieSceneSequenceID::Root, MakeExportConverterTestMarkSettings( false, true, true ) );

    if( !TestEqual( TEXT( "The first frame of 2 shots and one mark give 3 panels" ), Panels.Num(), 3 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The first panel is the first frame of the leaf shot, on the frame 0 of the root board" ), Panels[0].GlobalFrame.Value, FramesToTicks( 0 ) );
    TestEqual( TEXT( "The second panel is the mark of the leaf shot, on the frame 5 of the root board" ), Panels[1].GlobalFrame.Value, FramesToTicks( 5 ) );
    TestEqual( TEXT( "The third panel is the first frame of the side shot, on the frame 24 of the root board" ), Panels[2].GlobalFrame.Value, FramesToTicks( 24 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterMarkOnFirstFrameOfItsShotGivesOnePanelTest, "Odyssey.Epos.SequenceEditor.ExportConverter.MarkOnFirstFrameOfItsShotGivesOnePanel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterMarkOnFirstFrameOfItsShotGivesOnePanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    AddExportConverterTestMark( *Hierarchy.SideShot, 0, TEXT( "SideStartMark" ) );
    Hierarchy.TestSequencer->Refresh();

    const TArray<FExportPanel> Panels = ConvertExportConverterTestPanels( Hierarchy.TestSequencer->Sequencer, MovieSceneSequenceID::Root, MakeExportConverterTestMarkSettings( false, true, true ) );

    // The first frame of the leaf shot, then the first frame of the side shot which is also its mark
    if( !TestEqual( TEXT( "The first frame of 2 shots and a mark on the first frame of one of them give 2 panels" ), Panels.Num(), 2 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The second panel is on the frame 24 of the root board, where the side shot starts" ), Panels[1].GlobalFrame.Value, FramesToTicks( 24 ) );
    TestTrue( TEXT( "The panel of the first frame of the side shot holds the mark put on this frame" ), Panels[1].mSourceMark.IsSet() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterOnlyShotsUnderGivenBoardGivePanelsTest, "Odyssey.Epos.SequenceEditor.ExportConverter.OnlyShotsUnderGivenBoardGivePanels", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterOnlyShotsUnderGivenBoardGivePanelsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // The board played by the root board plays the leaf shot only: the side shot is played by the root board itself
    const TArray<FExportPanel> Panels = ConvertExportConverterTestPanels( Hierarchy.TestSequencer->Sequencer, Hierarchy.GetSequenceID( 0 ), MakeExportConverterTestMarkSettings( false, false, true ) );

    if( !TestEqual( TEXT( "The board played by the root board gives 1 panel for the first frame of its only shot" ), Panels.Num(), 1 ) )
    {
        return true;
    }

    TestTrue( TEXT( "The sequence of the panel is the leaf shot, the shot of the given board" ), Panels[0].mSequence == Hierarchy.LeafShot );
    TestEqual( TEXT( "The panel is on the frame 0 of the root board, where the leaf shot starts" ), Panels[0].GlobalFrame.Value, FramesToTicks( 0 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterShotGivenAsSequenceGivesItsOwnPanelsTest, "Odyssey.Epos.SequenceEditor.ExportConverter.ShotGivenAsSequenceGivesItsOwnPanels", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterShotGivenAsSequenceGivesItsOwnPanelsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    const TArray<FExportPanel> Panels = ConvertExportConverterTestPanels( Hierarchy.TestSequencer->Sequencer, Hierarchy.SideShotSection->GetSequenceID(), MakeExportConverterTestMarkSettings( false, false, true ) );

    if( !TestEqual( TEXT( "The side shot given as the sequence to convert gives 1 panel for its first frame" ), Panels.Num(), 1 ) )
    {
        return true;
    }

    TestTrue( TEXT( "The sequence of the panel is the side shot" ), Panels[0].mSequence == Hierarchy.SideShot );
    TestEqual( TEXT( "The panel is on the frame 24 of the root board, where the side shot starts" ), Panels[0].GlobalFrame.Value, FramesToTicks( 24 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterRootShotGivesPanelsWithTheRootIdTest, "Odyssey.Epos.SequenceEditor.ExportConverter.RootShotGivesPanelsWithTheRootId", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterRootShotGivesPanelsWithTheRootIdTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
    AddExportConverterTestMark( *Shot, 7, TEXT( "RootShotMark" ) );

    // The Sequencer is opened on the shot itself: no board plays it
    FTestSpawningSequencer TestSequencer( Shot );

    const TArray<FExportPanel> Panels = ConvertExportConverterTestPanels( TestSequencer.Sequencer, MovieSceneSequenceID::Root, MakeExportConverterTestMarkSettings( false, true, false ) );

    if( !TestEqual( TEXT( "One mark in a shot opened as the root sequence gives 1 panel when only the marks are asked" ), Panels.Num(), 1 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The panel of the mark on the frame 7 of the root shot is on the frame 7" ), Panels[0].GlobalFrame.Value, FramesToTicks( 7 ) );
    TestTrue( TEXT( "The sequence of the panel is the root shot" ), Panels[0].mSequence == Shot );
    TestTrue( TEXT( "The sequence id of the panel of a root shot is the root id" ), Panels[0].mSequenceId == MovieSceneSequenceID::Root );

    return true;
}

//---
// FExportConverter: animation cuts

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterAnimationCutsGivePanelsAtTheirFramesOfTheRootTest, "Odyssey.Epos.SequenceEditor.ExportConverter.AnimationCutsGivePanelsAtTheirFramesOfTheRoot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterAnimationCutsGivePanelsAtTheirFramesOfTheRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestExportConverterCutBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( TEXT( "The board holding a shot with an animation cut on its frames 0 and 10 is not built: the test cannot run" ) );
        return true;
    }

    const TArray<FExportPanel> Panels = TestBoard.Convert( MakeExportConverterTestMarkSettings( true, false, false ) );

    // The shot is played by the board from its frame 24
    if( !TestEqual( TEXT( "The 2 animation cuts of the shot give 2 panels when only the animation cuts are asked" ), Panels.Num(), 2 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The panel of the cut on the frame 0 of the shot is on the frame 24 of the board" ), Panels[0].GlobalFrame.Value, FramesToTicks( 24 ) );
    TestEqual( TEXT( "The panel of the cut on the frame 10 of the shot is on the frame 34 of the board" ), Panels[1].GlobalFrame.Value, FramesToTicks( 34 ) );
    TestTrue( TEXT( "The sequence of the panel of the first cut is the shot holding the animation" ), Panels[0].mSequence == TestBoard.Shot );
    TestTrue( TEXT( "The sequence of the panel of the second cut is the shot holding the animation" ), Panels[1].mSequence == TestBoard.Shot );
    TestTrue( TEXT( "The sequence id of the panel of the first cut is the one of the shot in the hierarchy" ), Panels[0].mSequenceId == TestBoard.ShotSection->GetSequenceID() );
    TestTrue( TEXT( "The sequence id of the panel of the second cut is the one of the shot in the hierarchy" ), Panels[1].mSequenceId == TestBoard.ShotSection->GetSequenceID() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterAnimationCutPanelKeepsTheCutOfTheShotTest, "Odyssey.Epos.SequenceEditor.ExportConverter.AnimationCutPanelKeepsTheCutOfTheShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterAnimationCutPanelKeepsTheCutOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestExportConverterCutBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( TEXT( "The board holding a shot with an animation cut on its frames 0 and 10 is not built: the test cannot run" ) );
        return true;
    }

    const TArray<FExportPanel> Panels = TestBoard.Convert( MakeExportConverterTestMarkSettings( true, false, false ) );
    if( Panels.Num() != 2 )
    {
        AddError( FString::Printf( TEXT( "The 2 animation cuts of the shot give %d panels instead of 2: the test cannot run" ), Panels.Num() ) );
        return true;
    }

    TestFalse( TEXT( "The panel of an animation cut holds no mark" ), Panels[1].mSourceMark.IsSet() );
    if( !TestTrue( TEXT( "The panel of an animation cut holds its animation cuts" ), Panels[1].mSourceAnimationCut.IsSet() ) )
    {
        return true;
    }

    const TArray<FExportPanelSourceAnimationCut::FAnimationCutAndBindingId>& AnimationCuts = Panels[1].mSourceAnimationCut.GetValue().mAnimationCuts;
    if( TestEqual( TEXT( "The panel of the cut of the only animation of the shot holds 1 animation cut" ), AnimationCuts.Num(), 1 ) )
    {
        TestEqual( TEXT( "The animation cut held by the second panel is on the frame 10 of the shot, not of the board" ), AnimationCuts[0].mCut.Value, FramesToTicks( 10 ) );
        TestTrue( TEXT( "The animation cut held by the panel has the binding of the animation actor of the shot" ), AnimationCuts[0].mBindingId == TestBoard.AnimationBinding );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterMarkOnAnimationCutGivesOnePanelHoldingBothTest, "Odyssey.Epos.SequenceEditor.ExportConverter.MarkOnAnimationCutGivesOnePanelHoldingBoth", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterMarkOnAnimationCutGivesOnePanelHoldingBothTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestExportConverterCutBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( TEXT( "The board holding a shot with an animation cut on its frames 0 and 10 is not built: the test cannot run" ) );
        return true;
    }
    AddExportConverterTestMark( *TestBoard.Shot, 10, TEXT( "CutMark" ) );
    TestBoard.TestSequencer->Refresh();

    const TArray<FExportPanel> Panels = TestBoard.Convert( MakeExportConverterTestMarkSettings( true, true, false ) );

    if( !TestEqual( TEXT( "2 animation cuts and a mark on the frame of the second cut give 2 panels" ), Panels.Num(), 2 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The second panel is on the frame 34 of the board, the frame 10 of the shot" ), Panels[1].GlobalFrame.Value, FramesToTicks( 34 ) );
    TestTrue( TEXT( "The panel of the frame 10 of the shot holds the mark put on this frame" ), Panels[1].mSourceMark.IsSet() );
    TestTrue( TEXT( "The panel of the frame 10 of the shot holds the animation cut of this frame" ), Panels[1].mSourceAnimationCut.IsSet() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterFirstFrameOfShotOnAnimationCutGivesOnePanelTest, "Odyssey.Epos.SequenceEditor.ExportConverter.FirstFrameOfShotOnAnimationCutGivesOnePanel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterFirstFrameOfShotOnAnimationCutGivesOnePanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestExportConverterCutBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( TEXT( "The board holding a shot with an animation cut on its frames 0 and 10 is not built: the test cannot run" ) );
        return true;
    }

    const TArray<FExportPanel> Panels = TestBoard.Convert( MakeExportConverterTestMarkSettings( true, false, true ) );

    // The first frame of the empty shot, then the first frame of the shot which is also its first cut, then its second cut
    if( !TestEqual( TEXT( "The first frame of 2 shots and 2 animation cuts, one of them on the first frame of its shot, give 3 panels" ), Panels.Num(), 3 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The first panel is on the frame 0 of the board, where the empty shot starts" ), Panels[0].GlobalFrame.Value, FramesToTicks( 0 ) );
    TestEqual( TEXT( "The second panel is on the frame 24 of the board, where the shot holding the animation starts" ), Panels[1].GlobalFrame.Value, FramesToTicks( 24 ) );
    TestEqual( TEXT( "The third panel is on the frame 34 of the board, the second cut of the animation" ), Panels[2].GlobalFrame.Value, FramesToTicks( 34 ) );
    TestTrue( TEXT( "The panel of the first frame of the shot holds the animation cut of this frame" ), Panels[1].mSourceAnimationCut.IsSet() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterAnimationCutsAreIgnoredWhenNotAskedTest, "Odyssey.Epos.SequenceEditor.ExportConverter.AnimationCutsAreIgnoredWhenNotAsked", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterAnimationCutsAreIgnoredWhenNotAskedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestExportConverterCutBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( TEXT( "The board holding a shot with an animation cut on its frames 0 and 10 is not built: the test cannot run" ) );
        return true;
    }

    const TArray<FExportPanel> Panels = TestBoard.Convert( MakeExportConverterTestMarkSettings( false, false, true ) );

    if( !TestEqual( TEXT( "2 shots, one of them with 2 animation cuts, give 2 panels when only the first frame of the shots is asked" ), Panels.Num(), 2 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The second panel is on the frame 24 of the board, where the shot holding the animation starts" ), Panels[1].GlobalFrame.Value, FramesToTicks( 24 ) );
    TestFalse( TEXT( "The panel of the first frame of the shot holds no animation cut when the animation cuts are not asked" ), Panels[1].mSourceAnimationCut.IsSet() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterDefaultMarkSettingsGiveOnlyTheAnimationCutsTest, "Odyssey.Epos.SequenceEditor.ExportConverter.DefaultMarkSettingsGiveOnlyTheAnimationCuts", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterDefaultMarkSettingsGiveOnlyTheAnimationCutsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestExportConverterCutBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( TEXT( "The board holding a shot with an animation cut on its frames 0 and 10 is not built: the test cannot run" ) );
        return true;
    }

    // A mark on the frame 20 of the shot (frame 44 of the board), and the first frame of the empty shot (frame 0 of the board), would give 2 more panels
    AddExportConverterTestMark( *TestBoard.Shot, 20, TEXT( "ShotMark" ) );
    TestBoard.TestSequencer->Refresh();

    const TArray<FExportPanel> Panels = TestBoard.Convert( FExportMarkSettings() );

    if( !TestEqual( TEXT( "2 shots, 2 animation cuts and 1 mark give 2 panels with the mark settings of a new export" ), Panels.Num(), 2 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The first panel is the first animation cut, on the frame 24 of the board" ), Panels[0].GlobalFrame.Value, FramesToTicks( 24 ) );
    TestEqual( TEXT( "The second panel is the second animation cut, on the frame 34 of the board" ), Panels[1].GlobalFrame.Value, FramesToTicks( 34 ) );

    return true;
}

//---
// GetMostRelevantCameraAspectRatio

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportAspectRatioWithoutSequencerIsSixteenNinthsTest, "Odyssey.Epos.SequenceEditor.ExportAspectRatio.WithoutSequencerIsSixteenNinths", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportAspectRatioWithoutSequencerIsSixteenNinthsTest::RunTest( const FString& Parameters )
{
    TestEqual( TEXT( "The most relevant aspect ratio asked without Sequencer is 1.77777" ), GetMostRelevantCameraAspectRatio( nullptr, MovieSceneSequenceID::Root ), 1.77777f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportAspectRatioWithoutCameraCutIsSixteenNinthsTest, "Odyssey.Epos.SequenceEditor.ExportAspectRatio.WithoutCameraCutIsSixteenNinths", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportAspectRatioWithoutCameraCutIsSixteenNinthsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    TestEqual( TEXT( "The most relevant aspect ratio of boards whose shots have no camera cut is 1.77777" ), GetMostRelevantCameraAspectRatio( Hierarchy.GetSequencer(), MovieSceneSequenceID::Root ), 1.77777f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportAspectRatioIsTheRatioOfTheCameraOfTheCameraCutTest, "Odyssey.Epos.SequenceEditor.ExportAspectRatio.IsTheRatioOfTheCameraOfTheCameraCut", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportAspectRatioIsTheRatioOfTheCameraOfTheCameraCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEditorActors Actors;
    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // Sensor of 36 x 24 mm: 36 / 24 = 1.5
    if( !AddExportConverterTestCameraCut( Actors, *Hierarchy.LeafShot, 36.f, 24.f ) )
    {
        AddError( TEXT( "The camera or the camera cut of the leaf shot is not created: the test cannot run" ) );
        return true;
    }
    Hierarchy.TestSequencer->Refresh();

    TestEqual( TEXT( "The most relevant aspect ratio of boards whose only camera cut shows a camera of 36 x 24 mm is 1.5" ), GetMostRelevantCameraAspectRatio( Hierarchy.GetSequencer(), MovieSceneSequenceID::Root ), 1.5f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportAspectRatioIsTheMostUsedRatioTest, "Odyssey.Epos.SequenceEditor.ExportAspectRatio.IsTheMostUsedRatio", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportAspectRatioIsTheMostUsedRatioTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEditorActors Actors;
    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // A third shot, played by the root board over its frames [48, 72)
    UShotSequence* ThirdShot = Hierarchy.Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    if( !FTestSequences::AddSection( Hierarchy.GetRootBoard(), ThirdShot, 48, 24 ) )
    {
        AddError( TEXT( "The section playing the third shot is not created: the test cannot run" ) );
        return true;
    }

    // The first shot met has the ratio 32 / 16 = 2, the two next ones the ratio 36 / 24 = 1.5
    const bool bHasCameraCuts = AddExportConverterTestCameraCut( Actors, *Hierarchy.LeafShot, 32.f, 16.f )
        && AddExportConverterTestCameraCut( Actors, *Hierarchy.SideShot, 36.f, 24.f )
        && AddExportConverterTestCameraCut( Actors, *ThirdShot, 36.f, 24.f );
    if( !bHasCameraCuts )
    {
        AddError( TEXT( "The camera or the camera cut of a shot is not created: the test cannot run" ) );
        return true;
    }
    Hierarchy.TestSequencer->Refresh();

    TestEqual( TEXT( "The most relevant aspect ratio of 3 shots whose cameras have the ratios 2, 1.5 and 1.5 is 1.5" ), GetMostRelevantCameraAspectRatio( Hierarchy.GetSequencer(), MovieSceneSequenceID::Root ), 1.5f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportAspectRatioCountsOnlyTheCamerasUnderTheGivenSequenceTest, "Odyssey.Epos.SequenceEditor.ExportAspectRatio.CountsOnlyTheCamerasUnderTheGivenSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportAspectRatioCountsOnlyTheCamerasUnderTheGivenSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEditorActors Actors;
    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // A third shot, played by the root board over its frames [48, 72)
    UShotSequence* ThirdShot = Hierarchy.Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    if( !FTestSequences::AddSection( Hierarchy.GetRootBoard(), ThirdShot, 48, 24 ) )
    {
        AddError( TEXT( "The section playing the third shot is not created: the test cannot run" ) );
        return true;
    }

    // The leaf shot, the only shot of the board played by the root board, has the ratio 32 / 16 = 2; the two shots of the root board the ratio 36 / 24 = 1.5
    const bool bHasCameraCuts = AddExportConverterTestCameraCut( Actors, *Hierarchy.LeafShot, 32.f, 16.f )
        && AddExportConverterTestCameraCut( Actors, *Hierarchy.SideShot, 36.f, 24.f )
        && AddExportConverterTestCameraCut( Actors, *ThirdShot, 36.f, 24.f );
    if( !bHasCameraCuts )
    {
        AddError( TEXT( "The camera or the camera cut of a shot is not created: the test cannot run" ) );
        return true;
    }
    Hierarchy.TestSequencer->Refresh();

    TestEqual( TEXT( "The most relevant aspect ratio of the board played by the root board is 2, the ratio of the camera of its only shot" ), GetMostRelevantCameraAspectRatio( Hierarchy.GetSequencer(), Hierarchy.GetSequenceID( 0 ) ), 2.f );

    return true;
}

//---
// FExportImageSequenceNamingFormatter

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportImageSequenceNamingPanelIndexStartsAtOneOnTheDigitsOfTheOptionsTest, "Odyssey.Epos.SequenceEditor.ExportImageSequenceNaming.PanelIndexStartsAtOneOnTheDigitsOfTheOptions", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportImageSequenceNamingPanelIndexStartsAtOneOnTheDigitsOfTheOptionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNamingConventionSettings NamingSettings;
    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    FExportImageSequenceOptions Options;
    Options.PanelIndexFormat.NumDigits = 3;
    const FExportPanel Panel = MakeExportConverterTestPanel( 5, Hierarchy.LeafShot, Hierarchy.GetSequenceID( 1 ) );

    FString Name;
    const bool bIsFormatted = FormatExportConverterTestName( Hierarchy.TestSequencer->Sequencer, Panel, 2, Options, TEXT( "{panel-index}" ), Name );

    TestTrue( TEXT( "The name of a panel of a shot played by the boards is formatted" ), bIsFormatted );
    TestEqual( TEXT( "The index of the third panel (index 2) written on 3 digits is 003" ), Name, FString( TEXT( "003" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportImageSequenceNamingPanelFrameIsTheDisplayedFrameOfTheRootBoardTest, "Odyssey.Epos.SequenceEditor.ExportImageSequenceNaming.PanelFrameIsTheDisplayedFrameOfTheRootBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportImageSequenceNamingPanelFrameIsTheDisplayedFrameOfTheRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNamingConventionSettings NamingSettings;
    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // The frame 30 of the root board is the frame 6 of the side shot. The Sequencer of the fixture displays the times as frames on 4 digits
    const FExportImageSequenceOptions Options;
    const FExportPanel Panel = MakeExportConverterTestPanel( 30, Hierarchy.SideShot, Hierarchy.SideShotSection->GetSequenceID() );

    FString Name;
    FormatExportConverterTestName( Hierarchy.TestSequencer->Sequencer, Panel, 0, Options, TEXT( "{panel-frame}" ), Name );

    TestEqual( TEXT( "The frame of a panel on the tick 30000 of the root board, displayed at 1000 ticks per frame on 4 digits, is 0030" ), Name, FString( TEXT( "0030" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportImageSequenceNamingRootBoardNameIsTheNameOfTheRootBoardTest, "Odyssey.Epos.SequenceEditor.ExportImageSequenceNaming.RootBoardNameIsTheNameOfTheRootBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportImageSequenceNamingRootBoardNameIsTheNameOfTheRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNamingConventionSettings NamingSettings;
    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // The boards of the fixture are all objects named "TestBoard", each in its own package: the root board gets a name of its own,
    // so the name of the board it plays ("TestBoard") or of the shot of the panel ("TestShot") would not pass
    Hierarchy.GetRootBoard()->Rename( TEXT( "RootTestBoard" ), nullptr, REN_DontCreateRedirectors | REN_DoNotDirty | REN_NonTransactional );

    const FExportImageSequenceOptions Options;
    const FExportPanel Panel = MakeExportConverterTestPanel( 5, Hierarchy.LeafShot, Hierarchy.GetSequenceID( 1 ) );

    FString Name;
    FormatExportConverterTestName( Hierarchy.TestSequencer->Sequencer, Panel, 0, Options, TEXT( "{root-board-name}" ), Name );

    TestEqual( TEXT( "The root board name of a panel of a shot played two boards deep is the name of the root board" ), Name, FString( TEXT( "RootTestBoard" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportImageSequenceNamingShotIndexIsTheOneOfTheShotShownAtThePanelFrameTest, "Odyssey.Epos.SequenceEditor.ExportImageSequenceNaming.ShotIndexIsTheOneOfTheShotShownAtThePanelFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportImageSequenceNamingShotIndexIsTheOneOfTheShotShownAtThePanelFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The index of a shot is written on 5 digits
    FTestNamingConventionSettings NamingSettings;
    FTestEditorActors Actors;
    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    Hierarchy.LeafShot->NameElements.Index = 12;
    Hierarchy.LeafShot->NameElements.TakeIndex = 3;
    Hierarchy.SideShot->NameElements.Index = 40;
    Hierarchy.SideShot->NameElements.TakeIndex = 1;
    const bool bHasCameraCuts = AddExportConverterTestCameraCut( Actors, *Hierarchy.LeafShot, 36.f, 24.f )
        && AddExportConverterTestCameraCut( Actors, *Hierarchy.SideShot, 36.f, 24.f );
    if( !bHasCameraCuts )
    {
        AddError( TEXT( "The camera or the camera cut of a shot is not created: the test cannot run" ) );
        return true;
    }
    Hierarchy.TestSequencer->Refresh();

    // The frame 30 of the root board is inside the side shot, played over [24, 48)
    const FExportImageSequenceOptions Options;
    const FExportPanel Panel = MakeExportConverterTestPanel( 30, Hierarchy.SideShot, Hierarchy.SideShotSection->GetSequenceID() );

    FString Name;
    FormatExportConverterTestName( Hierarchy.TestSequencer->Sequencer, Panel, 0, Options, TEXT( "{shot-index}" ), Name );

    TestEqual( TEXT( "The shot index of a panel on the frame 30 of the root board is the index 40 of the side shot, not the index 12 of the leaf shot" ), Name, FString( TEXT( "00040" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportImageSequenceNamingBoardIndexIsTheOneOfTheBoardPlayedAtThePanelFrameTest, "Odyssey.Epos.SequenceEditor.ExportImageSequenceNaming.BoardIndexIsTheOneOfTheBoardPlayedAtThePanelFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportImageSequenceNamingBoardIndexIsTheOneOfTheBoardPlayedAtThePanelFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The index of a board is written on 3 digits
    FTestNamingConventionSettings NamingSettings;
    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // The root board keeps no index: a name made from the root board instead of the board it plays would keep the keyword
    Hierarchy.Boards[1]->NameElements.Index = 5;

    // The frame 5 of the root board is inside the section playing the second board, over [0, 24)
    const FExportImageSequenceOptions Options;
    const FExportPanel Panel = MakeExportConverterTestPanel( 5, Hierarchy.LeafShot, Hierarchy.GetSequenceID( 1 ) );

    FString Name;
    FormatExportConverterTestName( Hierarchy.TestSequencer->Sequencer, Panel, 0, Options, TEXT( "{board-index}" ), Name );

    TestEqual( TEXT( "The board index of a panel on the frame 5 of the root board is the index 5 of the board the root board plays at this frame" ), Name, FString( TEXT( "005" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportImageSequenceNamingDefaultPatternNamesThePanelTest, "Odyssey.Epos.SequenceEditor.ExportImageSequenceNaming.DefaultPatternNamesThePanel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportImageSequenceNamingDefaultPatternNamesThePanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The index of a board is written on 3 digits, the one of a shot on 5 digits
    FTestNamingConventionSettings NamingSettings;
    FTestEditorActors Actors;
    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    Hierarchy.Boards[1]->NameElements.Index = 5;
    Hierarchy.LeafShot->NameElements.Index = 12;
    Hierarchy.LeafShot->NameElements.TakeIndex = 3;
    if( !AddExportConverterTestCameraCut( Actors, *Hierarchy.LeafShot, 36.f, 24.f ) )
    {
        AddError( TEXT( "The camera or the camera cut of the leaf shot is not created: the test cannot run" ) );
        return true;
    }
    Hierarchy.TestSequencer->Refresh();

    // The options of a new export: the pattern of the code, and the panel index on 4 digits
    const FExportImageSequenceOptions Options;
    const FExportPanel Panel = MakeExportConverterTestPanel( 5, Hierarchy.LeafShot, Hierarchy.GetSequenceID( 1 ) );

    FString Name;
    FormatExportConverterTestName( Hierarchy.TestSequencer->Sequencer, Panel, 0, Options, Options.Pattern, Name );

    // Panel index 1 - name of the root board - index 5 of the board played at the frame 5 - index 12 of the shot shown at the frame 5 - frame 5
    TestEqual( TEXT( "The first panel, on the frame 5 of the root board, is named by the pattern of a new export" ), Name, FString( TEXT( "0001-TestBoard-seq005-sh00012-p0005" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportImageSequenceNamingPanelOfNoPlayedSequenceIsNotFormattedTest, "Odyssey.Epos.SequenceEditor.ExportImageSequenceNaming.PanelOfNoPlayedSequenceIsNotFormatted", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportImageSequenceNamingPanelOfNoPlayedSequenceIsNotFormattedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNamingConventionSettings NamingSettings;
    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // The invalid id is the id of no sequence played by the Sequencer
    const FExportImageSequenceOptions Options;
    const FExportPanel Panel = MakeExportConverterTestPanel( 5, Hierarchy.LeafShot, MovieSceneSequenceID::Invalid );

    FString Name = TEXT( "untouched" );
    const bool bIsFormatted = FormatExportConverterTestName( Hierarchy.TestSequencer->Sequencer, Panel, 0, Options, TEXT( "{panel-index}" ), Name );

    TestFalse( TEXT( "The name of a panel whose sequence id is played by no board is not formatted" ), bIsFormatted );
    TestEqual( TEXT( "The given name is left as it was when the name is not formatted" ), Name, FString( TEXT( "untouched" ) ) );

    return true;
}

//---
// FPanelThumbnail

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportPanelThumbnailResizeToEmptySizeCreatesNoRenderTargetTest, "Odyssey.Epos.SequenceEditor.ExportPanelThumbnail.ResizeToEmptySizeCreatesNoRenderTarget", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportPanelThumbnailResizeToEmptySizeCreatesNoRenderTargetTest::RunTest( const FString& Parameters )
{
    const TSharedRef<FPanelThumbnail> Thumbnail = MakeShared<FPanelThumbnail>();

    // A width of 0: the creation of the texture waits for a real size
    Thumbnail->ResizeRenderTarget( FIntPoint( 0, 32 ) );

    TestNull( TEXT( "A thumbnail resized to a width of 0 has no render target" ), Thumbnail->GetRenderTarget() );
    TestNull( TEXT( "A thumbnail resized to a width of 0 has no texture to show" ), Thumbnail->GetViewportRenderTargetTexture() );

    return true;
}

//---
// FExportConverter: the conversion and its steps, called alone through FExportConverter::FTest

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * A converter whose own conversion gave no panel, to call one of its steps alone on a shot no sequence plays.
 *
 * The Sequencer (FTestSpawningSequencer) is opened on RootShot, an empty shot of 48 frames: the converter needs one to be created.
 * The converter is created with no kind of panel asked, so its conversion visits the root shot and gives nothing.
 * StepShot is an empty shot of 24 frames (playback range [0, 24)) which is not played by the Sequencer:
 * a test gives it its marks or its playback range, then gives it to a step with a transform and a list of panels made by hand.
 *
 * Limits: the step of the animation cuts reads the bindings of the shot through the Sequencer, so it needs a played shot (FTestExportConverterCutBoard).
 */
struct FTestExportConverterSteps
{
    FTestExportConverterSteps()
        : MarkSettings( MakeExportConverterTestMarkSettings( false, false, false ) )
    {
        RootShot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
        StepShot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );

        TestSequencer = MakeUnique<FTestSpawningSequencer>( RootShot );
        Converter = MakeUnique<FExportConverter>( TestSequencer->Sequencer, MovieSceneSequenceID::Root, &MarkSettings, &Struct );
    }

    FTestExportConverterSteps( const FTestExportConverterSteps& ) = delete;
    FTestExportConverterSteps& operator=( const FTestExportConverterSteps& ) = delete;

    FTestSequences Sequences;

    /** The shot the Sequencer is opened on: it holds nothing. */
    UShotSequence* RootShot = nullptr;

    /** The shot given to the steps: no sequence plays it. */
    UShotSequence* StepShot = nullptr;

    /** The settings of the converter: no kind of panel is asked. */
    const FExportMarkSettings MarkSettings;

    /** The result of the conversion done by the constructor of the converter: no panel. */
    FExportStruct Struct;

    /** Declared after the sequences: the Sequencer is closed before they are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;

    /** Declared last: the converter is destroyed before the Sequencer, the settings and the result it points to. */
    TUniquePtr<FExportConverter> Converter;
};

/**
 * Return the transform, from the root sequence to a sequence, of a sequence played twice as fast from the frame 12 of the root:
 * the frame R of the root is the frame 2 * R - 24 of the sequence, so the frame S of the sequence is the frame ( S + 24 ) / 2 of the root.
 */
static FMovieSceneSequenceTransform
MakeExportConverterTestStepTransform()
{
    return FMovieSceneSequenceTransform( FFrameTime( FrameToTick( -24 ) ), 2.f );
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterConvertAgainGivesThePanelsOfTheCurrentSequencesTest, "Odyssey.Epos.SequenceEditor.ExportConverter.ConvertAgainGivesThePanelsOfTheCurrentSequences", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterConvertAgainGivesThePanelsOfTheCurrentSequencesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // The constructor converts once: the first frame of the leaf shot and of the side shot
    const FExportMarkSettings MarkSettings = MakeExportConverterTestMarkSettings( false, true, true );
    FExportStruct Struct;
    FExportConverter Converter( Hierarchy.TestSequencer->Sequencer, MovieSceneSequenceID::Root, &MarkSettings, &Struct );
    if( Struct.Panels.Num() != 2 )
    {
        AddError( FString::Printf( TEXT( "The first frame of 2 shots gives %d panels instead of 2: the test cannot run" ), Struct.Panels.Num() ) );
        return true;
    }

    AddExportConverterTestMark( *Hierarchy.LeafShot, 5, TEXT( "LeafMark" ) );
    Hierarchy.TestSequencer->Refresh();

    FExportConverter::FTest::Convert( Converter );

    // 2 would be the panels of the first conversion, 5 the new panels added to them
    TestEqual( TEXT( "A converter converting again after a mark is added gives 3 panels: the first frame of 2 shots and the mark" ), Struct.Panels.Num(), 3 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterMarkStepGivesPanelOnTheRootFrameOfTheGivenTransformTest, "Odyssey.Epos.SequenceEditor.ExportConverter.MarkStepGivesPanelOnTheRootFrameOfTheGivenTransform", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterMarkStepGivesPanelOnTheRootFrameOfTheGivenTransformTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestExportConverterSteps Steps;
    AddExportConverterTestMark( *Steps.StepShot, 6, TEXT( "StepMark" ) );

    TArray<FExportPanel> Panels;
    FExportConverter::FTest::ProcessSequencerMarks( *Steps.Converter, *Steps.StepShot, FMovieSceneSequenceID( 7 ), MakeExportConverterTestStepTransform(), Panels );

    if( !TestEqual( TEXT( "The step of the marks gives 1 panel for a shot with one mark" ), Panels.Num(), 1 ) )
    {
        return true;
    }

    // ( 6 + 24 ) / 2 = 15
    TestEqual( TEXT( "The panel of a mark on the frame 6 of a shot played twice as fast from the frame 12 of the root is on the frame 15 of the root" ), Panels[0].GlobalFrame.Value, FramesToTicks( 15 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterFirstFrameStepGivesPanelAtTheStartOfThePlaybackRangeTest, "Odyssey.Epos.SequenceEditor.ExportConverter.FirstFrameStepGivesPanelAtTheStartOfThePlaybackRange", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterFirstFrameStepGivesPanelAtTheStartOfThePlaybackRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestExportConverterSteps Steps;

    // A playback range which does not start at the frame 0, unlike the one of every other test shot
    Steps.StepShot->GetMovieScene()->SetPlaybackRange( FramesToRange( 10, 34 ) );

    // The identity: the frames of the shot are the frames of the root
    const FMovieSceneSequenceTransform Transform;
    TArray<FExportPanel> Panels;
    FExportConverter::FTest::ProcessFirstShotFrame( *Steps.Converter, *Steps.StepShot, FMovieSceneSequenceID( 7 ), Transform, Panels );

    if( !TestEqual( TEXT( "The step of the first frame gives 1 panel for a shot" ), Panels.Num(), 1 ) )
    {
        return true;
    }

    TestEqual( TEXT( "The panel of the first frame of a shot whose playback range is [10, 34) is on the frame 10" ), Panels[0].GlobalFrame.Value, FramesToTicks( 10 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterFirstFrameStepGivesPanelOnTheRootFrameOfTheGivenTransformTest, "Odyssey.Epos.SequenceEditor.ExportConverter.FirstFrameStepGivesPanelOnTheRootFrameOfTheGivenTransform", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterFirstFrameStepGivesPanelOnTheRootFrameOfTheGivenTransformTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestExportConverterSteps Steps;

    // The playback range of the shot is [0, 24)
    TArray<FExportPanel> Panels;
    FExportConverter::FTest::ProcessFirstShotFrame( *Steps.Converter, *Steps.StepShot, FMovieSceneSequenceID( 7 ), MakeExportConverterTestStepTransform(), Panels );

    if( !TestEqual( TEXT( "The step of the first frame gives 1 panel for a shot" ), Panels.Num(), 1 ) )
    {
        return true;
    }

    // ( 0 + 24 ) / 2 = 12
    TestEqual( TEXT( "The panel of the first frame 0 of a shot played twice as fast from the frame 12 of the root is on the frame 12 of the root" ), Panels[0].GlobalFrame.Value, FramesToTicks( 12 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportConverterAnimationCutStepGivesPanelsOnTheRootFramesOfTheGivenTransformTest, "Odyssey.Epos.SequenceEditor.ExportConverter.AnimationCutStepGivesPanelsOnTheRootFramesOfTheGivenTransform", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportConverterAnimationCutStepGivesPanelsOnTheRootFramesOfTheGivenTransformTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestExportConverterCutBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( TEXT( "The board holding a shot with an animation cut on its frames 0 and 10 is not built: the test cannot run" ) );
        return true;
    }

    // No kind of panel is asked: the conversion done by the constructor gives nothing
    const FExportMarkSettings MarkSettings = MakeExportConverterTestMarkSettings( false, false, false );
    FExportStruct Struct;
    const FExportConverter Converter( TestBoard.TestSequencer->Sequencer, MovieSceneSequenceID::Root, &MarkSettings, &Struct );

    // The transform made by hand replaces the one of the board, which plays the shot from its frame 24 at the same speed
    TArray<FExportPanel> Panels;
    FExportConverter::FTest::ProcessAnimationCuts( Converter, *TestBoard.Shot, TestBoard.ShotSection->GetSequenceID(), MakeExportConverterTestStepTransform(), Panels );

    if( !TestEqual( TEXT( "The step of the animation cuts gives 2 panels for a shot whose animation has 2 cuts" ), Panels.Num(), 2 ) )
    {
        return true;
    }

    // ( 0 + 24 ) / 2 = 12 and ( 10 + 24 ) / 2 = 17
    TestEqual( TEXT( "The panel of the cut on the frame 0 of a shot played twice as fast from the frame 12 of the root is on the frame 12 of the root" ), Panels[0].GlobalFrame.Value, FramesToTicks( 12 ) );
    TestEqual( TEXT( "The panel of the cut on the frame 10 of a shot played twice as fast from the frame 12 of the root is on the frame 17 of the root" ), Panels[1].GlobalFrame.Value, FramesToTicks( 17 ) );

    return true;
}

//---
// FExportImageSequenceNamingFormatter: the sequences found for a panel, read through FExportImageSequenceNamingFormatter::FTest

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportImageSequenceNamingShotOfPanelPlayedTwoBoardsDeepHasItsIdInTheHierarchyTest, "Odyssey.Epos.SequenceEditor.ExportImageSequenceNaming.ShotOfPanelPlayedTwoBoardsDeepHasItsIdInTheHierarchy", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportImageSequenceNamingShotOfPanelPlayedTwoBoardsDeepHasItsIdInTheHierarchyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestEditorActors Actors;
    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    const bool bHasCameraCuts = AddExportConverterTestCameraCut( Actors, *Hierarchy.LeafShot, 36.f, 24.f )
        && AddExportConverterTestCameraCut( Actors, *Hierarchy.SideShot, 36.f, 24.f );
    if( !bHasCameraCuts )
    {
        AddError( TEXT( "The camera or the camera cut of a shot is not created: the test cannot run" ) );
        return true;
    }
    Hierarchy.TestSequencer->Refresh();

    // The frame 5 of the root board is inside the leaf shot, played over [0, 24) by the board the root board plays
    const FExportImageSequenceOptions Options;
    const FExportPanel Panel = MakeExportConverterTestPanel( 5, Hierarchy.LeafShot, Hierarchy.GetSequenceID( 1 ) );
    const FExportImageSequenceNamingFormatter Formatter( Hierarchy.TestSequencer->Sequencer, &Panel, 0, &Options );

    const TTuple<UShotSequence*, FMovieSceneSequenceID> ShotInfo = FExportImageSequenceNamingFormatter::FTest::GetShot( Formatter );

    TestTrue( TEXT( "The shot of a panel on the frame 5 of the root board is the leaf shot, whose camera cut holds this frame" ), ShotInfo.Get<0>() == Hierarchy.LeafShot );
    TestTrue( TEXT( "The id of the shot played two boards deep is its id in the hierarchy of the Sequencer, not the id of its section alone" ), ShotInfo.Get<1>() == Hierarchy.GetSequenceID( 1 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportImageSequenceNamingPlayedSequenceOfPanelIsTheOneOfTheRootBoardSectionAtThePanelFrameTest, "Odyssey.Epos.SequenceEditor.ExportImageSequenceNaming.PlayedSequenceOfPanelIsTheOneOfTheRootBoardSectionAtThePanelFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportImageSequenceNamingPlayedSequenceOfPanelIsTheOneOfTheRootBoardSectionAtThePanelFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 3 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 3 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // The frame 5 of the root board is inside its section playing the second board, over [0, 24). The leaf shot of the panel is played by the third board
    const FExportImageSequenceOptions Options;
    const FExportPanel Panel = MakeExportConverterTestPanel( 5, Hierarchy.LeafShot, Hierarchy.GetSequenceID( 2 ) );
    const FExportImageSequenceNamingFormatter Formatter( Hierarchy.TestSequencer->Sequencer, &Panel, 0, &Options );

    const TTuple<UMovieSceneSequence*, FMovieSceneSequenceID> SequenceInfo = FExportImageSequenceNamingFormatter::FTest::GetSequence( Formatter );

    TestTrue( TEXT( "The sequence found for a panel on the frame 5 of the root board is the second board, played by the root board at this frame, not the third board playing the shot" ), SequenceInfo.Get<0>() == Hierarchy.Boards[1] );
    TestTrue( TEXT( "The id of the sequence found for a panel on the frame 5 of the root board is the one of the section of the root board playing the second board" ), SequenceInfo.Get<1>() == Hierarchy.Sections[0]->GetSequenceID() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportImageSequenceNamingPlayedSequenceOfPanelIsNoneOutsideTheSectionsOfTheRootBoardTest, "Odyssey.Epos.SequenceEditor.ExportImageSequenceNaming.PlayedSequenceOfPanelIsNoneOutsideTheSectionsOfTheRootBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportImageSequenceNamingPlayedSequenceOfPanelIsNoneOutsideTheSectionsOfTheRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // The sections of the root board cover its frames [0, 48): no section holds the frame 60
    const FExportImageSequenceOptions Options;
    const FExportPanel Panel = MakeExportConverterTestPanel( 60, Hierarchy.LeafShot, Hierarchy.GetSequenceID( 1 ) );
    const FExportImageSequenceNamingFormatter Formatter( Hierarchy.TestSequencer->Sequencer, &Panel, 0, &Options );

    // Without root board, no sequence is found either: the test would pass without looking for a section
    if( FExportImageSequenceNamingFormatter::FTest::GetRootEposSequence( Formatter ) != Hierarchy.GetRootBoard() )
    {
        AddError( TEXT( "The root Epos sequence of the panel is not the root board: the test cannot run" ) );
        return true;
    }

    const TTuple<UMovieSceneSequence*, FMovieSceneSequenceID> SequenceInfo = FExportImageSequenceNamingFormatter::FTest::GetSequence( Formatter );

    TestNull( TEXT( "No sequence is found for a panel on the frame 60 of a root board whose sections end at the frame 48" ), SequenceInfo.Get<0>() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorExportImageSequenceNamingPlayedSequenceOfPanelIsNoneUnderARootShotTest, "Odyssey.Epos.SequenceEditor.ExportImageSequenceNaming.PlayedSequenceOfPanelIsNoneUnderARootShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorExportImageSequenceNamingPlayedSequenceOfPanelIsNoneUnderARootShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );

    // The Sequencer is opened on the shot itself: no board plays it
    FTestSpawningSequencer TestSequencer( Shot );

    const FExportImageSequenceOptions Options;
    const FExportPanel Panel = MakeExportConverterTestPanel( 7, Shot, MovieSceneSequenceID::Root );
    const FExportImageSequenceNamingFormatter Formatter( TestSequencer.Sequencer, &Panel, 0, &Options );

    // Without root Epos sequence, no sequence is found either: the test would pass without looking for a board track
    if( FExportImageSequenceNamingFormatter::FTest::GetRootEposSequence( Formatter ) != Shot )
    {
        AddError( TEXT( "The root Epos sequence of the panel is not the shot the Sequencer is opened on: the test cannot run" ) );
        return true;
    }

    const TTuple<UMovieSceneSequence*, FMovieSceneSequenceID> SequenceInfo = FExportImageSequenceNamingFormatter::FTest::GetSequence( Formatter );

    TestNull( TEXT( "No sequence is found for a panel of a shot opened as the root sequence, which has no board track" ), SequenceInfo.Get<0>() );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
