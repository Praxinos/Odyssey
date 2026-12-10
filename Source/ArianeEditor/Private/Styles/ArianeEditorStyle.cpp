// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Styles/ArianeEditorStyle.h"
// Unreal headers
#include "Styling/AppStyle.h"
#include "Styling/SlateTypes.h"

#include "Brushes/SlateBorderBrush.h"
#include "Brushes/SlateBoxBrush.h"
#include "Brushes/SlateImageBrush.h"
#include "Fonts/SlateFontInfo.h"
#include "Interfaces/IPluginManager.h"
#include "Layout/Margin.h"
#include "Misc/Paths.h"
#include "Styling/SlateStyleRegistry.h"
#include "Styling/SlateStyleMacros.h"
#include "Styling/StyleColors.h"

namespace
{
static const FVector2D Icon8x8( 8.0f, 8.0f );
static const FVector2D Icon14x14( 14.0f, 14.0f );
static const FVector2D Icon16x16( 16.0f, 16.0f );
static const FVector2D Icon20x20( 20.0f, 20.0f );
static const FVector2D Icon24x24( 24.0f, 24.0f );
static const FVector2D Icon48x48( 48.0f, 48.0f );
static const FVector2D Icon64x64( 64.0f, 64.0f );
}

//---

//static
void
FArianeEditorStyle::Register()
{
    FSlateStyleRegistry::RegisterSlateStyle( Get() );
}

//static
void
FArianeEditorStyle::Unregister()
{
    FSlateStyleRegistry::UnRegisterSlateStyle( Get() );
}

//---

FArianeEditorStyle::FArianeEditorStyle()
    : FSlateStyleSet( "ArianeEditorStyle" )
{
    SetParentStyleName( FAppStyle::Get().GetStyleSetName() );

    Init();
}

void
FArianeEditorStyle::Init()
{
    SetContentRoot( IPluginManager::Get().FindPlugin( "Odyssey" )->GetBaseDir() / TEXT( "Resources" ) / TEXT( "OdysseyAssetResources" ) );

    Set( "ArianeEditor.EdMode24", new IMAGE_BRUSH_SVG( "ArianeEditor/ariane_edmode", Icon24x24 ) );

    // Tooling
    Set( "ArianeEditor.ToolsTab.PathDrawing64"     , new IMAGE_BRUSH_SVG( "PainterEditor/ToolsTab/path_drawing_tool", Icon64x64 ) );
    Set( "ArianeEditor.ToolsTab.PrimitiveDrawing64", new IMAGE_BRUSH_SVG( "PainterEditor/ToolsTab/shapes_tool"      , Icon64x64 ) );
    Set( "ArianeEditor.ToolsTab.Eraser64"          , new IMAGE_BRUSH_SVG( "PainterEditor/ToolsTab/eraser_tool"      , Icon64x64 ) );
    Set( "ArianeEditor.ToolsTab.PathEdit64"        , new IMAGE_BRUSH_SVG( "PainterEditor/ToolsTab/path_edit_tool"   , Icon64x64 ) );
    Set( "ArianeEditor.ToolsTab.PathPush64"        , new IMAGE_BRUSH_SVG( "PainterEditor/ToolsTab/path_push_tool"   , Icon64x64 ) );
    Set( "ArianeEditor.ToolsTab.Transform64"       , new IMAGE_BRUSH_SVG( "PainterEditor/ToolsTab/transform_tool"   , Icon64x64 ) );
    Set( "ArianeEditor.ToolsTab.Transform16"       , new IMAGE_BRUSH_SVG( "PainterEditor/ToolsTab/transform_tool"   , Icon16x16 ) );
    Set( "ArianeEditor.ToolsTab.PaintBucket64"     , new IMAGE_BRUSH_SVG( "PainterEditor/ToolsTab/paint_bucket_tool", Icon64x64 ) );
    Set( "ArianeEditor.ToolsTab.UVMapping64"       , new IMAGE_BRUSH_SVG( "PainterEditor/ToolsTab/UVMapping_Tool"   , Icon64x64 ) );

    // Tools shortcut
    Set( "ArianeEditor.ToolsShortcuts.PathEditAddRemoveVertex20", new IMAGE_BRUSH_SVG( "PainterEditor/ToolsTab/path_edit_tool_add_remove_vertex", Icon20x20 ) );
    Set( "ArianeEditor.ToolsShortcuts.PathEditDeformSegment20", new IMAGE_BRUSH_SVG( "PainterEditor/ToolsTab/path_edit_tool_deform_segment", Icon20x20 ) );
    Set( "ArianeEditor.ToolsShortcuts.PathEditMoveVertex20", new IMAGE_BRUSH_SVG( "PainterEditor/ToolsTab/path_edit_tool_move_vertex", Icon20x20 ) );
    Set( "ArianeEditor.ToolsShortcuts.PathEditWidenVertex20", new IMAGE_BRUSH_SVG( "PainterEditor/ToolsTab/path_edit_tool_widen_vertex", Icon20x20 ) );

    Set("ArianeEditorCheckBoxStyle.ToggleButton", FCheckBoxStyle( FAppStyle::Get().GetWidgetStyle<FCheckBoxStyle>("ToggleButtonCheckbox") )
        .SetPadding(FMargin())
    );

    // Ariane Layer Stack
    Set( "ArianeEditor.Layers16", new IMAGE_BRUSH_SVG( "PainterEditor/layers", Icon16x16 ) );
    Set( "ArianeEditor.LayerStack.Visible16", new IMAGE_BRUSH_SVG( "OdysseyLayerStack/visible", Icon16x16 ) );
    Set( "ArianeEditor.LayerStack.NotVisible16", new IMAGE_BRUSH_SVG("OdysseyLayerStack/not_visible", Icon16x16));
    Set( "ArianeEditor.LayerStack.Locked16", new IMAGE_BRUSH_SVG( "OdysseyLayerStack/locked", Icon16x16 ) );
    Set( "ArianeEditor.LayerStack.Unlocked16", new IMAGE_BRUSH_SVG("OdysseyLayerStack/unlocked", Icon16x16));
    {
        FSlateColor selectedRow(FStyleColors::Select.GetSpecifiedColor().CopyWithNewOpacity(0.3f));
        FSlateColor selectedInactiveRow(FStyleColors::SelectInactive.GetSpecifiedColor().CopyWithNewOpacity(0.3f));
        FSlateColor selectedParentRow(FStyleColors::SelectParent.GetSpecifiedColor().CopyWithNewOpacity(0.3f));
        Set ("ArianeEditor.LayerStack.CurrentLayerBackgroundBrush", new FSlateColorBrush(FStyleColors::Select));
        Set ("ArianeEditor.LayerStack.CurrentLayerInactiveBackgroundBrush", new FSlateColorBrush(FStyleColors::SelectInactive));
        Set( "ArianeEditor.LayerStack.AlternatedRows", FTableRowStyle( FAppStyle::Get().GetWidgetStyle<FTableRowStyle>("TableView.Row") )
                .SetOddRowBackgroundBrush(FSlateColorBrush(FStyleColors::Header))
                .SetSelectorFocusedBrush(FSlateNoResource())
                .SetActiveBrush(FSlateColorBrush(selectedRow))
                .SetActiveHoveredBrush(FSlateColorBrush(selectedRow))
                .SetInactiveBrush(FSlateColorBrush(selectedInactiveRow))
                .SetInactiveHoveredBrush(FSlateColorBrush(selectedInactiveRow))
                .SetActiveHighlightedBrush(FSlateColorBrush(selectedParentRow)) // This is the parent hightlight
                .SetInactiveHighlightedBrush(FSlateColorBrush(selectedParentRow))// This is the parent highlight
                //.SetDropIndicator_Above(const FSlateBrush& InValue)
                //.SetDropIndicator_Onto(const FSlateBrush& InValue)
                //.SetDropIndicator_Below(const FSlateBrush& InValue)
        );
    }

    Set("ArianeEditor.LayerStack.IsTransformedToggle", FCheckBoxStyle( FAppStyle::Get().GetWidgetStyle<FCheckBoxStyle>("ToggleButtonCheckbox") )
        .SetPadding(FMargin(0)) //8 because left+right = 16 and top+bottom = 16
    );

    Set("ArianeEditor.LayerStack.IsVisibleToggle", FCheckBoxStyle()
        .SetPadding(FMargin(8)) //8 because left+right = 16 and top+bottom = 16
        .SetForegroundColor(FLinearColor(0, 0, 0, 0))
        .SetCheckBoxType(ESlateCheckBoxType::ToggleButton)
        .SetUncheckedImage(*GetBrush("ArianeEditor.LayerStack.NotVisible16"))
        .SetUncheckedHoveredImage(*GetBrush("ArianeEditor.LayerStack.NotVisible16"))
        .SetUncheckedPressedImage(*GetBrush("ArianeEditor.LayerStack.NotVisible16"))
        //.SetCheckedImage(FSlateNoResource())
        .SetCheckedImage(*GetBrush("ArianeEditor.LayerStack.Visible16"))
        .SetCheckedHoveredImage(*GetBrush("ArianeEditor.LayerStack.Visible16"))
        .SetCheckedPressedImage(*GetBrush("ArianeEditor.LayerStack.Visible16"))
    );

    Set("ArianeEditor.LayerStack.IsLockedToggle", FCheckBoxStyle()
        .SetPadding(FMargin(8)) //8 because left+right = 16 and top+bottom = 16
        .SetForegroundColor(FLinearColor(0, 0, 0, 0))
        .SetCheckBoxType(ESlateCheckBoxType::ToggleButton)
        .SetUncheckedImage(*GetBrush("ArianeEditor.LayerStack.Unlocked16"))
        .SetUncheckedHoveredImage(*GetBrush("ArianeEditor.LayerStack.Unlocked16"))
        .SetUncheckedPressedImage(*GetBrush("ArianeEditor.LayerStack.Unlocked16"))
        .SetCheckedImage(*GetBrush("ArianeEditor.LayerStack.Locked16"))
        .SetCheckedHoveredImage(*GetBrush("ArianeEditor.LayerStack.Locked16"))
        .SetCheckedPressedImage(*GetBrush("ArianeEditor.LayerStack.Locked16"))
    );

    //LayerStack
    {
        FTableRowStyle CoreTableRowStyle = FAppStyle::Get().GetWidgetStyle<FTableRowStyle>("TableView.Row");
        FSlateColor SelectedRow(FStyleColors::Select.GetSpecifiedColor().CopyWithNewOpacity(0.3f));
        FSlateColor SelectedInactiveRow(FStyleColors::SelectInactive.GetSpecifiedColor().CopyWithNewOpacity(0.3f));
        FSlateColor SelectedParentRow(FStyleColors::SelectParent.GetSpecifiedColor().CopyWithNewOpacity(0.3f));
        Set ("OdysseyLayerStack.CurrentLayerBackgroundBrush", new FSlateColorBrush(FStyleColors::Select));
        Set( "ArianeEditor.LayerStack.AlternatedRows", FTableRowStyle( CoreTableRowStyle )
            .SetOddRowBackgroundBrush(FSlateColorBrush(FStyleColors::Header))
            .SetSelectorFocusedBrush(FSlateNoResource())
            .SetActiveBrush(FSlateColorBrush(SelectedRow))
            .SetActiveHoveredBrush(FSlateColorBrush(SelectedRow))
            .SetInactiveBrush(FSlateColorBrush(SelectedInactiveRow))
            .SetInactiveHoveredBrush(FSlateColorBrush(SelectedInactiveRow))
            .SetActiveHighlightedBrush(FSlateColorBrush(SelectedParentRow)) // This is the parent hightlight
            .SetInactiveHighlightedBrush(FSlateColorBrush(SelectedParentRow))// This is the parent highlight
            //.SetDropIndicator_Above(const FSlateBrush& InValue)
            //.SetDropIndicator_Onto(const FSlateBrush& InValue)
            //.SetDropIndicator_Below(const FSlateBrush& InValue)
        );
    }

    // Ariane Show Grid
    Set( "ArianeEditor.TopBar.Grid64", new IMAGE_BRUSH_SVG( "PainterEditor/ToolsTab/grid_tool", Icon64x64 ) );

    // Ariane Editor Drawing Orientation
    Set( "ArianeEditor.DrawingOrientation.View20", new IMAGE_BRUSH_SVG( "ArianeEditor/Drawing/Orientation/view", Icon20x20 ) );
    Set( "ArianeEditor.DrawingOrientation.LayerXY20", new IMAGE_BRUSH_SVG( "ArianeEditor/Drawing/Orientation/xy", Icon20x20 ) );
    Set( "ArianeEditor.DrawingOrientation.LayerYZ20", new IMAGE_BRUSH_SVG( "ArianeEditor/Drawing/Orientation/yz", Icon20x20 ) );
    Set( "ArianeEditor.DrawingOrientation.LayerZX20", new IMAGE_BRUSH_SVG( "ArianeEditor/Drawing/Orientation/zx", Icon20x20 ) );
    Set( "ArianeEditor.DrawingOrientation.LayerDefined20", new IMAGE_BRUSH_SVG( "ArianeEditor/Drawing/Orientation/layer_defined", Icon20x20 ) );

    // Ariane Editor Drawing Settings overridden by the current layer
    Set( "ArianeEditor.DrawingSettings.LayerOverride16", new IMAGE_BRUSH_SVG( "ArianeEditor/layer_override", Icon16x16 ) );

    // Ariane Editor Drawing Origin
    Set( "ArianeEditor.DrawingOrigin.Layer20"  , new IMAGE_BRUSH_SVG( "ArianeEditor/Drawing/Origin/layer"  , Icon20x20 ) );
    Set( "ArianeEditor.DrawingOrigin.View20"   , new IMAGE_BRUSH_SVG( "ArianeEditor/Drawing/Origin/view"   , Icon20x20 ) );
    Set( "ArianeEditor.DrawingOrigin.Surface20", new IMAGE_BRUSH_SVG( "ArianeEditor/Drawing/Origin/surface", Icon20x20 ) );

    // Ariane Editor Drawing Coordinate System
    Set( "ArianeEditor.DrawingCoordinateSystem.World20"      , new IMAGE_BRUSH_SVG( "ArianeEditor/Drawing/CoordinateSystem/world", Icon20x20 ) );
    Set( "ArianeEditor.DrawingCoordinateSystem.Layer20"      , new IMAGE_BRUSH_SVG( "ArianeEditor/Drawing/CoordinateSystem/layer", Icon20x20 ) );
    Set( "ArianeEditor.DrawingCoordinateSystem.CommonGroup20", new IMAGE_BRUSH_SVG( "ArianeEditor/Drawing/CoordinateSystem/common_group", Icon20x20 ) );
    Set( "ArianeEditor.DrawingCoordinateSystem.Object20"     , new IMAGE_BRUSH_SVG( "ArianeEditor/Drawing/CoordinateSystem/object", Icon20x20 ) );

    // Ariane Editor Primitive Drawing Tool shapes (same icons and size as Odyssey's shape selector)
    Set( "ArianeEditor.Shapes.Ellipse16"  , new IMAGE_BRUSH_SVG( "ArianeEditor/Shapes/ellipse_filled"  , Icon16x16 ) );
    Set( "ArianeEditor.Shapes.Rectangle16", new IMAGE_BRUSH_SVG( "ArianeEditor/Shapes/rectangle_filled", Icon16x16 ) );
    Set( "ArianeEditor.Shapes.Line16"     , new IMAGE_BRUSH_SVG( "ArianeEditor/Shapes/line"            , Icon16x16 ) );
    Set( "ArianeEditor.Shapes.Polygon16"  , new IMAGE_BRUSH_SVG( "ArianeEditor/Shapes/polygon_filled"  , Icon16x16 ) );

    // Ariane Editor Scene Tree View
    Set( "ArianeEditor.SceneTreeView.Path", new IMAGE_BRUSH_SVG( "ArianeEditor/SceneTreeView/path", Icon16x16 ) );
    Set( "ArianeEditor.SceneTreeView.Ellipse", new IMAGE_BRUSH_SVG("ArianeEditor/SceneTreeView/primitive_ellipse", Icon16x16));
    Set( "ArianeEditor.SceneTreeView.Line", new IMAGE_BRUSH_SVG("ArianeEditor/SceneTreeView/primitive_line", Icon16x16));
    Set( "ArianeEditor.SceneTreeView.Polygon", new IMAGE_BRUSH_SVG("ArianeEditor/SceneTreeView/primitive_polygon", Icon16x16));
    Set( "ArianeEditor.SceneTreeView.Rectangle", new IMAGE_BRUSH_SVG("ArianeEditor/SceneTreeView/primitive_rectangle", Icon16x16));
    Set( "ArianeEditor.SceneTreeView.Cycle", new IMAGE_BRUSH_SVG( "ArianeEditor/SceneTreeView/cycle", Icon16x16 ) );
    Set( "ArianeEditor.SceneTreeView.Group", new IMAGE_BRUSH_SVG( "ArianeEditor/SceneTreeView/group", Icon16x16 ) );

    Set("ArianeEditor.SceneTreeView.IsVisibleToggle", FCheckBoxStyle()
        .SetPadding(FMargin(8)) //8 because left+right = 16 and top+bottom = 16
        .SetForegroundColor(FLinearColor(0, 0, 0, 0))
        .SetCheckBoxType(ESlateCheckBoxType::ToggleButton)
        .SetUncheckedImage(*FAppStyle::Get().GetBrush("Level.NotVisibleIcon16x"))
        .SetUncheckedHoveredImage(*FAppStyle::Get().GetBrush("Level.NotVisibleIcon16x"))
        .SetUncheckedPressedImage(*FAppStyle::Get().GetBrush("Level.NotVisibleIcon16x"))
        .SetCheckedImage(FSlateNoResource())
        .SetCheckedHoveredImage(*FAppStyle::Get().GetBrush("Level.VisibleIcon16x"))
        .SetCheckedPressedImage(*FAppStyle::Get().GetBrush("Level.VisibleIcon16x"))
    );
}

//static
const FArianeEditorStyle&
FArianeEditorStyle::Get()
{
    static FArianeEditorStyle* Style;

    if( Style == nullptr )
    {
        Style = new FArianeEditorStyle();
    }

    return *Style;
}
