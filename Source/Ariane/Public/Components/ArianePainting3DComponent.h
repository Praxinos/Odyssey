// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019


#pragma once

// Unreal headers
#include "CoreMinimal.h"
#include "Components/MeshComponent.h"
#include "PrimitiveSceneProxy.h"
#include "StaticMeshResources.h"
#include "LocalVertexFactory.h"
#include "RenderResource.h"
#include "RawIndexBuffer.h"
// Ariane Headers
#include "ArianePath.h" // for EArianePathLineType
#include "ArianePainting3DComponentInvalidationFlags.h"
// Odyssey Headers
#include "OdysseyPalette.h"

#include "ArianePainting3DComponent.generated.h"

class FArianeGeometryProxy;
struct FArianeObject;
struct FArianePath;
struct FArianeVertex;
class FArianePathGeometry3D;
struct FArianeSegment;
class UArianeLayerFolder;
class UArianeLayer;
class UArianeLayerVector;
class UArianeLayerStack;
class UOdysseyPalette;
class UOdysseyPaletteSet;
class UOdysseyPaletteEntryColor;
class UArianePainting3DStaticMeshComponent;



UCLASS()
class ARIANE_API UArianePainting3DComponent : public USceneComponent
{
    GENERATED_BODY()

    // The Pre receives what changed since the last Update, the Post acts on it
    DECLARE_MULTICAST_DELEGATE_TwoParams( FOnPreUpdateDelegate, bool /*bInteractive*/, const FArianePainting3DComponentInvalidationFlags& );
    DECLARE_MULTICAST_DELEGATE_OneParam( FOnPostUpdateDelegate, bool /*bInteractive*/ );

public:
    ~UArianePainting3DComponent();
    UArianePainting3DComponent(const FObjectInitializer& ObjectInitializer);

protected:
    virtual void BeginPlay() override;

public:
    virtual void PostLoad() override;
    virtual void Serialize( FArchive& Ar ) override;
    // Resets the runtime state (invalidation flags). Called by Serialize when loading (load, undo/redo, duplication)
    void ResetRuntimeState();


    #if WITH_EDITOR
    virtual void PostEditChangeProperty( FPropertyChangedEvent& event ) override;

    virtual void PostEditUndo() override;
    #endif

    void ResetHierarchy();
    virtual void OnComponentDestroyed( bool bDestroyingHierarchy ) override;
    void DeleteInstancedObject( FArianeObject* Object );

    UArianeLayerStack* GetLayerStack();
    const TArray<UOdysseyPaletteSet*>& GetPaletteSets() const;
    UOdysseyPaletteEntryColor* GetCurrentPaletteColorEntry() const;
    void SetCurrentPaletteSet( const FGuid& InCurrentPaletteSet );
    FGuid GetCurrentPaletteSet() const;
    void AddPaletteSet( UOdysseyPalette* iPalette );
    void RemovePaletteSet( UOdysseyPaletteSet* PaletteSet );
    void SetPaletteSet( FGuid Index, UOdysseyPaletteSet* PaletteSet );
    void SetCurrentPaletteColorEntry( UOdysseyPaletteEntryColor* Entry, FGuid Set );
    virtual void OnRegister() override;
    //const TArray<UMaterialInterface*>& GetUsedMaterials();
    // overrides UMeshComponent::GetNumMaterials()
    //virtual int32 GetNumMaterials() const override;
    // overrides UMeshComponent::GetMaterial()
    //virtual UMaterialInterface* GetMaterial(int32 ElementIndex) const override;
    // overrides UMeshComponent::SetMaterial()
    //virtual void SetMaterial( int32 ElementIndex, UMaterialInterface* Material ) override;
    // overrides UMeshComponent::GetUsedMaterials()
    //virtual void GetUsedMaterials(TArray<UMaterialInterface*>& OutMaterials, bool bGetDebugMaterials = false) const override;

    void Init();
    FOnPreUpdateDelegate& OnPreUpdateDelegate();
    FOnPostUpdateDelegate& OnPostUpdateDelegate();
    void Invalidate( const FArianePainting3DComponentInvalidationFlags& InInvalidationFlags );
    void Update( bool bInteractive );
    static FColor GetHUDForegroundColor();
    /** Pushed by the ArianeEditor module from its settings: the runtime module cannot read them. */
    static void SetHUDForegroundColor( const FColor& InHUDForegroundColor );
#if WITH_EDITOR
    void ConvertToStaticMesh( TArray<UMaterialInterface*>& OutMaterialInstanceConstants
                            , TArray<UMaterialInterface*>& OutDuplicatedPDOMaterials );
#endif
    UArianePainting3DStaticMeshComponent* GetStaticMeshComponent();
    virtual void PostInitProperties() override;
    bool GetCastShadows() const;
    void SetCastShadows(bool bValue);

protected:
    // The proxies capture bCastShadows
    void MarkAllLayersRenderStateDirty();

private:
    virtual FBoxSphereBounds CalcBounds( const FTransform& LocalToWorld ) const override;

protected:
    UPROPERTY(BlueprintReadOnly, Category = "Default", Instanced, meta = (AllowPrivateAccess = "true"))
    UArianeLayerStack* LayerStack;

    UPROPERTY()
    TArray<UOdysseyPaletteSet*> PaletteSets;

    // for conversions to static mesh
    UPROPERTY(Transient)
    UArianePainting3DStaticMeshComponent* StaticMeshComponent;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lighting", meta = (AllowPrivateAccess = "true"))
    bool bCastShadows;

    UPROPERTY()
    int FileVersion = 1;


protected:
    UOdysseyPaletteEntryColor* CurrentPaletteColorEntry;
    FGuid CurrentPaletteSet;
    //TArray<UMaterialInterface*> UsedMaterials;
    FOnPreUpdateDelegate OnPreUpdate;
    FOnPostUpdateDelegate OnPostUpdate;
    // Runtime state, see ResetRuntimeState
    FArianePainting3DComponentInvalidationFlags InvalidationFlags;
    // Shared by every component, it is an editor preference
    static FColor HUDForegroundColor;
};
