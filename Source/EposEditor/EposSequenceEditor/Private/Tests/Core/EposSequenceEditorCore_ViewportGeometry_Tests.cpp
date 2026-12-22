// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "ISequencer.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "Layout/Children.h"
#include "Layout/Geometry.h"
#include "Layout/Visibility.h"
#include "LevelEditorViewport.h"
#include "Math/Box2D.h"
#include "Math/Color.h"
#include "Math/Vector2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameTime.h"
#include "Misc/QualifiedFrameTime.h"
#include "MovieScene.h"
#include "MovieSceneFwd.h"
#include "MovieSceneMarkedFrame.h"
#include "Rendering/SlateLayoutTransform.h"
#include "Rendering/SlateRenderTransform.h"
#include "Styling/SlateColor.h"
#include "Templates/SharedPointer.h"
#include "Types/SlateAttributeMetaData.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/WeakObjectPtr.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/ITableRow.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STableViewBase.h"

#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "StoryboardViewport/SNotes.h"
#include "StoryboardViewport/SStoryboardLevelViewport.h"
#include "StoryboardViewport/SStoryboardLevelViewportCameraBounds.h"
#include "SequencerKeyCollection.h" // Complete type needed by a TUniquePtr member of SStoryboardTransportRange.
#include "StoryboardViewport/SStoryboardTransportRange.h"
#include "StoryboardViewport/StoryboardViewportZoomController.h"
#include "StoryboardViewport/StoryboardVisibleArea.h"
#include "Tests/Access/EposSequenceEditorTestAccess_NotesAsOverlay.h"
#include "Tests/Access/EposSequenceEditorTestAccess_NotesInViewport.h"
#include "Tests/Access/EposSequenceEditorTestAccess_StoryboardLevelViewportClient.h"
#include "Tests/Access/EposSequenceEditorTestAccess_StoryboardTransportRange.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-119: the pan of the zoom controller after a zoom, a rotation or a reset while the size of the viewport widget is still zero
//   (the size is only given by a drawn canvas). The tests of the limits of the zoom and of the rotation run through it and never read the pan;
//   the tests of the pan and of the visible area give a size to the widget through the test access (FTestViewportGeometrySizedClient);
// - EPOS-BUG-120: the visible area of a viewport client whose widget size is zero;
// - EPOS-BUG-131: the text of a note row which outlives its note. The font, the color and the shadow of such a row cannot be read either:
//   they are only refreshed together with the text;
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

/**
 * A viewport client of the storyboard viewport whose widget has a size, like after a canvas was drawn: 400 x 200 units.
 *
 * The camera bounds are the rectangle (50, 0) - (350, 200): a camera of ratio 3:2 centered in the widget, with a band of 50 units on each side.
 * The center of the widget, around which the view is zoomed and turned, is (200, 100).
 *
 * The client is created without viewport and without widget: nothing is drawn, so nothing writes the geometry again.
 */
struct FTestViewportGeometrySizedClient
{
    FTestViewportGeometrySizedClient()
        : Client( MakeShared<FStoryboardLevelViewportClient>() )
    {
        FStoryboardViewportGeometry& Geometry = FStoryboardLevelViewportClient::FTest::GetViewportGeometry( Client.Get() );
        Geometry.WidgetSize = FVector2D( 400., 200. );
        Geometry.CameraBounds = FBox2D( FVector2D( 50., 0. ), FVector2D( 350., 200. ) );
    }

    FTestViewportGeometrySizedClient( const FTestViewportGeometrySizedClient& ) = delete;
    FTestViewportGeometrySizedClient& operator=( const FTestViewportGeometrySizedClient& ) = delete;

    /** Return the zoom controller of the client. */
    FStoryboardViewportZoomController& GetZoomController() const
    {
        return Client->GetZoomController();
    }

    /** Return the corners of the camera bounds once panned, zoomed and turned, as the client computed them the last time the view changed. */
    const FStoryboardVisibleArea& GetVisibleArea() const
    {
        return Client->GetZoomedVisibleArea();
    }

    /** The viewport client, owned by the fixture. */
    TSharedRef<FStoryboardLevelViewportClient> Client;
};

/**
 * Return the first text block found in a widget or below it, null if there is none.
 */
static TSharedPtr<STextBlock>
FindViewportGeometryTextBlock( const TSharedRef<SWidget>& Widget )
{
    if( Widget->GetType() == FName( TEXT( "STextBlock" ) ) )
    {
        return StaticCastSharedRef<STextBlock>( Widget );
    }

    FChildren* Children = Widget->GetChildren();
    const int32 ChildCount = Children->Num();
    for( int32 ChildIndex = 0; ChildIndex < ChildCount; ++ChildIndex )
    {
        const TSharedPtr<STextBlock> TextBlock = FindViewportGeometryTextBlock( Children->GetChildAt( ChildIndex ) );
        if( TextBlock.IsValid() )
        {
            return TextBlock;
        }
    }

    return nullptr;
}

/**
 * A note, and the text block of the row a notes widget of the storyboard viewport makes for it.
 *
 * The note says "Fade to black", with a font of size 37, in orange (1, 0.5, 0, 1), over a half transparent blue shadow (0, 0, 1, 0.5)
 * shifted by (3, 4): none of these values is a default of the note, of the row or of its style.
 *
 * The row is made by the private MakeNoteRow of the widget, like its list does for a note of its source, but it is never added to the list:
 * nothing is ticked nor painted. The derived fixtures make the row; they give it to SetRow(), which reads the note once.
 * A test checks TextBlock before it reads it.
 */
struct FTestViewportGeometryNote
{
    FTestViewportGeometryNote()
        : Note( NewObject<UStoryNote>( GetTransientPackage() ) )
    {
        Note->Text = TEXT( "Fade to black" );
        Note->Font.Size = 37.f;
        Note->ColorAndOpacity = FLinearColor( 1.f, 0.5f, 0.f, 1.f );
        Note->ShadowColorAndOpacity = FLinearColor( 0.f, 0.f, 1.f, 0.5f );
        Note->ShadowOffset = FVector2D( 3., 4. );

        Items.Add( Note.Get() );
    }

    FTestViewportGeometryNote( const FTestViewportGeometryNote& ) = delete;
    FTestViewportGeometryNote& operator=( const FTestViewportGeometryNote& ) = delete;

protected:
    /**
     * Keep the row made for the note and find its text block, then read the note like the attribute pass of Slate does before a row is painted.
     *
     * Without this pass, the text block would still give the values of its style: only its text is read on demand.
     */
    void SetRow( const TSharedRef<ITableRow>& InRow )
    {
        Row = InRow;
        TextBlock = FindViewportGeometryTextBlock( InRow->AsWidget() );
        if( TextBlock.IsValid() )
        {
            FSlateAttributeMetaData::UpdateAllAttributes( *TextBlock, FSlateAttributeMetaData::EInvalidationPermission::DenyInvalidation );
        }
    }

public:
    /** The note shown by the row. */
    TStrongObjectPtr<UStoryNote> Note;

    /** The source of the list of the notes widget: the note alone. Declared before the widget, which keeps its address. */
    TArray<TWeakObjectPtr<UStoryNote>> Items;

    /** The row made for the note. */
    TSharedPtr<ITableRow> Row;

    /** The text block of the row, null if the row has none. */
    TSharedPtr<STextBlock> TextBlock;
};

/** The row made for a note by the notes widget shown in the storyboard viewport (SNotesInViewport): see FTestViewportGeometryNote. */
struct FTestViewportGeometryNoteInViewport : FTestViewportGeometryNote
{
    FTestViewportGeometryNoteInViewport()
        : Widget( SNew( SNotesInViewport ).ListItemsSource( &Items ) )
    {
        const TSharedRef<SListView<TWeakObjectPtr<UStoryNote>>> List = SNotesInViewport::FTest::GetWidgetList( Widget.Get() ).ToSharedRef();
        SetRow( SNotesInViewport::FTest::MakeNoteRow( Widget.Get(), TWeakObjectPtr<UStoryNote>( Note.Get() ), List ) );
    }

    /** The notes widget which made the row. */
    TSharedRef<SNotesInViewport> Widget;
};

/** The row made for a note by the notes widget laid over the storyboard viewport (SNotesAsOverlay): see FTestViewportGeometryNote. */
struct FTestViewportGeometryNoteAsOverlay : FTestViewportGeometryNote
{
    FTestViewportGeometryNoteAsOverlay()
        : Widget( SNew( SNotesAsOverlay ).ListItemsSource( &Items ) )
    {
        const TSharedRef<SListView<TWeakObjectPtr<UStoryNote>>> List = SNotesAsOverlay::FTest::GetWidgetList( Widget.Get() ).ToSharedRef();
        SetRow( SNotesAsOverlay::FTest::MakeNoteRow( Widget.Get(), TWeakObjectPtr<UStoryNote>( Note.Get() ), List ) );
    }

    /** The notes widget which made the row. */
    TSharedRef<SNotesAsOverlay> Widget;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Zoom controller of the storyboard viewport: limits of the zoom and of the rotation.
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

//---
// Zoom controller of the storyboard viewport: pan.
// The widget of the viewport client is 400 x 200 units (FTestViewportGeometrySizedClient).
// A pan is counted in half widgets, with the abscissa inverted: (1, 1) moves the view by 200 units to the left and by 100 units to the bottom.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportZoomWidgetToOffsetTest, "Odyssey.Epos.SequenceEditor.ViewportZoom.WidgetToOffsetCountsInHalfWidgetsWithTheAbscissaInverted", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportZoomWidgetToOffsetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometrySizedClient SizedClient;

    // 100 units are the half of the half width (200) of the widget, 50 units the half of its half height (100)
    const FVector2D Offset = SizedClient.GetZoomController().WidgetToOffset( FVector2D( 100., 50. ) );

    TestEqual( TEXT( "100 units to the right in a widget 400 units wide are an offset of -0.5" ), Offset.X, -0.5 );
    TestEqual( TEXT( "50 units to the bottom in a widget 200 units high are an offset of 0.5" ), Offset.Y, 0.5 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportZoomOffsetToWidgetTest, "Odyssey.Epos.SequenceEditor.ViewportZoom.OffsetToWidgetCountsInUnitsOfTheWidgetWithTheAbscissaInverted", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportZoomOffsetToWidgetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometrySizedClient SizedClient;

    const FVector2D WidgetPosition = SizedClient.GetZoomController().OffsetToWidget( FVector2D( 0.5, 0.5 ) );

    TestEqual( TEXT( "An offset of 0.5 in a widget 400 units wide is 100 units to the left" ), WidgetPosition.X, -100. );
    TestEqual( TEXT( "An offset of 0.5 in a widget 200 units high is 50 units to the bottom" ), WidgetPosition.Y, 50. );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportZoomTransformMovesByThePanTest, "Odyssey.Epos.SequenceEditor.ViewportZoom.TransformMovesAPointByThePan", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportZoomTransformMovesByThePanTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometrySizedClient SizedClient;
    FStoryboardViewportZoomController& ZoomController = SizedClient.GetZoomController();

    ZoomController.SetPan( FVector2D( 0.5, -0.5 ) );

    // Half of a half widget on each axis: 100 units to the left, 50 units to the top
    const FVector2D TransformedPoint = ZoomController.GetTransform().TransformPoint( FVector2D( 0., 0. ) );

    TestEqual( TEXT( "The abscissa of the origin moved by a pan of 0.5 in a widget 400 units wide is -100" ), TransformedPoint.X, -100. );
    TestEqual( TEXT( "The ordinate of the origin moved by a pan of -0.5 in a widget 200 units high is -50" ), TransformedPoint.Y, -50. );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportZoomAroundTheCenterScalesThePanTest, "Odyssey.Epos.SequenceEditor.ViewportZoom.ZoomAroundTheCenterScalesThePan", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportZoomAroundTheCenterScalesThePanTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometrySizedClient SizedClient;
    FStoryboardViewportZoomController& ZoomController = SizedClient.GetZoomController();
    ZoomController.SetPan( FVector2D( 0.5, 0.5 ) );

    // No position given: the zoom is made around the center of the widget, so what was panned away from it goes twice as far
    ZoomController.SetZoom( 2.f );

    const FVector2D Pan = ZoomController.GetPan();
    TestEqual( TEXT( "The abscissa of a pan of 0.5 after a zoom from 1 to 2 around the center of the widget is 1" ), Pan.X, 1. );
    TestEqual( TEXT( "The ordinate of a pan of 0.5 after a zoom from 1 to 2 around the center of the widget is 1" ), Pan.Y, 1. );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportZoomAroundAPositionKeepsItInPlaceTest, "Odyssey.Epos.SequenceEditor.ViewportZoom.ZoomAroundAPositionKeepsThePointUnderItInPlace", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportZoomAroundAPositionKeepsItInPlaceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometrySizedClient SizedClient;
    FStoryboardViewportZoomController& ZoomController = SizedClient.GetZoomController();

    // The offset (0.5, 0.5) is the point 100 units to the left of the center of the widget and 50 units below it
    ZoomController.SetZoom( 2.f, FVector2D( 0.5, 0.5 ) );

    // The point (-100, 50) is doubled to (-200, 100) by the zoom: the pan has to bring it back by (100, -50)
    const FVector2D TransformedPoint = ZoomController.GetTransform().TransformPoint( FVector2D( -100., 50. ) );
    TestEqual( TEXT( "The abscissa of the point (-100, 50), around which the view was zoomed 2 times, is still -100" ), TransformedPoint.X, -100. );
    TestEqual( TEXT( "The ordinate of the point (-100, 50), around which the view was zoomed 2 times, is still 50" ), TransformedPoint.Y, 50. );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportZoomRotationTurnsThePanTest, "Odyssey.Epos.SequenceEditor.ViewportZoom.RotationTurnsThePanAroundTheCenter", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportZoomRotationTurnsThePanTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometrySizedClient SizedClient;
    FStoryboardViewportZoomController& ZoomController = SizedClient.GetZoomController();
    // A view moved by (-100, 50) units
    ZoomController.SetPan( FVector2D( 0.5, 0.5 ) );

    ZoomController.SetRotation( 90.f );

    // A quarter turn brings the move (-100, 50) on (-50, -100): a quarter of the half width to the left, the whole half height to the top
    const FVector2D Pan = ZoomController.GetPan();
    TestEqual( TEXT( "The abscissa of a pan of (0.5, 0.5) in a widget of 400 x 200 units turned by 90 degrees is 0.25" ), Pan.X, 0.25 );
    TestEqual( TEXT( "The ordinate of a pan of (0.5, 0.5) in a widget of 400 x 200 units turned by 90 degrees is -1" ), Pan.Y, -1. );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportZoomResetCentersTheViewTest, "Odyssey.Epos.SequenceEditor.ViewportZoom.ResetBringsThePanBackToZero", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportZoomResetCentersTheViewTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometrySizedClient SizedClient;
    FStoryboardViewportZoomController& ZoomController = SizedClient.GetZoomController();
    ZoomController.SetPan( FVector2D( 0.5, 0.5 ) );
    ZoomController.SetZoom( 4.f );
    ZoomController.SetRotation( 45.f );

    ZoomController.Reset();

    const FVector2D Pan = ZoomController.GetPan();
    TestEqual( TEXT( "The abscissa of the pan of a view panned, zoomed and turned, then reset, is 0" ), Pan.X, 0. );
    TestEqual( TEXT( "The ordinate of the pan of a view panned, zoomed and turned, then reset, is 0" ), Pan.Y, 0. );

    return true;
}

//---
// Camera bounds seen through the pan, the zoom and the rotation of the storyboard viewport.
// The widget is 400 x 200 units, its center is (200, 100), the camera bounds are (50, 0) - (350, 200) (FTestViewportGeometrySizedClient).

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorCameraBoundsZoomScalesTheVisibleAreaTest, "Odyssey.Epos.SequenceEditor.CameraBounds.ZoomScalesTheVisibleAreaAroundTheCenterOfTheWidget", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorCameraBoundsZoomScalesTheVisibleAreaTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometrySizedClient SizedClient;

    SizedClient.GetZoomController().SetZoom( 2.f );

    // The corners are 150 units left or right of the center and 100 units above or below it: twice as far once zoomed, 300 and 200 units
    const FStoryboardVisibleArea& VisibleArea = SizedClient.GetVisibleArea();
    TestEqual( TEXT( "The abscissa of the top left corner of the camera bounds zoomed 2 times is 200 - 300 = -100" ), VisibleArea.TopLeft.X, -100. );
    TestEqual( TEXT( "The ordinate of the top left corner of the camera bounds zoomed 2 times is 100 - 200 = -100" ), VisibleArea.TopLeft.Y, -100. );
    TestEqual( TEXT( "The abscissa of the top right corner of the camera bounds zoomed 2 times is 200 + 300 = 500" ), VisibleArea.TopRight.X, 500. );
    TestEqual( TEXT( "The ordinate of the top right corner of the camera bounds zoomed 2 times is 100 - 200 = -100" ), VisibleArea.TopRight.Y, -100. );
    TestEqual( TEXT( "The abscissa of the bottom left corner of the camera bounds zoomed 2 times is 200 - 300 = -100" ), VisibleArea.BottomLeft.X, -100. );
    TestEqual( TEXT( "The ordinate of the bottom left corner of the camera bounds zoomed 2 times is 100 + 200 = 300" ), VisibleArea.BottomLeft.Y, 300. );
    TestEqual( TEXT( "The abscissa of the bottom right corner of the camera bounds zoomed 2 times is 200 + 300 = 500" ), VisibleArea.BottomRight.X, 500. );
    TestEqual( TEXT( "The ordinate of the bottom right corner of the camera bounds zoomed 2 times is 100 + 200 = 300" ), VisibleArea.BottomRight.Y, 300. );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorCameraBoundsPanMovesTheVisibleAreaTest, "Odyssey.Epos.SequenceEditor.CameraBounds.PanMovesTheVisibleArea", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorCameraBoundsPanMovesTheVisibleAreaTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometrySizedClient SizedClient;

    // Half of a half widget on each axis: 100 units to the left, 50 units to the bottom
    SizedClient.GetZoomController().SetPan( FVector2D( 0.5, 0.5 ) );

    const FStoryboardVisibleArea& VisibleArea = SizedClient.GetVisibleArea();
    TestEqual( TEXT( "The abscissa of the top left corner (50, 0) of the camera bounds panned by (0.5, 0.5) is 50 - 100 = -50" ), VisibleArea.TopLeft.X, -50. );
    TestEqual( TEXT( "The ordinate of the top left corner (50, 0) of the camera bounds panned by (0.5, 0.5) is 0 + 50 = 50" ), VisibleArea.TopLeft.Y, 50. );
    TestEqual( TEXT( "The abscissa of the top right corner (350, 0) of the camera bounds panned by (0.5, 0.5) is 350 - 100 = 250" ), VisibleArea.TopRight.X, 250. );
    TestEqual( TEXT( "The ordinate of the top right corner (350, 0) of the camera bounds panned by (0.5, 0.5) is 0 + 50 = 50" ), VisibleArea.TopRight.Y, 50. );
    TestEqual( TEXT( "The abscissa of the bottom left corner (50, 200) of the camera bounds panned by (0.5, 0.5) is 50 - 100 = -50" ), VisibleArea.BottomLeft.X, -50. );
    TestEqual( TEXT( "The ordinate of the bottom left corner (50, 200) of the camera bounds panned by (0.5, 0.5) is 200 + 50 = 250" ), VisibleArea.BottomLeft.Y, 250. );
    TestEqual( TEXT( "The abscissa of the bottom right corner (350, 200) of the camera bounds panned by (0.5, 0.5) is 350 - 100 = 250" ), VisibleArea.BottomRight.X, 250. );
    TestEqual( TEXT( "The ordinate of the bottom right corner (350, 200) of the camera bounds panned by (0.5, 0.5) is 200 + 50 = 250" ), VisibleArea.BottomRight.Y, 250. );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorCameraBoundsRotationTurnsTheVisibleAreaTest, "Odyssey.Epos.SequenceEditor.CameraBounds.RotationTurnsTheVisibleAreaAroundTheCenterOfTheWidget", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorCameraBoundsRotationTurnsTheVisibleAreaTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometrySizedClient SizedClient;

    SizedClient.GetZoomController().SetRotation( 90.f );

    // From the center (200, 100), a quarter turn brings (x, y) on (-y, x):
    // top left (-150, -100) -> (100, -150), top right (150, -100) -> (100, 150), bottom left (-150, 100) -> (-100, -150), bottom right (150, 100) -> (-100, 150)
    const FStoryboardVisibleArea& VisibleArea = SizedClient.GetVisibleArea();
    TestEqual( TEXT( "The abscissa of the top left corner of the camera bounds turned by 90 degrees is 200 + 100 = 300" ), VisibleArea.TopLeft.X, 300. );
    TestEqual( TEXT( "The ordinate of the top left corner of the camera bounds turned by 90 degrees is 100 - 150 = -50" ), VisibleArea.TopLeft.Y, -50. );
    TestEqual( TEXT( "The abscissa of the top right corner of the camera bounds turned by 90 degrees is 200 + 100 = 300" ), VisibleArea.TopRight.X, 300. );
    TestEqual( TEXT( "The ordinate of the top right corner of the camera bounds turned by 90 degrees is 100 + 150 = 250" ), VisibleArea.TopRight.Y, 250. );
    TestEqual( TEXT( "The abscissa of the bottom left corner of the camera bounds turned by 90 degrees is 200 - 100 = 100" ), VisibleArea.BottomLeft.X, 100. );
    TestEqual( TEXT( "The ordinate of the bottom left corner of the camera bounds turned by 90 degrees is 100 - 150 = -50" ), VisibleArea.BottomLeft.Y, -50. );
    TestEqual( TEXT( "The abscissa of the bottom right corner of the camera bounds turned by 90 degrees is 200 - 100 = 100" ), VisibleArea.BottomRight.X, 100. );
    TestEqual( TEXT( "The ordinate of the bottom right corner of the camera bounds turned by 90 degrees is 100 + 150 = 250" ), VisibleArea.BottomRight.Y, 250. );

    return true;
}

//---
// Transport range of the storyboard viewport: time snapped to the marked frames.
// The time is set by the private SetTime of the widget, the function its mouse handlers call, so the Sequencer is not put in the scrubbing state.
// The shot has a marked frame on the frame 19 (tick 19000). On the widget of 200 units showing 1 s, one frame is 8.33 units:
// the mouse positions are chosen far from the limit under which a marked frame attracts the time.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorTransportRangeSnapsToANearMarkedFrameTest, "Odyssey.Epos.SequenceEditor.TransportRange.TimeSnapsToAMarkedFrameNearTheMouse", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorTransportRangeSnapsToANearMarkedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportGeometryTransportRange TransportRange;
    TransportRange.Shot->GetMovieScene()->AddMarkedFrame( FMovieSceneMarkedFrame( FFrameNumber( 19000 ) ) );
    // After the fixture, which resets the settings of its Sequencer; nothing is saved
    if( !FTestSpawningSequencer::SetSetting( TEXT( "bSnapPlayTimeToMarkers" ), TEXT( "true" ) ) )
    {
        AddError( TEXT( "The setting bSnapPlayTimeToMarkers of the Sequencer could not be set" ) );
        return true;
    }
    // The snapping to the markers is only searched while the snapping itself is enabled
    if( !FTestSpawningSequencer::SetSetting( TEXT( "bIsSnapEnabled" ), TEXT( "true" ) ) )
    {
        AddError( TEXT( "The setting bIsSnapEnabled of the Sequencer could not be set" ) );
        return true;
    }

    // 150 on the screen is the quarter of the widget: the frame 18, one frame (8.33 units) before the marked frame
    SStoryboardTransportRange::FTest::SetTime( TransportRange.Widget.Get(), FTestViewportGeometryTransportRange::GetGeometry(), FTestViewportGeometryTransportRange::MakeMouseEvent( 150. ) );

    TestEqual( TEXT( "A time set on the frame 18 of a shot whose frame 19 is marked, with the snapping to the markers on, is the tick 19000" ), TransportRange.GetTime().GetFrame().Value, 19000 );

    FTestSpawningSequencer::SetSetting( TEXT( "bSnapPlayTimeToMarkers" ), TEXT( "false" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorTransportRangeKeepsTheTimeFarFromAMarkedFrameTest, "Odyssey.Epos.SequenceEditor.TransportRange.TimeDoesNotSnapToAMarkedFrameFarFromTheMouse", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorTransportRangeKeepsTheTimeFarFromAMarkedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportGeometryTransportRange TransportRange;
    TransportRange.Shot->GetMovieScene()->AddMarkedFrame( FMovieSceneMarkedFrame( FFrameNumber( 19000 ) ) );
    // After the fixture, which resets the settings of its Sequencer; nothing is saved
    if( !FTestSpawningSequencer::SetSetting( TEXT( "bSnapPlayTimeToMarkers" ), TEXT( "true" ) ) )
    {
        AddError( TEXT( "The setting bSnapPlayTimeToMarkers of the Sequencer could not be set" ) );
        return true;
    }
    // The snapping to the markers is only searched while the snapping itself is enabled
    if( !FTestSpawningSequencer::SetSetting( TEXT( "bIsSnapEnabled" ), TEXT( "true" ) ) )
    {
        AddError( TEXT( "The setting bIsSnapEnabled of the Sequencer could not be set" ) );
        return true;
    }

    // 125 on the screen is the eighth of the widget: 0.5 s + 1 s / 8 = 0.625 s, the frame 15, four frames (33.33 units) before the marked frame
    SStoryboardTransportRange::FTest::SetTime( TransportRange.Widget.Get(), FTestViewportGeometryTransportRange::GetGeometry(), FTestViewportGeometryTransportRange::MakeMouseEvent( 125. ) );

    TestEqual( TEXT( "A time set on the frame 15 of a shot whose frame 19 is marked, with the snapping to the markers on, stays the tick 15000" ), TransportRange.GetTime().GetFrame().Value, 15000 );

    FTestSpawningSequencer::SetSetting( TEXT( "bSnapPlayTimeToMarkers" ), TEXT( "false" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorTransportRangeKeepsTheTimeWhenSnappingIsOffTest, "Odyssey.Epos.SequenceEditor.TransportRange.TimeDoesNotSnapToAMarkedFrameWhenTheSnappingToTheMarkersIsOff", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorTransportRangeKeepsTheTimeWhenSnappingIsOffTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The snapping to the markers is off in the settings the fixture gives to its Sequencer (default of the engine)
    FTestViewportGeometryTransportRange TransportRange;
    TransportRange.Shot->GetMovieScene()->AddMarkedFrame( FMovieSceneMarkedFrame( FFrameNumber( 19000 ) ) );

    // 150 on the screen is the quarter of the widget: the frame 18, one frame (8.33 units) before the marked frame
    SStoryboardTransportRange::FTest::SetTime( TransportRange.Widget.Get(), FTestViewportGeometryTransportRange::GetGeometry(), FTestViewportGeometryTransportRange::MakeMouseEvent( 150. ) );

    TestEqual( TEXT( "A time set on the frame 18 of a shot whose frame 19 is marked, with the snapping to the markers off, stays the tick 18000" ), TransportRange.GetTime().GetFrame().Value, 18000 );

    return true;
}

//---
// Rows of the notes widgets of the storyboard viewport.
// The note says "Fade to black" in orange, with a font of size 37, over a half transparent blue shadow shifted by (3, 4) (FTestViewportGeometryNote).

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNotesInViewportRowTextTest, "Odyssey.Epos.SequenceEditor.NotesInViewport.RowShowsTheTextOfTheNote", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNotesInViewportRowTextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometryNoteInViewport NoteRow;
    if( !NoteRow.TextBlock.IsValid() )
    {
        AddError( TEXT( "The row made for the note by the notes widget of the viewport holds no text block" ) );
        return true;
    }

    TestEqual( TEXT( "The text of the row made for a note saying \"Fade to black\"" ), NoteRow.TextBlock->GetText().ToString(), FString( TEXT( "Fade to black" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNotesInViewportRowFontTest, "Odyssey.Epos.SequenceEditor.NotesInViewport.RowUsesTheFontOfTheNote", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNotesInViewportRowFontTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometryNoteInViewport NoteRow;
    if( !NoteRow.TextBlock.IsValid() )
    {
        AddError( TEXT( "The row made for the note by the notes widget of the viewport holds no text block" ) );
        return true;
    }

    TestEqual( TEXT( "The size of the font of the row made for a note whose font has the size 37" ), NoteRow.TextBlock->GetFont().Size, 37.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNotesInViewportRowColorTest, "Odyssey.Epos.SequenceEditor.NotesInViewport.RowUsesTheColorOfTheNote", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNotesInViewportRowColorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometryNoteInViewport NoteRow;
    if( !NoteRow.TextBlock.IsValid() )
    {
        AddError( TEXT( "The row made for the note by the notes widget of the viewport holds no text block" ) );
        return true;
    }

    TestEqual( TEXT( "The color of the text of the row made for an orange note is orange (1, 0.5, 0, 1)" ), NoteRow.TextBlock->GetColorAndOpacity().GetSpecifiedColor(), FLinearColor( 1.f, 0.5f, 0.f, 1.f ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNotesInViewportRowShadowTest, "Odyssey.Epos.SequenceEditor.NotesInViewport.RowUsesTheShadowOfTheNote", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNotesInViewportRowShadowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometryNoteInViewport NoteRow;
    if( !NoteRow.TextBlock.IsValid() )
    {
        AddError( TEXT( "The row made for the note by the notes widget of the viewport holds no text block" ) );
        return true;
    }

    const FVector2f ShadowOffset = NoteRow.TextBlock->GetShadowOffset();
    TestEqual( TEXT( "The color of the shadow of the row made for a note whose shadow is a half transparent blue (0, 0, 1, 0.5)" ), NoteRow.TextBlock->GetShadowColorAndOpacity(), FLinearColor( 0.f, 0.f, 1.f, 0.5f ) );
    TestEqual( TEXT( "The abscissa of the shadow offset of the row made for a note whose shadow is shifted by (3, 4)" ), ShadowOffset.X, 3.f );
    TestEqual( TEXT( "The ordinate of the shadow offset of the row made for a note whose shadow is shifted by (3, 4)" ), ShadowOffset.Y, 4.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNotesAsOverlayRowTextTest, "Odyssey.Epos.SequenceEditor.NotesAsOverlay.RowShowsTheTextOfTheNote", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNotesAsOverlayRowTextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometryNoteAsOverlay NoteRow;
    if( !NoteRow.TextBlock.IsValid() )
    {
        AddError( TEXT( "The row made for the note by the notes widget laid over the viewport holds no text block" ) );
        return true;
    }

    TestEqual( TEXT( "The text of the overlay row made for a note saying \"Fade to black\"" ), NoteRow.TextBlock->GetText().ToString(), FString( TEXT( "Fade to black" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNotesAsOverlayRowFontTest, "Odyssey.Epos.SequenceEditor.NotesAsOverlay.RowUsesTheFontOfTheNote", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNotesAsOverlayRowFontTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometryNoteAsOverlay NoteRow;
    if( !NoteRow.TextBlock.IsValid() )
    {
        AddError( TEXT( "The row made for the note by the notes widget laid over the viewport holds no text block" ) );
        return true;
    }

    // The font of the note wins over the one of the text style given to the overlay row
    TestEqual( TEXT( "The size of the font of the overlay row made for a note whose font has the size 37" ), NoteRow.TextBlock->GetFont().Size, 37.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNotesAsOverlayRowColorTest, "Odyssey.Epos.SequenceEditor.NotesAsOverlay.RowUsesTheColorOfTheNote", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNotesAsOverlayRowColorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometryNoteAsOverlay NoteRow;
    if( !NoteRow.TextBlock.IsValid() )
    {
        AddError( TEXT( "The row made for the note by the notes widget laid over the viewport holds no text block" ) );
        return true;
    }

    // The color of the note wins over the one of the text style given to the overlay row
    TestEqual( TEXT( "The color of the text of the overlay row made for an orange note is orange (1, 0.5, 0, 1)" ), NoteRow.TextBlock->GetColorAndOpacity().GetSpecifiedColor(), FLinearColor( 1.f, 0.5f, 0.f, 1.f ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNotesAsOverlayRowShadowTest, "Odyssey.Epos.SequenceEditor.NotesAsOverlay.RowUsesTheShadowOfTheNote", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNotesAsOverlayRowShadowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FTestViewportGeometryNoteAsOverlay NoteRow;
    if( !NoteRow.TextBlock.IsValid() )
    {
        AddError( TEXT( "The row made for the note by the notes widget laid over the viewport holds no text block" ) );
        return true;
    }

    // The shadow of the note wins over the one of the text style given to the overlay row
    const FVector2f ShadowOffset = NoteRow.TextBlock->GetShadowOffset();
    TestEqual( TEXT( "The color of the shadow of the overlay row made for a note whose shadow is a half transparent blue (0, 0, 1, 0.5)" ), NoteRow.TextBlock->GetShadowColorAndOpacity(), FLinearColor( 0.f, 0.f, 1.f, 0.5f ) );
    TestEqual( TEXT( "The abscissa of the shadow offset of the overlay row made for a note whose shadow is shifted by (3, 4)" ), ShadowOffset.X, 3.f );
    TestEqual( TEXT( "The ordinate of the shadow offset of the overlay row made for a note whose shadow is shifted by (3, 4)" ), ShadowOffset.Y, 4.f );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
