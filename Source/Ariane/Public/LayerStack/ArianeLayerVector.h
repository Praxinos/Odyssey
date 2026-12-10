// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019


#pragma once

// Unreal headers
#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "StructUtils/InstancedStruct.h"
#include "PrimitiveSceneProxy.h"
#include "SceneManagement.h"
#include "SceneView.h"
// Ariane Headers
#include "ArianeID.h"
#include "ArianeLayer.h"
#include "ArianeLayerVectorEnums.h"
#include "ArianeDrawingOriginSettings.h"
#include "ArianeCoreEnums.h"
#include "ArianeGraph.h"
#include "ArianeMeshRenderItem.h"
#include "ArianeLayerVector.generated.h"

struct FArianeObject;
struct FArianeGroup;
struct FArianeCycle;
struct FArianePath;
class UMaterialInterface;
class UArianeDrawing;
struct FArianeEllipse;
struct FArianeRectangle;
struct FArianeLine;
struct FArianePolygon;

class UArianeLayerVector;

// See the comment at the top of ArianeLayerVector.cpp
extern TAutoConsoleVariable<bool> CVarShowArianeNormals;

class ARIANE_API FArianeGeometryProxy : public FPrimitiveSceneProxy
{
    public:
        ~FArianeGeometryProxy();
        FArianeGeometryProxy( ERHIFeatureLevel::Type InFeatureLevel
                            , UArianeLayerVector* VectorLayer
                            , const TArray<FArianeMeshRenderItem>& InMeshItems );

        // A material that can't be used on a static mesh is replaced by the default surface material
        static UMaterialInterface* GetMeshCompatibleMaterial( UMaterialInterface* MaterialInterface );

        // Enqueued by UArianeLayerVector::EnqueueRenderItem(s)
        void SetMeshItem_RenderThread( int32 Index, const FArianeMeshRenderItem& Item );
        void SetMeshItems_RenderThread( TArray<FArianeMeshRenderItem>&& InMeshItems );

        virtual SIZE_T GetTypeHash() const override;
        virtual uint32 GetMemoryFootprint( void ) const override;

        virtual FPrimitiveViewRelevance GetViewRelevance( const FSceneView* View ) const override;
        virtual void GetDynamicMeshElements( const TArray<const FSceneView*>& Views
                                           , const FSceneViewFamily& ViewFamily
                                           , uint32 VisibilityMap
                                           , FMeshElementCollector& Collector) const override;
        virtual void DrawStaticElements( FStaticPrimitiveDrawInterface * PDI ) override;

    protected:
        void DrawMeshItem( const FArianeMeshRenderItem& Item
                         , const FSceneViewFamily& ViewFamily
                         , int32 ViewIndex
                         , FMeshElementCollector& Collector ) const;

    protected:
        // Render thread only: copy of the drawing's items
        TArray<FArianeMeshRenderItem> MeshItems;
        // Layer settings captured here: a change recreates the proxy (MarkRenderStateDirty)
        // UArianeLayer::IsVisible: includes the parent folders
        bool bLayerVisible;
        bool bCastShadows;
        FMaterialRelevance MaterialRelevance;
};

UCLASS()
class ARIANE_API UArianeLayerVector : public UArianeLayer
{
    GENERATED_BODY()


    DECLARE_MULTICAST_DELEGATE( FOnDrawingChanged );

public:
    ~UArianeLayerVector();
    UArianeLayerVector();

    virtual void Update( bool bInteractive ) override;

    /**
     * @brief Get the drawing origin
     * @return the drawing origin
     */
    EArianeDrawingOrigin GetDrawingOrigin();

    /**
     * @brief Set the drawing origin
     * @param the drawing origin type
     */
    void SetDrawingOrigin( EArianeDrawingOrigin InDrawingOrigin );

    /**
     * @brief Get the drawing orientation
     * @return the drawing orientation
     */
    EArianeDrawingOrientation GetDrawingOrientation();

    /**
     * @brief Set the drawing orientation
     * @param InDrawingOrientation the drawing orientation
     */
    void SetDrawingOrientation( EArianeDrawingOrientation InDrawingOrientation );

    /**
     * @brief Get the drawing coordinate system
     * @return the drawing coordinate system
     */
    EArianeDrawingCoordinateSystem GetDrawingCoordinateSystem();

    /**
     * @brief Set the drawing coordinate system
     * @param InDrawingCoordinateSystem the drawing coordinate system
     */
    void SetDrawingCoordinateSystem( EArianeDrawingCoordinateSystem InDrawingCoordinateSystem );

    //virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;
    UArianeDrawing* GetDrawing();
    void SetDrawing( UArianeDrawing* InDrawing, bool bTriggerEvent = true );
    virtual void OnRegister() override;

    virtual void GetUsedMaterials( TArray<UMaterialInterface*>& OutUsedMaterials, bool bGetDebugMaterials = false ) const override;
    virtual void OnUpdateTransform( EUpdateTransformFlags UpdateTransformFlags, ETeleportType TeleportType ) override;
    virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;
    virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
    FOnDrawingChanged& OnPreDrawingChangedDelegate();
    FOnDrawingChanged& OnPostDrawingChangedDelegate();
    virtual void Serialize(FArchive& Ar ) override;
    virtual void PreSave(FObjectPreSaveContext Context) override;
    virtual void PostLoad() override;
    virtual void PostDuplicate( bool bDuplicateForPIE ) override;
#if WITH_EDITOR
    virtual void PostEditImport() override;
#endif
    bool GetOverrideDrawingSettings() const;
    void SetOverrideDrawingSettings(bool bInOverrideDrawingSettings);
    void SetDrawingDistanceToPlane( float InDrawingDistanceToPlane );
    float GetDrawingDistanceToPlane();

    // Game thread. No proxy: nothing to do, the next CreateSceneProxy copies the whole array
    void EnqueueRenderItem( int32 Index, const FArianeMeshRenderItem& Item );
    void EnqueueRenderItems( const TArray<FArianeMeshRenderItem>& Items );
    // The settings stored in every item changed (normals, editor HUD color): the displayed drawings rebuild their items
    static void RebuildAllRenderItems();

protected:
    void BindDelegates();
    void UnbindDelegates();
    void OnRootObjectInvalidated();
    void OwnDrawing();
    // The settings of the current DrawingOrigin, nullptr for Surface (no plane)
    FArianeDrawingOriginSettings* GetCurrentDrawingOriginSettings();
    virtual void PropertyChanged( const FName& iPropertyName
                                , const FName& iMemberPropertyName
                                , const FName& iCategory ) override;

protected:
    UPROPERTY( EditAnywhere, Category = "Default", Instanced )
    UArianeDrawing* Drawing;

    UPROPERTY( EditAnywhere, Category = VectorLayerOptions )
    bool bOverrideDrawingSettings;

    UPROPERTY( EditAnywhere, Category = VectorLayerOptions
             , meta = ( ToolTip = "Drawing Origin"
                      , EditCondition = "bOverrideDrawingSettings == true"
                      , EditConditionHides ) )
    EArianeDrawingOrigin DrawingOrigin;

    // Only the settings of the current DrawingOrigin are displayed. Surface has none (no plane)
    UPROPERTY( EditAnywhere, Category = VectorLayerOptions
             , meta = ( DisplayName = "Drawing Settings"
                      , EditCondition = "( bOverrideDrawingSettings == true ) && ( DrawingOrigin == EArianeDrawingOrigin::Layer )"
                      , EditConditionHides ) )
    FArianeDrawingOriginSettings LayerSettings;

    UPROPERTY( EditAnywhere, Category = VectorLayerOptions
             , meta = ( DisplayName = "Drawing Settings"
                      , EditCondition = "( bOverrideDrawingSettings == true ) && ( DrawingOrigin == EArianeDrawingOrigin::View )"
                      , EditConditionHides ) )
    FArianeDrawingOriginSettings ViewSettings;

protected:
    FOnDrawingChanged OnPreDrawingChanged;
    FOnDrawingChanged OnPostDrawingChanged;
};
