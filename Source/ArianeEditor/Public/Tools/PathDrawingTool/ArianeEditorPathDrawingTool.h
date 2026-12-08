// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

// Unreal
#include "CoreMinimal.h"
#include "InteractiveToolBuilder.h"
// Ariane Editor Headers
#include "ArianeEditorTool.h"
#include "PathDrawingTool/ArianeEditorPathTracer.h"
#include "ArianeEditorLinearDepthBuffer.h"
// Ariane Headers
#include "ArianePainting3DComponent.h" // for EArianePainting3DGeometryMode
#include "ArianePath.h"

// Odyssey
#include "OdysseyPainterEditorColorType.h"

#include "ArianeEditorPathDrawingTool.generated.h"

class FArianeEditor;
struct FArianePath;

UENUM(BlueprintType)
enum class EArianeEditorPathDrawingToolSegmentType : uint8
{
    Polyline = 0,
    CubicBezier = 1,
};

UENUM()
enum class EArianeEditorPathDrawingToolTracingFidelity: uint8
{
    Lowest  = 10,
    Low     =  8,
    Average =  6,
    High    =  4,
    Higher  =  2,
    Highest =  1
};

UENUM()
enum class EArianeEditorPathDrawingToolStrokeMode: uint8
{
    None,
    FirstPoint,
    EndPoints,
    AllPoints,
};

UCLASS()
class ARIANEEDITOR_API UArianeEditorPathDrawingTool : public UArianeEditorTool
{
GENERATED_BODY()

    struct FIntersection
    {
        FIntersection( FArianeSegment* InSegment, double InSegmentT, double InCumulT, const FVector& InCrossedWorldPosition, const FVector& InStrokeWorldPosition )
            : Segment ( InSegment )
            , SegmentT ( InSegmentT )
            , CumulT ( InCumulT )
            , CrossedWorldPosition( InCrossedWorldPosition )
            , StrokeWorldPosition( InStrokeWorldPosition )
        {
        }

        FArianeSegment* Segment;
        double SegmentT;
        double CumulT;
        // where the stroke crosses the other segment, on that segment: the depth to reproject at
        FVector CrossedWorldPosition;
        // the same crossing on the stroke, under the same pixel: the depth the stroke was drawn at
        FVector StrokeWorldPosition;
    };

public:
    static FString GetStaticType() { return "ArianeEditor_PathDrawingTool"; };
    virtual FString GetType() override { return GetStaticType(); };

public:
    // Destructor
    virtual ~UArianeEditorPathDrawingTool();

    //Constructor
    UArianeEditorPathDrawingTool();

    //Mouse events overrides
    virtual bool OnMouseDown( FEditorViewportClient* iViewportClient
                            , FSceneView* View
                            , const FKey& iKey
                            , const FArianePointerState& State
                            , bool iRepeat = false ) override;
    virtual void OnMouseHover( FEditorViewportClient* iViewportClient
                             , FSceneView* View
                             , const FArianePointerState& State ) override;
    virtual bool OnMouseDrag( FEditorViewportClient* iViewportClient
                            , FSceneView* View
                            , const FKey& iKey
                            , const FArianePointerState& State ) override;
    virtual bool OnMouseUp( FEditorViewportClient* iViewportClient
                          , FSceneView* View
                          , const FKey& iKey
                          , const FArianePointerState& State ) override;
    virtual bool SupportsColorType( EOdysseyPainterEditorColorType ColorType ) override;

    virtual void RenderHUD(IToolsContextRenderAPI* RenderAPI) override;
    virtual void Init( FArianeEditor* InEditor ) override;
    virtual void DrawToolHUD ( FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI ) override;
    virtual bool GetCursor( EMouseCursor::Type& OutCursor ) override;
    virtual void PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent) override;
    virtual FText GetTooltip() const override;
    /** @brief Binds the delegates that keep the segment quad tree up to date, then builds it. */
    virtual void Activate() override;
    /** @brief Unbinds the delegates bound by Activate(). */
    virtual void Inactivate() override;

protected:
    virtual void ExtendContextMenu( FMenuBuilder& menu ) override;

    /**
     * @brief Rebuilds the segment quad tree from the root group of the current vector layer, in the active viewport.
     * The tree is only used by the stroke modes: it is freed when StrokeMode is None or the current layer is not a vector layer.
     */
    void ResetQuadTree();
    /** @brief Rebuilds the quad tree once the camera is idle, so that the next mouse down does not pay for it. */
    void OnCameraMoved( const FVector& Location, const FRotator& Rotation, ELevelViewportType ViewportType, int32 ViewIndex );
    /** @brief Removes the pending camera idle ticker, if any. */
    void ClearCameraIdleTicker();
    /** @brief Unbinds the delegates of the component about to be deselected. */
    void OnPre3DPaintingComponentSelectionChanged();
    /** @brief Binds the delegates of the newly selected component and rebuilds the quad tree. */
    void OnPost3DPaintingComponentSelectionChanged();
    /** @brief Rebuilds the quad tree after a non-interactive update (end of stroke, undo, edits from other tools). */
    void OnPostPainting3DComponentUpdate( bool bInteractive, UArianePainting3DComponent* Painting3DComponent );
    void OnPreLayerStackSelectionChanged( UArianeLayerStack* LayerStack );
    void OnPostLayerStackSelectionChanged( UArianeLayerStack* LayerStack );
    void OnPreLayerStackHierarchyChanged( UArianeLayerStack* LayerStack );
    void OnPostLayerStackHierarchyChanged( UArianeLayerStack* LayerStack );
    void OnPostDrawingChanged( UArianeLayerVector* VectorLayer );
    void BindEditorDelegates();
    void UnbindEditorDelegates();
    void BindComponentDelegates( UArianePainting3DComponent* Painting3DComponent );
    void UnbindComponentDelegates( UArianePainting3DComponent* Painting3DComponent );
    void BindLayerStackDelegates( UArianeLayerStack* LayerStack );
    void UnbindLayerStackDelegates( UArianeLayerStack* LayerStack );
    void BindVectorLayerDelegates( UArianeLayerVector* VectorLayer );
    void UnbindVectorLayerDelegates( UArianeLayerVector* VectorLayer );

    /**
     * @brief Add a new vertex to the current Path. Create a segment between this vertex and the previously created one.
     * @param ViewportClient
     * @param State the state of the input device (mouse or stylus)
     */
    void PlotVertex( FEditorViewportClient* ViewportClient
                   , const FArianePointerState& State
                   , bool bInteractive );
    FArianeGroup* GetParentGroup( UArianeLayerVector* VectorLayer );

    virtual void DrawCircleHUD( FCanvas* Canvas
                              , FEditorViewportClient* ViewportClient
                              , FSceneView* View
                              , const FVector2D& HUDCoords
                              , double Radius
                              , const FLinearColor& Color
                              , float Thickness ) override;

    void GetCrossedWorldPoints( FEditorViewportClient* ViewportClient
                              , FSceneView* View
                              , FArianeVertex* FromVertex
                              , FArianeSegment* FromSegment
                              , FArianeVertex* ToVertex
                              , TArray<FIntersection>& OutCrossedWorldPoints );
    /**
     * Finds where a stroke crosses a segment.
     * @param View                  view in which the crossing is tested
     * @param Point0WorldPosition   stroke start, world space
     * @param Point0ScreenPosition  stroke start, screen space
     * @param Point0T               T of the stroke start
     * @param Point1WorldPosition   stroke end, world space
     * @param Point1ScreenPosition  stroke end, screen space
     * @param Point1T               T of the stroke end
     * @param Segment               crossed segment
     * @param OutCrossedWorldPosition the crossing point on the crossed segment, world space. Only set when the stroke crosses the segment
     * @param OutStrokeWorldPosition the crossing point on the stroke, world space. Only set when the stroke crosses the segment
     * @return the T of the crossing between Point0T and Point1T, -1 when the stroke doesn't cross the segment
     */
    double IntersectSegment( FSceneView* View
                           , const FVector& Point0WorldPosition
                           , const FVector2D& Point0ScreenPosition
                           , double Point0T
                           , const FVector& Point1WorldPosition
                           , const FVector2D& Point1ScreenPosition
                           , double Point1T
                           , FArianeSegment* Segment
                           , FVector& OutCrossedWorldPosition
                           , FVector& OutStrokeWorldPosition );

    /**
     * Moves a point along its line of sight onto a plane: it stays under the same pixel.
     * @param View          view giving the lines of sight
     * @param Transform     transform of the point's owner
     * @param Point         point to move, in the owner's local space
     * @param Plane         destination plane, world space
     */
    static void ReprojectPoint( FSceneView* View
                              , const FTransform& Transform
                              , FArianePoint* Point
                              , const FPlane& Plane );

    /**
     * Moves the vertices and handles of a chain onto a plane, without changing their screen positions.
     * The vertex normals are set to the plane normal.
     * @param View          view giving the lines of sight
     * @param FromVertex    first vertex of the chain
     * @param FromSegment   first segment of the chain, attached to FromVertex
     * @param ToVertex      last vertex of the chain
     * @param RePlane       destination plane, world space
     * @param RadiusScale   factor applied to the vertex radii, to keep the stroke thickness on screen
     */
    void Reproject( FSceneView* View
                  , FArianeVertex* FromVertex
                  , FArianeSegment* FromSegment
                  , FArianeVertex* ToVertex
                  , const FPlane& RePlane
                  , double RadiusScale );

    /**
     * Gets the factor keeping the on-screen thickness of a stroke moved along its lines of sight
     * @param View                  view the stroke is seen from
     * @param StrokeWorldPosition   a point of the stroke before the move, world space
     * @param AnchorWorldPosition   the same point after the move, under the same pixel, world space
     * @return the depth ratio after / before in perspective, 1 in orthographic
     */
    static double GetRadiusScale( const FSceneView* View
                                , const FVector& StrokeWorldPosition
                                , const FVector& AnchorWorldPosition );

    /**
     * Finds the world position of the path drawn under a point, using the depth buffer
     * @param View              view the point is seen from
     * @param WorldPosition     point to look under, world space
     * @param OutWorldPosition  position on the path found under the point, world space. Only set when a path is found
     * @return true when a path is drawn under the point
     */
    bool GetDepthWorldPosition( FSceneView* View
                              , const FVector& WorldPosition
                              , FVector& OutWorldPosition ) const;

    /**
     * FirstPoint stroke mode: moves the edited path onto the plane facing the camera through the first crossed path.
     * Without any 3D crossing, the path drawn under the first vertex is used
     * @param ViewportClient    viewport the stroke was drawn in
     * @param View              view the stroke was drawn in
     * @param LastVertex        last vertex of the edited path
     */
    void ReprojectFirstPoint( FEditorViewportClient* ViewportClient
                            , FSceneView* View
                            , FArianeVertex* LastVertex );

    /**
     * EndPoints stroke mode: moves the edited path onto the plane through the first and last crossed paths, facing the camera the most.
     * The depth buffer replaces the missing crossings: under the last vertex with 1 crossing, under both end vertices with none
     * @param ViewportClient    viewport the stroke was drawn in
     * @param View              view the stroke was drawn in
     * @param LastVertex        last vertex of the edited path
     */
    void ReprojectEndPoints( FEditorViewportClient* ViewportClient
                           , FSceneView* View
                           , FArianeVertex* LastVertex );

public:
    UPROPERTY( EditAnywhere
             , Category = PathDrawingTool )
    EArianeEditorPathDrawingToolStrokeMode StrokeMode;

    UPROPERTY( EditAnywhere
             , Category = PathDrawingTool
             , meta = ( ToolTip = "Size"
                      , ClampMin = "0.01"
                      , LinearDeltaSensitivity = "15"
                      , Delta = "0.1"
                      , UIMin = "0.01" ) )
    double Size;

    UPROPERTY( EditAnywhere
             , Category = PathDrawingTool
             , meta=( DisplayName = "Size indicator"
                    , ToolTip = "Show a circle indicating the brush size" ) )
    bool bShowSizeIndicator;

    UPROPERTY( EditAnywhere
             , Category = PathDrawingTool )
    bool bPressureSensitivity;

    UPROPERTY( EditAnywhere
             , Category = PathDrawingTool )
    EArianePathLineType LineType;

    UPROPERTY( EditAnywhere
             , Category = PathDrawingTool )
    EArianeEditorPathDrawingToolSegmentType SegmentType;

    UPROPERTY( EditAnywhere
                , Category = PathDrawingTool
                , meta=( DisplayName = "Tracing Fidelity"
                       , ToolTip = "Tracing Fidelity"
                       , UIMin = "0"
                       , ClampMin = "0"
                       , UIMax = "100"
                       , ClampMax = "100"
                       , Units = Percent ) )
    float TracingFidelityPercent;

    UPROPERTY( EditAnywhere
             , Category = PathDrawingTool )
    UMaterialInterface* MaterialInterface;


protected:
    FArianePath* EditedPath;
    FArianeEditorPathTracer PathTracer;
    FArianeSegment* PreviousSegment;
    FArianeSegment* CurrentSegment;
    EMouseCursor::Type Cursor;
    // Rebuilds the quad tree once the camera is idle: mousewheel moves have no begin/end events
    FTSTicker::FDelegateHandle CameraIdleTickerHandle;
    FBox2D DragRect;
    // Depth of the paths of the current layer, rebuilt with the quad tree. Used when the stroke doesn't cross enough paths
    FArianeEditorLinearDepthBuffer DepthBuffer;
};
