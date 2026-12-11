// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019


#pragma once

// Unreal headers
#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
// Ariane Headers
#include "ArianeID.h"
#include "ArianeLayer.h"
#include "ArianeCoreEnums.h"
#include "ArianeGraph.h"
#include "ArianeMeshRenderItem.h"
#include "ArianeDrawing.generated.h"

struct FArianeObject;
struct FArianeGroup;
struct FArianeCycle;
struct FArianePath;
class UMaterialInterface;
struct FArianeEllipse;
struct FArianeRectangle;
struct FArianeLine;
struct FArianePolygon;
class UArianeLayerVector;
struct FArianeDrawingKeyData;

UCLASS()
class ARIANE_API UArianeDrawing : public UObject
{
    GENERATED_BODY()

public:
    ~UArianeDrawing();
    UArianeDrawing(const FObjectInitializer& ObjectInitializer);
    UArianeDrawing();

    virtual void Update( bool bInteractive );
#if WITH_EDITOR
    virtual void PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent ) override;
#endif
    virtual void PostLoad() override;
    virtual void PostInitProperties() override;

    /**
     * @brief Get the top-most vector object
     * @return the top-most vector object
     */
    FArianeGroup* GetRootGroup();

    /**
     * @brief Allocate a new path (in a FInstancedStruct)
     * @param InMaterialInterface a material interface or nullptr to use the default one
     * @param AllocationModel
     * @return the new path
     */
    FArianePath* AllocPath( UMaterialInterface* InMaterialInterface
                          , const FName& InName
                          , EArianeAllocationModel AllocationModel );

    /**
     * @brief Allocate a new basic object (in a FInstancedStruct)
     * @param AllocationModel
     * @return the new object
     */
    FArianeObject* AllocObject( const FName& InName, EArianeAllocationModel AllocationModel );

    /**
     * @brief Allocate a new group (in a FInstancedStruct)
     * @param AllocationModel
     * @return the new group
     */
    FArianeGroup* AllocGroup( const FName& InName, EArianeAllocationModel AllocationModel );


    /**
     * @brief Get all instanced objects
     * @return an array of all instanced objects
     */
    const TArray<FInstancedStruct>& GetInstancedObjects() const;

    TArray<FInstancedStruct>& GetInstancedObjects();

    /**
     * @brief Get an instanced object by its ID
     * @return the desired object
     */
    FArianeObject* GetObject( const FGuid& InGuid );

    /**
     * @brief Delete (deallocate) an instanced object
     * @param the object to deallocate
     */
    void DeleteInstancedObject( FArianeObject* Object );

    /** Empty the whole object tree and create a new one **/
    void ResetHierarchy();

    // debug
    void PrintPointers();

    /**
     * @brief Get used materials
     * @OutUsedMaterials output array
     * @bEmptyFirst empty the output array first.
     */
    void GetUsedMaterials( TArray<UMaterialInterface*>& OutUsedMaterials, bool bGetDebugMaterials = false ) const;

    void AppendUsedMaterials( TArray<UMaterialInterface*>& OutUsedMaterials ) const;
    void ClearObjectSelection();
    void SelectObject( FArianeObject* ObjectToSelect );
    const TArray<FArianeObject*>& GetSelectedObjects() const;
    TArray<FArianeObject*>& GetSelectedObjects();
    void AppendSelectedTrees( TArray<FArianeObject*>& SelectedTrees );
    void GetSelectedTrees( TArray<FArianeObject*>& SelectedTrees );
    void UnselectObject( FArianeObject* ObjectToSelect );
    FArianeEllipse* AllocEllipse( UMaterialInterface* InMaterialInterface
                                , const FName& InName
                                , double RadiusX
                                , double RadiusY
                                , double StrokeWidth
                                , EArianeAllocationModel AllocationModel );
    FArianeRectangle* AllocRectangle( UMaterialInterface* InMaterialInterface
                                    , const FName& InName
                                    , double Width
                                    , double Height
                                    , double StrokeWidth
                                    , EArianeAllocationModel AllocationModel );
    FArianeLine* AllocLine( UMaterialInterface* InMaterialInterface
                          , const FName& InName
                          , const FVector& StartPoint
                          , const FVector& EndPoint
                          , double StrokeWidth
                          , EArianeAllocationModel AllocationModel );
    FArianePolygon* AllocPolygon( UMaterialInterface* InMaterialInterface
                                , const FName& InName
                                , uint32 CornerCount
                                , double Radius
                                , double StrokeWidth
                                , EArianeAllocationModel AllocationModel );
    FArianeCycle* AllocCycle( UMaterialInterface* InMaterialInterface
                            , const FName& InName
                            , EArianeAllocationModel AllocationModel );
    virtual void BeginDestroy() override;
    //virtual void InitializeComponent() override;

    void SetVectorLayer( TWeakObjectPtr<UArianeLayerVector> InVectorLayer );
    TWeakObjectPtr<UArianeLayerVector> GetVectorLayer();
    void OnRegisterLayer();
    void Animate( const FArianeDrawingKeyData* KeyData, const FArianeDrawingKeyData* NextKeyData, float T );
    virtual void Serialize(FArchive& Ar) override;
    void InvalidateObjectIDCaches();
    FGuid GetObjectGenerationGuid();
    void Invalidate();
    void Reset();
#if WITH_EDITOR
    virtual void PostEditImport();
#endif

    // Game thread. The proxy holds a copy: see the top of ArianeLayerVector.cpp
    const TArray<FArianeMeshRenderItem>& GetRenderItems() const;
    FArianeMeshRenderItem& GetRenderItem( int32 Index );
    // Enqueues one item to the proxy. Detached drawing: nothing
    void EnqueueRenderItem( int32 Index );
    // Reassigns the RenderIndex and enqueues the whole array
    void RebuildRenderItems();
    // Before the proxy is created: the meshes built before the world existed have no vertex factory
    void InitVertexFactories();

protected:
    void BindDelegates();
    void UnbindDelegates();
    void OnRootObjectInvalidated();
    void UpdateUsedMaterials();

protected:
    // Declared before InstancedObjects: still alive when the meshes are destroyed (HideRenderItem)
    TArray<FArianeMeshRenderItem> RenderItems;
    // Set by a Hierarchy invalidation, consumed at the end of Update
    bool bRenderItemsNeedRebuild;

public:
    UPROPERTY( EditAnywhere, Category = "Default" )
    TArray<FInstancedStruct> InstancedObjects;

protected:
    UPROPERTY( EditAnywhere, Category = "Default" )
    mutable FArianeObjectID RootGroupID;

    // Only the displayed drawing knows its layer (UArianeLayerVector::SetDrawing).
    // NonTransactional: an undo would restore the layer of a drawing that isn't displayed anymore (previous sequencer key)
    UPROPERTY( EditAnywhere, Category = "Default", NonTransactional )
    TWeakObjectPtr<UArianeLayerVector> VectorLayer;

    // counter to determine how many times the material is used (i.e by how many objects)
    UPROPERTY( Transient )
    TArray<UMaterialInterface*> UsedMaterials;

protected:
    // Changed whenever the objects may have been recreated: the FArianeObjectID caches compare it to know if
    // their pointer is still valid. See ArianeID.h
    FGuid ObjectGenerationGuid = FGuid::NewGuid();


    // Temp
    TArray<FArianeObject*> SelectedObjects;
    bool bUpdateUsedMaterials;

    // Set by PostInitProperties when built from a template: the Reset waits for the layer to be connected (OnRegisterLayer)
    bool bResetOnRegister;
};
