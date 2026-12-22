// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

// Ariane Editor headers
#include "UVMappingTool/ArianeEditorUVMappingTool.h"
#include "ArianeEditor.h"
#include "ArianeEditorStyle.h"
// Ariane headers
#include "ArianePainting3DComponent.h"
#include "ArianeDrawing.h"
#include "ArianeLayerVector.h"
#include "ArianeLayerFolder.h"
#include "ArianeCycle.h"
#include "ArianeGroup.h"
#include "ArianeCore.h"
#include "ArianeVertex.h"
#include "ArianeLayerStack.h"
#include "ArianeSegmentCubic.h"
// Odyssey Widgets
#include "SOdysseySinglePropertyView.h"
// Unreal headers
#include "Subsystems/EditorActorSubsystem.h"
#include "SceneView.h"
#include "Math/UnrealMathUtility.h"
#include "IStylusState.h"
#include "InteractiveToolManager.h"
#include "CanvasTypes.h"
#include "CanvasItem.h"
#include "Widgets/Input/SSegmentedControl.h"
#include "Math/Plane.h"

#define LOCTEXT_NAMESPACE "ArianeEditor"

UArianeEditorUVMappingTool::~UArianeEditorUVMappingTool()
{

}

UArianeEditorUVMappingTool::UArianeEditorUVMappingTool()
    : ScreenMousePositionAtDown( FVector::Zero() )
    , ScreenMousePositionAtDrag( FVector::Zero() )
    , bMouseButtonDown ( false )
{
    Icon = FArianeEditorStyle::Get().GetBrush( "ArianeEditor.ToolsTab.UVMapping64");

    bHasContextMenu = true;
}

// static
bool
UArianeEditorUVMappingTool::OnMouseDown( FEditorViewportClient* ViewportClient
                                      , FSceneView* View
                                      , const FKey& Key
                                      , const FArianePointerState& PointerState
                                      , bool iRepeat )
{
    ScreenMousePositionAtDown = ScreenMousePositionAtDrag = FVector2D( PointerState.ViewportX, PointerState.ViewportY );

    bMouseButtonDown = true;

    return false;
}

bool
UArianeEditorUVMappingTool::OnMouseDrag( FEditorViewportClient* ViewportClient
                                      , FSceneView* View
                                      , const FKey& iKey
                                      , const FArianePointerState& PointerState )
{
    ScreenMousePositionAtDrag = FVector2D( PointerState.ViewportX, PointerState.ViewportY );

    return false;
}

void
UArianeEditorUVMappingTool::RemapTree( FSceneView* View
                                     , FArianeObject* Tree
                                     , const FIntRect& UVRect
                                     , const FVector& WorldNormal  )
{
    FArianeObject::Traverse( Tree
                            , FArianeObject::ETraversalPolicy::AllChildren
                            , [ this
                              , View
                              , UVRect
                              , WorldNormal ] (  FArianeObject* Object ) -> FArianeObject::ETraversalReturnValue
        {
            if( Object->GetClass() == FArianeCycle::StaticClass() )
            {
                FArianeCycle* Cycle = static_cast<FArianeCycle*>( Object );
                TArray<FArianePoint>& CyclePoints = Cycle->GetPoints();
                const FTransform& CycleTransform = Cycle->GetTransform();

                if( CyclePoints.Num() )
                {
                    TArray<FVector2f> UVs;

                    UVs.SetNumZeroed( CyclePoints.Num() );

                    for( int32 i = 0; i < CyclePoints.Num(); i++ )
                    {
                        FArianePoint& Point = CyclePoints[i];
                        FVector2f& UV = UVs[i];
                        FVector WorldPoint = CycleTransform.TransformPosition( Point.GetPosition() );
                        FVector2D ScreenPoint;

                        if( WorldToScreen( View, WorldPoint, ScreenPoint ) )
                        {
                            UV.X = ( ScreenPoint.X - UVRect.Min.X ) / UVRect.Width();
                            UV.Y = ( ScreenPoint.Y - UVRect.Min.Y ) / UVRect.Height();
                        }
                    }

                    Cycle->SetUVs( UVs, WorldNormal );
                }
            }

            return FArianeObject::ETraversalReturnValue::Continue;
        } );
}

FIntRect
UArianeEditorUVMappingTool::GetMappingRect()
{
    FIntRect UVRect;

    UVRect.Min.X = FMath::Min( ScreenMousePositionAtDown.X, ScreenMousePositionAtDrag.X );
    UVRect.Min.Y = FMath::Min( ScreenMousePositionAtDown.Y, ScreenMousePositionAtDrag.Y );
    UVRect.Max.X = FMath::Max( ScreenMousePositionAtDown.X, ScreenMousePositionAtDrag.X );
    UVRect.Max.Y = FMath::Max( ScreenMousePositionAtDown.Y, ScreenMousePositionAtDrag.Y );

    return UVRect;
}

bool
UArianeEditorUVMappingTool::OnMouseUp( FEditorViewportClient* ViewportClient
                                     , FSceneView* View
                                     , const FKey& iKey
                                     , const FArianePointerState& PointerState )
{
    bool Ret = false;

    if( iKey == EKeys::LeftMouseButton )
    {
        UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();

        if( Painting3DComponent && bMouseButtonDown )
        {
            UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(GetCurrentLayer());

            if( VectorLayer )
            {
                TArray<FArianeObject*> SelectedTrees;
                FIntRect UVRect = GetMappingRect();

                VectorLayer->GetDrawing()->GetSelectedTrees( SelectedTrees );

                if( SelectedTrees.Num() == 0 )
                {
                    SelectedTrees.Add( VectorLayer->GetDrawing()->GetRootGroup() );
                }

                GetToolManager()->BeginUndoTransaction( LOCTEXT( "ariane-uv-mapping-tool.map-uvs", "Map UVs" ) );

                VectorLayer->GetDrawing()->Modify();

                for( FArianeObject* SelectedTree : SelectedTrees )
                {
                    RemapTree( View, SelectedTree, UVRect, - View->GetViewDirection() );
                }

                GetToolManager()->EndUndoTransaction();
            }

            Painting3DComponent->Update( false );
        }

        Ret = true;
    }

    if( iKey == EKeys::RightMouseButton )
    {

        Ret = false;
    }

    ScreenMousePositionAtDown = ScreenMousePositionAtDrag = FVector2D::Zero();
    bMouseButtonDown = false;


    return Ret;
}

void
UArianeEditorUVMappingTool::DrawToolHUD ( FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI )
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();
    FEditorViewportClient* ViewportClient = GetActiveViewportClient();

    // Null when the focused viewport was closed, or before any viewport got the focus: no view to draw in
    if( ViewportClient )
    {
        FSceneViewFamilyContext ViewFamily( FSceneViewFamily::ConstructionValues( ViewportClient->Viewport
                                                                                , ViewportClient->GetScene()
                                                                                , ViewportClient->EngineShowFlags ) );
        // Note: View is not allocated, it will be destroyed by Unreal at the end of the scope
        FSceneView* View = ViewportClient->CalcSceneView( &ViewFamily );
        FLinearColor FgColor = GetForegroundColor();
        FLinearColor BgColor = GetBackgroundColor();
        FLinearColor HcColor = GetHighlightColor();
        UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(GetCurrentLayer());
        FArianeEditorHUD::FDrawingFlags HUDDrawingFlags = FArianeEditorHUD::FDrawingFlags().SetCycleContour();

        if( VectorLayer )
        {
            // the selection is read every frame instead of being cached, so no selection or hierarchy delegate is needed
            TArray<FArianeObject*> TraversalRoots = VectorLayer->GetDrawing()->GetSelectedObjects();

            // same fallback as OnMouseUp: without selection, the whole drawing is remapped
            if( TraversalRoots.Num() == 0 )
            {
                TraversalRoots.Add( VectorLayer->GetDrawing()->GetRootGroup() );
            }

            for( FArianeObject* TraversalRoot : TraversalRoots )
            {
                FArianeObject::Traverse( TraversalRoot
                                       , FArianeObject::ETraversalPolicy::AllChildren
                                       , [ this
                                         , TraversalRoot
                                         , Canvas
                                         , ViewportClient
                                         , View
                                         , FgColor
                                         , BgColor
                                         , HcColor
                                         , HUDDrawingFlags ]( FArianeObject* Object ) -> FArianeObject::ETraversalReturnValue
                {
                    // a selected descendant is the root of its own traversal: it is drawn from there, not twice
                    if( ( Object != TraversalRoot ) && Object->IsSelected() )
                    {
                        return FArianeObject::ETraversalReturnValue::IgnoreChildren;
                    }

                    if( Object->GetClass() == FArianeCycle::StaticClass() )
                    {
                        FArianeCycle* Cycle = static_cast<FArianeCycle*>( Object );

                        DrawCycleHUD( Canvas, ViewportClient, View, Cycle, FgColor, BgColor, HcColor, 2.0f, HUDDrawingFlags );
                    }

                    return FArianeObject::ETraversalReturnValue::Continue;
                } );
            }
        }

        DrawMappingRectHUD( Canvas, ViewportClient, View, HcColor );
    }
}

void
UArianeEditorUVMappingTool::DrawMappingRectHUD( FCanvas* Canvas
                                              , FEditorViewportClient* ViewportClient
                                              , FSceneView* View
                                              , const FLinearColor& Color )
{
    FIntRect UVMappingRect = GetMappingRect();
    // the rectangle is in screen pixels, the HUD is drawn with DPI scaling
    FVector2D HUDMin = ScreenToHUD( ViewportClient, FVector2D( UVMappingRect.Min.X, UVMappingRect.Min.Y ) );
    FVector2D HUDMax = ScreenToHUD( ViewportClient, FVector2D( UVMappingRect.Max.X, UVMappingRect.Max.Y ) );

    DrawLineHUD( Canvas
               , ViewportClient
               , View
               , FVector2D( HUDMin.X, HUDMin.Y )
               , FVector2D( HUDMax.X, HUDMin.Y )
               , Color
               , 1.0f );

    DrawLineHUD( Canvas
               , ViewportClient
               , View
               , FVector2D( HUDMax.X, HUDMin.Y )
               , FVector2D( HUDMax.X, HUDMax.Y )
               , Color
               , 1.0f );

    DrawLineHUD( Canvas
               , ViewportClient
               , View
               , FVector2D( HUDMax.X, HUDMax.Y )
               , FVector2D( HUDMin.X, HUDMax.Y )
               , Color
               , 1.0f );

    DrawLineHUD( Canvas
               , ViewportClient
               , View
               , FVector2D( HUDMin.X, HUDMax.Y )
               , FVector2D( HUDMin.X, HUDMin.Y )
               , Color
               , 1.0f );
}

bool
UArianeEditorUVMappingTool::SupportsColorType( EOdysseyPainterEditorColorType ColorType )
{
    return true;
}

FText
UArianeEditorUVMappingTool::GetTooltip() const
{
    return FText( LOCTEXT("ariane-uvmapping-tool.tooltip","UV Mapping Tool") );
}

#undef LOCTEXT_NAMESPACE
