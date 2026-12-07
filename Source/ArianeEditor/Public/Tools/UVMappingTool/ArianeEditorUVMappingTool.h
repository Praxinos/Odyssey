// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

// Unreal
#include "CoreMinimal.h"
#include "InteractiveToolBuilder.h"
// Ariane Editor Headers
#include "ArianeEditorTool.h"
#include "ArianeEditorUVMappingToolBuilder.h" // that way only this header needs to be included by files using this tool
// Ariane Headers
#include "ArianePainting3DComponent.h" // for EArianePainting3DGeometryMode
#include "ArianePath.h"
#include "ArianeSegment.h"

// Odyssey
#include "OdysseyPainterEditorColorType.h"

#include "ArianeEditorUVMappingTool.generated.h"

class FArianeEditor;
struct FArianePath;
struct FArianePoint;
struct FArianeVertex;
struct FArianeSegment;
struct FArianeHandleSegment;

UCLASS()
class ARIANEEDITOR_API UArianeEditorUVMappingTool : public UArianeEditorTool
{
GENERATED_BODY()

public:
    static FString GetStaticType() { return "ArianeEditor_UVMappingTool"; };
    virtual FString GetType() override { return GetStaticType(); };

public:
    // Destructor
    virtual ~UArianeEditorUVMappingTool();

    //Constructor
    UArianeEditorUVMappingTool();

    //Mouse events overrides
    virtual bool OnMouseDown( FEditorViewportClient* iViewportClient
                            , FSceneView* View
                            , const FKey& iKey
                            , const FArianePointerState& State
                            , bool iRepeat = false ) override;
    virtual bool OnMouseDrag( FEditorViewportClient* iViewportClient
                            , FSceneView* View
                            , const FKey& iKey
                            , const FArianePointerState& State ) override;
    virtual bool OnMouseUp( FEditorViewportClient* iViewportClient
                          , FSceneView* View
                          , const FKey& iKey
                          , const FArianePointerState& State ) override;
    virtual bool SupportsColorType( EOdysseyPainterEditorColorType ColorType ) override;

    virtual void DrawToolHUD ( FCanvas* Canvas, IToolsContextRenderAPI* RenderAPI ) override;
    virtual FText GetTooltip() const override;

protected:
    void RemapTree( FSceneView* View
                  , FArianeObject* Tree
                  , const FIntRect& UVRect
                  , const FVector& WorldNormal  );
    FIntRect GetMappingRect();
    void DrawMappingRectHUD( FCanvas* Canvas
                           , FEditorViewportClient* ViewportClient
                           , FSceneView* View
                           , const FLinearColor& Color );

protected:
    FVector2D ScreenMousePositionAtDown;
    FVector2D ScreenMousePositionAtDrag;
    bool bMouseButtonDown;
};
