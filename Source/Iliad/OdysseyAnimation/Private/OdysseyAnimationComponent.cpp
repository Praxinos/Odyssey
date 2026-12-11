// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyAnimationComponent.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationPlayer.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Misc/TransactionObjectEvent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "MaterialShared.h"
#include "Rendering/ColorVertexBuffer.h"
#include "Materials/MaterialInstanceConstant.h"
#include "UObject/ConstructorHelpers.h"

#include "OdysseyAnimationLog.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(OdysseyAnimationComponent)

namespace UE::OdysseyAnimation::Private
{
/** The mesh animations are displayed on, a 1x1 plane. */
const TCHAR* const DefaultMeshPath = TEXT("/Odyssey/Meshes/S_1_Unit_Plane.S_1_Unit_Plane");

/**
 * The time, in seconds, a component still counts as on screen after a view drew it: the time of the last draw is
 * known a few frames late.
 */
constexpr float OnScreenToleranceSeconds = 0.5f;

/** OnScreenToleranceSeconds in frames, for frames so long that it covers fewer than the render thread trails by. */
constexpr float OnScreenToleranceFrames = 3.0f;
}

//////////////////////////////////////////////////////////////////////////
// UOdysseyAnimationComponent

UOdysseyAnimation*
UOdysseyAnimationComponent::GetAnimation() const
{
    if (Mode == EOdysseyAnimationComponentMode::Animation)
    {
        return Animation;
    }

    if (Mode == EOdysseyAnimationComponentMode::Player)
    {
        if (Player)
            return Player->GetAnimation();
    }

    return nullptr;
}

UOdysseyAnimationPlayer*
UOdysseyAnimationComponent::GetPlayer() const
{
    if (Mode == EOdysseyAnimationComponentMode::Animation)
    {
        return DefaultPlayer;
    }

    if (Mode == EOdysseyAnimationComponentMode::Player)
    {
        return Player;
    }

    return nullptr;
}

EOdysseyAnimationComponentMode
UOdysseyAnimationComponent::GetMode() const
{
    return Mode;
}

UMaterialInterface*
UOdysseyAnimationComponent::GetAnimationMaterial() const
{
    return Material;
}

void
UOdysseyAnimationComponent::SetAnimation(UOdysseyAnimation* iAnimation)
{
    if (iAnimation == Animation )
        return;

    Modify();

    Animation = iAnimation;
    AnimationChanged();
}

void
UOdysseyAnimationComponent::SetPlayer(UOdysseyAnimationPlayer* iPlayer)
{
    if (iPlayer == Player )
        return;

    Modify();

    Player = iPlayer;
    PlayerChanged();
}

void
UOdysseyAnimationComponent::SetMode(EOdysseyAnimationComponentMode iMode)
{
    if (iMode == Mode )
        return;

    Modify();

    Mode = iMode;
    ModeChanged();
}

void
UOdysseyAnimationComponent::SetAnimationMaterial( UMaterialInterface* iMaterial )
{
    Modify();

    Material = iMaterial;
    UpdateMaterialInstance( true );
}

UOdysseyAnimationComponent::UOdysseyAnimationComponent(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Mobility = EComponentMobility::Movable;
    SetGenerateOverlapEvents(false);
    bUseDefaultCollision = false;

#if WITH_EDITOR
    bAlwaysAllowTranslucentSelect = true;
#endif

    bCastStaticShadow = false;
    bCastDynamicShadow = true;
    bSelectable = true;

    // To tell its player whether it is on screen, also when a paused game shows it.
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bTickEvenWhenPaused = true;

    // Loaded once, by the class default object: components are also constructed on the loading thread, where loading would recurse.
    struct FDefaultAssets
    {
        /** The mesh every component displays on by default. */
        ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh{ UE::OdysseyAnimation::Private::DefaultMeshPath };
        /** The material every component renders its animation with by default. */
        ConstructorHelpers::FObjectFinder<UMaterial> Material{ TEXT("/Odyssey/Animation2D/DefaultAnimationMaterial.DefaultAnimationMaterial") };
    };
    static const FDefaultAssets DefaultAssets;

    DefaultPlayer = CreateDefaultSubobject<UOdysseyAnimationPlayer>(TEXT("DefaultPlayer"));
    // Also set on instances: those whose archetype is the class default object keep their constructor values.
    SetStaticMesh(DefaultAssets.Mesh.Object);
    Material = DefaultAssets.Material.Object;
}

void
UOdysseyAnimationComponent::InitializeFromAnimation(UOdysseyAnimation* iAnimation)
{
    SetMode(EOdysseyAnimationComponentMode::Animation);
    SetAnimation(iAnimation);
    SetPlayer(nullptr);
}


void
UOdysseyAnimationComponent::InitializeFromPlayer(UOdysseyAnimationPlayer* iPlayer)
{
    SetMode(EOdysseyAnimationComponentMode::Animation);
    SetAnimation(nullptr);
    SetPlayer(iPlayer);
}

/*
Here to remember that PostReinitProperties can be called
after PostInitProperties when creating an object with a Template
Example: NewObject<Type>(Outer, Name, Flags, TemplateObject);

PostReinitProperties will be called after
the properties of TemplateObject have been copied to the new object.
*/
/*
void
UOdysseyAnimationComponent::PostReinitProperties()
{
    Super::PostReinitProperties();

    if (HasAnyFlags(RF_ClassDefaultObject))
        return;
}
*/

void
UOdysseyAnimationComponent::PostLoad()
{
    Super::PostLoad();

    if( !GetStaticMesh() )
    {
        InitializeFromAnimation( Animation );
    }

    const UStaticMesh* const LoadedMesh = GetStaticMesh();
    if (!LoadedMesh)
    {
        UE_LOGF(LogOdysseyAnimation, Warning, "%ls: no static mesh after load.", *GetPathName());
    }
    else
    {
        const FString LoadedMeshPath = LoadedMesh->GetPathName();
        if (LoadedMeshPath == TEXT("/Engine/BasicShapes/Plane.Plane")) // Old mesh (deprecated) used for animation actor component
        {
            UStaticMesh* const UnitPlaneMesh = LoadObject<UStaticMesh>(this, UE::OdysseyAnimation::Private::DefaultMeshPath);
            SetStaticMesh(UnitPlaneMesh);
            FVector old_scale = GetRelativeScale3D();
            FVector new_scale = old_scale * FVector( 100.f, 100.f, 1.f ); // Because Plane.Plane mesh is 100x100 and S_1_Unit_Plane.S_1_Unit_Plane is 1x1
            SetRelativeScale3D( new_scale );
        }
    }

    if (Player)
    {
        PreviousPlayer = Player;
        Player->OnAnimationChanged().RemoveAll(this);
        Player->OnAnimationChanged().AddUObject(this, &UOdysseyAnimationComponent::OnPlayerAnimationChanged);
    }
}

TStructOnScope<FActorComponentInstanceData>
UOdysseyAnimationComponent::GetComponentInstanceData() const
{
    return MakeStructOnScope<FActorComponentInstanceData, FOdysseyAnimationComponentInstanceData>(this);
}

void
UOdysseyAnimationComponent::ApplyComponentInstanceData(FOdysseyAnimationComponentInstanceData* ComponentInstanceData)
{
    if (!ComponentInstanceData)
        return;

    Material = ComponentInstanceData->Material;
    Mode = ComponentInstanceData->Mode;
    Player = ComponentInstanceData->Player;
    Animation = ComponentInstanceData->Animation;
    LODGroup = ComponentInstanceData->LODGroup;
    bForceAnimationRatio = ComponentInstanceData->bForceAnimationRatio;
    ForceAnimationRatio = ComponentInstanceData->ForceAnimationRatio;
    //Here we don't call AnimationChanged() and similar "*Changed()" functions
    //to avoid calling RescaleToMatchAnimation()
    //The correct Transform is already applied by UStaticMeshComponent::ApplyComponentInstanceData()
    //Calling RescaleToMatchAnimation() here would prevent change the component scale in the details Panel

    DefaultPlayer->SetLODGroup(LODGroup);
    DefaultPlayer->SetAnimation(Animation);

    if (PreviousPlayer)
        PreviousPlayer->OnAnimationChanged().RemoveAll(this);

    PreviousPlayer = Player;

    if (Player)
    {
        Player->OnAnimationChanged().RemoveAll(this);
        Player->OnAnimationChanged().AddUObject(this, &UOdysseyAnimationComponent::OnPlayerAnimationChanged);
    }

    UpdateMaterialInstance();

    //TODO: Copy important parameters to DefaultPlayer
}

void
UOdysseyAnimationComponent::ModeChanged()
{
    UpdateMaterialInstance();
    ReportViewerState();
}

void
UOdysseyAnimationComponent::RescaleToMatchAnimation(UOdysseyAnimation* iAnimation)
{
    if (!iAnimation)
        return;

    if (!bForceAnimationRatio)
        return;

    float scale = 1.0f;
    FVector scaleVector(1.0f, 1.0f, 1.0f);
    switch (ForceAnimationRatio.BaseMeasurement)
    {
        case EOdysseyAnimationComponentMeasurement::Height:
        {
            scale = (float)iAnimation->GetWidth() / (float)iAnimation->GetHeight();
            scaleVector = FVector(scale * ForceAnimationRatio.BaseSize, ForceAnimationRatio.BaseSize, ForceAnimationRatio.BaseSize);
        }
        break;

        case EOdysseyAnimationComponentMeasurement::Width:
        {
            scale = (float)iAnimation->GetHeight() / (float)iAnimation->GetWidth();
            scaleVector = FVector(ForceAnimationRatio.BaseSize, scale *ForceAnimationRatio.BaseSize, ForceAnimationRatio.BaseSize);
        }
        break;
    }

    SetRelativeScale3D(scaleVector);
    MarkRenderStateDirty();
}

void
UOdysseyAnimationComponent::AnimationChanged()
{
    if (Mode == EOdysseyAnimationComponentMode::Animation)
    {
        DefaultPlayer->SetAnimation(Animation);
        RescaleToMatchAnimation(Animation);
    }
}

void
UOdysseyAnimationComponent::OnPlayerAnimationChanged()
{
    if (Mode == EOdysseyAnimationComponentMode::Player)
    {
        if (Player)
            RescaleToMatchAnimation(Player->GetAnimation());
    }
}

void
UOdysseyAnimationComponent::PlayerChanged()
{
    if (PreviousPlayer)
        PreviousPlayer->OnAnimationChanged().RemoveAll(this);

    PreviousPlayer = Player;

    if (Player)
    {
        Player->OnAnimationChanged().RemoveAll(this);
        Player->OnAnimationChanged().AddUObject(this, &UOdysseyAnimationComponent::OnPlayerAnimationChanged);
        RescaleToMatchAnimation(Player->GetAnimation());
    }
    UpdateMaterialInstance();
    ReportViewerState();
}

bool
UOdysseyAnimationComponent::GetForceAnimationRatio() const
{
    return bForceAnimationRatio;
}

FOdysseyAnimationComponentForceRatio
UOdysseyAnimationComponent::GetForceAnimationRatioParameters() const
{
    return ForceAnimationRatio;
}

void
UOdysseyAnimationComponent::SetForceAnimationRatio(bool ForceRatio)
{
    Modify();

    bForceAnimationRatio = ForceRatio;
    ForceAnimationRatioChanged();
}

void
UOdysseyAnimationComponent::SetForceAnimationRatioParameters(FOdysseyAnimationComponentForceRatio Parameters)
{
    Modify();

    ForceAnimationRatio = Parameters;
    ForceAnimationRatioChanged();
}

void
UOdysseyAnimationComponent::MaterialChanged()
{
    UpdateMaterialInstance();
}

void
UOdysseyAnimationComponent::LODGroupChanged()
{
    DefaultPlayer->SetLODGroup(LODGroup);
}

void
UOdysseyAnimationComponent::ForceAnimationRatioChanged()
{
    RescaleToMatchAnimation(Animation);
}

#if WITH_EDITOR
void
UOdysseyAnimationComponent::PropertyChanged(const FName& iPropertyName, bool iIsInteractive)
{
    if (!iIsInteractive)
    {
        if ( iPropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyAnimationComponent, Mode) )
            ModeChanged();
        if ( iPropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyAnimationComponent, Animation) )
            AnimationChanged();
        if ( iPropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyAnimationComponent, Player) )
            PlayerChanged();
        if ( iPropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyAnimationComponent, Material) )
            MaterialChanged();
        if ( iPropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyAnimationComponent, LODGroup) )
            LODGroupChanged();
    }

    if ( iPropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyAnimationComponent, bForceAnimationRatio) ||
        iPropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyAnimationComponent, ForceAnimationRatio) ||
        iPropertyName == GET_MEMBER_NAME_CHECKED(FOdysseyAnimationComponentForceRatio, BaseSize) ||
        iPropertyName == GET_MEMBER_NAME_CHECKED(FOdysseyAnimationComponentForceRatio, BaseMeasurement)
        )
        ForceAnimationRatioChanged();
}

void
UOdysseyAnimationComponent::PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent)
{
    bool isInteractive = PropertyChangedEvent.ChangeType & EPropertyChangeType::Interactive;
    PropertyChanged(PropertyChangedEvent.GetPropertyName(), isInteractive);
    Super::PostEditChangeProperty(PropertyChangedEvent);
}

void
UOdysseyAnimationComponent::PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent)
{
    //PostEditChangeChainProperty is called on the Archetype Component Object before PostEditChangeProperty
    //This fixes incoherences like  UOdysseyAnimationComponent::Animation != UOdysseyAnimationPlayer::Animation
    bool isInteractive = PropertyChangedEvent.ChangeType & EPropertyChangeType::Interactive;
    PropertyChanged(PropertyChangedEvent.GetPropertyName(), isInteractive);
    Super::PostEditChangeChainProperty(PropertyChangedEvent);
}

void
UOdysseyAnimationComponent::PostTransacted(const FTransactionObjectEvent& iTransactionEvent)
{
    Super::PostTransacted(iTransactionEvent);

    if ( iTransactionEvent.GetEventType() != ETransactionObjectEventType::UndoRedo )
        return;

    const TArray<FName>& changedPropertyNames = iTransactionEvent.GetChangedProperties();
    for ( const FName& propertyName : changedPropertyNames )
    {
        PropertyChanged(propertyName, false);
    }
}
#endif

void
UOdysseyAnimationComponent::UpdateMaterialInstance( bool iForceRecreate )
{
    if (!Material)
    {
        UStaticMeshComponent::SetMaterial(0, nullptr);
        return;
    }

    UMaterialInstanceDynamic* materialInstance = Cast<UMaterialInstanceDynamic>(UStaticMeshComponent::GetMaterial(0));
    if (iForceRecreate || !materialInstance || materialInstance->GetOuter() != this)
    {
        //A material instance is needed to be either {transient} or {public + standalone} (saved in its own asset)
        //If not, we get an error when saving the object containing it (here when we save the actor containing the component)
        //Here the material instance is not saved in its own asset so we set it to be transient
        //And we also define its Outer to be this, because it is owned by the Component even if it's Transient
        //By the way UImagePlateComponent in the ImagePlate Plugin does exactly the same
        materialInstance = UMaterialInstanceDynamic::Create(Material, this);
        materialInstance->SetFlags(RF_Transient);
        //materialInstance->SetFlags(RF_Public);
        UStaticMeshComponent::SetMaterial(0, materialInstance);
    }

    if (materialInstance->Parent != Material)
    {
        materialInstance->Parent = Material;
#if WITH_EDITOR
        materialInstance->PostEditChange();
#endif
    }

    UOdysseyAnimationPlayer* player = GetPlayer();
    if (!player)
    {
        materialInstance->ClearParameterValues();
        return;
    }

    UTextureRenderTarget2D* renderTarget = player->GetRenderTarget();
    if (!renderTarget)
    {
        //Needed because SetTextureParameterValue does nothing if texture is nullptr
        materialInstance->ClearParameterValues();
        return;
    }

    materialInstance->SetTextureParameterValue("AnimationTexture", renderTarget);
}


void
UOdysseyAnimationComponent::OnRegister()
{
    Super::OnRegister();
    UpdateMaterialInstance();
    ReportViewerState();
}

void
UOdysseyAnimationComponent::OnUnregister()
{
    UOdysseyAnimationPlayer* const FormerPlayer = ViewedPlayer.Get();
    if (FormerPlayer != nullptr)
    {
        FormerPlayer->RemoveViewer(this);
    }
    ViewedPlayer = nullptr;
    Super::OnUnregister();
}

void
UOdysseyAnimationComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* const ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    ReportViewerState();
}

void
UOdysseyAnimationComponent::SetComponentTickEnabled(const bool bEnabled)
{
    Super::SetComponentTickEnabled(bEnabled);
    ReportViewerState();
}

void
UOdysseyAnimationComponent::SetOffScreenBehaviour(const EOdysseyAnimationOffScreenBehaviour InOffScreenBehaviour)
{
    OffScreenBehaviour = InOffScreenBehaviour;
    ReportViewerState();
}

EOdysseyAnimationOffScreenBehaviour
UOdysseyAnimationComponent::GetOffScreenBehaviour() const
{
    return OffScreenBehaviour;
}

void
UOdysseyAnimationComponent::ReportViewerState()
{
    UOdysseyAnimationPlayer* const FormerPlayer = ViewedPlayer.Get();
    UOdysseyAnimationPlayer* NewPlayer = nullptr;
    if (IsRegistered())
    {
        NewPlayer = GetPlayer();
    }

    if (FormerPlayer != nullptr && FormerPlayer != NewPlayer)
    {
        FormerPlayer->RemoveViewer(this);
    }
    ViewedPlayer = NewPlayer;
    if (NewPlayer == nullptr)
    {
        return;
    }

    // On screen by default: an off-screen viewer of the same player must not suspend what this component shows.
    EOdysseyAnimationViewerState State = EOdysseyAnimationViewerState::OnScreen;
    const UWorld* const World = GetWorld();
    // The viewports of the editor do not all draw at the time of their world: there, the time of the last draw tells nothing.
    const bool bIsInGame = World != nullptr && World->IsGameWorld();
    // Without tick, the state would never be told again.
    const bool bIsTickEnabled = IsComponentTickEnabled();
    if (bIsInGame && bIsTickEnabled && OffScreenBehaviour == EOdysseyAnimationOffScreenBehaviour::Suspend)
    {
        State = ComputeViewerState(World);
    }
    NewPlayer->SetViewerState(this, State);
}

EOdysseyAnimationViewerState
UOdysseyAnimationComponent::ComputeViewerState(const TNotNull<const UWorld*> World) const
{
    // On screen: a component only drawn into a shadow shows no image.
    const float LastDrawSeconds = GetLastRenderTimeOnScreen();
    const double ElapsedSeconds = World->TimeSince(LastDrawSeconds);
    const float TrailSeconds = UE::OdysseyAnimation::Private::OnScreenToleranceFrames * World->GetDeltaSeconds();
    const float ToleranceSeconds = FMath::Max(UE::OdysseyAnimation::Private::OnScreenToleranceSeconds, TrailSeconds);
    if (ElapsedSeconds <= ToleranceSeconds)
    {
        return EOdysseyAnimationViewerState::OnScreen;
    }
    return EOdysseyAnimationViewerState::OffScreen;
}

/*
void
UOdysseyAnimationComponent::OnComponentCreated()
{
    Super::OnComponentCreated();
    UpdateMaterialInstance();
}
*/

//======================================================================================

//NEEDED BY FOdysseyStaticMeshComponentInstanceDataPATCH
#include "StaticMeshComponentLODInfo.h"

FOdysseyStaticMeshComponentInstanceDataPATCH::FOdysseyStaticMeshComponentInstanceDataPATCH(const UStaticMeshComponent* SourceComponent)
    : FPrimitiveComponentInstanceData(SourceComponent)
    , StaticMesh(SourceComponent->GetStaticMesh())
{
    for (const FStaticMeshComponentLODInfo& LODDataEntry : SourceComponent->LODData)
    {
        CachedStaticLighting.Add(LODDataEntry.OriginalMapBuildDataId);
        CachedStaticLighting.Add(LODDataEntry.MapBuildDataId);
    }

    // Backup the texture streaming data.
    StreamingTextureData = SourceComponent->StreamingTextureData;
#if WITH_EDITORONLY_DATA
    MaterialStreamingRelativeBoxes = SourceComponent->MaterialStreamingRelativeBoxes;
#endif

    // Cache instance vertex colors
    for (int32 LODIndex = 0; LODIndex < SourceComponent->LODData.Num(); ++LODIndex)
    {
        const FStaticMeshComponentLODInfo& LODInfo = SourceComponent->LODData[LODIndex];

        // Note: we don't need to check LODInfo.PaintedVertices here since it's not always required.
        if (LODInfo.OverrideVertexColors && LODInfo.OverrideVertexColors->GetNumVertices() > 0)
        {
            AddVertexColorData(LODInfo, LODIndex);
        }
    }
}

bool FOdysseyStaticMeshComponentInstanceDataPATCH::ContainsData() const
{
    return Super::ContainsData()
        || StreamingTextureData.Num() > 0
        || CachedStaticLighting.Num() > 0
#if WITH_EDITORONLY_DATA
        || MaterialStreamingRelativeBoxes.Num() > 0
#endif
        || StaticMesh != nullptr;
}

void FOdysseyStaticMeshComponentInstanceDataPATCH::ApplyToComponent(UActorComponent* Component, const ECacheApplyPhase CacheApplyPhase)
{
    Super::ApplyToComponent(Component, CacheApplyPhase);
    if (CacheApplyPhase == ECacheApplyPhase::PostUserConstructionScript)
    {
        CastChecked<UStaticMeshComponent>(Component)->ApplyComponentInstanceData(reinterpret_cast<FStaticMeshComponentInstanceData*>(this));
    }
}

void FOdysseyStaticMeshComponentInstanceDataPATCH::AddReferencedObjects(FReferenceCollector& Collector)
{
    Super::AddReferencedObjects(Collector);
    Collector.AddReferencedObject(StaticMesh);
}

/** Add vertex color data for a specified LOD before RerunConstructionScripts is called */
void FOdysseyStaticMeshComponentInstanceDataPATCH::AddVertexColorData(const struct FStaticMeshComponentLODInfo& LODInfo, uint32 LODIndex)
{
    if (VertexColorLODs.Num() <= (int32)LODIndex)
    {
        VertexColorLODs.SetNum(LODIndex + 1);
    }
    FStaticMeshVertexColorLODData& VertexColorData = VertexColorLODs[LODIndex];
    VertexColorData.LODIndex = LODIndex;
    VertexColorData.PaintedVertices = LODInfo.PaintedVertices;
    LODInfo.OverrideVertexColors->GetVertexColors(VertexColorData.VertexBufferColors);
}

/** Re-apply vertex color data after RerunConstructionScripts is called */
bool FOdysseyStaticMeshComponentInstanceDataPATCH::ApplyVertexColorData(UStaticMeshComponent* StaticMeshComponent) const
{
    bool bAppliedAnyData = false;

    if (StaticMeshComponent != NULL)
    {
        StaticMeshComponent->SetLODDataCount(VertexColorLODs.Num(), StaticMeshComponent->LODData.Num());

        // Its possible that we have recreated LODs in SetLODDataCount that existed prior
        // to reconstruction, but not *rebuilt* them because static lighting usage was clobbered
        // by the construction script. In this case we should recover the GUIDs we had before
        // so we dont end up creating new (non-deterministic) data
        for(int32 LODIndex = 0; LODIndex < StaticMeshComponent->LODData.Num(); ++LODIndex)
        {
            FStaticMeshComponentLODInfo& LODInfo = StaticMeshComponent->LODData[LODIndex];
            if(CachedStaticLighting.IsValidIndex((LODIndex*2)+1))
            {
                LODInfo.OriginalMapBuildDataId = CachedStaticLighting[(LODIndex*2)];
                LODInfo.MapBuildDataId = CachedStaticLighting[(LODIndex*2)+1];
            }
        }

        for (int32 LODDataIndex = 0; LODDataIndex < VertexColorLODs.Num(); ++LODDataIndex)
        {
            const FStaticMeshVertexColorLODData& VertexColorLODData = VertexColorLODs[LODDataIndex];
            uint32 LODIndex = VertexColorLODData.LODIndex;

            if (StaticMeshComponent->LODData.IsValidIndex(LODIndex))
            {
                FStaticMeshComponentLODInfo& LODInfo = StaticMeshComponent->LODData[LODIndex];
                // this component could have been constructed from a template
                // that had its own vert color overrides; so before we apply
                // the instance's color data, we need to clear the old
                // vert colors (so we can properly call InitFromColorArray())
                StaticMeshComponent->RemoveInstanceVertexColorsFromLOD(LODIndex);
                // may not be null at the start (could have been initialized
                // from a  component template with vert coloring), but should
                // be null at this point, after RemoveInstanceVertexColorsFromLOD()
                if (LODInfo.OverrideVertexColors == NULL && VertexColorLODData.VertexBufferColors.Num() > 0)
                {
                    LODInfo.PaintedVertices = VertexColorLODData.PaintedVertices;

                    LODInfo.OverrideVertexColors = new FColorVertexBuffer;
                    LODInfo.OverrideVertexColors->InitFromColorArray(VertexColorLODData.VertexBufferColors);

                    check(LODInfo.OverrideVertexColors->GetStride() > 0);
                    BeginInitResource(LODInfo.OverrideVertexColors);
                    bAppliedAnyData = true;
                }
            }
        }
    }

    return bAppliedAnyData;
}

//=======================================================================================

FOdysseyAnimationComponentInstanceData::FOdysseyAnimationComponentInstanceData(const UOdysseyAnimationComponent* SourceComponent)
    : FOdysseyStaticMeshComponentInstanceDataPATCH(SourceComponent)
{
    Material = SourceComponent->Material;
    Mode = SourceComponent->Mode;
    Animation = SourceComponent->Animation;
    Player = SourceComponent->Player;
    LODGroup = SourceComponent->LODGroup;
    DefaultPlayer = SourceComponent->DefaultPlayer;
    bForceAnimationRatio = SourceComponent->bForceAnimationRatio;
    ForceAnimationRatio = SourceComponent->ForceAnimationRatio;
}
