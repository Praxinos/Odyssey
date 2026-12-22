// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "CoreMinimal.h"
#include "Containers/Array.h"
#include "Containers/Map.h"
#include "Containers/UnrealString.h"
#include "IFilmOverlay.h"
#include "Input/HittestGrid.h"
#include "Internationalization/Text.h"
#include "Layout/Geometry.h"
#include "Layout/SlateRect.h"
#include "Math/Color.h"
#include "Math/Vector2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/Optional.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateLayoutTransform.h"
#include "Styling/SlateBrush.h"
#include "Styling/WidgetStyle.h"
#include "Templates/SharedPointer.h"
#include "Types/PaintArgs.h"
#include "Types/SlateVector2.h"
#include "UObject/NameTypes.h"
#include "UObject/Object.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

#include "FilmOverlayToolkit2.h"
#include "StoryboardViewport/FilmOverlays.h"
#include "Styles/EposSequenceEditorStyle.h"
#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"
#include "Tests/Access/EposSequenceEditorTestAccess_FilmOverlayOptions.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-132: the menu of the composition overlays built with one or two primary overlays registered;
// - EPOS-BUG-133: the primary overlay of the options widget read after the picked overlay was unregistered;
// - EPOS-BUG-134: a safe frame size or a letterbox ratio term outside the limits of their widgets, a letterbox ratio with a zero height;
// - no id yet (FilmOverlays.cpp:330, to add to the document): the last point of the safe frame outline, one pixel beyond the first corner
//   instead of on it.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Film overlay of the tests: paints one line, from the top left corner to the bottom right corner of the given geometry, with its tint.
 */
struct FTestFilmOverlaysLineOverlay : IFilmOverlay
{
    virtual FText
    GetDisplayName() const override
    {
        return FText::FromString( TEXT( "Film overlay of the tests" ) );
    }

    virtual const FSlateBrush*
    GetThumbnail() const override
    {
        return nullptr;
    }

    virtual void
    Paint( const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId ) const override
    {
        TArray<FVector2f> Points;
        Points.Add( FVector2f::ZeroVector );
        Points.Add( FVector2f( AllottedGeometry.GetLocalSize() ) );

        FSlateDrawElement::MakeLines( OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), MoveTemp( Points ), ESlateDrawEffect::None, Tint );
    }
};

/**
 * Isolates a test from the film overlays registered in the editor, and gives them back on destruction.
 *
 * On creation: keeps the overlays registered in UFilmOverlayToolkit2 (primary and toggleable), the tint and the enabled state of each one,
 * the size of the default safe frames and the ratio of the default letterbox; then disables every toggleable overlay, so that a paint of
 * SFilmOverlay only shows what the test enables.
 * On destruction: registers again the kept overlay of each name the test replaced, unregisters the names the test added (the default overlays
 * included, when the test is the first to register them), and restores the kept tints, enabled states, sizes and ratio.
 *
 * How to use it: declare it first in the test, then register test overlays under names of the test, or call SFilmOverlayOptions::RegisterDefaultOverlays().
 *
 * Limits: a test must not unregister a name which was registered before it (the place of the name in the menus would change, and the default
 * frames would be lost for the scripts): it replaces the overlay of the name instead. The default overlays keep the sizes, ratio and tints they
 * have in the editor: a test sets the values it needs.
 */
struct FTestFilmOverlaysRegistry
{
    FTestFilmOverlaysRegistry()
        : PrimaryOverlays( UFilmOverlayToolkit2::GetPrimaryFilmOverlays() )
        , ToggleableOverlays( UFilmOverlayToolkit2::GetToggleableFilmOverlays() )
        , LetterboxAspectRatio( UE::EposSequenceEditor::FilmOverlays::GetLetterboxAspectRatio() )
    {
        KeepStates( PrimaryOverlays );
        KeepStates( ToggleableOverlays );

        for( const TPair<FName, TSharedPtr<IFilmOverlay>>& Pair : ToggleableOverlays )
        {
            const TOptional<int32> SafeFrameSize = UE::EposSequenceEditor::FilmOverlays::GetSafeFrameSize( Pair.Key );
            if( SafeFrameSize.IsSet() )
            {
                SafeFrameSizes.Add( Pair.Key, SafeFrameSize.GetValue() );
            }

            if( Pair.Value.IsValid() )
            {
                Pair.Value->SetEnabled( false );
            }
        }
    }

    ~FTestFilmOverlaysRegistry()
    {
        RestoreRegistry( /* bPrimary */ true, PrimaryOverlays );
        RestoreRegistry( /* bPrimary */ false, ToggleableOverlays );

        for( const FState& State : States )
        {
            State.Overlay->SetTint( State.Tint );
            State.Overlay->SetEnabled( State.bEnabled );
        }

        for( const TPair<FName, int32>& SafeFrameSize : SafeFrameSizes )
        {
            UE::EposSequenceEditor::FilmOverlays::SetSafeFrameSize( SafeFrameSize.Key, SafeFrameSize.Value );
        }

        if( LetterboxAspectRatio.IsSet() )
        {
            const FVector2D& Ratio = LetterboxAspectRatio.GetValue();
            UE::EposSequenceEditor::FilmOverlays::SetLetterboxAspectRatio( static_cast<float>( Ratio.X ), static_cast<float>( Ratio.Y ) );
        }
    }

    FTestFilmOverlaysRegistry( const FTestFilmOverlaysRegistry& ) = delete;
    FTestFilmOverlaysRegistry& operator=( const FTestFilmOverlaysRegistry& ) = delete;

private:
    /** The tint and the enabled state of an overlay when the fixture was created. */
    struct FState
    {
        /** The overlay, kept alive until the fixture is destroyed. */
        TSharedPtr<IFilmOverlay> Overlay;

        /** Its tint. */
        FLinearColor Tint;

        /** Whether it was enabled. */
        bool bEnabled;
    };

    /** The primary (bPrimary) or toggleable overlays registered now. */
    static const TMap<FName, TSharedPtr<IFilmOverlay>>&
    GetRegistry( bool bPrimary )
    {
        return bPrimary ? UFilmOverlayToolkit2::GetPrimaryFilmOverlays() : UFilmOverlayToolkit2::GetToggleableFilmOverlays();
    }

    /** Keep the tint and the enabled state of each overlay of the given registry. */
    void
    KeepStates( const TMap<FName, TSharedPtr<IFilmOverlay>>& Overlays )
    {
        for( const TPair<FName, TSharedPtr<IFilmOverlay>>& Pair : Overlays )
        {
            if( Pair.Value.IsValid() )
            {
                States.Add( FState{ Pair.Value, Pair.Value->GetTint(), Pair.Value->IsEnabled() } );
            }
        }
    }

    /** Give back to a registry (primary or toggleable) the overlays it had, and withdraw the names it did not have. */
    void
    RestoreRegistry( bool bPrimary, const TMap<FName, TSharedPtr<IFilmOverlay>>& PreviousOverlays )
    {
        const TMap<FName, TSharedPtr<IFilmOverlay>>& Registry = GetRegistry( bPrimary );

        for( const TPair<FName, TSharedPtr<IFilmOverlay>>& Pair : PreviousOverlays )
        {
            const TSharedPtr<IFilmOverlay>* CurrentOverlay = Registry.Find( Pair.Key );
            if( CurrentOverlay && *CurrentOverlay == Pair.Value )
            {
                continue;
            }

            // Registering a name which is still there replaces its overlay and keeps its place
            if( bPrimary )
            {
                UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( Pair.Key, Pair.Value );
            }
            else
            {
                UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( Pair.Key, Pair.Value );
            }
        }

        TArray<FName> NewNames;
        for( const TPair<FName, TSharedPtr<IFilmOverlay>>& Pair : Registry )
        {
            if( !PreviousOverlays.Contains( Pair.Key ) )
            {
                NewNames.Add( Pair.Key );
            }
        }

        for( const FName& NewName : NewNames )
        {
            if( bPrimary )
            {
                UFilmOverlayToolkit2::UnregisterPrimaryFilmOverlay( NewName );
            }
            else
            {
                UFilmOverlayToolkit2::UnregisterToggleableFilmOverlay( NewName );
            }
        }
    }

    /** The primary overlays registered when the fixture was created. */
    TMap<FName, TSharedPtr<IFilmOverlay>> PrimaryOverlays;

    /** The toggleable overlays registered when the fixture was created. */
    TMap<FName, TSharedPtr<IFilmOverlay>> ToggleableOverlays;

    /** The tint and the enabled state of each of these overlays. */
    TArray<FState> States;

    /** The size of each default safe frame reachable when the fixture was created, by name. */
    TMap<FName, int32> SafeFrameSizes;

    /** The ratio of the default letterbox, unset if it was not reachable when the fixture was created. */
    TOptional<FVector2D> LetterboxAspectRatio;
};

/**
 * Give the lines painted into a list of draw elements.
 *
 * @param DrawElements  The list given to a paint.
 * @return              The line elements of the list, in the order of their creation.
 */
static const FSlateDrawElementArray<FSlateLineElement>&
GetFilmOverlaysTestLines( const FSlateWindowElementList& DrawElements )
{
    return DrawElements.GetUncachedDrawElements().Get<static_cast<uint8>( EElementType::ET_Line )>();
}

/**
 * Give the boxes painted into a list of draw elements.
 *
 * @param DrawElements  The list given to a paint.
 * @return              The box elements of the list, in the order of their creation.
 */
static const FSlateDrawElementArray<FSlateBoxElement>&
GetFilmOverlaysTestBoxes( const FSlateWindowElementList& DrawElements )
{
    return DrawElements.GetUncachedDrawElements().Get<static_cast<uint8>( EElementType::ET_Box )>();
}

/**
 * Write the points of a painted line, to compare them with the expected ones in one assertion.
 *
 * @param Line  The painted line.
 * @return      The points in their order, each one as "(x,y)": "(100,0)(100,150)".
 */
static FString
DescribeFilmOverlaysTestLine( const FSlateLineElement& Line )
{
    FString Description;
    for( const FVector2f& Point : Line.GetPoints() )
    {
        Description += FString::Printf( TEXT( "(%g,%g)" ), Point.X, Point.Y );
    }

    return Description;
}

/**
 * Write the first points of a painted line, to compare them with the expected ones in one assertion.
 *
 * @param Line        The painted line.
 * @param PointCount  The number of points to write, from the first one; the line must have at least as many points.
 * @return            The points in their order, each one as "(x,y)": "(100,0)(100,150)".
 */
static FString
DescribeFilmOverlaysTestLineStart( const FSlateLineElement& Line, int32 PointCount )
{
    const TArray<FVector2f>& Points = Line.GetPoints();

    FString Description;
    for( int32 PointIndex = 0; PointIndex < PointCount; ++PointIndex )
    {
        Description += FString::Printf( TEXT( "(%g,%g)" ), Points[PointIndex].X, Points[PointIndex].Y );
    }

    return Description;
}

/**
 * Write the place of a painted box, to compare it with the expected one in one assertion.
 *
 * @param Box  The painted box.
 * @return     The position of the box then its size: "(0,225) 300x75".
 */
static FString
DescribeFilmOverlaysTestBox( const FSlateBoxElement& Box )
{
    const FVector2f Position = UE::Slate::CastToVector2f( Box.GetPosition() );
    const FVector2f Size = UE::Slate::CastToVector2f( Box.GetLocalSize() );

    return FString::Printf( TEXT( "(%g,%g) %gx%g" ), Position.X, Position.Y, Size.X, Size.Y );
}

/**
 * Paint an overlay alone, on a viewport of the given size placed at the origin, without scale.
 *
 * @param Overlay          The overlay to paint.
 * @param Size             The size of the viewport.
 * @param OutDrawElements  The list receiving what the overlay paints.
 */
static void
PaintFilmOverlaysTestOverlay( const IFilmOverlay& Overlay, const FVector2f& Size, FSlateWindowElementList& OutDrawElements )
{
    const FGeometry Geometry = FGeometry::MakeRoot( Size, FSlateLayoutTransform() );
    Overlay.Paint( Geometry, FSlateRect( 0.f, 0.f, Size.X, Size.Y ), OutDrawElements, 0 );
}

/**
 * Paint the overlay widget of a viewport of 300 x 150 placed at the origin, without scale.
 *
 * @param Widget           The widget to paint.
 * @param LayerId          The layer given to the paint.
 * @param OutDrawElements  The list receiving what the widget paints.
 * @return                 The layer returned by the paint.
 */
static int32
PaintFilmOverlaysTestWidget( const SFilmOverlay& Widget, int32 LayerId, FSlateWindowElementList& OutDrawElements )
{
    FHittestGrid HittestGrid;
    const FPaintArgs PaintArgs( nullptr, HittestGrid, FVector2f::ZeroVector, 0., 0.f );
    const FGeometry Geometry = FGeometry::MakeRoot( FVector2f( 300.f, 150.f ), FSlateLayoutTransform() );

    return Widget.OnPaint( PaintArgs, Geometry, FSlateRect( 0.f, 0.f, 300.f, 150.f ), OutDrawElements, LayerId, FWidgetStyle(), true );
}

/**
 * Film overlay of the tests with a thumbnail of its own, to tell it from the thumbnails of the style.
 */
struct FTestFilmOverlaysThumbnailOverlay : FTestFilmOverlaysLineOverlay
{
    virtual const FSlateBrush*
    GetThumbnail() const override
    {
        return &Thumbnail;
    }

    /** The brush given as thumbnail. */
    FSlateBrush Thumbnail;
};

/**
 * Gives back on destruction the default frames known by the scripts (the file-statics DefaultSafeFrames and DefaultLetterBox of FilmOverlays.cpp).
 *
 * How to use it: declare it after FTestFilmOverlaysRegistry, so that it is destroyed first: the registry fixture restores the sizes and the
 * ratio of the frames of the editor through the scripts, which must already know these frames again.
 */
struct FTestFilmOverlaysDefaultFrames
{
    FTestFilmOverlaysDefaultFrames()
        : SafeFrames( GetDefaultSafeFrames() )
        , LetterBox( GetDefaultLetterBox() )
    {
    }

    ~FTestFilmOverlaysDefaultFrames()
    {
        GetDefaultSafeFrames() = SafeFrames;
        GetDefaultLetterBox() = LetterBox;
    }

    FTestFilmOverlaysDefaultFrames( const FTestFilmOverlaysDefaultFrames& ) = delete;
    FTestFilmOverlaysDefaultFrames& operator=( const FTestFilmOverlaysDefaultFrames& ) = delete;

private:
    /** The default safe frames known by the scripts when the fixture was created, by name. */
    TMap<FName, TWeakPtr<FFilmOverlay_SafeFrame>> SafeFrames;

    /** The default letterbox known by the scripts when the fixture was created. */
    TWeakPtr<FFilmOverlay_LetterBox> LetterBox;
};

/**
 * Make RegisterDefaultOverlays create the default safe frames and the default letterbox again, whatever the editor registered before.
 *
 * Each of their names is first given an empty overlay (the name keeps its place in the registry), which RegisterDefaultOverlays then
 * replaces by a new default frame. To call with FTestFilmOverlaysRegistry and FTestFilmOverlaysDefaultFrames alive, which give the
 * frames of the editor back.
 */
static void
RecreateFilmOverlaysTestDefaultFrames()
{
    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( FName( TEXT( "ActionSafe" ) ), nullptr );
    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( FName( TEXT( "TitleSafe" ) ), nullptr );
    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( FName( TEXT( "CustomSafe" ) ), nullptr );
    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( UE::EposSequenceEditor::FilmOverlays::LetterBoxName, nullptr );

    SFilmOverlayOptions::RegisterDefaultOverlays();
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysDefaultPrimaryOverlaysAreRegisteredTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.DefaultPrimaryOverlaysAreRegistered", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysDefaultPrimaryOverlaysAreRegisteredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;

    SFilmOverlayOptions::RegisterDefaultOverlays();

    const TMap<FName, TSharedPtr<IFilmOverlay>>& PrimaryOverlays = UFilmOverlayToolkit2::GetPrimaryFilmOverlays();

    TestTrue( TEXT( "The overlay which paints nothing is registered without name" ), PrimaryOverlays.FindRef( NAME_None ).IsValid() );
    TestTrue( TEXT( "The 3x3 grid is registered as 'Grid3x3'" ), PrimaryOverlays.FindRef( FName( TEXT( "Grid3x3" ) ) ).IsValid() );
    TestTrue( TEXT( "The 2x2 grid is registered as 'Grid2x2'" ), PrimaryOverlays.FindRef( FName( TEXT( "Grid2x2" ) ) ).IsValid() );
    TestTrue( TEXT( "The crosshair is registered as 'Crosshair'" ), PrimaryOverlays.FindRef( FName( TEXT( "Crosshair" ) ) ).IsValid() );
    TestTrue( TEXT( "The rabatment is registered as 'Rabatment'" ), PrimaryOverlays.FindRef( FName( TEXT( "Rabatment" ) ) ).IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysDefaultFramesAreReachedByScriptsTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.DefaultFramesAreReachedByScripts", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysDefaultFramesAreReachedByScriptsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;
    namespace FilmOverlays = UE::EposSequenceEditor::FilmOverlays;

    FTestFilmOverlaysRegistry Registry;

    SFilmOverlayOptions::RegisterDefaultOverlays();

    TestTrue( TEXT( "The action safe frame is registered as 'ActionSafe' and gives its size" ), FilmOverlays::GetSafeFrameSize( FName( TEXT( "ActionSafe" ) ) ).IsSet() );
    TestTrue( TEXT( "The title safe frame is registered as 'TitleSafe' and gives its size" ), FilmOverlays::GetSafeFrameSize( FName( TEXT( "TitleSafe" ) ) ).IsSet() );
    TestTrue( TEXT( "The custom safe frame is registered as 'CustomSafe' and gives its size" ), FilmOverlays::GetSafeFrameSize( FName( TEXT( "CustomSafe" ) ) ).IsSet() );
    TestTrue( TEXT( "The letterbox is registered and gives its ratio" ), FilmOverlays::GetLetterboxAspectRatio().IsSet() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysDefaultsKeepARegisteredPrimaryOverlayTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.DefaultsKeepARegisteredPrimaryOverlay", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysDefaultsKeepARegisteredPrimaryOverlayTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;

    const FName GridName( TEXT( "Grid2x2" ) );
    const TSharedRef<FTestFilmOverlaysLineOverlay> OwnOverlay = MakeShared<FTestFilmOverlaysLineOverlay>();
    UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( GridName, OwnOverlay );

    SFilmOverlayOptions::RegisterDefaultOverlays();

    TestTrue( TEXT( "The overlay registered as 'Grid2x2' before the default overlays is not replaced by the default 2x2 grid" ), UFilmOverlayToolkit2::GetPrimaryFilmOverlays().FindRef( GridName ) == OwnOverlay );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysDefaultsKeepARegisteredFrameTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.DefaultsKeepARegisteredFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysDefaultsKeepARegisteredFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;

    const FName FrameName( TEXT( "CustomSafe" ) );
    const TSharedRef<FTestFilmOverlaysLineOverlay> OwnOverlay = MakeShared<FTestFilmOverlaysLineOverlay>();
    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( FrameName, OwnOverlay );

    SFilmOverlayOptions::RegisterDefaultOverlays();

    TestTrue( TEXT( "The overlay registered as 'CustomSafe' before the default overlays is not replaced by the default custom safe frame" ), UFilmOverlayToolkit2::GetToggleableFilmOverlays().FindRef( FrameName ) == OwnOverlay );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysGrid3x3PaintsLinesAtTheThirdsTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.Grid3x3PaintsLinesAtTheThirds", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysGrid3x3PaintsLinesAtTheThirdsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;

    SFilmOverlayOptions::RegisterDefaultOverlays();

    const TSharedPtr<IFilmOverlay> Grid = UFilmOverlayToolkit2::GetPrimaryFilmOverlays().FindRef( FName( TEXT( "Grid3x3" ) ) );
    if( !Grid.IsValid() )
    {
        AddError( TEXT( "The test cannot run: the default 3x3 grid is not registered" ) );
        return true;
    }

    FSlateWindowElementList DrawElements( nullptr );
    PaintFilmOverlaysTestOverlay( *Grid, FVector2f( 300.f, 150.f ), DrawElements );

    const FSlateDrawElementArray<FSlateLineElement>& Lines = GetFilmOverlaysTestLines( DrawElements );
    if( TestEqual( TEXT( "A 3x3 grid paints 4 lines" ), Lines.Num(), 4 ) )
    {
        TestEqual( TEXT( "On a viewport of 300 x 150, the first line is vertical, at the first third of the width" ), DescribeFilmOverlaysTestLine( Lines[0] ), FString( TEXT( "(100,0)(100,150)" ) ) );
        TestEqual( TEXT( "On a viewport of 300 x 150, the second line is vertical, at the second third of the width" ), DescribeFilmOverlaysTestLine( Lines[1] ), FString( TEXT( "(200,0)(200,150)" ) ) );
        TestEqual( TEXT( "On a viewport of 300 x 150, the third line is horizontal, at the first third of the height" ), DescribeFilmOverlaysTestLine( Lines[2] ), FString( TEXT( "(0,50)(300,50)" ) ) );
        TestEqual( TEXT( "On a viewport of 300 x 150, the fourth line is horizontal, at the second third of the height" ), DescribeFilmOverlaysTestLine( Lines[3] ), FString( TEXT( "(0,100)(300,100)" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysGrid2x2PaintsLinesAtTheHalvesTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.Grid2x2PaintsLinesAtTheHalves", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysGrid2x2PaintsLinesAtTheHalvesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;

    SFilmOverlayOptions::RegisterDefaultOverlays();

    const TSharedPtr<IFilmOverlay> Grid = UFilmOverlayToolkit2::GetPrimaryFilmOverlays().FindRef( FName( TEXT( "Grid2x2" ) ) );
    if( !Grid.IsValid() )
    {
        AddError( TEXT( "The test cannot run: the default 2x2 grid is not registered" ) );
        return true;
    }

    FSlateWindowElementList DrawElements( nullptr );
    PaintFilmOverlaysTestOverlay( *Grid, FVector2f( 300.f, 150.f ), DrawElements );

    const FSlateDrawElementArray<FSlateLineElement>& Lines = GetFilmOverlaysTestLines( DrawElements );
    if( TestEqual( TEXT( "A 2x2 grid paints 2 lines" ), Lines.Num(), 2 ) )
    {
        TestEqual( TEXT( "On a viewport of 300 x 150, the first line is vertical, at the half of the width" ), DescribeFilmOverlaysTestLine( Lines[0] ), FString( TEXT( "(150,0)(150,150)" ) ) );
        TestEqual( TEXT( "On a viewport of 300 x 150, the second line is horizontal, at the half of the height" ), DescribeFilmOverlaysTestLine( Lines[1] ), FString( TEXT( "(0,75)(300,75)" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysCrosshairPaintsFourSegmentsAroundTheCenterTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.CrosshairPaintsFourSegmentsAroundTheCenter", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysCrosshairPaintsFourSegmentsAroundTheCenterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;

    SFilmOverlayOptions::RegisterDefaultOverlays();

    const TSharedPtr<IFilmOverlay> Crosshair = UFilmOverlayToolkit2::GetPrimaryFilmOverlays().FindRef( FName( TEXT( "Crosshair" ) ) );
    if( !Crosshair.IsValid() )
    {
        AddError( TEXT( "The test cannot run: the default crosshair is not registered" ) );
        return true;
    }

    // Center (300, 150); each segment goes from 30 (a tenth of the smallest side, 300) to 7.5 (a quarter of it) away from the center
    FSlateWindowElementList DrawElements( nullptr );
    PaintFilmOverlaysTestOverlay( *Crosshair, FVector2f( 600.f, 300.f ), DrawElements );

    const FSlateDrawElementArray<FSlateLineElement>& Lines = GetFilmOverlaysTestLines( DrawElements );
    if( TestEqual( TEXT( "A crosshair paints 4 segments" ), Lines.Num(), 4 ) )
    {
        TestEqual( TEXT( "On a viewport of 600 x 300, the first segment is above the center" ), DescribeFilmOverlaysTestLine( Lines[0] ), FString( TEXT( "(300,120)(300,142.5)" ) ) );
        TestEqual( TEXT( "On a viewport of 600 x 300, the second segment is below the center" ), DescribeFilmOverlaysTestLine( Lines[1] ), FString( TEXT( "(300,180)(300,157.5)" ) ) );
        TestEqual( TEXT( "On a viewport of 600 x 300, the third segment is at the left of the center" ), DescribeFilmOverlaysTestLine( Lines[2] ), FString( TEXT( "(270,150)(292.5,150)" ) ) );
        TestEqual( TEXT( "On a viewport of 600 x 300, the fourth segment is at the right of the center" ), DescribeFilmOverlaysTestLine( Lines[3] ), FString( TEXT( "(330,150)(307.5,150)" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysRabatmentPaintsTheSquaresOfBothSidesTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.RabatmentPaintsTheSquaresOfBothSides", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysRabatmentPaintsTheSquaresOfBothSidesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;

    SFilmOverlayOptions::RegisterDefaultOverlays();

    const TSharedPtr<IFilmOverlay> Rabatment = UFilmOverlayToolkit2::GetPrimaryFilmOverlays().FindRef( FName( TEXT( "Rabatment" ) ) );
    if( !Rabatment.IsValid() )
    {
        AddError( TEXT( "The test cannot run: the default rabatment is not registered" ) );
        return true;
    }

    FSlateWindowElementList DrawElements( nullptr );
    PaintFilmOverlaysTestOverlay( *Rabatment, FVector2f( 400.f, 300.f ), DrawElements );

    const FSlateDrawElementArray<FSlateLineElement>& Lines = GetFilmOverlaysTestLines( DrawElements );
    if( TestEqual( TEXT( "A rabatment paints 2 lines" ), Lines.Num(), 2 ) )
    {
        TestEqual( TEXT( "On a viewport of 400 x 300, the first line closes the square of side 300 which starts at the left side" ), DescribeFilmOverlaysTestLine( Lines[0] ), FString( TEXT( "(300,0)(300,300)" ) ) );
        TestEqual( TEXT( "On a viewport of 400 x 300, the second line closes the square of side 300 which ends at the right side" ), DescribeFilmOverlaysTestLine( Lines[1] ), FString( TEXT( "(100,0)(100,300)" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysSafeFramePaintsAnOutlineOfItsSizeTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.SafeFramePaintsAnOutlineOfItsSize", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysSafeFramePaintsAnOutlineOfItsSizeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;
    namespace FilmOverlays = UE::EposSequenceEditor::FilmOverlays;

    FTestFilmOverlaysRegistry Registry;

    SFilmOverlayOptions::RegisterDefaultOverlays();

    const FName FrameName( TEXT( "ActionSafe" ) );
    const TSharedPtr<IFilmOverlay> SafeFrame = UFilmOverlayToolkit2::GetToggleableFilmOverlays().FindRef( FrameName );
    if( !SafeFrame.IsValid() || !FilmOverlays::SetSafeFrameSize( FrameName, 80 ) )
    {
        AddError( TEXT( "The test cannot run: the default action safe frame is not registered, or its size cannot be set" ) );
        return true;
    }

    // 80 percent of 300 x 150: a margin of 10 percent on each side, 30 horizontally and 15 vertically
    FSlateWindowElementList DrawElements( nullptr );
    PaintFilmOverlaysTestOverlay( *SafeFrame, FVector2f( 300.f, 150.f ), DrawElements );

    const FSlateDrawElementArray<FSlateLineElement>& Lines = GetFilmOverlaysTestLines( DrawElements );
    if( !TestEqual( TEXT( "A safe frame paints 1 line" ), Lines.Num(), 1 ) )
    {
        return true;
    }

    // Only the 4 corners are compared: the point which closes the outline is not decided (see the top of the file)
    if( TestTrue( TEXT( "The line of a safe frame has at least the 4 points of its corners" ), Lines[0].GetPoints().Num() >= 4 ) )
    {
        TestEqual( TEXT( "On a viewport of 300 x 150, a safe frame of 80 percent goes through its 4 corners, clockwise from the top left one" ), DescribeFilmOverlaysTestLineStart( Lines[0], 4 ), FString( TEXT( "(30,15)(270,15)(270,135)(30,135)" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysLetterboxMasksTopAndBottomOfATallerViewportTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.LetterboxMasksTopAndBottomOfATallerViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysLetterboxMasksTopAndBottomOfATallerViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;
    namespace FilmOverlays = UE::EposSequenceEditor::FilmOverlays;

    FTestFilmOverlaysRegistry Registry;

    SFilmOverlayOptions::RegisterDefaultOverlays();

    const TSharedPtr<IFilmOverlay> Letterbox = UFilmOverlayToolkit2::GetToggleableFilmOverlays().FindRef( FilmOverlays::LetterBoxName );
    if( !Letterbox.IsValid() || !FilmOverlays::SetLetterboxAspectRatio( 2.f, 1.f ) )
    {
        AddError( TEXT( "The test cannot run: the default letterbox is not registered, or its ratio cannot be set" ) );
        return true;
    }

    // A fully transparent mask would not be painted
    Letterbox->SetTint( FLinearColor( 0.f, 0.f, 0.f, 0.5f ) );

    // A picture of ratio 2:1 in 300 x 300 is 300 x 150: 150 pixels of height are left, 75 above and 75 below
    FSlateWindowElementList DrawElements( nullptr );
    PaintFilmOverlaysTestOverlay( *Letterbox, FVector2f( 300.f, 300.f ), DrawElements );

    const FSlateDrawElementArray<FSlateBoxElement>& Boxes = GetFilmOverlaysTestBoxes( DrawElements );
    if( TestEqual( TEXT( "A letterbox paints 2 masks on a viewport taller than its ratio" ), Boxes.Num(), 2 ) )
    {
        TestEqual( TEXT( "On a viewport of 300 x 300, the first mask of a 2:1 letterbox covers the 75 pixels of the top" ), DescribeFilmOverlaysTestBox( Boxes[0] ), FString( TEXT( "(0,0) 300x75" ) ) );
        TestEqual( TEXT( "On a viewport of 300 x 300, the second mask of a 2:1 letterbox covers the 75 pixels of the bottom" ), DescribeFilmOverlaysTestBox( Boxes[1] ), FString( TEXT( "(0,225) 300x75" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysLetterboxMasksLeftAndRightOfAWiderViewportTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.LetterboxMasksLeftAndRightOfAWiderViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysLetterboxMasksLeftAndRightOfAWiderViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;
    namespace FilmOverlays = UE::EposSequenceEditor::FilmOverlays;

    FTestFilmOverlaysRegistry Registry;

    SFilmOverlayOptions::RegisterDefaultOverlays();

    const TSharedPtr<IFilmOverlay> Letterbox = UFilmOverlayToolkit2::GetToggleableFilmOverlays().FindRef( FilmOverlays::LetterBoxName );
    if( !Letterbox.IsValid() || !FilmOverlays::SetLetterboxAspectRatio( 2.f, 1.f ) )
    {
        AddError( TEXT( "The test cannot run: the default letterbox is not registered, or its ratio cannot be set" ) );
        return true;
    }

    // A fully transparent mask would not be painted
    Letterbox->SetTint( FLinearColor( 0.f, 0.f, 0.f, 0.5f ) );

    // A picture of ratio 2:1 in 600 x 200 is 400 x 200: 200 pixels of width are left, 100 at the left and 100 at the right
    FSlateWindowElementList DrawElements( nullptr );
    PaintFilmOverlaysTestOverlay( *Letterbox, FVector2f( 600.f, 200.f ), DrawElements );

    const FSlateDrawElementArray<FSlateBoxElement>& Boxes = GetFilmOverlaysTestBoxes( DrawElements );
    if( TestEqual( TEXT( "A letterbox paints 2 masks on a viewport wider than its ratio" ), Boxes.Num(), 2 ) )
    {
        TestEqual( TEXT( "On a viewport of 600 x 200, the first mask of a 2:1 letterbox covers the 100 pixels of the left" ), DescribeFilmOverlaysTestBox( Boxes[0] ), FString( TEXT( "(0,0) 100x200" ) ) );
        TestEqual( TEXT( "On a viewport of 600 x 200, the second mask of a 2:1 letterbox covers the 100 pixels of the right" ), DescribeFilmOverlaysTestBox( Boxes[1] ), FString( TEXT( "(500,0) 100x200" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysLetterboxMasksNothingOnAViewportOfItsRatioTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.LetterboxMasksNothingOnAViewportOfItsRatio", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysLetterboxMasksNothingOnAViewportOfItsRatioTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;
    namespace FilmOverlays = UE::EposSequenceEditor::FilmOverlays;

    FTestFilmOverlaysRegistry Registry;

    SFilmOverlayOptions::RegisterDefaultOverlays();

    const TSharedPtr<IFilmOverlay> Letterbox = UFilmOverlayToolkit2::GetToggleableFilmOverlays().FindRef( FilmOverlays::LetterBoxName );
    if( !Letterbox.IsValid() || !FilmOverlays::SetLetterboxAspectRatio( 2.f, 1.f ) )
    {
        AddError( TEXT( "The test cannot run: the default letterbox is not registered, or its ratio cannot be set" ) );
        return true;
    }

    // A fully transparent mask would not be painted whatever the viewport
    Letterbox->SetTint( FLinearColor( 0.f, 0.f, 0.f, 0.5f ) );

    FSlateWindowElementList DrawElements( nullptr );
    PaintFilmOverlaysTestOverlay( *Letterbox, FVector2f( 400.f, 200.f ), DrawElements );

    TestEqual( TEXT( "A 2:1 letterbox paints no mask on a viewport of 400 x 200" ), GetFilmOverlaysTestBoxes( DrawElements ).Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysSafeFrameSizeIsSetOnTheNamedFrameTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.SafeFrameSizeIsSetOnTheNamedFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysSafeFrameSizeIsSetOnTheNamedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;
    namespace FilmOverlays = UE::EposSequenceEditor::FilmOverlays;

    FTestFilmOverlaysRegistry Registry;

    SFilmOverlayOptions::RegisterDefaultOverlays();

    const FName ActionSafeName( TEXT( "ActionSafe" ) );
    const FName TitleSafeName( TEXT( "TitleSafe" ) );

    TestTrue( TEXT( "The size of the title safe frame is accepted" ), FilmOverlays::SetSafeFrameSize( TitleSafeName, 60 ) );
    TestTrue( TEXT( "The size of the action safe frame is accepted" ), FilmOverlays::SetSafeFrameSize( ActionSafeName, 70 ) );

    const TOptional<int32> ActionSafeSize = FilmOverlays::GetSafeFrameSize( ActionSafeName );
    if( TestTrue( TEXT( "The action safe frame gives a size" ), ActionSafeSize.IsSet() ) )
    {
        TestEqual( TEXT( "The action safe frame has the size set on it, 70 percent" ), ActionSafeSize.GetValue(), 70 );
    }

    const TOptional<int32> TitleSafeSize = FilmOverlays::GetSafeFrameSize( TitleSafeName );
    if( TestTrue( TEXT( "The title safe frame gives a size" ), TitleSafeSize.IsSet() ) )
    {
        TestEqual( TEXT( "The title safe frame keeps its 60 percent when the size of the action safe frame is set" ), TitleSafeSize.GetValue(), 60 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysSafeFrameSizeIsRefusedForTheLetterboxTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.SafeFrameSizeIsRefusedForTheLetterbox", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysSafeFrameSizeIsRefusedForTheLetterboxTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;
    namespace FilmOverlays = UE::EposSequenceEditor::FilmOverlays;

    FTestFilmOverlaysRegistry Registry;

    SFilmOverlayOptions::RegisterDefaultOverlays();

    const FName LetterboxName = FilmOverlays::LetterBoxName;
    if( !UFilmOverlayToolkit2::GetToggleableFilmOverlays().FindRef( LetterboxName ).IsValid() )
    {
        AddError( TEXT( "The test cannot run: the default letterbox is not registered" ) );
        return true;
    }

    TestFalse( TEXT( "A safe frame size is refused for the letterbox, which is a frame without size" ), FilmOverlays::SetSafeFrameSize( LetterboxName, 70 ) );
    TestFalse( TEXT( "The letterbox gives no safe frame size" ), FilmOverlays::GetSafeFrameSize( LetterboxName ).IsSet() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysReplacedSafeFrameIsNotReachedByScriptsTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.ReplacedSafeFrameIsNotReachedByScripts", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysReplacedSafeFrameIsNotReachedByScriptsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;
    namespace FilmOverlays = UE::EposSequenceEditor::FilmOverlays;

    FTestFilmOverlaysRegistry Registry;

    SFilmOverlayOptions::RegisterDefaultOverlays();

    // The default frame is kept alive: only the registration under its name changes
    const FName FrameName( TEXT( "TitleSafe" ) );
    const TSharedPtr<IFilmOverlay> DefaultFrame = UFilmOverlayToolkit2::GetToggleableFilmOverlays().FindRef( FrameName );
    if( !DefaultFrame.IsValid() || !FilmOverlays::GetSafeFrameSize( FrameName ).IsSet() )
    {
        AddError( TEXT( "The test cannot run: the default title safe frame is not registered, or does not give its size" ) );
        return true;
    }

    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( FrameName, MakeShared<FTestFilmOverlaysLineOverlay>() );

    TestFalse( TEXT( "A safe frame size is refused once another overlay is registered as 'TitleSafe'" ), FilmOverlays::SetSafeFrameSize( FrameName, 70 ) );
    TestFalse( TEXT( "No safe frame size is given once another overlay is registered as 'TitleSafe'" ), FilmOverlays::GetSafeFrameSize( FrameName ).IsSet() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysLetterboxAspectRatioIsSetOnTheLetterboxTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.LetterboxAspectRatioIsSetOnTheLetterbox", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysLetterboxAspectRatioIsSetOnTheLetterboxTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;
    namespace FilmOverlays = UE::EposSequenceEditor::FilmOverlays;

    FTestFilmOverlaysRegistry Registry;

    SFilmOverlayOptions::RegisterDefaultOverlays();

    TestTrue( TEXT( "The ratio of the letterbox is accepted" ), FilmOverlays::SetLetterboxAspectRatio( 2.5f, 1.5f ) );

    const TOptional<FVector2D> Ratio = FilmOverlays::GetLetterboxAspectRatio();
    if( TestTrue( TEXT( "The letterbox gives a ratio" ), Ratio.IsSet() ) )
    {
        TestEqual( TEXT( "The letterbox has the width and height terms set on it, 2.5 and 1.5" ), Ratio.GetValue(), FVector2D( 2.5, 1.5 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysReplacedLetterboxIsNotReachedByScriptsTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.ReplacedLetterboxIsNotReachedByScripts", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysReplacedLetterboxIsNotReachedByScriptsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;
    namespace FilmOverlays = UE::EposSequenceEditor::FilmOverlays;

    FTestFilmOverlaysRegistry Registry;

    SFilmOverlayOptions::RegisterDefaultOverlays();

    // The default letterbox is kept alive: only the registration under its name changes
    const FName LetterboxName = FilmOverlays::LetterBoxName;
    const TSharedPtr<IFilmOverlay> DefaultLetterbox = UFilmOverlayToolkit2::GetToggleableFilmOverlays().FindRef( LetterboxName );
    if( !DefaultLetterbox.IsValid() || !FilmOverlays::GetLetterboxAspectRatio().IsSet() )
    {
        AddError( TEXT( "The test cannot run: the default letterbox is not registered, or does not give its ratio" ) );
        return true;
    }

    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( LetterboxName, MakeShared<FTestFilmOverlaysLineOverlay>() );

    TestFalse( TEXT( "A letterbox ratio is refused once another overlay is registered under the name of the letterbox" ), FilmOverlays::SetLetterboxAspectRatio( 2.5f, 1.5f ) );
    TestFalse( TEXT( "No letterbox ratio is given once another overlay is registered under the name of the letterbox" ), FilmOverlays::GetLetterboxAspectRatio().IsSet() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysPickedPrimaryOverlayIsPaintedTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.PickedPrimaryOverlayIsPainted", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysPickedPrimaryOverlayIsPaintedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;

    const FName PrimaryName( TEXT( "EposFilmOverlaysTestPrimary" ) );
    UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( PrimaryName, MakeShared<FTestFilmOverlaysLineOverlay>() );

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    Widget->SetPrimaryFilmOverlay( PrimaryName );

    FSlateWindowElementList DrawElements( nullptr );
    PaintFilmOverlaysTestWidget( *Widget, 0, DrawElements );

    TestEqual( TEXT( "The viewport paints the line of the primary overlay it picked" ), GetFilmOverlaysTestLines( DrawElements ).Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysPrimaryOverlayNotPickedIsNotPaintedTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.PrimaryOverlayNotPickedIsNotPainted", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysPrimaryOverlayNotPickedIsNotPaintedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;

    // Enabled, as a toggleable overlay must be to get painted: a primary overlay is painted only when picked
    const TSharedRef<FTestFilmOverlaysLineOverlay> Primary = MakeShared<FTestFilmOverlaysLineOverlay>();
    Primary->SetEnabled( true );
    UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( FName( TEXT( "EposFilmOverlaysTestPrimary" ) ), Primary );

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );

    FSlateWindowElementList DrawElements( nullptr );
    PaintFilmOverlaysTestWidget( *Widget, 0, DrawElements );

    TestEqual( TEXT( "The viewport paints no line of a primary overlay it did not pick" ), GetFilmOverlaysTestLines( DrawElements ).Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysUnregisteredPickedOverlayIsNotPaintedTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.UnregisteredPickedOverlayIsNotPainted", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysUnregisteredPickedOverlayIsNotPaintedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;

    const FName PrimaryName( TEXT( "EposFilmOverlaysTestPrimary" ) );
    UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( PrimaryName, MakeShared<FTestFilmOverlaysLineOverlay>() );

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    Widget->SetPrimaryFilmOverlay( PrimaryName );

    UFilmOverlayToolkit2::UnregisterPrimaryFilmOverlay( PrimaryName );

    FSlateWindowElementList DrawElements( nullptr );
    PaintFilmOverlaysTestWidget( *Widget, 0, DrawElements );

    TestEqual( TEXT( "The viewport paints nothing for a picked primary overlay which was unregistered since" ), GetFilmOverlaysTestLines( DrawElements ).Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysOnlyEnabledFramesArePaintedTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.OnlyEnabledFramesArePainted", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysOnlyEnabledFramesArePaintedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;

    const TSharedRef<FTestFilmOverlaysLineOverlay> EnabledFrame = MakeShared<FTestFilmOverlaysLineOverlay>();
    EnabledFrame->SetTint( FLinearColor::Red );
    EnabledFrame->SetEnabled( true );
    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( FName( TEXT( "EposFilmOverlaysTestEnabledFrame" ) ), EnabledFrame );

    const TSharedRef<FTestFilmOverlaysLineOverlay> DisabledFrame = MakeShared<FTestFilmOverlaysLineOverlay>();
    DisabledFrame->SetTint( FLinearColor::Green );
    DisabledFrame->SetEnabled( false );
    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( FName( TEXT( "EposFilmOverlaysTestDisabledFrame" ) ), DisabledFrame );

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );

    FSlateWindowElementList DrawElements( nullptr );
    PaintFilmOverlaysTestWidget( *Widget, 0, DrawElements );

    const FSlateDrawElementArray<FSlateLineElement>& Lines = GetFilmOverlaysTestLines( DrawElements );
    if( TestEqual( TEXT( "The viewport paints 1 line when one of the two toggleable overlays is enabled" ), Lines.Num(), 1 ) )
    {
        TestEqual( TEXT( "The painted line is the red one of the enabled toggleable overlay" ), Lines[0].GetTint(), FLinearColor::Red );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysFramesArePaintedAboveThePrimaryOverlayTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.FramesArePaintedAboveThePrimaryOverlay", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysFramesArePaintedAboveThePrimaryOverlayTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;

    const FName PrimaryName( TEXT( "EposFilmOverlaysTestPrimary" ) );
    UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( PrimaryName, MakeShared<FTestFilmOverlaysLineOverlay>() );

    const TSharedRef<FTestFilmOverlaysLineOverlay> Frame = MakeShared<FTestFilmOverlaysLineOverlay>();
    Frame->SetTint( FLinearColor::Red );
    Frame->SetEnabled( true );
    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( FName( TEXT( "EposFilmOverlaysTestFrame" ) ), Frame );

    // The picked primary overlay takes the tint of the viewport: blue here, to tell its line from the red one of the frame
    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    Widget->SetPrimaryTint( FLinearColor::Blue );
    Widget->SetPrimaryFilmOverlay( PrimaryName );

    FSlateWindowElementList DrawElements( nullptr );
    PaintFilmOverlaysTestWidget( *Widget, 10, DrawElements );

    const FSlateDrawElementArray<FSlateLineElement>& Lines = GetFilmOverlaysTestLines( DrawElements );
    if( TestEqual( TEXT( "The viewport paints the line of the primary overlay and the line of the enabled toggleable overlay" ), Lines.Num(), 2 ) )
    {
        TestEqual( TEXT( "The first painted line is the blue one of the primary overlay" ), Lines[0].GetTint(), FLinearColor::Blue );
        TestEqual( TEXT( "The primary overlay is painted on the layer given to the viewport, 10" ), Lines[0].GetLayer(), 10 );
        TestEqual( TEXT( "The second painted line is the red one of the toggleable overlay" ), Lines[1].GetTint(), FLinearColor::Red );
        TestEqual( TEXT( "The toggleable overlay is painted one layer above the primary overlay, on the layer 11" ), Lines[1].GetLayer(), 11 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysPaintReturnsTheLayerAboveThePaintedOverlaysTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.PaintReturnsTheLayerAboveThePaintedOverlays", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysPaintReturnsTheLayerAboveThePaintedOverlaysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;

    const FName PrimaryName( TEXT( "EposFilmOverlaysTestPrimary" ) );
    UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( PrimaryName, MakeShared<FTestFilmOverlaysLineOverlay>() );

    const TSharedRef<FTestFilmOverlaysLineOverlay> Frame = MakeShared<FTestFilmOverlaysLineOverlay>();
    Frame->SetEnabled( true );
    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( FName( TEXT( "EposFilmOverlaysTestFrame" ) ), Frame );

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    Widget->SetPrimaryFilmOverlay( PrimaryName );

    FSlateWindowElementList DrawElements( nullptr );
    const int32 ReturnedLayer = PaintFilmOverlaysTestWidget( *Widget, 10, DrawElements );

    TestEqual( TEXT( "A viewport painted from the layer 10 with a primary overlay and a toggleable overlay returns the layer 12" ), ReturnedLayer, 12 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysPaintWithoutOverlayReturnsTheGivenLayerTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.PaintWithoutOverlayReturnsTheGivenLayer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysPaintWithoutOverlayReturnsTheGivenLayerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // Every toggleable overlay of the editor is disabled by the fixture, and the new viewport picked no primary overlay
    FTestFilmOverlaysRegistry Registry;

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );

    FSlateWindowElementList DrawElements( nullptr );
    const int32 ReturnedLayer = PaintFilmOverlaysTestWidget( *Widget, 10, DrawElements );

    TestEqual( TEXT( "A viewport painted from the layer 10 without any overlay to paint returns the layer 10" ), ReturnedLayer, 10 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysPickedOverlayTakesTheDefaultTintOfANewViewportTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.PickedOverlayTakesTheDefaultTintOfANewViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysPickedOverlayTakesTheDefaultTintOfANewViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;

    const FName PrimaryName( TEXT( "EposFilmOverlaysTestPrimary" ) );
    const TSharedRef<FTestFilmOverlaysLineOverlay> Primary = MakeShared<FTestFilmOverlaysLineOverlay>();
    Primary->SetTint( FLinearColor::Red );
    UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( PrimaryName, Primary );

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    Widget->SetPrimaryFilmOverlay( PrimaryName );

    TestEqual( TEXT( "A red primary overlay picked by a new viewport takes the default tint of the film overlays" ), Primary->GetTint(), IFilmOverlay::DefaultTint );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysPrimaryTintIsAppliedToThePickedOverlayTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.PrimaryTintIsAppliedToThePickedOverlay", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysPrimaryTintIsAppliedToThePickedOverlayTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;

    const FName PrimaryName( TEXT( "EposFilmOverlaysTestPrimary" ) );
    const TSharedRef<FTestFilmOverlaysLineOverlay> Primary = MakeShared<FTestFilmOverlaysLineOverlay>();
    UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( PrimaryName, Primary );

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    Widget->SetPrimaryFilmOverlay( PrimaryName );

    Widget->SetPrimaryTint( FLinearColor( 0.25f, 0.5f, 0.75f, 1.f ) );

    TestEqual( TEXT( "The primary overlay already picked takes the tint set on the viewport" ), Primary->GetTint(), FLinearColor( 0.25f, 0.5f, 0.75f, 1.f ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysPrimaryTintIsAppliedToTheNextPickedOverlayTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.PrimaryTintIsAppliedToTheNextPickedOverlay", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysPrimaryTintIsAppliedToTheNextPickedOverlayTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;

    const FName FirstName( TEXT( "EposFilmOverlaysTestPrimary" ) );
    UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( FirstName, MakeShared<FTestFilmOverlaysLineOverlay>() );

    const FName SecondName( TEXT( "EposFilmOverlaysTestOtherPrimary" ) );
    const TSharedRef<FTestFilmOverlaysLineOverlay> SecondPrimary = MakeShared<FTestFilmOverlaysLineOverlay>();
    UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( SecondName, SecondPrimary );

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    Widget->SetPrimaryFilmOverlay( FirstName );
    Widget->SetPrimaryTint( FLinearColor( 0.25f, 0.5f, 0.75f, 1.f ) );

    Widget->SetPrimaryFilmOverlay( SecondName );

    TestEqual( TEXT( "Another primary overlay picked afterwards takes the tint set on the viewport" ), SecondPrimary->GetTint(), FLinearColor( 0.25f, 0.5f, 0.75f, 1.f ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysDefaultSafeFramesAreCreatedWithTheirSizesTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.DefaultSafeFramesAreCreatedWithTheirSizes", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysDefaultSafeFramesAreCreatedWithTheirSizesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;
    namespace FilmOverlays = UE::EposSequenceEditor::FilmOverlays;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    RecreateFilmOverlaysTestDefaultFrames();

    const TOptional<int32> ActionSafeSize = FilmOverlays::GetSafeFrameSize( FName( TEXT( "ActionSafe" ) ) );
    if( TestTrue( TEXT( "The new action safe frame gives a size" ), ActionSafeSize.IsSet() ) )
    {
        TestEqual( TEXT( "The action safe frame is created with a size of 95 percent" ), ActionSafeSize.GetValue(), 95 );
    }

    const TOptional<int32> TitleSafeSize = FilmOverlays::GetSafeFrameSize( FName( TEXT( "TitleSafe" ) ) );
    if( TestTrue( TEXT( "The new title safe frame gives a size" ), TitleSafeSize.IsSet() ) )
    {
        TestEqual( TEXT( "The title safe frame is created with a size of 90 percent" ), TitleSafeSize.GetValue(), 90 );
    }

    const TOptional<int32> CustomSafeSize = FilmOverlays::GetSafeFrameSize( FName( TEXT( "CustomSafe" ) ) );
    if( TestTrue( TEXT( "The new custom safe frame gives a size" ), CustomSafeSize.IsSet() ) )
    {
        TestEqual( TEXT( "The custom safe frame is created with a size of 85 percent" ), CustomSafeSize.GetValue(), 85 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysDefaultSafeFramesAreCreatedWithTheirColorsTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.DefaultSafeFramesAreCreatedWithTheirColors", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysDefaultSafeFramesAreCreatedWithTheirColorsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    RecreateFilmOverlaysTestDefaultFrames();

    const TMap<FName, TSharedPtr<IFilmOverlay>>& ToggleableOverlays = UFilmOverlayToolkit2::GetToggleableFilmOverlays();
    const TSharedPtr<IFilmOverlay> ActionSafe = ToggleableOverlays.FindRef( FName( TEXT( "ActionSafe" ) ) );
    const TSharedPtr<IFilmOverlay> TitleSafe = ToggleableOverlays.FindRef( FName( TEXT( "TitleSafe" ) ) );
    const TSharedPtr<IFilmOverlay> CustomSafe = ToggleableOverlays.FindRef( FName( TEXT( "CustomSafe" ) ) );
    if( !ActionSafe.IsValid() || !TitleSafe.IsValid() || !CustomSafe.IsValid() )
    {
        AddError( TEXT( "The test cannot run: the default safe frames are not registered" ) );
        return true;
    }

    TestEqual( TEXT( "The action safe frame is created red" ), ActionSafe->GetTint(), FLinearColor::Red );
    TestEqual( TEXT( "The title safe frame is created yellow" ), TitleSafe->GetTint(), FLinearColor::Yellow );
    TestEqual( TEXT( "The custom safe frame is created green" ), CustomSafe->GetTint(), FLinearColor::Green );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysLetterboxIsCreatedWithTheRatio2Point35To1Test, "Odyssey.Epos.SequenceEditor.FilmOverlays.LetterboxIsCreatedWithTheRatio2Point35To1", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysLetterboxIsCreatedWithTheRatio2Point35To1Test::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const TSharedRef<FFilmOverlay_LetterBox> Letterbox = MakeFilmOverlayLetterBox();

    TestEqual( TEXT( "A new letterbox has the width and height terms 2.35 and 1" ), CallLetterBoxGetAspectRatio( *Letterbox ), FVector2D( 2.35f, 1.f ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysLetterboxIsCreatedHalfTransparentBlackTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.LetterboxIsCreatedHalfTransparentBlack", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysLetterboxIsCreatedHalfTransparentBlackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const TSharedRef<IFilmOverlay> Letterbox = AsFilmOverlay( MakeFilmOverlayLetterBox() );

    TestEqual( TEXT( "A new letterbox masks with black at 50 percent of opacity" ), Letterbox->GetTint(), FLinearColor( 0.f, 0.f, 0.f, 0.5f ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysGridPaintsOneLineLessThanItsDivisionsOnEachAxisTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.GridPaintsOneLineLessThanItsDivisionsOnEachAxis", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysGridPaintsOneLineLessThanItsDivisionsOnEachAxisTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const TSharedRef<IFilmOverlay> Grid = MakeFilmOverlayGrid( 4, 2 );

    FSlateWindowElementList DrawElements( nullptr );
    PaintFilmOverlaysTestOverlay( *Grid, FVector2f( 400.f, 200.f ), DrawElements );

    const FSlateDrawElementArray<FSlateLineElement>& Lines = GetFilmOverlaysTestLines( DrawElements );
    if( TestEqual( TEXT( "A 4x2 grid paints 4 lines" ), Lines.Num(), 4 ) )
    {
        TestEqual( TEXT( "On a viewport of 400 x 200, the first line is vertical, at the first quarter of the width" ), DescribeFilmOverlaysTestLine( Lines[0] ), FString( TEXT( "(100,0)(100,200)" ) ) );
        TestEqual( TEXT( "On a viewport of 400 x 200, the second line is vertical, at the half of the width" ), DescribeFilmOverlaysTestLine( Lines[1] ), FString( TEXT( "(200,0)(200,200)" ) ) );
        TestEqual( TEXT( "On a viewport of 400 x 200, the third line is vertical, at the third quarter of the width" ), DescribeFilmOverlaysTestLine( Lines[2] ), FString( TEXT( "(300,0)(300,200)" ) ) );
        TestEqual( TEXT( "On a viewport of 400 x 200, the fourth line is horizontal, at the half of the height" ), DescribeFilmOverlaysTestLine( Lines[3] ), FString( TEXT( "(0,100)(400,100)" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysSafeFrameNotRegisteredIsNotReachedByScriptsTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.SafeFrameNotRegisteredIsNotReachedByScripts", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysSafeFrameNotRegisteredIsNotReachedByScriptsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;
    namespace FilmOverlays = UE::EposSequenceEditor::FilmOverlays;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    // Known by the scripts under a name of the test, alive, but registered nowhere
    const FName FrameName( TEXT( "EposFilmOverlaysTestSafeFrame" ) );
    const TSharedRef<FFilmOverlay_SafeFrame> SafeFrame = MakeFilmOverlaySafeFrame( FText::FromString( TEXT( "Safe frame of the tests" ) ), 40, FLinearColor::Red );
    GetDefaultSafeFrames().Add( FrameName, SafeFrame );

    TestFalse( TEXT( "A safe frame size is refused for a safe frame which is not registered under its name" ), FilmOverlays::SetSafeFrameSize( FrameName, 70 ) );
    TestFalse( TEXT( "No safe frame size is given for a safe frame which is not registered under its name" ), FilmOverlays::GetSafeFrameSize( FrameName ).IsSet() );
    TestEqual( TEXT( "The safe frame which is not registered keeps its 40 percent" ), CallSafeFrameGetSizePercentage( *SafeFrame ), 40 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysLetterboxNotRegisteredIsNotReachedByScriptsTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.LetterboxNotRegisteredIsNotReachedByScripts", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysLetterboxNotRegisteredIsNotReachedByScriptsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;
    namespace FilmOverlays = UE::EposSequenceEditor::FilmOverlays;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    // Known by the scripts as the default letterbox, alive, but registered nowhere
    const TSharedRef<FFilmOverlay_LetterBox> Letterbox = MakeFilmOverlayLetterBox();
    CallLetterBoxSetAspectRatio( *Letterbox, 2.f, 1.f );
    GetDefaultLetterBox() = Letterbox;

    TestFalse( TEXT( "A letterbox ratio is refused for a letterbox which is not registered under its name" ), FilmOverlays::SetLetterboxAspectRatio( 2.5f, 1.5f ) );
    TestFalse( TEXT( "No letterbox ratio is given for a letterbox which is not registered under its name" ), FilmOverlays::GetLetterboxAspectRatio().IsSet() );
    TestEqual( TEXT( "The letterbox which is not registered keeps its width and height terms, 2 and 1" ), CallLetterBoxGetAspectRatio( *Letterbox ), FVector2D( 2., 1. ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysOptionsThumbnailIsTheOneOfThePickedOverlayTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.OptionsThumbnailIsTheOneOfThePickedOverlay", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysOptionsThumbnailIsTheOneOfThePickedOverlayTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    const FName PrimaryName( TEXT( "EposFilmOverlaysTestPrimary" ) );
    const TSharedRef<FTestFilmOverlaysThumbnailOverlay> Primary = MakeShared<FTestFilmOverlaysThumbnailOverlay>();
    UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( PrimaryName, Primary );

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    Widget->SetPrimaryFilmOverlay( PrimaryName );
    const TSharedRef<SFilmOverlayOptions> Options = SNew( SFilmOverlayOptions, Widget );

    TestTrue( TEXT( "The button of the overlay options shows the thumbnail of the primary overlay picked by the viewport" ), SFilmOverlayOptions::FTest::GetCurrentThumbnail( *Options ) == &Primary->Thumbnail );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysOptionsThumbnailIsTheDefaultOneWithoutPickedOverlayTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.OptionsThumbnailIsTheDefaultOneWithoutPickedOverlay", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysOptionsThumbnailIsTheDefaultOneWithoutPickedOverlayTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    const TSharedRef<SFilmOverlayOptions> Options = SNew( SFilmOverlayOptions, Widget );

    TestTrue( TEXT( "The button of the overlay options shows the brush 'FilmOverlay.DefaultThumbnail' when the viewport picked no primary overlay" ), SFilmOverlayOptions::FTest::GetCurrentThumbnail( *Options ) == FEposSequenceEditorStyle::Get().GetBrush( "FilmOverlay.DefaultThumbnail" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysOptionsThumbnailIsTheDefaultOneOnceThePickedOverlayIsUnregisteredTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.OptionsThumbnailIsTheDefaultOneOnceThePickedOverlayIsUnregistered", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysOptionsThumbnailIsTheDefaultOneOnceThePickedOverlayIsUnregisteredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    const FName PrimaryName( TEXT( "EposFilmOverlaysTestPrimary" ) );
    UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( PrimaryName, MakeShared<FTestFilmOverlaysThumbnailOverlay>() );

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    Widget->SetPrimaryFilmOverlay( PrimaryName );
    const TSharedRef<SFilmOverlayOptions> Options = SNew( SFilmOverlayOptions, Widget );

    UFilmOverlayToolkit2::UnregisterPrimaryFilmOverlay( PrimaryName );

    TestTrue( TEXT( "The button of the overlay options shows the brush 'FilmOverlay.DefaultThumbnail' for a picked primary overlay which was unregistered since" ), SFilmOverlayOptions::FTest::GetCurrentThumbnail( *Options ) == FEposSequenceEditorStyle::Get().GetBrush( "FilmOverlay.DefaultThumbnail" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysOptionsThumbnailIsTheDefaultOneWithoutViewportTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.OptionsThumbnailIsTheDefaultOneWithoutViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysOptionsThumbnailIsTheDefaultOneWithoutViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    const TSharedRef<SFilmOverlayOptions> Options = SNew( SFilmOverlayOptions, TSharedPtr<SFilmOverlay>() );

    TestTrue( TEXT( "The button of the overlay options shows the brush 'FilmOverlay.DefaultThumbnail' when it controls no overlay widget" ), SFilmOverlayOptions::FTest::GetCurrentThumbnail( *Options ) == FEposSequenceEditorStyle::Get().GetBrush( "FilmOverlay.DefaultThumbnail" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysOptionsPickThePrimaryOverlayOfTheViewportTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.OptionsPickThePrimaryOverlayOfTheViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysOptionsPickThePrimaryOverlayOfTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    const FName PrimaryName( TEXT( "EposFilmOverlaysTestPrimary" ) );
    UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( PrimaryName, MakeShared<FTestFilmOverlaysLineOverlay>() );

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    const TSharedRef<SFilmOverlayOptions> Options = SNew( SFilmOverlayOptions, Widget );

    SFilmOverlayOptions::FTest::SetPrimaryFilmOverlay( *Options, PrimaryName );

    TestEqual( TEXT( "The primary overlay picked in the overlay options is the one picked by the viewport" ), Widget->GetPrimaryFilmOverlay(), PrimaryName );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysOptionsGiveThePrimaryOverlayPickedByTheViewportTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.OptionsGiveThePrimaryOverlayPickedByTheViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysOptionsGiveThePrimaryOverlayPickedByTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    const FName PrimaryName( TEXT( "EposFilmOverlaysTestPrimary" ) );
    const TSharedRef<FTestFilmOverlaysLineOverlay> Primary = MakeShared<FTestFilmOverlaysLineOverlay>();
    UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( PrimaryName, Primary );

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    Widget->SetPrimaryFilmOverlay( PrimaryName );
    const TSharedRef<SFilmOverlayOptions> Options = SNew( SFilmOverlayOptions, Widget );

    const IFilmOverlay* ExpectedOverlay = &Primary.Get();
    TestTrue( TEXT( "The overlay options give the overlay registered under the name picked by the viewport" ), SFilmOverlayOptions::FTest::GetPrimaryFilmOverlay( *Options ) == ExpectedOverlay );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysOptionsGiveNoPrimaryOverlayWithoutPickedOverlayTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.OptionsGiveNoPrimaryOverlayWithoutPickedOverlay", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysOptionsGiveNoPrimaryOverlayWithoutPickedOverlayTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    const TSharedRef<SFilmOverlayOptions> Options = SNew( SFilmOverlayOptions, Widget );

    TestNull( TEXT( "The overlay options give no primary overlay when the viewport picked none" ), SFilmOverlayOptions::FTest::GetPrimaryFilmOverlay( *Options ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysOptionsToggleEnablesADisabledFrameTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.OptionsToggleEnablesADisabledFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysOptionsToggleEnablesADisabledFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    const FName FrameName( TEXT( "EposFilmOverlaysTestFrame" ) );
    const TSharedRef<FTestFilmOverlaysLineOverlay> Frame = MakeShared<FTestFilmOverlaysLineOverlay>();
    Frame->SetEnabled( false );
    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( FrameName, Frame );

    const TSharedRef<SFilmOverlayOptions> Options = SNew( SFilmOverlayOptions, TSharedPtr<SFilmOverlay>() );

    SFilmOverlayOptions::FTest::ToggleFilmOverlay( *Options, FrameName );

    TestTrue( TEXT( "A disabled toggleable overlay is enabled once toggled by its name" ), Frame->IsEnabled() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysOptionsToggleDisablesAnEnabledFrameTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.OptionsToggleDisablesAnEnabledFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysOptionsToggleDisablesAnEnabledFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    const FName FrameName( TEXT( "EposFilmOverlaysTestFrame" ) );
    const TSharedRef<FTestFilmOverlaysLineOverlay> Frame = MakeShared<FTestFilmOverlaysLineOverlay>();
    Frame->SetEnabled( true );
    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( FrameName, Frame );

    const TSharedRef<SFilmOverlayOptions> Options = SNew( SFilmOverlayOptions, TSharedPtr<SFilmOverlay>() );

    SFilmOverlayOptions::FTest::ToggleFilmOverlay( *Options, FrameName );

    TestFalse( TEXT( "An enabled toggleable overlay is disabled once toggled by its name" ), Frame->IsEnabled() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysOptionsToggleOfAnUnknownNameChangesNoFrameTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.OptionsToggleOfAnUnknownNameChangesNoFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysOptionsToggleOfAnUnknownNameChangesNoFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    const TSharedRef<FTestFilmOverlaysLineOverlay> EnabledFrame = MakeShared<FTestFilmOverlaysLineOverlay>();
    EnabledFrame->SetEnabled( true );
    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( FName( TEXT( "EposFilmOverlaysTestEnabledFrame" ) ), EnabledFrame );

    const TSharedRef<FTestFilmOverlaysLineOverlay> DisabledFrame = MakeShared<FTestFilmOverlaysLineOverlay>();
    DisabledFrame->SetEnabled( false );
    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( FName( TEXT( "EposFilmOverlaysTestDisabledFrame" ) ), DisabledFrame );

    const TSharedRef<SFilmOverlayOptions> Options = SNew( SFilmOverlayOptions, TSharedPtr<SFilmOverlay>() );

    const FName UnknownName( TEXT( "EposFilmOverlaysTestUnknownFrame" ) );
    SFilmOverlayOptions::FTest::ToggleFilmOverlay( *Options, UnknownName );

    TestTrue( TEXT( "The enabled toggleable overlay stays enabled when a name which is not registered is toggled" ), EnabledFrame->IsEnabled() );
    TestFalse( TEXT( "The disabled toggleable overlay stays disabled when a name which is not registered is toggled" ), DisabledFrame->IsEnabled() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysOptionsActiveOverlaysAreThePickedPrimaryThenTheEnabledFramesTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.OptionsActiveOverlaysAreThePickedPrimaryThenTheEnabledFrames", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysOptionsActiveOverlaysAreThePickedPrimaryThenTheEnabledFramesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    const FName PrimaryName( TEXT( "EposFilmOverlaysTestPrimary" ) );
    const TSharedRef<FTestFilmOverlaysLineOverlay> Primary = MakeShared<FTestFilmOverlaysLineOverlay>();
    UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( PrimaryName, Primary );

    const TSharedRef<FTestFilmOverlaysLineOverlay> EnabledFrame = MakeShared<FTestFilmOverlaysLineOverlay>();
    EnabledFrame->SetEnabled( true );
    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( FName( TEXT( "EposFilmOverlaysTestEnabledFrame" ) ), EnabledFrame );

    const TSharedRef<FTestFilmOverlaysLineOverlay> DisabledFrame = MakeShared<FTestFilmOverlaysLineOverlay>();
    DisabledFrame->SetEnabled( false );
    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( FName( TEXT( "EposFilmOverlaysTestDisabledFrame" ) ), DisabledFrame );

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    Widget->SetPrimaryFilmOverlay( PrimaryName );
    const TSharedRef<SFilmOverlayOptions> Options = SNew( SFilmOverlayOptions, Widget );

    // Every toggleable overlay of the editor is disabled by the fixture
    const TArray<IFilmOverlay*> ActiveOverlays = SFilmOverlayOptions::FTest::GetActiveFilmOverlays( *Options );

    const IFilmOverlay* ExpectedPrimary = &Primary.Get();
    const IFilmOverlay* ExpectedFrame = &EnabledFrame.Get();
    if( TestEqual( TEXT( "With a picked primary overlay, an enabled and a disabled toggleable overlay, 2 overlays are active" ), ActiveOverlays.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first active overlay is the primary overlay picked by the viewport" ), ActiveOverlays[0] == ExpectedPrimary );
        TestTrue( TEXT( "The second active overlay is the enabled toggleable overlay" ), ActiveOverlays[1] == ExpectedFrame );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysOptionsActiveOverlaysWithoutPickedPrimaryAreTheEnabledFramesTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.OptionsActiveOverlaysWithoutPickedPrimaryAreTheEnabledFrames", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysOptionsActiveOverlaysWithoutPickedPrimaryAreTheEnabledFramesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    // Registered but not picked by the viewport
    UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( FName( TEXT( "EposFilmOverlaysTestPrimary" ) ), MakeShared<FTestFilmOverlaysLineOverlay>() );

    const TSharedRef<FTestFilmOverlaysLineOverlay> EnabledFrame = MakeShared<FTestFilmOverlaysLineOverlay>();
    EnabledFrame->SetEnabled( true );
    UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( FName( TEXT( "EposFilmOverlaysTestEnabledFrame" ) ), EnabledFrame );

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    const TSharedRef<SFilmOverlayOptions> Options = SNew( SFilmOverlayOptions, Widget );

    // Every toggleable overlay of the editor is disabled by the fixture
    const TArray<IFilmOverlay*> ActiveOverlays = SFilmOverlayOptions::FTest::GetActiveFilmOverlays( *Options );

    const IFilmOverlay* ExpectedFrame = &EnabledFrame.Get();
    if( TestEqual( TEXT( "Without picked primary overlay and with an enabled toggleable overlay, 1 overlay is active" ), ActiveOverlays.Num(), 1 ) )
    {
        TestTrue( TEXT( "The active overlay is the enabled toggleable overlay" ), ActiveOverlays[0] == ExpectedFrame );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysOptionsGiveThePrimaryTintOfTheViewportTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.OptionsGiveThePrimaryTintOfTheViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysOptionsGiveThePrimaryTintOfTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    Widget->SetPrimaryTint( FLinearColor( 0.25f, 0.5f, 0.75f, 1.f ) );
    const TSharedRef<SFilmOverlayOptions> Options = SNew( SFilmOverlayOptions, Widget );

    TestEqual( TEXT( "The tint shown by the overlay options is the primary tint of the viewport" ), SFilmOverlayOptions::FTest::GetPrimaryColorTint( *Options ), FLinearColor( 0.25f, 0.5f, 0.75f, 1.f ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysOptionsSetThePrimaryTintOfTheViewportTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.OptionsSetThePrimaryTintOfTheViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysOptionsSetThePrimaryTintOfTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    const TSharedRef<SFilmOverlay> Widget = SNew( SFilmOverlay );
    const TSharedRef<SFilmOverlayOptions> Options = SNew( SFilmOverlayOptions, Widget );

    SFilmOverlayOptions::FTest::SetPrimaryColorTint( *Options, FLinearColor( 0.25f, 0.5f, 0.75f, 1.f ) );

    TestEqual( TEXT( "The tint picked in the overlay options is the primary tint of the viewport" ), Widget->GetPrimaryTint(), FLinearColor( 0.25f, 0.5f, 0.75f, 1.f ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFilmOverlaysOptionsGiveTheDefaultTintOnceTheViewportIsDestroyedTest, "Odyssey.Epos.SequenceEditor.FilmOverlays.OptionsGiveTheDefaultTintOnceTheViewportIsDestroyed", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFilmOverlaysOptionsGiveTheDefaultTintOnceTheViewportIsDestroyedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestFilmOverlaysRegistry Registry;
    FTestFilmOverlaysDefaultFrames DefaultFrames;

    TSharedPtr<SFilmOverlay> Widget = SNew( SFilmOverlay );
    Widget->SetPrimaryTint( FLinearColor( 0.25f, 0.5f, 0.75f, 1.f ) );
    const TSharedRef<SFilmOverlayOptions> Options = SNew( SFilmOverlayOptions, Widget );

    // The overlay options do not keep the overlay widget alive
    Widget.Reset();

    TestEqual( TEXT( "The tint shown by the overlay options is the default tint of the film overlays once the overlay widget is destroyed" ), SFilmOverlayOptions::FTest::GetPrimaryColorTint( *Options ), IFilmOverlay::DefaultTint );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
