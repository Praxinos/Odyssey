// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

// Ariane headers
#include "ArianePainting3DComponent.h"
#include "ArianePainting3DActor.h"
#include "ArianePainting3DStaticMeshComponent.h"
#include "ArianeDrawing.h"
#include "ArianePath.h"
#include "ArianeCycle.h"
#include "ArianeSegment.h"
#include "ArianeVertex.h"
#include "ArianeGroup.h"
#include "ArianeLayerStack.h"
#include "ArianeLayerFolder.h"
#include "ArianeLayerVector.h"
// Unreal headers
#include "Engine/EngineBaseTypes.h"
#include "StaticMeshResources.h"
#include "RenderResource.h"
#include "MeshBatch.h"
#include "Kismet/KismetMathLibrary.h"
#include "RawIndexBuffer.h"
#include "Materials/Material.h"
#include "Materials/MaterialRenderProxy.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"

// testing
#include "Components/LineBatchComponent.h"

#define LOCTEXT_NAMESPACE "ArianeEditor"

FColor UArianePainting3DComponent::HUDForegroundColor = FColor( 0, 169, 157, 255 ); // Odyssey's teal

UArianePainting3DComponent::~UArianePainting3DComponent()
{
}

UArianePainting3DComponent::UArianePainting3DComponent(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
    , LayerStack ( nullptr )
    , DefaultMaterial ( nullptr )
    , bCastShadows ( true )
    , CurrentPaletteColorEntry ( nullptr )
{
    LayerStack = ObjectInitializer.CreateDefaultSubobject<UArianeLayerStack>(this, TEXT("LayerStack"));
    LayerStack->SetupAttachment( this );

    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
    PrimaryComponentTick.SetTickFunctionEnable(true);

    bAutoRegister = true;
    bWantsInitializeComponent = true;
    bAutoActivate = true;
    bTickInEditor = true;

    StaticMeshComponent = CreateDefaultSubobject<UArianePainting3DStaticMeshComponent>(TEXT("Dummy"));

    StaticMeshComponent->SetVisibility(false);
    StaticMeshComponent->SetHiddenInGame(true);
    StaticMeshComponent->SetCastShadow(false);
    //StaticMeshComponent->bComponentTickEnabled = false;

    StaticMeshComponent->SetupAttachment(this);

#if WITH_EDITORONLY_DATA
    // Hidden from Sequencer's "add track" menu. Also makes it editor-only: it only serves ConvertToStaticMesh
    StaticMeshComponent->SetIsVisualizationComponent( true );
#endif

/*
    SelectionOverrideDelegate.BindLambda([](const UPrimitiveComponent*) {
        return false; // don't draw the outline
    });
*/

    //LineBatchComponent = CreateDefaultSubobject<ULineBatchComponent>(TEXT("LineBatcher"));
}

UArianePainting3DStaticMeshComponent*
UArianePainting3DComponent::GetStaticMeshComponent()
{
    return StaticMeshComponent;
}

UMaterialInstanceDynamic*
UArianePainting3DComponent::GetDefaultMaterial()
{
    return DefaultMaterial;
}

void
UArianePainting3DComponent::PostInitProperties()
{
    Super::PostInitProperties();
}

void
UArianePainting3DComponent::OnRegister()
{
    AArianePainting3DActor* Painting3DActor = Cast<AArianePainting3DActor>(GetOwner());
    UMaterial* BaseMaterial = Cast<UMaterial>( StaticLoadObject( UMaterial::StaticClass()
                                                               , nullptr
                                                               , TEXT("/Odyssey/Materials/ArianeDefaultMaterial.ArianeDefaultMaterial") ) );

    Super::OnRegister();

/*
    if( LayerStack == nullptr )
    {
        LayerStack = NewObject<UArianeLayerStack>( this
                                                 , "LayerStack"
                                                 , RF_Transactional | RF_Public );
    }
*/

    //if( Painting3DActor->GetInstanceComponents().Contains(LayerStack) == false )
    //{
    //    Painting3DActor->AddInstanceComponent( LayerStack );
    //}

    if( LayerStack->GetAttachParent() != this )
    {
        LayerStack->AttachToComponent( this, FAttachmentTransformRules::KeepRelativeTransform );
    }

    // commented-out : not needed for objects created with CreateDefaultSubObject
    //LayerStack->RegisterComponent();

    if( DefaultMaterial == nullptr )
    {
        DefaultMaterial = UMaterialInstanceDynamic::Create( BaseMaterial, this );
        // disable emission
        //DefaultMaterial->SetVectorParameterValue(FName("EmissiveColor"), FLinearColor::Black);
    }
}

/*
void
UArianePainting3DComponent::GetUsedMaterials( TArray<UMaterialInterface*>& OutMaterials, bool bGetDebugMaterials ) const
{
    if( DefaultMaterial )
    {
        OutMaterials.Add( DefaultMaterial );
    }

    LayerStack->GetRootFolder()->Traverse( [ &OutMaterials ] ( UArianeLayer* Layer ) -> UArianeLayerFolder::ETraversalReturnValue
        {
            UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(Layer);

            if( VectorLayer )
            {
                TArray<UMaterialInterface*> VectorLayerUsedMaterials;

                VectorLayer->GetUsedMaterials( VectorLayerUsedMaterials );

                OutMaterials.Append( VectorLayerUsedMaterials );
            }

            return UArianeLayerFolder::ETraversalReturnValue::Continue;
        } );
}


int32
UArianePainting3DComponent::GetNumMaterials() const
{
    return UsedMaterials.Num();
}

UMaterialInterface*
UArianePainting3DComponent::GetMaterial(int32 ElementIndex) const
{
    if ( UsedMaterials.IsValidIndex( ElementIndex ) )
    {
        return UsedMaterials[ElementIndex];
    }
    return nullptr;
}

void
UArianePainting3DComponent::SetMaterial( int32 ElementIndex, UMaterialInterface* Material )
{
    if (ElementIndex >= 0 )
    {
        if ( ElementIndex >= UsedMaterials.Num() )
        {
            UsedMaterials.SetNum( ElementIndex + 1 );
        }

        UsedMaterials[ElementIndex] = Material;

        // This call will destroy the Proxy and create a new one with the new data (via CreateSceneProxy)
        MarkRenderStateDirty();
    }
}
*/

void
UArianePainting3DComponent::Init()
{
    Update( false );
}

void
UArianePainting3DComponent::PostLoad()
{
    Super::PostLoad();

    Init();
    //Update( false );
}

#if WITH_EDITOR
void
UArianePainting3DComponent::PostEditUndo()
{
    Super::PostEditUndo();

    Update( false );
}
#endif

UArianeLayerStack*
UArianePainting3DComponent::GetLayerStack()
{
    return LayerStack;
}

void
UArianePainting3DComponent::BeginPlay()
{
    Super::BeginPlay();
}

void
UArianePainting3DComponent::OnComponentDestroyed( bool bDestroyingHierarchy )
{
    Super::OnComponentDestroyed( bDestroyingHierarchy );

    //LayerStack->OnComponentDestroyed( bDestroyingHierarchy );
}

FBoxSphereBounds
UArianePainting3DComponent::CalcBounds(const FTransform& LocalToWorld) const
{
    //FBoxSphereBounds RetBounds = Super::CalcBounds( FTransform::Identity );
    FBoxSphereBounds RetBounds = FBoxSphereBounds(ForceInit);

    if( LayerStack )
    {
        RetBounds = /*RetBounds +*/ LayerStack->GetBounds();
    }

    return RetBounds.TransformBy( LocalToWorld );
}

UArianePainting3DComponent::FOnUpdateDelegate&
UArianePainting3DComponent::OnPreUpdateDelegate()
{
    return OnPreUpdate;
}

UArianePainting3DComponent::FOnUpdateDelegate&
UArianePainting3DComponent::OnPostUpdateDelegate()
{
    return OnPostUpdate;
}

void
UArianePainting3DComponent::Update( bool bInteractive )
{
    if( LayerStack )
    {
        OnPreUpdate.Broadcast( bInteractive );

        LayerStack->Update( bInteractive );

        // will call CalcBounds (nb: calling UMeshComponent::UpdateBounds() does not work sometimes, especially when then
        // path starts empty but this works.
        UpdateComponentToWorld();

        OnPostUpdate.Broadcast( bInteractive );
    }

//UpdateBounds();
//MarkRenderTransformDirty();
}

#if WITH_EDITOR
void
UArianePainting3DComponent::PostEditChangeProperty( FPropertyChangedEvent& event )
{
    /*
    if( event.GetPropertyName() == GET_MEMBER_NAME_CHECKED( UArianePainting3DComponent, GeometryMode ) )
    {
        for( FInstancedStruct& InstancedObject : InstancedObjects )
        {
            FArianeObject* Object = InstancedObject.GetMutablePtr<FArianeObject>();

            if( Object->GetClass() == FArianePath::StaticClass() )
            {
                FArianePath* Path = static_cast<FArianePath*>(Object);

                Path->InvalidateAllSegments();
            }
        }

        RootObjectID.GetObject()->Update( true );
    }
    */

    if( event.GetPropertyName() == GET_MEMBER_NAME_CHECKED( UArianePainting3DComponent, bCastShadows ) )
    {
        MarkAllLayersRenderStateDirty();
    }

    Super::PostEditChangeProperty( event );
}
#endif

bool UArianePainting3DComponent::GetCastShadows() const
{
    return bCastShadows;
}

void UArianePainting3DComponent::SetCastShadows(bool bInCastShadows)
{
    bCastShadows = bInCastShadows;

    MarkAllLayersRenderStateDirty();
}

void
UArianePainting3DComponent::MarkAllLayersRenderStateDirty()
{
    UArianeLayerFolder::Traverse( LayerStack->GetRootFolder(), []( UArianeLayer* Layer ) -> UArianeLayer::ETraversalReturnValue
        {
            Layer->MarkRenderStateDirty();

            return UArianeLayer::ETraversalReturnValue::Continue;
        } );
}


const TArray<UOdysseyPaletteSet*>&
UArianePainting3DComponent::GetPaletteSets() const
{
    return PaletteSets;
}

UOdysseyPaletteEntryColor*
UArianePainting3DComponent::GetCurrentPaletteColorEntry() const
{
    return CurrentPaletteColorEntry;
}

void
UArianePainting3DComponent::SetCurrentPaletteSet( const FGuid& InCurrentPaletteSet )
{
    CurrentPaletteSet = InCurrentPaletteSet;
}

FGuid
UArianePainting3DComponent::GetCurrentPaletteSet() const
{
    return CurrentPaletteSet;
}

void
UArianePainting3DComponent::AddPaletteSet( UOdysseyPalette* iPalette )
{
}

void
UArianePainting3DComponent::RemovePaletteSet( UOdysseyPaletteSet* PaletteSet )
{
}

void
UArianePainting3DComponent::SetPaletteSet( FGuid Index, UOdysseyPaletteSet* PaletteSet )
{
}

void
UArianePainting3DComponent::SetCurrentPaletteColorEntry( UOdysseyPaletteEntryColor* Entry, FGuid Set )
{
}

// static
FColor
UArianePainting3DComponent::GetHUDForegroundColor()
{
    return HUDForegroundColor;
}

// static
void
UArianePainting3DComponent::SetHUDForegroundColor( const FColor& InHUDForegroundColor )
{
    HUDForegroundColor = InHUDForegroundColor;

    // Stored in every render item
    UArianeLayerVector::RebuildAllRenderItems();
}

#if WITH_EDITOR
void
UArianePainting3DComponent::ConvertToStaticMesh( TArray<UMaterialInterface*>& OutMaterialInstanceConstants
                                               , TArray<UMaterialInterface*>& OutDuplicatedPDOMaterials )
{
    StaticMeshComponent->ConvertToStaticMesh( OutMaterialInstanceConstants, OutDuplicatedPDOMaterials );
}
#endif

#undef LOCTEXT_NAMESPACE
