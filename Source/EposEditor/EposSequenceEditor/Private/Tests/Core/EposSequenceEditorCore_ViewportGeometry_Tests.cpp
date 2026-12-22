// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "CoreMinimal.h"
#include "ISequencer.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "Layout/Geometry.h"
#include "Layout/Visibility.h"
#include "LevelEditorViewport.h"
#include "Math/Vector2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameTime.h"
#include "Misc/QualifiedFrameTime.h"
#include "MovieScene.h"
#include "MovieSceneFwd.h"
#include "Rendering/SlateLayoutTransform.h"
#include "Rendering/SlateRenderTransform.h"
#include "Templates/SharedPointer.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SWidget.h"

#include "Shot/ShotSequence.h"
#include "StoryboardViewport/SStoryboardLevelViewport.h"
#include "StoryboardViewport/SStoryboardLevelViewportCameraBounds.h"
#include "SequencerKeyCollection.h" // Complete type needed by a TUniquePtr member of SStoryboardTransportRange.
#include "StoryboardViewport/SStoryboardTransportRange.h"
#include "StoryboardViewport/StoryboardViewportZoomController.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-119: the pan of the zoom controller after a zoom, a rotation or a reset while the size of the viewport widget is still zero
//   (always the case here: the size is only given by a drawn canvas). The tests of the zoom and of the rotation run through it and never read the pan;
// - EPOS-BUG-120: the visible area of a viewport client whose widget size is zero;
// - EPOS-BUG-131: the text of a note row which outlives its note;
// - EPOS-BUG-135: a transport range whose Sequencer has no focused sequence;
// - EPOS-BUG-136: the grouping threshold of the marked frames of the transport range.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * A transport range widget controlling a Sequencer opened on a shot of 48 frames (2 seconds), whose view range is [0.5 s, 1.5 s]: the frames 12 to 36.
 *
 * The widget is never painted: its mouse handlers are called with the geometry of GetGeometry() and the mouse events of MakeMouseEvent().
 * With this geometry, 200 units wide and starting at the abscissa 100 of the screen, one unit of the screen is 1/200 of the view range:
 * 5 ms, which are 120 ticks.
 *
 * The times asked by the tests are whole displayed frames inside the playback range of the shot, so neither the evaluation locked on the frames
 * nor a limit of the scrubbing changes them. The shot has no key and no marked frame: the time is never snapped.
 */
struct FTestViewportGeometryTransportRange
{
    FTestViewportGeometryTransportRange()
        : Shot( Sequences.CreateShot( ETestSequenceKind::Transient, 48 ) )
        , TestSequencer( Shot )
        , Widget( SNew( SStoryboardTransportRange ) )
    {
        FMovieSceneEditorData& EditorData = Shot->GetMovieScene()->GetEditorData();
        EditorData.ViewStart = 0.5;
        EditorData.ViewEnd = 1.5;

        Widget->SetSequencer( TestSequencer.Sequencer );
    }

    FTestViewportGeometryTransportRange( const FTestViewportGeometryTransportRange& ) = delete;
    FTestViewportGeometryTransportRange& operator=( const FTestViewportGeometryTransportRange& ) = delete;

    /** Return the geometry given to the mouse handlers: a widget of 200 x 14 units whose top left corner is at (100, 50) on the screen, not scaled. */
    static FGeometry GetGeometry()
    {
        return FGeometry::MakeRoot( FVector2D( 200., 14. ), FSlateLayoutTransform( FVector2D( 100., 50. ) ) );
    }

    /**
     * Create the event of the left mouse button at a place of the screen, on the row of the widget.
     *
     * @param ScreenX   The abscissa of the mouse on the screen: 100 is the left border of the widget, 300 its right border.
     */
    static FPointerEvent MakeMouseEvent( double ScreenX )
    {
        const FVector2D ScreenPosition( ScreenX, 55. );
        TSet<FKey> PressedButtons;
        PressedButtons.Add( EKeys::LeftMouseButton );

        return FPointerEvent( 0, ScreenPosition, ScreenPosition, PressedButtons, EKeys::LeftMouseButton, 0.f, FModifierKeysState() );
    }

    /** Return the time of the Sequencer in the shot. */
    FFrameTime GetTime() const
    {
        return TestSequencer.Sequencer->GetLocalTime().Time;
    }

    FTestSequences Sequences;
    FTestEditorWorldScope WorldScope;

    /** The shot the Sequencer plays: 48 frames, seen from 0.5 s to 1.5 s. */
    UShotSequence* Shot = nullptr;

    FTestSpawningSequencer TestSequencer;

    /** The transport range controlling the Sequencer. */
    TSharedRef<SStoryboardTransportRange> Widget;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Zoom controller of the storyboard viewport.
// The viewport client is created without viewport and without widget: nothing is drawn, the size of its widget stays zero.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportZoomAboveMaximumIsClampedTest, "Odyssey.Epos.SequenceEditor.ViewportZoom.ZoomAboveTheMaximumIsClampedTo200", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportZoomAboveMaximumIsClampedTest::RunTest( const FString& Parameters )
{
    const TSharedRef<FStoryboardLevelViewportClient> Client = MakeShared<FStoryboardLevelViewportClient>();
    FStoryboardViewportZoomController& ZoomController = Client->GetZoomController();

    ZoomController.SetZoom( 500.f );

    TestEqual( TEXT( "A zoom of 500 asked to the zoom controller is brought back to the maximum, 200" ), ZoomController.GetZoom(), 200.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportZoomBelowMinimumIsClampedTest, "Odyssey.Epos.SequenceEditor.ViewportZoom.ZoomBelowTheMinimumIsClampedToOneHundredth", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportZoomBelowMinimumIsClampedTest::RunTest( const FString& Parameters )
{
    const TSharedRef<FStoryboardLevelViewportClient> Client = MakeShared<FStoryboardLevelViewportClient>();
    FStoryboardViewportZoomController& ZoomController = Client->GetZoomController();

    ZoomController.SetZoom( 0.f );

    TestEqual( TEXT( "A zoom of 0 asked to the zoom controller is brought back to the minimum, 0.01" ), ZoomController.GetZoom(), 0.01f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportZoomInsideLimitsIsKeptTest, "Odyssey.Epos.SequenceEditor.ViewportZoom.ZoomInsideTheLimitsIsKept", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportZoomInsideLimitsIsKeptTest::RunTest( const FString& Parameters )
{
    const TSharedRef<FStoryboardLevelViewportClient> Client = MakeShared<FStoryboardLevelViewportClient>();
    FStoryboardViewportZoomController& ZoomController = Client->GetZoomController();

    ZoomController.SetZoom( 2.5f );

    TestEqual( TEXT( "A zoom of 2.5, between the minimum and the maximum, is the zoom of the zoom controller" ), ZoomController.GetZoom(), 2.5f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportZoomRotationAboveHalfTurnWrapsTest, "Odyssey.Epos.SequenceEditor.ViewportZoom.RotationAboveAHalfTurnWrapsToTheNegativeSide", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportZoomRotationAboveHalfTurnWrapsTest::RunTest( const FString& Parameters )
{
    const TSharedRef<FStoryboardLevelViewportClient> Client = MakeShared<FStoryboardLevelViewportClient>();
    FStoryboardViewportZoomController& ZoomController = Client->GetZoomController();

    ZoomController.SetRotation( 270.f );

    TestEqual( TEXT( "A rotation of 270 degrees asked to the zoom controller is kept as the same angle in ]-180, 180]: -90 degrees" ), ZoomController.GetRotation(), -90.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportZoomRotationOfSeveralTurnsTest, "Odyssey.Epos.SequenceEditor.ViewportZoom.RotationOfSeveralTurnsIsBroughtBackInsideOneTurn", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportZoomRotationOfSeveralTurnsTest::RunTest( const FString& Parameters )
{
    const TSharedRef<FStoryboardLevelViewportClient> Client = MakeShared<FStoryboardLevelViewportClient>();
    FStoryboardViewportZoomController& ZoomController = Client->GetZoomController();

    // 810 = 2 x 360 + 90
    ZoomController.SetRotation( 810.f );

    TestEqual( TEXT( "A rotation of 810 degrees, two turns and a quarter, is kept as 90 degrees" ), ZoomController.GetRotation(), 90.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportZoomNegativeHalfTurnIsPositiveTest, "Odyssey.Epos.SequenceEditor.ViewportZoom.RotationOfMinus180DegreesIsKeptAsPlus180", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportZoomNegativeHalfTurnIsPositiveTest::RunTest( const FString& Parameters )
{
    const TSharedRef<FStoryboardLevelViewportClient> Client = MakeShared<FStoryboardLevelViewportClient>();
    FStoryboardViewportZoomController& ZoomController = Client->GetZoomController();

    ZoomController.SetRotation( -180.f );

    TestEqual( TEXT( "A rotation of -180 degrees, excluded from ]-180, 180], is kept as 180 degrees" ), ZoomController.GetRotation(), 180.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportZoomPositiveHalfTurnIsKeptTest, "Odyssey.Epos.SequenceEditor.ViewportZoom.RotationOf180DegreesIsKept", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportZoomPositiveHalfTurnIsKeptTest::RunTest( const FString& Parameters )
{
    const TSharedRef<FStoryboardLevelViewportClient> Client = MakeShared<FStoryboardLevelViewportClient>();
    FStoryboardViewportZoomController& ZoomController = Client->GetZoomController();

    ZoomController.SetRotation( 180.f );

    TestEqual( TEXT( "A rotation of 180 degrees, the upper bound of ]-180, 180], is kept as it is" ), ZoomController.GetRotation(), 180.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportZoomTransformRotatesThenZoomsTest, "Odyssey.Epos.SequenceEditor.ViewportZoom.TransformTurnsAPointByTheRotationScaledByTheZoom", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportZoomTransformRotatesThenZoomsTest::RunTest( const FString& Parameters )
{
    const TSharedRef<FStoryboardLevelViewportClient> Client = MakeShared<FStoryboardLevelViewportClient>();
    FStoryboardViewportZoomController& ZoomController = Client->GetZoomController();

    ZoomController.SetRotation( 90.f );
    ZoomController.SetZoom( 2.f );
    // Given last: the rotation and the zoom recompute the pan from the size of the widget, which is zero here (EPOS-BUG-119)
    ZoomController.SetPan( FVector2D( 0., 0. ) );

    // A quarter turn brings the unit of the abscissas (1, 0) on the unit of the ordinates (0, 1); the zoom doubles it
    const FVector2D TransformedPoint = ZoomController.GetTransform().TransformPoint( FVector2D( 1., 0. ) );

    TestEqual( TEXT( "The abscissa of (1, 0) turned by 90 degrees and zoomed 2 times is 0" ), TransformedPoint.X, 0. );
    TestEqual( TEXT( "The ordinate of (1, 0) turned by 90 degrees and zoomed 2 times is 2" ), TransformedPoint.Y, 2. );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportZoomResetTest, "Odyssey.Epos.SequenceEditor.ViewportZoom.ResetGivesBackTheViewNeitherZoomedNorTurned", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportZoomResetTest::RunTest( const FString& Parameters )
{
    const TSharedRef<FStoryboardLevelViewportClient> Client = MakeShared<FStoryboardLevelViewportClient>();
    FStoryboardViewportZoomController& ZoomController = Client->GetZoomController();
    ZoomController.SetZoom( 4.f );
    ZoomController.SetRotation( 45.f );

    ZoomController.Reset();

    TestEqual( TEXT( "The zoom of a zoom controller zoomed 4 times then reset is 1" ), ZoomController.GetZoom(), 1.f );
    TestEqual( TEXT( "The rotation of a zoom controller turned by 45 degrees then reset is 0 degree" ), ZoomController.GetRotation(), 0.f );

    return true;
}

//---
// Camera bounds widget of the storyboard viewport

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorCameraBoundsLetsTheMouseThroughTest, "Odyssey.Epos.SequenceEditor.CameraBounds.WidgetLetsTheMouseReachTheViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorCameraBoundsLetsTheMouseThroughTest::RunTest( const FString& Parameters )
{
    const TSharedRef<SStoryboardLevelViewportCameraBounds> CameraBounds = SNew( SStoryboardLevelViewportCameraBounds, TSharedPtr<SStoryboardLevelViewport>() );

    // The widget covers the whole viewport: visible to the mouse, it would take the clicks meant for the viewport
    TestTrue( TEXT( "The camera bounds widget is drawn but invisible to the mouse" ), CameraBounds->GetVisibility() == EVisibility::HitTestInvisible );

    return true;
}

//---
// Transport range of the storyboard viewport

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorTransportRangeClickSetsTheTimeTest, "Odyssey.Epos.SequenceEditor.TransportRange.ClickSetsTheTimeAtTheSameFractionOfTheViewRange", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorTransportRangeClickSetsTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportGeometryTransportRange TransportRange;

    // 150 on the screen is 50 units after the left border of the widget, a quarter of its 200 units: 0.5 s + 1 s / 4 = 0.75 s, the frame 18
    TransportRange.Widget->OnMouseButtonDown( FTestViewportGeometryTransportRange::GetGeometry(), FTestViewportGeometryTransportRange::MakeMouseEvent( 150. ) );

    const FFrameTime Time = TransportRange.GetTime();
    TestEqual( TEXT( "A click at the quarter of a transport range showing [0.5 s, 1.5 s] sets the time to the tick 18000 (0.75 s)" ), Time.GetFrame().Value, 18000 );
    TestEqual( TEXT( "A click at the quarter of a transport range showing [0.5 s, 1.5 s] sets the time on a whole tick" ), Time.GetSubFrame(), 0.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorTransportRangeClickLeftOfTheWidgetTest, "Odyssey.Epos.SequenceEditor.TransportRange.ClickLeftOfTheWidgetSetsTheStartOfTheViewRange", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorTransportRangeClickLeftOfTheWidgetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportGeometryTransportRange TransportRange;

    // 40 on the screen is 60 units before the left border of the widget
    TransportRange.Widget->OnMouseButtonDown( FTestViewportGeometryTransportRange::GetGeometry(), FTestViewportGeometryTransportRange::MakeMouseEvent( 40. ) );

    TestEqual( TEXT( "A mouse pressed before the left border of a transport range showing [0.5 s, 1.5 s] sets the time to the tick 12000 (0.5 s)" ), TransportRange.GetTime().GetFrame().Value, 12000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorTransportRangeClickRightOfTheWidgetTest, "Odyssey.Epos.SequenceEditor.TransportRange.ClickRightOfTheWidgetSetsTheEndOfTheViewRange", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorTransportRangeClickRightOfTheWidgetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportGeometryTransportRange TransportRange;

    // 500 on the screen is 200 units after the right border of the widget
    TransportRange.Widget->OnMouseButtonDown( FTestViewportGeometryTransportRange::GetGeometry(), FTestViewportGeometryTransportRange::MakeMouseEvent( 500. ) );

    TestEqual( TEXT( "A mouse pressed after the right border of a transport range showing [0.5 s, 1.5 s] sets the time to the tick 36000 (1.5 s)" ), TransportRange.GetTime().GetFrame().Value, 36000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorTransportRangeClickStartsScrubbingTest, "Odyssey.Epos.SequenceEditor.TransportRange.ClickStartsScrubbing", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorTransportRangeClickStartsScrubbingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportGeometryTransportRange TransportRange;

    TransportRange.Widget->OnMouseButtonDown( FTestViewportGeometryTransportRange::GetGeometry(), FTestViewportGeometryTransportRange::MakeMouseEvent( 150. ) );

    TestTrue( TEXT( "The Sequencer of a transport range whose mouse button is pressed is scrubbing" ), TransportRange.TestSequencer.Sequencer->GetPlaybackStatus() == EMovieScenePlayerStatus::Scrubbing );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorTransportRangeReleaseEndsScrubbingTest, "Odyssey.Epos.SequenceEditor.TransportRange.ReleaseEndsScrubbing", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorTransportRangeReleaseEndsScrubbingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportGeometryTransportRange TransportRange;
    const FGeometry Geometry = FTestViewportGeometryTransportRange::GetGeometry();
    const FPointerEvent MouseEvent = FTestViewportGeometryTransportRange::MakeMouseEvent( 150. );
    TransportRange.Widget->OnMouseButtonDown( Geometry, MouseEvent );

    TransportRange.Widget->OnMouseButtonUp( Geometry, MouseEvent );

    TestTrue( TEXT( "The Sequencer of a transport range whose mouse button is released is stepping, not scrubbing anymore" ), TransportRange.TestSequencer.Sequencer->GetPlaybackStatus() == EMovieScenePlayerStatus::Stepping );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorTransportRangeClickCapturesTheMouseTest, "Odyssey.Epos.SequenceEditor.TransportRange.ClickCapturesTheMouse", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorTransportRangeClickCapturesTheMouseTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportGeometryTransportRange TransportRange;

    const FReply Reply = TransportRange.Widget->OnMouseButtonDown( FTestViewportGeometryTransportRange::GetGeometry(), FTestViewportGeometryTransportRange::MakeMouseEvent( 150. ) );

    // Without the capture, the drag would stop as soon as the mouse leaves the thin widget
    const TSharedPtr<SWidget> MouseCaptor = Reply.GetMouseCaptor();
    const SWidget* TransportRangeWidget = &TransportRange.Widget.Get();
    TestTrue( TEXT( "A transport range whose mouse button is pressed asks to capture the mouse for itself" ), MouseCaptor.Get() == TransportRangeWidget );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorTransportRangeReleaseFreesTheMouseTest, "Odyssey.Epos.SequenceEditor.TransportRange.ReleaseFreesTheMouse", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorTransportRangeReleaseFreesTheMouseTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportGeometryTransportRange TransportRange;
    const FGeometry Geometry = FTestViewportGeometryTransportRange::GetGeometry();
    const FPointerEvent MouseEvent = FTestViewportGeometryTransportRange::MakeMouseEvent( 150. );
    TransportRange.Widget->OnMouseButtonDown( Geometry, MouseEvent );

    const FReply Reply = TransportRange.Widget->OnMouseButtonUp( Geometry, MouseEvent );

    TestTrue( TEXT( "A transport range whose mouse button is released asks to release the capture of the mouse" ), Reply.ShouldReleaseMouse() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorTransportRangeDragFollowsTheMouseTest, "Odyssey.Epos.SequenceEditor.TransportRange.MoveWithTheButtonPressedSetsTheTimeUnderTheMouse", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorTransportRangeDragFollowsTheMouseTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportGeometryTransportRange TransportRange;
    const FGeometry Geometry = FTestViewportGeometryTransportRange::GetGeometry();
    TransportRange.Widget->OnMouseButtonDown( Geometry, FTestViewportGeometryTransportRange::MakeMouseEvent( 150. ) );

    // 200 on the screen is the middle of the widget: 0.5 s + 1 s / 2 = 1 s, the frame 24
    TransportRange.Widget->OnMouseMove( Geometry, FTestViewportGeometryTransportRange::MakeMouseEvent( 200. ) );

    TestEqual( TEXT( "A mouse dragged to the middle of a transport range showing [0.5 s, 1.5 s] sets the time to the tick 24000 (1 s)" ), TransportRange.GetTime().GetFrame().Value, 24000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorTransportRangeMoveWithoutClickTest, "Odyssey.Epos.SequenceEditor.TransportRange.MoveWithoutButtonPressedKeepsTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorTransportRangeMoveWithoutClickTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportGeometryTransportRange TransportRange;
    TransportRange.TestSequencer.GoToFrame( 5 );

    // The middle of the widget: the frame 24 if the move were taken
    TransportRange.Widget->OnMouseMove( FTestViewportGeometryTransportRange::GetGeometry(), FTestViewportGeometryTransportRange::MakeMouseEvent( 200. ) );

    TestEqual( TEXT( "A mouse moved over a transport range whose button was never pressed leaves the time on the tick 5000 (frame 5)" ), TransportRange.GetTime().GetFrame().Value, 5000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorTransportRangeMoveAfterReleaseTest, "Odyssey.Epos.SequenceEditor.TransportRange.MoveAfterReleaseKeepsTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorTransportRangeMoveAfterReleaseTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportGeometryTransportRange TransportRange;
    const FGeometry Geometry = FTestViewportGeometryTransportRange::GetGeometry();
    const FPointerEvent PressEvent = FTestViewportGeometryTransportRange::MakeMouseEvent( 150. );
    // Pressed at the quarter of the widget: the frame 18
    TransportRange.Widget->OnMouseButtonDown( Geometry, PressEvent );
    TransportRange.Widget->OnMouseButtonUp( Geometry, PressEvent );

    // The middle of the widget: the frame 24 if the move were taken
    TransportRange.Widget->OnMouseMove( Geometry, FTestViewportGeometryTransportRange::MakeMouseEvent( 200. ) );

    TestEqual( TEXT( "A mouse moved over a transport range after its button was released leaves the time on the tick 18000, where it was pressed" ), TransportRange.GetTime().GetFrame().Value, 18000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorTransportRangeMoveAfterCaptureLostTest, "Odyssey.Epos.SequenceEditor.TransportRange.MoveAfterTheMouseCaptureIsLostKeepsTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorTransportRangeMoveAfterCaptureLostTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportGeometryTransportRange TransportRange;
    const FGeometry Geometry = FTestViewportGeometryTransportRange::GetGeometry();
    // Pressed at the quarter of the widget: the frame 18
    TransportRange.Widget->OnMouseButtonDown( Geometry, FTestViewportGeometryTransportRange::MakeMouseEvent( 150. ) );
    TransportRange.Widget->OnMouseCaptureLost( FCaptureLostEvent( 0, 0 ) );

    // The middle of the widget: the frame 24 if the move were taken
    TransportRange.Widget->OnMouseMove( Geometry, FTestViewportGeometryTransportRange::MakeMouseEvent( 200. ) );

    TestEqual( TEXT( "A mouse moved over a transport range which lost the capture of the mouse leaves the time on the tick 18000, where it was pressed" ), TransportRange.GetTime().GetFrame().Value, 18000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorTransportRangeClickWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.TransportRange.ClickWithoutSequencerIsHandled", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorTransportRangeClickWithoutSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // No Sequencer is given to the widget: the storyboard viewport shows it before any Epos sequence is opened
    const TSharedRef<SStoryboardTransportRange> Widget = SNew( SStoryboardTransportRange );

    const FReply Reply = Widget->OnMouseButtonDown( FTestViewportGeometryTransportRange::GetGeometry(), FTestViewportGeometryTransportRange::MakeMouseEvent( 150. ) );

    TestTrue( TEXT( "A click on a transport range which controls no Sequencer is handled by the widget" ), Reply.IsEventHandled() );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
