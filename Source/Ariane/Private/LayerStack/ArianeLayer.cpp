// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

// Ariane headers
#include "ArianeLayer.h"
#include "ArianeLayerFolder.h"
#include "ArianeLayerVector.h"
#include "ArianeLayerStack.h"
#include "ArianePainting3DComponent.h"
#include "ArianePainting3DActor.h"
#include "ArianeDrawing.h"
#include "ArianeCycle.h"
#include "ArianeVertex.h"
#include "ArianePath.h"
#include "ArianeGroup.h"

UArianeLayer::~UArianeLayer()
{
}

UArianeLayer::UArianeLayer()
    : //bVisible ( true )
      //ParentFolder( nullptr )
      bLocked ( false )
    , WorldTransformVersion( 0 )
    , bInvalidated ( false )
{
    // for Transform operations
    SetMobility(EComponentMobility::Movable);

    bWantsOnUpdateTransform = true;

/*
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
    PrimaryComponentTick.SetTickFunctionEnable(true);
    bTickInEditor = true;


    bAutoRegister = true;
    bWantsInitializeComponent = true;
    bAutoActivate = true;
*/
}

UArianeLayerFolder*
UArianeLayer::GetRootFolder()
{
    UArianeLayerFolder* Candidate = this->GetParentFolder();

    while ( Candidate )
    {
        if( Candidate->GetParentFolder() == nullptr )
        {
            return Candidate;
        }

        Candidate = Candidate->GetParentFolder();
    }

    return nullptr;
}

UArianeLayerStack*
UArianeLayer::GetLayerStack() const
{
    AArianePainting3DActor* Painting3DActor = Cast<AArianePainting3DActor>(GetOwner());

    // Painting3DActor can be null if the layer is copied in the clipboard
    return Painting3DActor ? Painting3DActor->GetPainting3DComponent()->GetLayerStack() : nullptr;
    //return Cast<UArianeLayerStack>(GetOuter());
}

#if WITH_EDITOR
void
UArianeLayer::PreEditUndo()
{
    Super::PreEditUndo();
}

void
UArianeLayer::PostEditUndo()
{
    Super::PostEditUndo();
}
#endif

void
UArianeLayer::PostLoad()
{
    Super::PostLoad();

    // retrocompatibility - Set The display name from the UObject's Name
    if ( DisplayName.IsEmpty() )
    {
        DisplayName = GetName();
    }
}

void UArianeLayer::SetDisplayName( const FString & InDisplayName )
{
    DisplayName = InDisplayName;
}

const FString& UArianeLayer::GetDisplayName() const
{
    return DisplayName;
}

/*
void
UArianeLayer::SetVisible( bool bInVisible )
{
    bVisible = bInVisible;
}

bool
UArianeLayer::IsVisible( bool bHierarchical )
{
    UArianeLayerFolder* ParentLayer = GetParent();

    if( bHierarchical && ParentLayer )
    {
        return ParentLayer->IsVisible( bHierarchical ) && bVisible;
    }

    return bVisible;
}
*/

void
UArianeLayer::SetLocked( bool bInLocked )
{
    bLocked = bInLocked;
}

bool
UArianeLayer::IsLocked( bool bHierarchical )
{
    UArianeLayerFolder* ParentLayer = GetParentFolder();

    if( bHierarchical && ParentLayer )
    {
        return ParentLayer->IsLocked( bHierarchical ) || bLocked;
    }

    return bLocked;
}

bool UArianeLayer::IsVisible() const
{
    const UArianeLayerFolder* ParentFolder = const_cast<UArianeLayer*>(this)->GetParentFolder();

    if( ParentFolder )
    {
        return Super::IsVisible() && ParentFolder->IsVisible();
    }

    return Super::IsVisible();
}

#if WITH_EDITOR
bool
UArianeLayer::IsSelectedInEditor() const
{
    UArianeLayerStack* LayerStack = GetLayerStack();

    // No layer stack: a copy in the clipboard, never selected
    return LayerStack ? LayerStack->GetSelectedLayers().Contains( this )
                      : false;
}
#endif

/*
void
UArianeLayer::SetParentFolder( UArianeLayerFolder* InParentFolder )
{
    ParentFolder = InParentFolder;
}
*/

UArianeLayerFolder*
UArianeLayer::GetParentFolder()
{
    return Cast<UArianeLayerFolder>(GetAttachParent()) /*ParentFolder*/;
}

void
UArianeLayer::Invalidate()
{
    UArianeLayerFolder* ParentFolder = GetParentFolder();

    if( ParentFolder )
    {
        ParentFolder->InvalidateChildLayer( this );
    }

    bInvalidated = true;

    //GetLayerStack()->GetPainting3DComponent()->MarkRenderStateDirty();
}

bool
UArianeLayer::IsInvalidated()
{
    return bInvalidated;
}

void
UArianeLayer::ResetRuntimeState()
{
    // A version: changed, not reset, or else the objects that saw 0 would think their transform is up to date
    WorldTransformVersion++;
    bInvalidated = false;
}

void
UArianeLayer::Serialize( FArchive& Ar )
{
    Super::Serialize( Ar );

    // Load, undo/redo, duplication: the runtime state was computed from the previous data
    if( Ar.IsLoading() )
    {
        ResetRuntimeState();
    }
}

void
UArianeLayer::Update( bool Interactive )
{
    // will call CalcBounds (nb: calling UMeshComponent::UpdateBounds() does not work sometimes, especially when then
    // path starts empty but this works.
    UpdateComponentToWorld();

    // The layer is up to date
    bInvalidated = false;
}

UArianeLayer::FOnTransformChanged&
UArianeLayer::GetOnTransformChangedDelegate()
{
    return OnTransformChanged;
}

uint32
UArianeLayer::GetWorldTransformVersion() const
{
    return WorldTransformVersion;
}

void
UArianeLayer::OnUpdateTransform(EUpdateTransformFlags UpdateTransformFlags, ETeleportType Teleport)
{
    Super::OnUpdateTransform( UpdateTransformFlags, Teleport );

    WorldTransformVersion++;

    OnTransformChanged.Broadcast();
}

UArianeLayer::ETraversalReturnValue
UArianeLayer::TraverseBackwards_Private( TFunctionRef<ETraversalReturnValue(UArianeLayer*)> Callback )
{
    UArianeLayerFolder* ParentFolder = GetParentFolder();
    ETraversalReturnValue Ret = Callback( this );

    if( Ret == ETraversalReturnValue::Stop )
    {
        return Ret;
    }

    if( ParentFolder )
    {
        ETraversalReturnValue ParentRet = ParentFolder->TraverseBackwards_Private( Callback );

        if( ParentRet == ETraversalReturnValue::Stop )
        {
            return ParentRet;
        }
    }

    return Ret;
}

void
UArianeLayer::TraverseBackwards( TFunctionRef<ETraversalReturnValue(UArianeLayer*)> Callback )
{
    TraverseBackwards_Private( Callback );
}

bool
UArianeLayer::HasAncestor( UArianeLayer* CandidateAncestor )
{
    bool bHasAncestor = false;

    TraverseBackwards( [ this
                       , CandidateAncestor
                       , &bHasAncestor ]( UArianeLayer* Ancestor ) -> ETraversalReturnValue
        {
            // TraverseBackwards starts on the layer itself, which is not its own ancestor
            if( ( Ancestor != this ) && ( Ancestor == CandidateAncestor ) )
            {
                bHasAncestor = true;

                return ETraversalReturnValue::Stop;
            }

            return ETraversalReturnValue::Continue;
        } );

    return bHasAncestor;
}

#if WITH_EDITOR
void
UArianeLayer::PostEditChangeProperty (FPropertyChangedEvent & PropertyChangedEvent)
{
    FProperty* PropertyThatChanged = PropertyChangedEvent.Property;

    Super::PostEditChangeProperty( PropertyChangedEvent );

    if(PropertyThatChanged)
    {
        PropertyChanged( PropertyChangedEvent.GetPropertyName()
                       , PropertyChangedEvent.MemberProperty->GetFName()
                       , FName(PropertyChangedEvent.Property->GetMetaData(TEXT("Category"))) );
    }
}
#endif

void
UArianeLayer::PropertyChanged( const FName& PropertyName
                             , const FName& MemberPropertyName
                             , const FName& Category )
{
    if( ( MemberPropertyName == "RelativeLocation" )
      ||( MemberPropertyName == "RelativeRotation" )
      ||( MemberPropertyName == "RelativeScale3D"  ) )
    {
        // Force Update transforms (will update the transform of the rootGroup of drawing layers)
        // as it seems UActorcomponent::bRegistered is set to false when a component is edited via the GUI
        // and bRegistered is a boolean that decides if OnupdateTransform should be called or not in
        // USceneComponent::PropagateTransformUpdate()
        OnUpdateTransform( EUpdateTransformFlags::None, ETeleportType::None );
    }
}
