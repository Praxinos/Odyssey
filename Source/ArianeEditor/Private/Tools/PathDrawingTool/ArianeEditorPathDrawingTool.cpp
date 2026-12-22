// IDDN.FR.001.060015.016.S.X.2019.000.00000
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
#include "Editor.h"
#include "Materials/Material.h"
#include "Subsystems/EditorActorSubsystem.h"
#include "SceneView.h"
#include "Math/UnrealMathUtility.h"
#include "IStylusState.h"
#include "InteractiveToolManager.h"

#define LOCTEXT_NAMESPACE "ArianeEditor"

UArianeEditorPathDrawingTool::~UArianeEditorPathDrawingTool()
{
    // the camera idle ticker captures this
    ClearCameraIdleTicker();
}

UArianeEditorPathDrawingTool::UArianeEditorPathDrawingTool()
    : Size( 10.0 )
    , bShowSizeIndicator ( true )
    , bPressureSensitivity( true )
    , bRecordPressureProfile( true )
    , LineType ( EArianePathLineType::Flat )
    , SegmentType ( EArianeEditorPathDrawingToolSegmentType::CubicBezier )
    , TracingFidelityPercent( 90.0f )
    , MaterialInterface ( nullptr )
    , EditedPath(nullptr)
    , Cursor( EMouseCursor::Type::Crosshairs )
{
    Icon = FArianeEditorStyle::Get().GetBrush( "ArianeEditor.ToolsTab.PathDrawing64");

    PathTracer.SetTracingWidth( (100.0f - TracingFidelityPercent) / 100.f * 10.f );
    PathTracer.SetRecordPressureProfile( bPressureSensitivity && bRecordPressureProfile );

    bHasContextMenu = true;
}

void
UArianeEditorPathDrawingTool::Init( FArianeEditor* InEditor )
{
    const UArianeEditorUserSettings* Settings = GetDefault<UArianeEditorUserSettings>();

    Super::Init( InEditor );

    MaterialInterface = Settings->GetDefaultPathDrawingMaterial();
}

void
UArianeEditorPathDrawingTool::Activate()
{
    Super::Activate();

    BindEditorDelegates();
    Reset();
}

void
UArianeEditorPathDrawingTool::Inactivate()
{
    UnbindEditorDelegates();

    Super::Inactivate();
}

void
UArianeEditorPathDrawingTool::Reset()
{
    ResetQuadTree();
}

void
UArianeEditorPathDrawingTool::ResetQuadTree()
{
    FEditorViewportClient* ViewportClient = GetActiveViewportClient();
    UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(GetCurrentLayer());

    // without a stroke mode the tree is useless. Without a vector layer it would keep pointing
    // to the segments of a layer that may have been destroyed
    if( ( StrokeMode == EArianeEditorPathDrawingToolStrokeMode::None ) || ( VectorLayer == nullptr ) )
    {
        delete SegmentQuadTree;
        SegmentQuadTree = nullptr;
        // a default-constructed buffer has an empty rect: GetDepth always fails
        DepthBuffer = FArianeEditorLinearDepthBuffer();
    }
    else if( ViewportClient )
    {
        FSceneViewFamilyContext ViewFamily( FSceneViewFamily::ConstructionValues( ViewportClient->Viewport
                                                                                , ViewportClient->GetScene()
                                                                                , ViewportClient->EngineShowFlags ) );
        // Note: View is not allocated, it will be destroyed by Unreal at the end of the scope
        FSceneView* View = ViewportClient->CalcSceneView( &ViewFamily );
        TArray<FArianeObject*> MappedTrees = { VectorLayer->GetDrawing()->GetRootGroup() };
        TArray<FArianeSegment*> Segments;

        MakeSegmentQuadTree( ViewportClient, View, MappedTrees, true );

        FArianeObject::Traverse( VectorLayer->GetDrawing()->GetRootGroup()
                               , FArianeObject::ETraversalPolicy::AllChildren
                               , [ &Segments ]( FArianeObject* Object ) -> FArianeObject::ETraversalReturnValue
        {
            if( Object->GetClass() == FArianePath::StaticClass() )
            {
                Segments.Append( static_cast<FArianePath*>( Object )->GetSegments() );
            }

            return FArianeObject::ETraversalReturnValue::Continue;
        } );

        // the whole viewport, like the quad tree: off-screen triangles are rejected by Build
        DepthBuffer.Build( View, View->UnscaledViewRect, Segments );
    }
}

void
UArianeEditorPathDrawingTool::OnCameraMoved( const FVector& Location, const FRotator& Rotation, ELevelViewportType ViewportType, int32 ViewIndex )
{
    ClearCameraIdleTicker();

    // the quad tree is in screen space: rebuild it once the camera is idle (mousewheel has no begin/end events)
    CameraIdleTickerHandle = FTSTicker::GetCoreTicker().AddTicker( FTickerDelegate::CreateLambda( [this]( float )
                                                                   {
                                                                       CameraIdleTickerHandle.Reset();

                                                                       // The tree is the drawing before the stroke: rebuilt during a stroke, it would hold
                                                                       // the stroke's segments and GetWayPoints would cross the stroke with itself.
                                                                       // The stroke's final Update( false ) rebuilds it
                                                                       if( EditedPath == nullptr )
                                                                       {
                                                                           ResetQuadTree();
                                                                       }

                                                                       return false;
                                                                   } )
                                                                 , 0.1f ); // 100 ms
}

void
UArianeEditorPathDrawingTool::ClearCameraIdleTicker()
{
    if( CameraIdleTickerHandle.IsValid() )
    {
        FTSTicker::GetCoreTicker().RemoveTicker( CameraIdleTickerHandle );
        CameraIdleTickerHandle.Reset();
    }
}

void
UArianeEditorPathDrawingTool::OnPre3DPaintingComponentSelectionChanged()
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        UnbindComponentDelegates( Painting3DComponent );
    }
}

void
UArianeEditorPathDrawingTool::OnPost3DPaintingComponentSelectionChanged()
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        BindComponentDelegates( Painting3DComponent );
    }

    Reset();
}

void
UArianeEditorPathDrawingTool::OnPostPainting3DComponentUpdate( bool bInteractive, UArianePainting3DComponent* Painting3DComponent )
{
    // interactive updates come at each drag event of a stroke: the tree is rebuilt once, at the final update
    if( bInteractive == false )
    {
        Reset();
    }
}

void
UArianeEditorPathDrawingTool::OnPreLayerStackSelectionChanged( UArianeLayerStack* LayerStack )
{
    UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(LayerStack->GetCurrentLayer());

    if( VectorLayer )
    {
        UnbindVectorLayerDelegates( VectorLayer );
    }
}

void
UArianeEditorPathDrawingTool::OnPostLayerStackSelectionChanged( UArianeLayerStack* LayerStack )
{
    UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(LayerStack->GetCurrentLayer());

    if( VectorLayer )
    {
        BindVectorLayerDelegates( VectorLayer );
    }

    // the current layer may have changed: the quad tree must follow it
    Reset();
}

void
UArianeEditorPathDrawingTool::OnPreLayerStackHierarchyChanged( UArianeLayerStack* LayerStack )
{
    UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(LayerStack->GetCurrentLayer());

    if( VectorLayer )
    {
        UnbindVectorLayerDelegates( VectorLayer );
    }
}

void
UArianeEditorPathDrawingTool::OnPostLayerStackHierarchyChanged( UArianeLayerStack* LayerStack )
{
    UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(LayerStack->GetCurrentLayer());

    if( VectorLayer )
    {
        BindVectorLayerDelegates( VectorLayer );
    }

    // a removed or moved layer may change the current layer or destroy the mapped segments
    Reset();
}

void
UArianeEditorPathDrawingTool::OnPostDrawingChanged( UArianeLayerVector* VectorLayer )
{
    Reset();
}

void
UArianeEditorPathDrawingTool::BindVectorLayerDelegates( UArianeLayerVector* VectorLayer )
{
    VectorLayer->OnPostDrawingChangedDelegate().AddUObject( this, &UArianeEditorPathDrawingTool::OnPostDrawingChanged, VectorLayer );
}

void
UArianeEditorPathDrawingTool::UnbindVectorLayerDelegates( UArianeLayerVector* VectorLayer )
{
    VectorLayer->OnPostDrawingChangedDelegate().RemoveAll( this );
}

void
UArianeEditorPathDrawingTool::BindLayerStackDelegates( UArianeLayerStack* LayerStack )
{
    UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(LayerStack->GetCurrentLayer());

    LayerStack->OnPreSelectionChangedDelegate().AddUObject( this, &UArianeEditorPathDrawingTool::OnPreLayerStackSelectionChanged, LayerStack );
    LayerStack->OnPostSelectionChangedDelegate().AddUObject( this, &UArianeEditorPathDrawingTool::OnPostLayerStackSelectionChanged, LayerStack );
    LayerStack->OnPreHierarchyChangedDelegate().AddUObject( this, &UArianeEditorPathDrawingTool::OnPreLayerStackHierarchyChanged, LayerStack );
    LayerStack->OnPostHierarchyChangedDelegate().AddUObject( this, &UArianeEditorPathDrawingTool::OnPostLayerStackHierarchyChanged, LayerStack );

    if( VectorLayer )
    {
        BindVectorLayerDelegates( VectorLayer );
    }
}

void
UArianeEditorPathDrawingTool::UnbindLayerStackDelegates( UArianeLayerStack* LayerStack )
{
    UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(LayerStack->GetCurrentLayer());

    LayerStack->OnPreSelectionChangedDelegate().RemoveAll( this );
    LayerStack->OnPostSelectionChangedDelegate().RemoveAll( this );
    LayerStack->OnPreHierarchyChangedDelegate().RemoveAll( this );
    LayerStack->OnPostHierarchyChangedDelegate().RemoveAll( this );

    if( VectorLayer )
    {
        UnbindVectorLayerDelegates( VectorLayer );
    }
}

void
UArianeEditorPathDrawingTool::BindComponentDelegates( UArianePainting3DComponent* Painting3DComponent )
{
    Painting3DComponent->OnPostUpdateDelegate().AddUObject( this
                                                          , &UArianeEditorPathDrawingTool::OnPostPainting3DComponentUpdate
                                                          , Painting3DComponent );

    BindLayerStackDelegates( Painting3DComponent->GetLayerStack() );
}

void
UArianeEditorPathDrawingTool::UnbindComponentDelegates( UArianePainting3DComponent* Painting3DComponent )
{
    Painting3DComponent->OnPostUpdateDelegate().RemoveAll( this );

    UnbindLayerStackDelegates( Painting3DComponent->GetLayerStack() );
}

void
UArianeEditorPathDrawingTool::BindEditorDelegates()
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();

    Editor->OnPre3DPaintingComponentSelectionChangedDelegate().AddUObject( this, &UArianeEditorPathDrawingTool::OnPre3DPaintingComponentSelectionChanged );
    Editor->OnPost3DPaintingComponentSelectionChangedDelegate().AddUObject( this, &UArianeEditorPathDrawingTool::OnPost3DPaintingComponentSelectionChanged );
    FEditorDelegates::OnEditorCameraMoved.AddUObject( this, &UArianeEditorPathDrawingTool::OnCameraMoved );
    // An undo recreates the drawing objects: no selection notification when a component is selected
    FEditorDelegates::PostUndoRedo.AddUObject( this, &UArianeEditorPathDrawingTool::Reset );

    if( Painting3DComponent )
    {
        BindComponentDelegates( Painting3DComponent );
    }
}

void
UArianeEditorPathDrawingTool::UnbindEditorDelegates()
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();

    Editor->OnPre3DPaintingComponentSelectionChangedDelegate().RemoveAll( this );
    Editor->OnPost3DPaintingComponentSelectionChangedDelegate().RemoveAll( this );
    FEditorDelegates::OnEditorCameraMoved.RemoveAll( this );
    FEditorDelegates::PostUndoRedo.RemoveAll( this );

    if( Painting3DComponent )
    {
        UnbindComponentDelegates( Painting3DComponent );
    }

    // would rebuild the quad tree after the tool is inactivated
    ClearCameraIdleTicker();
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

    // an FBox2D() starts at (0,0): the rectangle would always reach the viewport's corner
    DragRect = FBox2D( ForceInit );
    DragRect += FVector2D( PointerState.ViewportX, PointerState.ViewportY );

    if( iKey == EKeys::LeftMouseButton )
    {
        UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();
        ::ULIS::FColor color = Editor->GetPaintColor();
        ::ULIS::FColor rgba8 = color.ToFormat( ::ULIS::eFormat::Format_RGBA8 );
        FColor ueColor = FColor( rgba8.R8(), rgba8.G8(), rgba8.B8(), rgba8.A8() );

        if( Painting3DComponent )
        {
            //painting3DComponent->PrintPointers();
            UArianeLayerStack* LayerStack = Painting3DComponent->GetLayerStack();
            UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(LayerStack->GetCurrentLayer());

            if( VectorLayer )
            {
                // the transaction only exists while a path is being drawn, it is ended in OnMouseUp
                GetToolManager()->BeginUndoTransaction(LOCTEXT("ariane-path-drawing-tool.draw-path","Draw Path"));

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

double // T
UArianeEditorPathDrawingTool::IntersectSegment( FSceneView* View
                                              , const FVector& Point0WorldPosition
                                              , const FVector2D& Point0ScreenPosition
                                              , double Point0T
                                              , const FVector& Point1WorldPosition
                                              , const FVector2D& Point1ScreenPosition
                                              , double Point1T
                                              , FArianeSegment* Segment
                                              , FVector& OutCrossedWorldPosition
                                              , FVector& OutStrokeWorldPosition )
{
    const FTransform& OwnerTransform = Segment->GetOwner()->GetTransform();

    for( const FArianeSegment::FFraction& Fraction : Segment->GetFractions() )
    {
        FVector FractionP0WorldPoition = OwnerTransform.TransformPosition( Fraction.Steps[0]->Point->GetPosition() );
        FVector FractionP1WorldPoition = OwnerTransform.TransformPosition( Fraction.Steps[1]->Point->GetPosition() );
        FVector2D FractionP0ScreenPosition;
        FVector2D FractionP1ScreenPosition;

        if( WorldToScreen( View, FractionP0WorldPoition, FractionP0ScreenPosition )
         && WorldToScreen( View, FractionP1WorldPoition, FractionP1ScreenPosition ) )
        {
            // first test, 2D
            if( FArianeCore::IntersectSegment( Point0ScreenPosition
                                             , Point1ScreenPosition
                                             , FractionP0ScreenPosition
                                             , FractionP1ScreenPosition
                                             , nullptr
                                             , nullptr ) )
            {
                FVector RayOrigin, RayDirection;

                // Now perform a plane intersection for accurate perspective intersection finding. the test above is 2D. This is 3D
                DeprojectViewportPosition( View, FractionP1ScreenPosition, RayOrigin, RayDirection );

                // the cutting plane contains the crossed fraction and goes into the depth.
                // A ray direction instead of the view location keeps it valid in orthographic views
                FPlane CuttingPlane = FPlane( FractionP0WorldPoition, FractionP1WorldPoition, FractionP1WorldPoition + RayDirection );

                // where the stroke crosses the plane, as a parameter of the stroke
                double StrokeT = FMath::RayPlaneIntersectionParam( Point0WorldPosition, ( Point1WorldPosition - Point0WorldPosition ), CuttingPlane );

                if( ( StrokeT >= 0.0 ) && ( StrokeT <= 1.0 ) )
                {
                    FVector StrokeRayOrigin, StrokeRayDirection;

                    // the crossed point itself: the crossed fraction meets the plane that contains the stroke
                    DeprojectViewportPosition( View, Point1ScreenPosition, StrokeRayOrigin, StrokeRayDirection );

                    FPlane StrokePlane = FPlane( Point0WorldPosition, Point1WorldPosition, Point1WorldPosition + StrokeRayDirection );
                    double FractionT = FMath::RayPlaneIntersectionParam( FractionP0WorldPoition, ( FractionP1WorldPoition - FractionP0WorldPoition ), StrokePlane );

                    OutCrossedWorldPosition = FractionP0WorldPoition + ( FractionP1WorldPoition - FractionP0WorldPoition ) * FractionT;
                    OutStrokeWorldPosition = Point0WorldPosition + ( Point1WorldPosition - Point0WorldPosition ) * StrokeT;

                    // StrokeT will allow us to sort the intersections in order
                    return Point0T + ( Point1T - Point0T ) * StrokeT;
                }
            }
        }
    }

    return -1.0;
}

void
UArianeEditorPathDrawingTool::GetWayPoints( FEditorViewportClient* ViewportClient
                                          , FSceneView* View
                                          , FArianeVertex* FromVertex
                                          , FArianeSegment* FromSegment
                                          , FArianeVertex* ToVertex
                                          , bool bRebuildTopology
                                          , TArray<FWayPoint>& OutWayPoints
                                          , TArray<int32>& OutIntersectionIndices )
{
    TArray<FArianeSegment*> PickedSegments;
    FArianeVertex* ChainVertex = FromVertex;
    FArianeSegment* ChainSegment = FromSegment;
    FArianeSegment* LastChainSegment = FromSegment;
    double CumulT = 0.0;
    TArray<FArianeVertex*> AddedVertices;
    TArray<FArianeSegment*> AddedSegments;
    TArray<FArianeSegment*> RemovedSegments;

    if( SegmentQuadTree )
    {
        SegmentQuadTree->PickSegmentsInRect( View, DragRect, PickedSegments );
    }

    while( ChainSegment && ( ChainVertex != ToVertex ) )
    {
        const FTransform& OwnerTransform = ChainSegment->GetOwner()->GetTransform();
        FArianeVertex* NextVertex = ChainSegment->GetOtherVertex( ChainVertex );
        FArianeSegment* NextSegment = NextVertex->GetOtherSegment( ChainSegment );

        // the vertex starting this segment
        OutWayPoints.Emplace( ChainVertex, ChainSegment, ChainSegment->GetVertexT( ChainVertex ), CumulT );

        for( const FArianeSegment::FFraction& Fraction : ChainSegment->GetFractions() )
        {
            FVector P0WorldPoition = OwnerTransform.TransformPosition( Fraction.Steps[0]->Point->GetPosition() );
            FVector P1WorldPoition = OwnerTransform.TransformPosition( Fraction.Steps[1]->Point->GetPosition() );
            FVector2D P0ScreenPosition;
            FVector2D P1ScreenPosition;

            if( WorldToScreen( View, P0WorldPoition, P0ScreenPosition )
             && WorldToScreen( View, P1WorldPoition, P1ScreenPosition ) )
            {
                for( FArianeSegment* PickedSgment : PickedSegments )
                {
                    FVector CrossedWorldPosition;
                    FVector StrokeWorldPosition;
                    double ChainSegmentT = IntersectSegment( View
                                                           , P0WorldPoition
                                                           , P0ScreenPosition
                                                           , Fraction.Steps[0]->T
                                                           , P1WorldPoition
                                                           , P1ScreenPosition
                                                           , Fraction.Steps[1]->T
                                                           , PickedSgment
                                                           , CrossedWorldPosition
                                                           , StrokeWorldPosition );

                    // At T = 0 or 1 the crossing is on a vertex of the stroke: it would cut a zero-length
                    // segment, and its CumulT ties with that vertex, which the sort may place on the wrong side
                    if( ( ChainSegmentT > 0.0 ) && ( ChainSegmentT < 1.0 ) )
                    {
                        OutWayPoints.Emplace( ChainSegment, ChainSegmentT, CumulT + ChainSegmentT, CrossedWorldPosition, StrokeWorldPosition );
                    }
                }
            }
        }

        LastChainSegment = ChainSegment;
        ChainSegment = NextSegment;
        ChainVertex = NextVertex;
        CumulT += 1.0;
    }

    // the vertex ending the stroke, on its last segment
    OutWayPoints.Emplace( ToVertex, LastChainSegment, LastChainSegment->GetVertexT( ToVertex ), CumulT );

    // the crossings are collected segment by segment, in the order of the picked segments:
    // sort them along the stroke
    OutWayPoints.Sort( []( const FWayPoint& A, const FWayPoint& B )
    {
        return A.CumulT < B.CumulT;
    } );

    // the indices are taken after the sort, they would point to other waypoints otherwise
    for( int32 i = 0; i < OutWayPoints.Num(); i++ )
    {
        FWayPoint& WayPoint = OutWayPoints[i];

        if( WayPoint.OriginalVertex )
        {
            WayPoint.AssignedVertex = WayPoint.OriginalVertex;
        }
        else
        {
            OutIntersectionIndices.Add( i );

            if( bRebuildTopology )
            {
                // placed by Extract
                WayPoint.AssignedVertex = EditedPath->AllocVertex( FVector::Zero()
                                                                 , FVector::Zero()
                                                                 , 0.0
                                                                 , EArianeAllocationModel::InstancedStruct );

                AddedVertices.Add( WayPoint.AssignedVertex );
            }
        }
    }

    if( bRebuildTopology && OutIntersectionIndices.Num() )
    {
        for( int32 i = 0; i < OutWayPoints.Num() - 1; i++ )
        {
            const FWayPoint& WayPoint0 = OutWayPoints[i];
            const FWayPoint& WayPoint1 = OutWayPoints[i + 1];

            // between two original vertices the segment is kept
            if( ( WayPoint0.OriginalVertex == nullptr ) || ( WayPoint1.OriginalVertex == nullptr ) )
            {
                // WayPoint1 is on the same segment, or is the vertex ending it
                double T1 = ( WayPoint1.Segment == WayPoint0.Segment ) ? WayPoint1.SegmentT
                                                                       : WayPoint0.Segment->GetVertexT( WayPoint1.OriginalVertex );

                // always extracted from the original segment, with its own T: no T to adjust
                AddedSegments.Add( WayPoint0.Segment->Extract( EditedPath
                                                             , WayPoint0.AssignedVertex
                                                             , WayPoint0.SegmentT
                                                             , WayPoint1.AssignedVertex
                                                             , T1
                                                             , EArianeAllocationModel::InstancedStruct ) );
                RemovedSegments.AddUnique( WayPoint0.Segment );
            }
        }

        // Process Removing
        for( FArianeSegment* RemovedSegment : RemovedSegments )
        {
            EditedPath->RemoveSegment( RemovedSegment, true );
        }

        // Process Adding
        for( FArianeVertex* AddedVertex : AddedVertices )
        {
            EditedPath->AddVertex( AddedVertex );
        }

        for( FArianeSegment* AddedSegment : AddedSegments )
        {
            EditedPath->AddSegment( AddedSegment );
        }

        // the chains are only rebuilt by the path update: the reprojection walks them right after
        EditedPath->FindChains();
    }
}

// static
void
UArianeEditorPathDrawingTool::ReprojectPoint( FSceneView* View
                                            , const FTransform& Transform
                                            , FArianePoint* Point
                                            , const FPlane& Plane )
{
    FVector WorldPosition = Transform.TransformPosition( Point->GetPosition() );
    // in orthographic views all the lines of sight are parallel to the view direction
    FVector LineOfSight = View->IsPerspectiveProjection() ? WorldPosition - FVector( View->ViewMatrices.GetViewOrigin() )
                                                          : View->GetViewDirection();
    FVector ReprojectedWorldPosition = FMath::RayPlaneIntersection( WorldPosition, LineOfSight, Plane );

    Point->SetPosition( Transform.InverseTransformPosition( ReprojectedWorldPosition ) );
}

// static
void
UArianeEditorPathDrawingTool::ReprojectVertex( FSceneView* View
                                             , const FTransform& Transform
                                             , FArianeVertex* Vertex
                                             , const FPlane& Plane
                                             , const FVector& WorldNormal
                                             , double RadiusScale )
{
    ReprojectPoint( View, Transform, Vertex, Plane );
    // same conversion as when the vertices are plotted
    Vertex->SetNormal( Transform.Inverse().TransformVector( WorldNormal ) );
    // the same factor for the whole stroke: the radius ratios of the pressure stay as drawn
    Vertex->SetRadius( Vertex->GetRadius() * RadiusScale );
}

// static
FPlane
UArianeEditorPathDrawingTool::GetRePlane( const FVector& ViewDirection
                                        , const FVector& WorldPosition0
                                        , const FVector& WorldPosition1 )
{
    FVector V0V1 = WorldPosition1 - WorldPosition0;
    // ViewDirection x V0V1 is the normal of the plane through V0V1 seen edge-on (the worst one).
    // V0V1 x that normal turns it by 90° around V0V1: the plane through both points that faces the camera the most
    FVector RePlaneNormal = FVector::CrossProduct( V0V1, FVector::CrossProduct( ViewDirection, V0V1 ) ).GetSafeNormal();
    // same thing: the view direction minus its component along V0V1
    // FVector RePlaneNormal = ( ViewDirection - ( V0V1.GetSafeNormal() * FVector::DotProduct( ViewDirection, V0V1.GetSafeNormal() ) ) ).GetSafeNormal();

    // a null normal: both points are under the same pixel (or are the same point)
    return RePlaneNormal.IsNearlyZero() ? FPlane( WorldPosition0, ViewDirection )
                                        : FPlane( WorldPosition0, RePlaneNormal );
}

// static
double
UArianeEditorPathDrawingTool::GetRadiusScale( const FSceneView* View
                                            , const FVector& StrokeWorldPosition
                                            , const FVector& AnchorWorldPosition )
{
    // in orthographic the depth doesn't change the size on screen
    if( View->IsPerspectiveProjection() == false )
    {
        return 1.0;
    }

    const FVector ViewOrigin = FVector( View->ViewMatrices.GetViewOrigin() );
    const FVector ViewDirection = View->GetViewDirection();

    // the size on screen goes as radius / depth: the radius must follow the depth
    return FVector::DotProduct( AnchorWorldPosition - ViewOrigin, ViewDirection )
         / FVector::DotProduct( StrokeWorldPosition - ViewOrigin, ViewDirection );
}

void
UArianeEditorPathDrawingTool::Reproject( FSceneView* View
                                       , FArianeVertex* FromVertex
                                       , FArianeSegment* FromSegment
                                       , FArianeVertex* ToVertex
                                       , const FPlane& RePlane
                                       , double RadiusScale )
{
    const FTransform& Transform = FromVertex->GetOwner()->GetTransform();
    FVector WorldNormal = FVector( RePlane );
    FArianeVertex* ChainVertex = FromVertex;
    FArianeSegment* ChainSegment = FromSegment;

    ReprojectVertex( View, Transform, ChainVertex, RePlane, WorldNormal, RadiusScale );

    while( ChainVertex != ToVertex )
    {
        FArianeVertex* NextVertex = ChainSegment->GetOtherVertex( ChainVertex );

        // the profile's radii are absolute: same factor as the vertices
        ChainSegment->ScalePressureProfile( RadiusScale );

        // the handles shape the curve between the vertices: they must land on the plane as well
        if( ChainSegment->GetClass() == FArianeSegmentCubic::StaticClass() )
        {
            FArianeSegmentCubic* CubicSegment = static_cast<FArianeSegmentCubic*>( ChainSegment );

            ReprojectPoint( View, Transform, CubicSegment->GetHandle( (uint32) 0 ), RePlane );
            ReprojectPoint( View, Transform, CubicSegment->GetHandle( (uint32) 1 ), RePlane );
        }

        ReprojectVertex( View, Transform, NextVertex, RePlane, WorldNormal, RadiusScale );

        ChainVertex = NextVertex;
        ChainSegment = NextVertex->GetOtherSegment( ChainSegment );
    }
}

bool
UArianeEditorPathDrawingTool::GetDepthWorldPosition( FSceneView* View
                                                   , const FVector& WorldPosition
                                                   , FVector& OutWorldPosition ) const
{
    FVector2D ScreenPosition;
    double Depth;

    if( WorldToScreen( View, WorldPosition, ScreenPosition )
     && DepthBuffer.GetDepth( ScreenPosition, Depth ) )
    {
        // same pixel, at the depth of the path drawn there
        OutWorldPosition = ScreenToWorld( View, ScreenPosition, Depth );

        return true;
    }

    return false;
}

void
UArianeEditorPathDrawingTool::ReprojectFirstPoint( FSceneView* View
                                                 , FArianeVertex* LastVertex
                                                 , const TArray<FWayPoint>& WayPoints
                                                 , const TArray<int32>& IntersectionIndices )
{
    FArianeVertex* FirstVertex = EditedPath->GetChains()[0].LeadingVertex;
    FArianeSegment* FirstSegment = EditedPath->GetChains()[0].Segments[0];
    const FTransform& PathTransform = EditedPath->GetTransform();
    FVector WorldPosition;
    FVector StrokeWorldPosition;
    bool bFound = false;

    // the 3D crossings first: the depth buffer only replaces a missing one
    if( IntersectionIndices.Num() >= 1 )
    {
        const FWayPoint& Intersection = WayPoints[IntersectionIndices[0]];

        WorldPosition = Intersection.CrossedWorldPosition;
        StrokeWorldPosition = Intersection.StrokeWorldPosition;
        bFound = true;
    }
    else
    {
        // the depth is read under the vertex itself
        StrokeWorldPosition = PathTransform.TransformPosition( FirstVertex->GetPosition() );
        bFound = GetDepthWorldPosition( View, StrokeWorldPosition, WorldPosition );
    }

    if( bFound )
    {
        // the depth of the crossed path, not of the stroke
        Reproject( View, FirstVertex, FirstSegment, LastVertex
                 , FPlane( WorldPosition, View->GetViewDirection() )
                 , GetRadiusScale( View, StrokeWorldPosition, WorldPosition ) );
    }
}

void
UArianeEditorPathDrawingTool::ReprojectEndPoints( FSceneView* View
                                                , FArianeVertex* LastVertex
                                                , const TArray<FWayPoint>& WayPoints
                                                , const TArray<int32>& IntersectionIndices )
{
    FArianeVertex* FirstVertex = EditedPath->GetChains()[0].LeadingVertex;
    FArianeSegment* FirstSegment = EditedPath->GetChains()[0].Segments[0];
    const FTransform& PathTransform = EditedPath->GetTransform();
    FVector ViewDirection = View->GetViewDirection();
    FVector WorldPositions[2];
    // the stroke points under the same pixels as WorldPositions
    FVector StrokeWorldPositions[2];
    int32 NumWorldPositions = 0;

    // the 3D crossings first: the depth buffer only replaces the missing ones.
    // 1 crossing: the depth under the last vertex. 0 crossing: the depths under the first and last vertices
    if( IntersectionIndices.Num() >= 1 )
    {
        const FWayPoint& Intersection = WayPoints[IntersectionIndices[0]];

        WorldPositions[NumWorldPositions] = Intersection.CrossedWorldPosition;
        StrokeWorldPositions[NumWorldPositions] = Intersection.StrokeWorldPosition;
        NumWorldPositions++;
    }
    else
    {
        StrokeWorldPositions[NumWorldPositions] = PathTransform.TransformPosition( FirstVertex->GetPosition() );

        if( GetDepthWorldPosition( View, StrokeWorldPositions[NumWorldPositions], WorldPositions[NumWorldPositions] ) )
        {
            NumWorldPositions++;
        }
    }

    if( IntersectionIndices.Num() >= 2 )
    {
        const FWayPoint& Intersection = WayPoints[IntersectionIndices.Last()];

        WorldPositions[NumWorldPositions] = Intersection.CrossedWorldPosition;
        StrokeWorldPositions[NumWorldPositions] = Intersection.StrokeWorldPosition;
        NumWorldPositions++;
    }
    else
    {
        StrokeWorldPositions[NumWorldPositions] = PathTransform.TransformPosition( LastVertex->GetPosition() );

        if( GetDepthWorldPosition( View, StrokeWorldPositions[NumWorldPositions], WorldPositions[NumWorldPositions] ) )
        {
            NumWorldPositions++;
        }
    }

    if( NumWorldPositions >= 1 )
    {
        // a single point: the plane facing the camera through it
        FPlane RePlane = ( NumWorldPositions == 2 ) ? GetRePlane( ViewDirection, WorldPositions[0], WorldPositions[1] )
                                                    : FPlane( WorldPositions[0], ViewDirection );

        Reproject( View, FirstVertex, FirstSegment, LastVertex, RePlane
                 , GetRadiusScale( View, StrokeWorldPositions[0], WorldPositions[0] ) );
    }
}

void
UArianeEditorPathDrawingTool::ReprojectAllPoints( FSceneView* View
                                                , FArianeVertex* LastVertex
                                                , const TArray<FWayPoint>& WayPoints
                                                , const TArray<int32>& IntersectionIndices )
{
    // less than 2 crossings: a single plane, EndPoints completes it with the depth buffer
    if( IntersectionIndices.Num() < 2 )
    {
        ReprojectEndPoints( View, LastVertex, WayPoints, IntersectionIndices );
    }
    else
    {
        const FTransform& Transform = EditedPath->GetTransform();
        FVector ViewDirection = View->GetViewDirection();
        const FWayPoint& FirstIntersection = WayPoints[IntersectionIndices[0]];
        // uniform, as in the other modes
        double RadiusScale = GetRadiusScale( View, FirstIntersection.StrokeWorldPosition, FirstIntersection.CrossedWorldPosition );
        TArray<FPlane> RePlanes;
        FArianeVertex* ChainVertex = EditedPath->GetChains()[0].LeadingVertex;
        FArianeSegment* ChainSegment = EditedPath->GetChains()[0].Segments[0];
        int32 PlaneIndex = 0;
        // the plane changes at the inner crossings only: the first plane also takes the head, the last one the tail
        int32 NextInnerIntersection = 1;

        // one plane per pair of consecutive crossings
        for( int32 i = 0; i < IntersectionIndices.Num() - 1; i++ )
        {
            RePlanes.Add( GetRePlane( ViewDirection
                                    , WayPoints[IntersectionIndices[i]].CrossedWorldPosition
                                    , WayPoints[IntersectionIndices[i + 1]].CrossedWorldPosition ) );
        }

        ReprojectVertex( View, Transform, ChainVertex, RePlanes[0], FVector( RePlanes[0] ), RadiusScale );

        while( ChainVertex != LastVertex )
        {
            FArianeVertex* NextVertex = ChainSegment->GetOtherVertex( ChainVertex );

            // the profile's radii are absolute: same factor as the vertices
            ChainSegment->ScalePressureProfile( RadiusScale );

            // the handles shape the curve of the segment: they go onto the plane of its portion
            if( ChainSegment->GetClass() == FArianeSegmentCubic::StaticClass() )
            {
                FArianeSegmentCubic* CubicSegment = static_cast<FArianeSegmentCubic*>( ChainSegment );

                ReprojectPoint( View, Transform, CubicSegment->GetHandle( (uint32) 0 ), RePlanes[PlaneIndex] );
                ReprojectPoint( View, Transform, CubicSegment->GetHandle( (uint32) 1 ), RePlanes[PlaneIndex] );
            }

            if( ( NextInnerIntersection < IntersectionIndices.Num() - 1 )
             && ( NextVertex == WayPoints[IntersectionIndices[NextInnerIntersection]].AssignedVertex ) )
            {
                // on both planes: the normal in between, so that the shading doesn't break at the joint
                FVector WorldNormal = ( FVector( RePlanes[PlaneIndex] ) + FVector( RePlanes[PlaneIndex + 1] ) ).GetSafeNormal();

                ReprojectVertex( View, Transform, NextVertex, RePlanes[PlaneIndex], WorldNormal, RadiusScale );

                PlaneIndex++;
                NextInnerIntersection++;
            }
            else
            {
                ReprojectVertex( View, Transform, NextVertex, RePlanes[PlaneIndex], FVector( RePlanes[PlaneIndex] ), RadiusScale );
            }

            ChainVertex = NextVertex;
            ChainSegment = NextVertex->GetOtherSegment( ChainSegment );
        }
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

    // EditedPath is only allocated at mouse down when the current layer was a vector layer,
    // the current layer may have changed since
    if( ( Painting3DComponent ) && ( EditedPath ) )
    {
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

bool
UArianeEditorPathDrawingTool::OnMouseDrag( FEditorViewportClient* ViewportClient
                                         , FSceneView* View
                                         , const FKey& iKey
                                         , const FArianePointerState& PointerState )
{
    if( iKey == EKeys::LeftMouseButton )
    {
        DragRect += FVector2D( PointerState.ViewportX, PointerState.ViewportY );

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
        // EditedPath and the undo transaction only exist when the mouse down happened on a vector layer
        if( EditedPath )
        {
            UArianeDrawing* Image = EditedPath->GetDrawing();
            FArianeVertex *LastVertex = EditedPath->GetVertices().Num() ? EditedPath->GetVertices().Last()
                                                                        : nullptr;
            FVector2D ViewportPosition = FVector2D( PointerState.ViewportX
                                                  , PointerState.ViewportY );
            switch ( SegmentType )
            {
                case EArianeEditorPathDrawingToolSegmentType::CubicBezier :
                {
                    PathTracer.Flush( View
                                    , LastVertex
                                    , nullptr );
                }
                break;

                default :
                break;
            }

            if( EditedPath->GetSegments().Num() == 0 )
            {
                // the path is freed here: nothing left to reproject
                EditedPath->GetParent()->RemoveChild( EditedPath, true );
            }
            else if( StrokeMode != EArianeEditorPathDrawingToolStrokeMode::None )
            {
                TArray<FWayPoint> WayPoints;
                TArray<int32> IntersectionIndices;

                GetWayPoints( ViewportClient
                            , View
                            , EditedPath->GetChains()[0].LeadingVertex //FromVertex
                            , EditedPath->GetChains()[0].Segments[0] //FromSegment
                            , LastVertex //ToVertex
                            , StrokeMode == EArianeEditorPathDrawingToolStrokeMode::AllPoints //bRebuildTopology
                            , WayPoints
                            , IntersectionIndices );

                switch( StrokeMode )
                {
                    case EArianeEditorPathDrawingToolStrokeMode::FirstPoint :
                    {
                        ReprojectFirstPoint( View, LastVertex, WayPoints, IntersectionIndices );
                    }
                    break;

                    case EArianeEditorPathDrawingToolStrokeMode::EndPoints :
                    {
                        ReprojectEndPoints( View, LastVertex, WayPoints, IntersectionIndices );
                    }
                    break;

                    case EArianeEditorPathDrawingToolStrokeMode::AllPoints :
                    {
                        ReprojectAllPoints( View, LastVertex, WayPoints, IntersectionIndices );
                    }
                    break;

                    default:
                    break;
                }
            }

            // the component may have been deselected during the stroke, the transaction must be ended anyway
            if( Painting3DComponent )
            {
                Painting3DComponent->Update( false );
            }

            // The stroke is over: don't keep a pointer an undo could invalidate
            EditedPath = nullptr;

            GetToolManager()->EndUndoTransaction();
        }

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

    // Null when the focused viewport was closed, or before any viewport got the focus: no view to draw in
    if( ViewportClient )
    {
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

         // picking circle, hidden while drawing: it would hide the end of the stroke
        if( bShowSizeIndicator && ( EditedPath == nullptr ) )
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

    if( ( PropertyName == GET_MEMBER_NAME_CHECKED(UArianeEditorPathDrawingTool, bPressureSensitivity) )
     || ( PropertyName == GET_MEMBER_NAME_CHECKED(UArianeEditorPathDrawingTool, bRecordPressureProfile) ) )
    {
        // without pressure all the records have the same radius: a profile would be flat
        PathTracer.SetRecordPressureProfile( bPressureSensitivity && bRecordPressureProfile );
    }

    if( PropertyName == GET_MEMBER_NAME_CHECKED(UArianeEditorPathDrawingTool, MaterialInterface) )
    {
        if( MaterialInterface == nullptr )
        {
            MaterialInterface = Settings->GetDefaultPathDrawingMaterial();
        }
    }

    // the quad tree only exists when a stroke mode needs it
    if( PropertyName == GET_MEMBER_NAME_CHECKED(UArianeEditorPathDrawingTool, StrokeMode) )
    {
        ResetQuadTree();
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

FText
UArianeEditorPathDrawingTool::GetTooltip() const
{
    return FText( LOCTEXT("ariane-path-drawing-tool.tooltip","Path Drawing Tool") );
}

bool
UArianeEditorPathDrawingTool::HasRadius() const
{
    return true;
}

double
UArianeEditorPathDrawingTool::GetRadius() const
{
    return Size * 0.5;
}

void
UArianeEditorPathDrawingTool::SetRadius( double Radius )
{
    // Same minimum as the property's ClampMin
    Size = FMath::Max( 0.01, Radius * 2.0 );
}

double
UArianeEditorPathDrawingTool::GetRadiusHUD( FEditorViewportClient* ViewportClient
                                          , FSceneView* View
                                          , const FVector2D& CenterViewportPosition )
{
    // Size is in world units on the drawing plane: measure its projection under the given position
    FPlane DrawingPlane = GetDrawingPlane( ViewportClient, nullptr );
    FVector RayOrigin;
    FVector RayDirection;
    FVector CenterWorld;
    double RadiusHUD = 0.0;

    DeprojectViewportPosition( View, CenterViewportPosition, RayOrigin, RayDirection );

    if( FArianeCore::IntersectPlane( DrawingPlane, RayOrigin, RayDirection, CenterWorld ) )
    {
        FVector2D CenterHUD;
        FVector2D EdgeHUD;

        // Along the camera's right axis: the on-screen radius, whatever the plane's orientation
        if( ( WorldToHUD( ViewportClient, View, CenterWorld, CenterHUD ) )
         && ( WorldToHUD( ViewportClient, View, CenterWorld + ( Size * 0.5 ) * View->GetViewRight(), EdgeHUD ) ) )
        {
            RadiusHUD = FVector2D::Distance( CenterHUD, EdgeHUD );
        }
    }

    return RadiusHUD;
}

#undef LOCTEXT_NAMESPACE
