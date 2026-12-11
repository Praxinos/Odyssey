// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

// Unreal
#include "CoreMinimal.h"
#include "EditorViewportClient.h"
#include "Framework/MultiBox/MultiBoxExtender.h"
#include "InteractiveTool.h"
#include "BaseBehaviors/BehaviorTargetInterfaces.h"
// Ariane Editor
#include "ArianePointerState.h"
#include "ArianeEditorHUD.h"
// OdysseyHeaders
#include "OdysseyPainterEditorColorType.h"
#include "StylusInputHandler.h"
// Common
#include <chrono>

#include "ArianeEditorTool.generated.h"

class UToolMenu;
class FArianeEditor;
struct FArianeVertex;
struct FArianeSegment;
struct FArianeSegmentCubic;
struct FArianeObject;
struct FArianePath;
struct FArianeCycle;
struct FArianePoint;
struct FArianeHandleSegment;
class FSceneView;
class FStylusState;
struct FSlateBrush;
class UArianeLayer;
class UArianeLayerVector;
class FArianeEditorToolInputProcessor;
class FUICommandInfo;

UCLASS(Abstract)
class ARIANEEDITOR_API UArianeEditorTool : public UInteractiveTool
                                         , public IClickDragBehaviorTarget
                                         , public IHoverBehaviorTarget
                                         , public FOdysseyStylusInputHandler
{
    GENERATED_BODY()

public:
    enum class eStylusEventFence
    {
        kNone,
        kStylusUp,
        kStylusDown,
    };

    struct FSegmentQuadTreeEntry
    {
        FArianeSegment* Segment;
        FBox2D ScreenRect;

        FSegmentQuadTreeEntry( FArianeSegment* InSegment, const FBox2D& InScreenRect )
        {
            Segment = InSegment;
            ScreenRect = InScreenRect;
        }
    };

    struct ARIANEEDITOR_API FSegmentQuadTree
    {
        public:
           ~FSegmentQuadTree();
           FSegmentQuadTree( const FBox2D& InRect
                           , uint32 MaxSegmentsPerQuad
                           , TArray<FSegmentQuadTreeEntry>& InSegmentQuadTreeEntries
                           , uint32 Depth
                           , uint32 MaxDepth );

            void Build( uint32 MaxSegmentsPerQuad
                      , TArray<FSegmentQuadTreeEntry>& ParentPointQuadTreeEntries
                      , uint32 Depth
                      , uint32 MaxDepth );

            void PickSegments( FEditorViewportClient* ViewportClient
                             , FSceneView* View
                             , const FVector2D& ScreenMousePosition
                             , double SelectionRadius
                             , TArray<FArianeSegment*>& OutPickedSegments );

            void PickSegmentsInRect( FSceneView* View
                                   , const FBox2D& ScreenPickingRect
                                   , TArray<FArianeSegment*>& OutPickedSegments );

        private:
            TArray<FSegmentQuadTreeEntry> SegmentQuadTreeEntries;
            FSegmentQuadTree* Children[4];
            FBox2D ScreenRect;
    };

    struct FPointQuadTreeEntry
    {
        FArianePoint* Point;
        FVector2D ScreenPosition;

        FPointQuadTreeEntry( FArianePoint* InPoint, const FVector2D& InScreenPosition )
        {
            Point = InPoint;
            ScreenPosition = InScreenPosition;
        }
    };

    struct ARIANEEDITOR_API FPointQuadTree
    {
        public:
           ~FPointQuadTree();
           FPointQuadTree( const FIntRect& InRect
                         , uint32 MaxPointsPerQuad
                         , TArray<FPointQuadTreeEntry>& PointQuadTreeEntries
                         , uint32 Depth
                         , uint32 MaxDepth );

            void Build( uint32 MaxPointsPerQuad
                      , TArray<FPointQuadTreeEntry>& ParentPointQuadTreeEntries
                      , uint32 Depth
                      , uint32 MaxDepth );

            void PickPoints( const FVector2D& HUDPosition
                           , double SelectionRadius
                           , TArray<FArianePoint*>& OutPickedPoints );
        private:
            TArray<FPointQuadTreeEntry> PointQuadTreeEntries;
            FPointQuadTree* Children[4];
            FIntRect Rect;
    };

    struct FPickingFlags
    {
        public:
            FPickingFlags& SetPathVertex()        { PathVertex         = true; return *this; };
            FPickingFlags& SetPathSegment()       { PathSegment        = true; return *this; };
            FPickingFlags& SetPathSegmentHandle() { PathSegmentHandle  = true; return *this; };
            FPickingFlags& SetPathVertexHandle()  { PathVertexHandle   = true; return *this; };

        public:
            bool PathVertex         : 1 = 0;
            bool PathSegment        : 1 = 0;
            bool PathSegmentHandle  : 1 = 0;
            bool PathVertexHandle   : 1 = 0;
    };

public:
    // Destructor
    virtual ~UArianeEditorTool();

    //Constructor
    UArianeEditorTool();

public:
    virtual FString GetType() { return FString(); };

public:
    // UInteractiveTool::Setup
    virtual void Setup() override;
    // UInteractiveTool::Shutdown
    virtual void Shutdown( EToolShutdownType ShutdownType ) override;

    // Implements IClickDragBehaviorTarget::CanBeginClickSequence
    virtual FInputRayHit CanBeginClickDragSequence(const FInputDeviceRay& PressPos) override;
    // Implements IClickDragBehaviorTarget::OnClickPress
    virtual void OnClickPress(const FInputDeviceRay& PressPos) override;
    // Implements IClickDragBehaviorTarget::OnClickDrag
    virtual void OnClickDrag(const FInputDeviceRay& DragPos) override;
    // Implements IClickDragBehaviorTarget::OnClickRelease
    virtual void OnClickRelease(const FInputDeviceRay& ReleasePos) override;
    // Implements IClickDragBehaviorTarget::OnTerminateDragSequence
    virtual void OnTerminateDragSequence()override;

    // Implements IHoverBehaviorTarget::FInputRayHit
    virtual FInputRayHit BeginHoverSequenceHitTest(const FInputDeviceRay& PressPos) override;
    // Implements IHoverBehaviorTarget::OnBeginHover
    virtual void OnBeginHover(const FInputDeviceRay& DevicePos) override;
    // Implements IHoverBehaviorTarget::OnUpdateHover
    virtual bool OnUpdateHover(const FInputDeviceRay& DevicePos) override;
    // Implements IHoverBehaviorTarget::OnEndHover
    virtual void OnEndHover() override;

    // Implements UInteractiveTool::Render for rendering in 3D space. The tools implement RenderHUD
    virtual void Render(IToolsContextRenderAPI* RenderAPI) override;
    // Draws the tool HUD (vertices, handles...). Not called while the Sequencer plays or scrubs
    virtual void RenderHUD(IToolsContextRenderAPI* RenderAPI);

    //Mouse events
    virtual bool OnMouseDown( FEditorViewportClient* iViewportClient
                            , FSceneView* View
                            , const FKey& iKey
                            , const FArianePointerState& State
                            , bool iRepeat = false );
    virtual void OnMouseHover( FEditorViewportClient* iViewportClient
                             , FSceneView* View
                             , const FArianePointerState& State );
    virtual bool OnMouseDrag( FEditorViewportClient* iViewportClient
                            , FSceneView* View
                            , const FKey& iKey
                            , const FArianePointerState& State );
    virtual bool OnMouseUp( FEditorViewportClient* iViewportClient
                          , FSceneView* View
                          , const FKey& iKey
                          , const FArianePointerState& State );
    virtual bool OnMouseClick( FEditorViewportClient* iViewportClient
                             , FSceneView* View
                             , const FKey& iKey
                             , const FArianePointerState& State );

    virtual bool OnMouseEnter( FEditorViewportClient* ViewportClient,
                               FViewport* Viewport,
                               int32 x,
                               int32 y );

    virtual bool OnMouseLeave( FEditorViewportClient* ViewportClient,
                               FViewport* Viewport );

    // Implements UInteractiveTool::DrawHUD for overlay drawing in 2D space. The tools implement DrawToolHUD
    virtual void DrawHUD ( FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI ) override;
    // Draws the tool 2D overlay. Not called while the Sequencer plays or scrubs
    virtual void DrawToolHUD ( FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI );

    /** Get the tool's tooltip */
    virtual FText GetTooltip() const;
    /** Is the tool activable ? */
    virtual bool IsActivable() const;
    /** Is the tool activated ? */
    virtual bool IsActivated() const;

    /** Callback for when the tool is activated */
    virtual void Activate();
    /** Callback for when the tool is inactivated */
    virtual void Inactivate();

    virtual bool SupportsColorType( EOdysseyPainterEditorColorType ColorType );

    /**
     * @brief Set the editor
     * @param InEditor
     */
    virtual void Init( FArianeEditor* InEditor );

    /**
     * @brief Get the current mouse cursor to display
     * @return the current mouse cursor to display
     */
    virtual bool GetCursor( EMouseCursor::Type& OutCursor );


    bool ProcessKeyUpGlobal(const FKeyEvent& InKeyEvent);
    bool ProcessKeyDownGlobal(const FKeyEvent& InKeyEvent);

    // For global key press events
    virtual bool OnKeyUpGlobal(const FKeyEvent& InKeyEvent);
    virtual bool OnKeyDownGlobal(const FKeyEvent& InKeyEvent);

public:
    // UInteractiveTool
    virtual void OnTick(float DeltaTime) override;

private:
    /** FOdysseyStylusInputHandler Overrides and utilities */
    virtual void OnPacket(const UE::StylusInput::FStylusInputPacket& iPacket, UE::StylusInput::IStylusInputInstance* iInstance) override;
    void StartStylusInputRecord(const FKey& iMouseButton);
    void StopStylusInputRecord();
    void ReadStylusInput(eStylusEventFence iUntilEventType = eStylusEventFence::kNone);
    FArianePointerState StylusPacketToArianePointerState(const UE::StylusInput::FStylusInputPacket& iPacket);

    /**
     * @brief Called instead of OnMouseDown by the mouse and stylus paths: starts the radius mode when the SetToolRadius shortcut is held, otherwise forwards to the tool
     * @param ViewportClient
     * @param View
     * @param Key the pressed mouse button
     * @param State the pointer state
     */
    void HandleMouseDown( FEditorViewportClient* ViewportClient
                        , FSceneView* View
                        , const FKey& Key
                        , const FArianePointerState& State );

    /**
     * @brief Called instead of OnMouseDrag by the mouse and stylus paths: sets the radius in radius mode, otherwise forwards to the tool
     * @param ViewportClient
     * @param View
     * @param Key the pressed mouse button
     * @param State the pointer state
     */
    void HandleMouseDrag( FEditorViewportClient* ViewportClient
                        , FSceneView* View
                        , const FKey& Key
                        , const FArianePointerState& State );

    /**
     * @brief Called instead of OnMouseUp by the mouse and stylus paths: ends the radius mode and restores the cursor, otherwise forwards to the tool
     * @param ViewportClient
     * @param View
     * @param Key the released mouse button
     * @param State the pointer state
     */
    void HandleMouseUp( FEditorViewportClient* ViewportClient
                      , FSceneView* View
                      , const FKey& Key
                      , const FArianePointerState& State );

    /**
     * @brief Draws the radius being adjusted: a circle with a cross, centered where the drag started
     * @param Canvas
     */
    void DrawRadiusAdjustmentHUD( FCanvas* Canvas );

protected:
    void PopupContextMenu();
    TSharedPtr<SWidget> CreateContextMenu();
    virtual void ExtendContextMenu( FMenuBuilder& menu );

    /**
     * @brief Get a layer's drawing plane
     * @param ViewportClient
     * @param VectorLayer the layer from get the plane from
     */
    FPlane GetDrawingPlane( FEditorViewportClient* ViewportClient, FVector* OutPlaneWorldPosition );

    /**
     * @brief Get the active viewport client
     * @return the active viewport client
     */
    FEditorViewportClient* GetActiveViewportClient();

    /**
     * @brief Shows or hides the selection display in all level viewports (see bHideSelectionOutline)
     * @param bVisible true to show it, false to hide it
     */
    void SetSelectionDisplayVisible( bool bVisible );

    /**
     * @brief Tells whether any level viewport shows the selection display
     */
    bool IsSelectionDisplayVisible() const;

    /**
     * @brief Draw the drawing grid
     * @param RenderAPI
     * @param VectorLayer
     */
    void RenderDrawingGrid( IToolsContextRenderAPI* RenderAPI );

    /**
     * @brief Get the current layer
     * @return the current layer if any Painting3DActor and a layer are selected
     */
    UArianeLayer* GetCurrentLayer();

    /** Is the tool allowed to act on the viewport ? */
    virtual bool CanDraw();

   /**
     * @brief converts screen position to HUD position (i.e with DPI scaling)
     * @param ViewportClient
     * @param ScreenPosition
     */
    static FVector2D ScreenToHUD( FEditorViewportClient* ViewportClient, const FVector2D& ScreenPosition );

    static bool WorldToPixel( FSceneView* View, const FVector& WorldPosition, FVector2D& OutHUDPosition );
    /**
     * @brief same as FSceneView::DeprojectFVector2D but keeps the sub-pixel part of the position
     * @param View
     * @param ViewportPosition in pixels, same space as FSceneView::WorldToPixel
     * @param OutRayOrigin
     * @param OutRayDirection normalized
     */
    static void DeprojectViewportPosition( const FSceneView* View
                                         , const FVector2D& ViewportPosition
                                         , FVector& OutRayOrigin
                                         , FVector& OutRayDirection );
    static bool WorldToScreen( FSceneView* View, const FVector& WorldPosition, FVector2D& OutScreenPosition );
    /**
     * @brief reverse of WorldToScreen: rebuilds the world position seen under a screen position at a given depth
     * @param View
     * @param ScreenPosition in pixels, same space as FSceneView::WorldToPixel
     * @param Depth linear view depth, in world units along the view direction (see FArianeEditorLinearDepthBuffer)
     * @return the world position
     */
    static FVector ScreenToWorld( const FSceneView* View
                                , const FVector2D& ScreenPosition
                                , double Depth );
    static bool WorldToHUD( FEditorViewportClient* ViewportClient
                          , FSceneView* View
                          , const FVector& WorldPosition
                          , FVector2D& OutHUDPosition );
    bool AreAllGlobalPressedKeysModifierKeys();

    /**
     * @brief Tells whether the key of one of the command's active chords (primary or secondary) is held right now, modifiers ignored
     * @param Command the command, e.g. FArianeEditorCommands::Get().SetToolRadius
     * @return true if the key is held
     */
    bool IsCommandHeld( const TSharedPtr<FUICommandInfo>& Command ) const;

    /**
     * @brief Tells whether the tool has a radius, set by dragging while the SetToolRadius shortcut is held
     * @return false by default
     */
    virtual bool HasRadius() const { return false; }

    /**
     * @brief Get the tool's radius
     * @return the radius, in the tool's own unit
     */
    virtual double GetRadius() const { return 0.0; }

    /**
     * @brief Set the tool's radius, the tool clamps it
     * @param Radius the radius, in the tool's own unit
     */
    virtual void SetRadius( double Radius ) {}

/* Gary

    virtual bool OnMouseClick(const FOdysseyPoint& iPointInTexture, const FKey& iKey );
    virtual bool OnMouseDoubleClick(const FOdysseyPoint& iPointInTexture, const FKey& iKey);
    virtual bool OnKeyDown(const FKey& iKey);
    virtual bool OnKeyUp(const FKey& iKey);
    // For global key press events
    virtual bool OnKeyUpGlobal(const FKeyEvent& InKeyEvent);
    virtual bool OnKeyDownGlobal(const FKeyEvent& InKeyEvent);
*/
    FVector GetCenterFromSelection();

public:
    virtual void ExtendToolbar( UToolMenu* iToolMenu );

/* Gary
    virtual void BindShortcuts(TSharedPtr<FUICommandList> iCommandList);
    virtual void ExtendMenu( TSharedRef<FExtender> iExtender );
    virtual TSharedPtr<FOdysseyHUDElement> GetHUD();
*/

protected:
    virtual void PropertyChanged(const FName& iPropertyName);
    virtual void PropertyChanged(const FName& iPropertyName, const FName& iMemberPropertyName, bool iIsInteractive);
    virtual void PostPropertyChanged(const FName& iPropertyName, bool iIsInteractive);

protected:
    // UObject overrides
    virtual void PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent) override;
    virtual void PostTransacted(const FTransactionObjectEvent& iTransactionEvent) override;
    virtual void PostInitProperties() override;
    virtual void PostDuplicate(EDuplicateMode::Type DuplicateMode) override;

protected:
    // Temp
    void FlushStylusInput();
    void ListenStylusInput();
    void IgnoreStylusInput();

    // Segment Picking
protected:
    static void MapPathSegments( FEditorViewportClient* ViewportClient
                               , FSceneView* View
                               , FArianePath* Path
                               , const FBox2D& Rect
                               , TArray<FSegmentQuadTreeEntry>& OutSegmentQuadTreeEntries );
    static void MapSegments( FEditorViewportClient* ViewportClient
                           , FSceneView* View
                           , FArianeObject* Object
                           , const FBox2D& Rect
                           , TArray<FSegmentQuadTreeEntry>& OutSegmentQuadTreeEntries );

    void MakeSegmentQuadTree( FEditorViewportClient* ViewportClient
                            , FSceneView* View
                            , TArray<FArianeObject*> MappedTrees
                            , bool bFocusedObjectsOnly );

    bool PickPathSegments( FEditorViewportClient* ViewportClient
                         , FSceneView* View
                         , FArianePath* Path
                         , const FVector2D& HUDPosition
                         , double PickingRadius
                         , TArray<FArianeSegment*>& OutPickedVertices
                         , const FPickingFlags& PickingFlags );

    // Point Picking
protected:
    static void MapPath( FEditorViewportClient* ViewportClient
                       , FSceneView* View
                       , FArianePath* Path
                       , const FIntRect& Rect
                       , TArray<FPointQuadTreeEntry>& OutPointQuadTreeEntries );
    static void MapPoints( FEditorViewportClient* ViewportClient
                         , FSceneView* View
                         , FArianeObject* Object
                         , const FIntRect& Rect
                         , TArray<FPointQuadTreeEntry>& OutPointQuadTreeEntries );

    void MakePointQuadTree( FEditorViewportClient* ViewportClient
                          , FSceneView* View
                          , TArray<FArianeObject*> MappedTrees
                          , bool bFocusedObjectsOnly );

    bool PickPathPoints( FEditorViewportClient* ViewportClient
                       , FSceneView* View
                       , FArianePath* Path
                       , const FVector2D& ScreenPosition
                       , double PickingRadius
                       , TArray<FArianeVertex*>& OutPickedVertices
                       , TArray<FArianeHandleSegment*>& OutPickedHandles
                       , const FPickingFlags& PickingFlags );


protected:
    FVector2D WorldToPlane( const FVector& WorldPosition, const FPlane& ProjectionPlane );
    static void GetVertexHandlePositions( FArianeVertex* Vertex, FVector OutVertexHandlePositions[2] );
    // Removes the paths with their subtrees. A path with an ancestor in the list is skipped: removing the
    // ancestor already frees it
    static void RemovePaths( const TArray<FArianePath*>& Paths );

    // HUD
protected:
    void DrawLineHUD( FCanvas* Canvas
                    , FEditorViewportClient* ViewportClient
                    , FSceneView* View
                    , const FVector2D& HUDCoordsP0
                    , const FVector2D& HUDCoordsP1
                    , const FLinearColor& Color
                    , float Thickness );
    void DraweOutlinedLineHUD( FCanvas* Canvas
                             , FEditorViewportClient* ViewportClient
                             , FSceneView* View
                             , const FVector2D& HUDCoordsP0
                             , const FVector2D& HUDCoordsP1
                             , const FLinearColor& Color
                             , float Thickness );
    void DrawVertexHUD( FCanvas* Canvas
                      , FEditorViewportClient* ViewportClient
                      , FSceneView* View
                      , FArianeVertex* Vertex
                      , const FLinearColor& FgColor
                      , const FLinearColor& BgColor
                      , const FLinearColor& HcColor
                      , const FArianeEditorHUD::FDrawingFlags& HUDDrawingFlags );
    void DrawCubicSegmentHUD( FCanvas* Canvas
                            , FEditorViewportClient* ViewportClient
                            , FSceneView* View
                            , FArianeSegmentCubic* CubicSegment
                            , const FLinearColor& FgColor
                            , const FLinearColor& BgColor
                            , const FLinearColor& HcColor
                            , const FArianeEditorHUD::FDrawingFlags& HUDDrawingFlags );
    void DrawSegmentHUD( FCanvas* Canvas
                       , FEditorViewportClient* ViewportClient
                       , FSceneView* View
                       , FArianeSegment* CubicSegment
                       , const FLinearColor& FgColor
                       , const FLinearColor& BgColor
                       , const FLinearColor& HcColor
                       , const FArianeEditorHUD::FDrawingFlags& HUDDrawingFlags );
    void DrawPathHUD( FCanvas* Canvas
                    , FEditorViewportClient* ViewportClient
                    , FSceneView* View
                    , FArianePath* Path
                    , const FLinearColor& FgColor
                    , const FLinearColor& BgColor
                    , const FLinearColor& HcColor
                    , const FArianeEditorHUD::FDrawingFlags& HUDDrawingFlags );
    void DrawCycleHUD( FCanvas* Canvas
                     , FEditorViewportClient* ViewportClient
                     , FSceneView* View
                     , FArianeCycle* Cycle
                     , const FLinearColor& FgColor
                     , const FLinearColor& BgColor
                     , const FLinearColor& HcColor
                     , float LineThickness
                     , const FArianeEditorHUD::FDrawingFlags& HUDDrawingFlags );

    virtual void DrawCircleHUD( FCanvas* Canvas
                              , FEditorViewportClient* ViewportClient
                              , FSceneView* View
                              , const FVector2D& HUDCoords
                              , double Radius
                              , const FLinearColor& Color
                              , float Thickness );

    /**
     * @brief Get the radius drawn while it is adjusted, in HUD pixels
     * @param ViewportClient
     * @param View
     * @param CenterViewportPosition the circle center, in viewport pixels
     * @return GetRadius() by default, for tools whose radius is already in HUD pixels
     */
    virtual double GetRadiusHUD( FEditorViewportClient* ViewportClient
                               , FSceneView* View
                               , const FVector2D& CenterViewportPosition );

    FLinearColor GetForegroundColor();
    FLinearColor GetBackgroundColor();
    FLinearColor GetHighlightColor();

public:
    FArianeEditor* GetEditor() const;

    /**
     * @brief Tells whether a radius drag is in progress
     * @return true between the down and the up of a drag started with the SetToolRadius shortcut held
     */
    bool IsAdjustingRadius() const;

protected:
    /** Patch (kinda): Stylus state and time of last event, so that we can have a little control for differentiating mouse and stylus events */
    std::chrono::steady_clock::time_point   StylusLastEventTime;

    bool bIsRecordingStylus = false;
    bool bIsStylusDown = false;
    bool bIsFocused = false;

protected:
    TSharedPtr<FArianeEditorToolInputProcessor> InputProcessor;
    FArianeEditor* Editor;
    TSharedPtr<FUICommandList> CommandList;
    bool bHasContextMenu;
    bool bInited;
    TSet<FKey> GlobalPressedKeys;
    FKey PressedKey;
    // Temp
    FPointQuadTree* PointQuadTree;
    FSegmentQuadTree* SegmentQuadTree;
    // The selection display gets in the way of drawing: hidden while a tool is active, unless the tool sets this to false
    bool bHideSelectionOutline;

private:
    // Radius mode: a drag started while the SetToolRadius shortcut is held sets the radius instead of using the tool
    bool bIsAdjustingRadius;
    double RadiusAtDown;
    // Viewport pixels
    FVector2D MousePositionAtDown;
    // Position of the last down or drag: OnTerminateDragSequence has no position to release at
    FArianePointerState LastPointerState;

// HUD Tiles
protected:
    UTexture* VertexTexture;
    UTexture* VertexContourTexture;
    UTexture* HandleTexture;
    UTexture* LineOutlinedTexture;
    // Translucent vertex color material, depth tested unlike the engine gizmo one so the drawings stay in front
    UMaterialInterface* GridBackgroundMaterial;

public:
    const FSlateBrush* Icon;
};

// define bitwise op
//ENUM_CLASS_FLAGS(FArianeHUD::EModeFlags)
