// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

// Ariane Editor headers
#include "PathDrawingTool/ArianeEditorPathDrawingTool.h"
#include "ArianeEditor.h"
#include "ArianeEditorUserSettings.h"
#include "ArianeEditorStyle.h"
// Ariane headers
#include "ArianePainting3DComponent.h"
#include "ArianeDrawing.h"
#include "ArianeLayerVector.h"
#include "ArianeLayerFolder.h"
#include "ArianePath.h"
#include "ArianeGroup.h"
#include "ArianeCore.h"
#include "ArianeVertex.h"
#include "ArianeLayerStack.h"
#include "ArianeSegmentCubic.h"

// Unreal headers
#include "Subsystems/EditorActorSubsystem.h"
#include "SceneView.h"
#include "Math/UnrealMathUtility.h"
#include "IStylusState.h"
#include "InteractiveToolManager.h"

#define LOCTEXT_NAMESPACE "ArianeEditor"

UArianeEditorPathDrawingTool::~UArianeEditorPathDrawingTool()
{
}

UArianeEditorPathDrawingTool::UArianeEditorPathDrawingTool()
    : Size( 10.0 )
    , bShowSizeIndicator ( true )
    , bPressureSensitivity( true )
    , LineType ( EArianePathLineType::Flat )
    , SegmentType ( EArianeEditorPathDrawingToolSegmentType::CubicBezier )
    , TracingFidelityPercent( 90.0f )
    , MaterialInterface ( nullptr )
    , EditedPath(nullptr)
    , Cursor( EMouseCursor::Type::Crosshairs )
{
    Icon = FArianeEditorStyle::Get().GetBrush( "ArianeEditor.ToolsTab.PathDrawing64");

    PathTracer.SetTracingWidth( (100.0f - TracingFidelityPercent) / 100.f * 10.f );

    bHasContextMenu = true;
}

void
UArianeEditorPathDrawingTool::Init( FArianeEditor* InEditor )
{
    const UArianeEditorUserSettings* Settings = GetDefault<UArianeEditorUserSettings>();

    Super::Init( InEditor );

    MaterialInterface = Settings->GetDefaultPathDrawingMaterial();
}

FArianeGroup*
UArianeEditorPathDrawingTool::GetParentGroup( UArianeLayerVector* VectorLayer )
{
    TArray<FArianeObject*>& SelectedObjects = VectorLayer->GetDrawing()->GetSelectedObjects();

    if( SelectedObjects.Num() == 1 )
    {
       if( SelectedObjects[0]->GetClass() == FArianeGroup::StaticClass() )
       {
           return static_cast<FArianeGroup*>(SelectedObjects[0]);
       }
    }

    return VectorLayer->GetDrawing()->GetRootGroup();
}

bool
UArianeEditorPathDrawingTool::OnMouseDown( FEditorViewportClient* ViewportClient
                                         , FSceneView* View
                                         , const FKey& iKey
                                         , const FArianePointerState& PointerState
                                         , bool iRepeat )
{
    const UArianeEditorUserSettings* Settings = GetDefault<UArianeEditorUserSettings>();

    PreviousSegment = CurrentSegment = nullptr;

    if( iKey == EKeys::LeftMouseButton )
    {
        UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();
        ::ULIS::FColor color = Editor->GetPaintColor();
        ::ULIS::FColor rgba8 = color.ToFormat( ::ULIS::eFormat::Format_RGBA8 );
        FColor ueColor = FColor( rgba8.R8(), rgba8.G8(), rgba8.B8(), rgba8.A8() );

        GetToolManager()->BeginUndoTransaction(LOCTEXT("ariane-path-drawing-tool.draw-path","Draw Path"));

        if( Painting3DComponent )
        {
            //painting3DComponent->PrintPointers();
            UArianeLayerStack* LayerStack = Painting3DComponent->GetLayerStack();
            UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(LayerStack->GetCurrentLayer());

            if( VectorLayer )
            {
                // choose between the root group and the selected group if any
                FArianeGroup* ParentGroup = GetParentGroup( VectorLayer );
                int PathNumber = VectorLayer->GetDrawing()->GetInstancedObjects().Num();

                VectorLayer->GetDrawing()->Modify();

                EditedPath = VectorLayer->GetDrawing()->AllocPath( MaterialInterface
                                                                   , *(FString( "Path_" ) + FString::FromInt( PathNumber ))
                                                                   , EArianeAllocationModel::InstancedStruct );

                ParentGroup->AppendChild( EditedPath, FArianeObject::ETransformPolicy::KeepRelative );
                EditedPath->UpdateTransform();
                EditedPath->SetColor( ueColor );
                EditedPath->SetLineType( LineType );

                switch ( SegmentType )
                {
                    case EArianeEditorPathDrawingToolSegmentType::CubicBezier :
                        PathTracer.AttachPath( EditedPath );
                    break;

                    default :
                    break;
                }

                PlotVertex( ViewportClient, PointerState, true );
                //PlotVertex( ViewportClient, FArianePointerState( PointerState.ViewportX + 100, PointerState.ViewportY + 100 ), true );
            }
        }

        return true;
    }

    return false;
}

void
UArianeEditorPathDrawingTool::OnMouseHover( FEditorViewportClient* ViewportClient
                                          , FSceneView* View
                                          , const FArianePointerState& State )
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());

        if( VectorLayer )
        {
            FPlane DrawingPlane = GetDrawingPlane( ViewportClient, nullptr );
            FVector RayOrigin, RayDirection;
            FVector IntersectAt;
            FVector2D ViewportPosition = FVector2D( ViewportClient->Viewport->GetMouseX()
                                                  , ViewportClient->Viewport->GetMouseY() );

            DeprojectViewportPosition( View
                                     , ViewportPosition
                                     , RayOrigin
                                     , RayDirection );

            Cursor =( FArianeCore::IntersectPlane( DrawingPlane
                                                  , RayOrigin
                                                  , RayDirection
                                                  , IntersectAt ) ) ? EMouseCursor::Type::Crosshairs
                                                                           : EMouseCursor::Type::SlashedCircle;
        }
    }
}

bool
UArianeEditorPathDrawingTool::GetCursor( EMouseCursor::Type& OutCursor )
{
    OutCursor = Cursor;

    return true;
}

void
//UArianeEditorTool::OnTick(float DeltaTime)
UArianeEditorPathDrawingTool::RenderHUD(IToolsContextRenderAPI* RenderAPI)
{
    if  ( Editor->GetShowGrid() )
    {
        RenderDrawingGrid( RenderAPI );
    }
}

void
UArianeEditorPathDrawingTool::PlotVertex( FEditorViewportClient* ViewportClient
                                        , const FArianePointerState& PointerState
                                        , bool bInteractive )
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();
    FSceneViewFamilyContext ViewFamily( FSceneViewFamily::ConstructionValues( ViewportClient->Viewport
                                                                            , ViewportClient->GetScene()
                                                                            , ViewportClient->EngineShowFlags ) );
    // Note: View is not allocated, it will be destroyed by Unreal at the end of the scope
    FSceneView* View = ViewportClient->CalcSceneView( &ViewFamily );
    double Radius = bPressureSensitivity ? ( Size * 0.5f * PointerState.Pressure )
                                         : ( Size * 0.5f );
    FVector2D PlotAt = FVector2D( PointerState.ViewportX, PointerState.ViewportY );
    static FVector2D PreviousPlotAt = FVector2D( -1, -1 );

    if( Painting3DComponent )
    {
        //painting3DComponent->PrintPointers();
        UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());

        if( VectorLayer )
        {
            UArianeDrawing* Image = VectorLayer->GetDrawing();
            const FTransform& PathTransform = EditedPath->GetTransform();
            // note: we could do that at MouseDown
            FPlane DrawingPlane = GetDrawingPlane( ViewportClient, nullptr );
            FVector RayOrigin, RayDirection;
            FVector IntersectAt;
            FVector2D ViewportPosition = FVector2D( PointerState.ViewportX
                                                  , PointerState.ViewportY );

            DeprojectViewportPosition( View
                                     , ViewportPosition
                                     , RayOrigin
                                     , RayDirection );

            if( FArianeCore::IntersectPlane( DrawingPlane, RayOrigin, RayDirection, IntersectAt ) )
            {
                FVector localCoords = PathTransform.Inverse().TransformFVector4( IntersectAt );
                FVector localNormal = PathTransform.Inverse().TransformVector( FVector( DrawingPlane ) );
                FArianeVertex *Vertex0 = EditedPath->GetVertices().Num() ? EditedPath->GetVertices().Last()
                                                                         : nullptr;

///////////////////////
/*
FArianeVertex* TestVertex0 = EditedPath->AllocVertex( localCoords, localNormal, Radius );
FArianeVertex* TestVertex1 = EditedPath->AllocVertex( localCoords + FVector(400,0,   0), localNormal, Radius );
FArianeVertex* TestVertex2 = EditedPath->AllocVertex( localCoords + FVector(200,0,-400), localNormal, Radius );

EditedPath->AddVertex( TestVertex0 );
EditedPath->AddVertex( TestVertex1 );
EditedPath->AddVertex( TestVertex2 );

EditedPath->AddSegment( EditedPath->AllocCubicSegment( TestVertex0
                                                     , TestVertex0->GetPosition().X
                                                     , TestVertex0->GetPosition().Y
                                                     , TestVertex0->GetPosition().Z + 200
                                                     , TestVertex1->GetPosition().X
                                                     , TestVertex1->GetPosition().Y
                                                     , TestVertex1->GetPosition().Z + 200
                                                     , TestVertex1 ) );

EditedPath->AddSegment( EditedPath->AllocCubicSegment( TestVertex1
                                                     , TestVertex1->GetPosition().X
                                                     , TestVertex1->GetPosition().Y
                                                     , TestVertex1->GetPosition().Z - 200
                                                     , TestVertex1->GetPosition().X
                                                     , TestVertex2->GetPosition().Y
                                                     , TestVertex2->GetPosition().Z
                                                     , TestVertex2 ) );
*/
///////////////////////

                                            // if both points are at the same location, the segment will have length 0
                                            // which will result in a broken continuity (angled continuity). Quick-fix to prevent this
                if( ( Vertex0 == nullptr ) || ( ( PreviousPlotAt - PlotAt ).Length() > 2.0f ) )
                {
                    if( Vertex0 == nullptr )
                    {
                        Vertex0 = EditedPath->AllocVertex( localCoords
                                                         , localNormal
                                                         , Radius
                                                         , EArianeAllocationModel::InstancedStruct );

                        Vertex0->EnableHandleAlignment( FArianeVertex::EHandleAlignmentPolicy::None );

                        EditedPath->AddVertex( Vertex0 );

                        // the mouse down point is the first point of the stroke, or else the tracer
                        // starts on the first drag point, which can be several pixels away with a mouse
                        if( SegmentType == EArianeEditorPathDrawingToolSegmentType::CubicBezier )
                        {
                            CurrentSegment = PathTracer.Trace( View
                                                             , nullptr
                                                             , Vertex0
                                                             , nullptr
                                                             , ViewportPosition
                                                             , localCoords
                                                             , localNormal
                                                             , Radius );
                        }
                    }
                    else
                    {
                        switch ( SegmentType )
                        {
                            case EArianeEditorPathDrawingToolSegmentType::Polyline :
                            {
                                FArianeVertex *Vertex1 = EditedPath->AllocVertex( localCoords
                                                                                , localNormal
                                                                                , Radius
                                                                                , EArianeAllocationModel::InstancedStruct );

                                Vertex1->EnableHandleAlignment( FArianeVertex::EHandleAlignmentPolicy::None );

                                EditedPath->AddVertex( Vertex1 );

                                FArianeSegment *Segment = EditedPath->AllocCubicSegment( Vertex0
                                                                                       , Vertex0->GetPosition()
                                                                                       , Vertex1->GetPosition()
                                                                                       , Vertex1
                                                                                       , EArianeAllocationModel::InstancedStruct );

                                EditedPath->AddSegment( Segment );
                            }
                            break;

                            case EArianeEditorPathDrawingToolSegmentType::CubicBezier :
                            {
                                FArianeSegmentCubic* CurrentCubicSegment = static_cast<FArianeSegmentCubic*>(CurrentSegment);

                                FArianeSegment* NewSegment = PathTracer.Trace( View
                                                                             , PreviousSegment
                                                                             , CurrentCubicSegment ? CurrentCubicSegment->GetVertex(0)
                                                                                                   : Vertex0
                                                                             , CurrentCubicSegment
                                                                             , ViewportPosition
                                                                             , localCoords
                                                                             , localNormal
                                                                             , Radius );

                                if( NewSegment != CurrentSegment )
                                {
                                    PreviousSegment = CurrentSegment;
                                    CurrentSegment = NewSegment;
                                }
                            }
                            break;

                            default :
                            break;
                        }
                    }

                    PreviousPlotAt = PlotAt;
                }
            }

            Painting3DComponent->Update( bInteractive );
        }
    }
}

bool
UArianeEditorPathDrawingTool::OnMouseDrag( FEditorViewportClient* ViewportClient
                                         , FSceneView* View
                                         , const FKey& iKey
                                         , const FArianePointerState& PointerState )
{
    if( iKey == EKeys::LeftMouseButton )
    {
        PlotVertex( ViewportClient, PointerState, true );
    }

    return false;
}

bool
UArianeEditorPathDrawingTool::OnMouseUp( FEditorViewportClient* ViewportClient
                                       , FSceneView* View
                                       , const FKey& iKey
                                       , const FArianePointerState& PointerState )
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();

    if( iKey == EKeys::LeftMouseButton )
    {
        // EditedPath is only allocated at mouse down when the current layer is a vector layer
        if( ( Painting3DComponent ) && ( EditedPath ) )
        {
            UArianeDrawing* Image = EditedPath->GetDrawing();
            FArianeVertex *Vertex0 = EditedPath->GetVertices().Num() ? EditedPath->GetVertices().Last()
                                                                     : nullptr;
            FVector2D ViewportPosition = FVector2D( PointerState.ViewportX
                                                  , PointerState.ViewportY );
            switch ( SegmentType )
            {
                case EArianeEditorPathDrawingToolSegmentType::CubicBezier :
                {
                    PathTracer.Flush( View
                                    , Vertex0
                                    , nullptr );
                }
                break;

                default :
                break;
            }

            if( EditedPath->GetSegments().Num() == 0 )
            {
                EditedPath->GetParent()->RemoveChild( EditedPath, true );
            }

            Painting3DComponent->Update( false );
        }

        // The stroke is over: don't keep a pointer an undo could invalidate
        EditedPath = nullptr;

        GetToolManager()->EndUndoTransaction();

        return true;
    }

    if( iKey == EKeys::RightMouseButton )
    {

        return false;
    }

    return false;
}

void
UArianeEditorPathDrawingTool::DrawCircleHUD( FCanvas* Canvas
                                           , FEditorViewportClient* ViewportClient
                                           , FSceneView* View
                                           , const FVector2D& IgnoredHUDCoords
                                           , double Radius
                                           , const FLinearColor& Color
                                           , float Thickness )
{
    FPlane DrawingPlane = GetDrawingPlane( ViewportClient, nullptr );
    FVector RayOrigin, RayDirection;
    FVector IntersectAt;
    FVector2D ViewportPosition = FVector2D( ViewportClient->GetCachedMouseX()
                                          , ViewportClient->GetCachedMouseY() );
    DeprojectViewportPosition( View
                             , ViewportPosition
                             , RayOrigin
                             , RayDirection );

    if( FArianeCore::IntersectPlane( DrawingPlane, RayOrigin, RayDirection, IntersectAt ) )
    {
        // display a disc in flat mode, a "sphere" in tube mode (a disc facing the camera).
        FPlane CirclePlane = ( LineType == EArianePathLineType::Flat ) ? DrawingPlane
                                                                       : FPlane( IntersectAt, View->GetViewDirection() );
        const int32 NumSegments = 64;
        double StepAngle = ( 2.0f * UE_PI ) / NumSegments;
        double Angle = StepAngle;
        FVector AxisU;
        FVector AxisV;

        CirclePlane.GetNormal().FindBestAxisVectors( AxisU, AxisV );

        FVector P0World = IntersectAt + ( Radius * AxisU );
        FVector2D P0HUD;
        bool P0Projected = WorldToHUD( ViewportClient
                                     , View
                                     , P0World
                                     , P0HUD );

        for (int32 Index = 0; Index < NumSegments; Index++, Angle += StepAngle )
        {
            FVector P1World = IntersectAt + ( Radius * FMath::Cos( Angle ) * AxisU )
                                          + ( Radius * FMath::Sin( Angle ) * AxisV );
            FVector2D P1HUD;
            bool P1Projected = WorldToHUD( ViewportClient
                                         , View
                                         , P1World
                                         , P1HUD );

            if( P0Projected && P1Projected )
            {
                DrawLineHUD( Canvas
                           , ViewportClient
                           , View
                           , P0HUD
                           , P1HUD
                           , Color
                           , Thickness );
            }

            P0HUD = P1HUD;
            P0Projected = P1Projected;
        }
    }
}

void
UArianeEditorPathDrawingTool::DrawToolHUD ( FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI )
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();
    FEditorViewportClient* ViewportClient = GetActiveViewportClient();
    FSceneViewFamilyContext ViewFamily( FSceneViewFamily::ConstructionValues( ViewportClient->Viewport
                                                                            , ViewportClient->GetScene()
                                                                            , ViewportClient->EngineShowFlags ) );
    // Note: View is not allocated, it will be destroyed by Unreal at the end of the scope
    FSceneView* View = ViewportClient->CalcSceneView( &ViewFamily );
    //FLinearColor FgColor = GetForegroundColor();
    //FLinearColor BgColor = GetBackgroundColor();
    FLinearColor HcColor = GetHighlightColor();
    FVector2D MousePosition = FVector2D( ViewportClient->GetCachedMouseX()
                                       , ViewportClient->GetCachedMouseY() );

     // picking circle
    if( bShowSizeIndicator )
    {
        DrawCircleHUD( Canvas
                     , ViewportClient
                     , View
                     , FVector2D( ViewportClient->GetCachedMouseX()
                                , ViewportClient->GetCachedMouseY() )
                     , Size * 0.5f
                     , HcColor
                     , 1.0f );
    }
}

bool
UArianeEditorPathDrawingTool::SupportsColorType( EOdysseyPainterEditorColorType ColorType )
{
    return true;
}

void
UArianeEditorPathDrawingTool::PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent)
{
    const UArianeEditorUserSettings* Settings = GetDefault<UArianeEditorUserSettings>();

    Super::PostEditChangeProperty(PropertyChangedEvent);
    FName PropertyName = PropertyChangedEvent.GetPropertyName();
    FName MemberPropertyName = PropertyChangedEvent.GetMemberPropertyName();

    if( PropertyName == GET_MEMBER_NAME_CHECKED(UArianeEditorPathDrawingTool, TracingFidelityPercent) )
    {
        PathTracer.SetTracingWidth( (100.0f - TracingFidelityPercent) / 100.f * 10.f );
    }

    if( PropertyName == GET_MEMBER_NAME_CHECKED(UArianeEditorPathDrawingTool, MaterialInterface) )
    {
        if( MaterialInterface == nullptr )
        {
            MaterialInterface = Settings->GetDefaultPathDrawingMaterial();
        }
    }

    return Super::PostEditChangeProperty( PropertyChangedEvent );
}

void
UArianeEditorPathDrawingTool::ExtendContextMenu( FMenuBuilder& menu )
{
/*
    UEditorActorSubsystem* editorActorSubsystem = GEditor->GetEditorSubsystem<UEditorActorSubsystem>();

    menu.AddMenuEntry(
          LOCTEXT("ariane-path-drawing-tool.context-menu.add-painting3D-component.name", "Add Painting3D component")
        , LOCTEXT("ariane-path-drawing-tool.context-menu.add-painting3D-component.tooltip", "Add Painting3D component")
        , FSlateIcon()
        , FUIAction( FExecuteAction::CreateRaw( Editor
                                              , &FArianeEditor::AddPainting3DComponent
                                              , editorActorSubsystem->GetSelectedLevelActors() ) ) );
*/
}

#undef LOCTEXT_NAMESPACE
