// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyAnimation.h"

#include "CanvasTypes.h"
#include "Engine/AssetUserData.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/FeedbackContext.h"
#include "Misc/PackageName.h"
#include "Misc/TransactionObjectEvent.h"
#include "RenderGraphBuilder.h"
#include "ScreenPass.h"
#include "TextureResource.h"
#include "UObject/DevObjectVersion.h"
#include "UObject/ObjectSaveContext.h"
#include "UObject/ObjectSaveOverride.h"
#include "UObject/SavePackage.h"

#if WITH_EDITOR
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#endif

#include "OdysseyAnimationFrameBaker.h"
#include "OdysseyAnimationLog.h"
#include "OdysseyAnimationRenderingOverride.h"
#include "OdysseyAnimationRenderContext.h"
#include "OdysseyTextureHelper.h"
#include "OdysseyRenderContext.h"

#define LOCTEXT_NAMESPACE "Animation"

DEFINE_LOG_CATEGORY(LogOdysseyAnimation);

int
UOdysseyAnimation::GetWidth() const
{
    return mWidth;
}

int
UOdysseyAnimation::GetHeight() const
{
    return mHeight;
}

int
UOdysseyAnimation::GetWidthFromHeightKeepingRatio( int iHeight )
{
    float ratio = mWidth / (float)mHeight;

    return int( iHeight * ratio );
}
int
UOdysseyAnimation::GetHeightFromWidthKeepingRatio( int iWidth )
{
    float ratio = mWidth / (float)mHeight;

    return int( iWidth / ratio );
}

EOdysseyAnimationFormat
UOdysseyAnimation::GetFormat() const
{
    return Format;
}

FTimespan
UOdysseyAnimation::GetDuration() const
{
    if (GetFrameCount() == 0)
    {
        return FTimespan::FromSeconds(0);
    }
    return FTimespan::FromSeconds(GetFrameCount() / GetFramesPerSecond()) - FTimespan(1);
}

FInt32Range
UOdysseyAnimation::GetFrameRange() const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyAnimation::GetFrameRange);
    #if WITH_EDITOR
    return FInt32Range::Inclusive(GetLeftBoundValue(), GetRightBoundValue());
    #else
    int frameCount = 0;
    for (const FOdysseyAnimationFrame& frame : Frames)
    {
        frameCount += frame.Exposure;
    }
    return FInt32Range::Inclusive(0, frameCount - 1);
    #endif
}

int
UOdysseyAnimation::GetFrameCount() const
{
    FInt32Range frameRange = GetFrameRange();
    return FMath::Max(0, frameRange.GetUpperBoundValue() - frameRange.GetLowerBoundValue() + 1);
}

float
UOdysseyAnimation::GetFramesPerSecond() const
{
    return FramesPerSecond;
}

TRange<FTimespan>
UOdysseyAnimation::GetFrameTimeRange(int iFrameIndex) const
{
    FTimespan start = FTimespan::FromSeconds(iFrameIndex / GetFramesPerSecond());

    //Remove one tick because end timespan is included in the range
    //That way we never have two frame with overlapping timeranges
    FTimespan end = FTimespan::FromSeconds((iFrameIndex + 1) / GetFramesPerSecond()) - FTimespan(1);
    return TRange<FTimespan>(start, end);
}

/* UMediaSource overrides
 *****************************************************************************/

FString UOdysseyAnimation::GetUrl() const
{
    return FString(TEXT("odysseyanimation://")) + GetPathName();
}

bool UOdysseyAnimation::Validate() const
{
    return true;
}

int
UOdysseyAnimation::GetFrameIndexAtFrame(int iFrame) const
{
    int frameIndex = 0;
    int framePos = 0;
    for (const FOdysseyAnimationFrame& frame : Frames)
    {
        if ( iFrame >= framePos && iFrame < framePos + frame.Exposure)
            return frameIndex;

        framePos += frame.Exposure;
        frameIndex++;
    }
    return INDEX_NONE;
}

TArray<FOdysseyRenderingCompositionEntry>
UOdysseyAnimation::GetRenderingComposition(uint64 iRenderType, int iFrameIndex) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyAnimation::GetRenderingComposition);
    TArray<FOdysseyRenderingCompositionEntry> idComposition = { GetRenderingCompositionEntry() };

#if WITH_EDITOR
    const IOdysseyTextureRenderingAbility* renderingOverride = GetRenderingOverride();
    if ( !renderingOverride )
        return idComposition;

    idComposition.Append(renderingOverride->GetRenderingComposition(iRenderType, iFrameIndex));
#else
    int frameIndex = GetFrameIndexAtFrame(iFrameIndex);
    if ( frameIndex == INDEX_NONE )
        return idComposition;

    const TArray<FOdysseyRenderingCompositionEntry> frameComposition = UE::OdysseyRendering::MakeUnrevisedComposition(Frames[frameIndex].RenderingComposition);
    idComposition.Append(frameComposition);
#endif

    return idComposition;
}

FIntRect
UOdysseyAnimation::GetDefaultRenderRect() const
{
    return FIntRect(0, 0, GetWidth(), GetHeight());
}

bool
UOdysseyAnimation::BuildRenderPipelineInternal(
    IOdysseyTextureRenderingAbility::FRenderFunction& oRenderFunction,
    const TArray<const IOdysseyTextureRenderingAbility*>& iParents, const FOdysseyRenderContext* RenderContext
) const
{
    const FOdysseyAnimationRenderContext* AnimationContext = RenderContext ? RenderContext->GetExtension<FOdysseyAnimationRenderContext>() : nullptr;
    const FFrameNumber Frame = AnimationContext ? AnimationContext->Frame.Get(FFrameNumber(0)) : FFrameNumber(0);
#if WITH_EDITOR
    const IOdysseyTextureRenderingAbility* renderingOverride = GetRenderingOverride();
    if ( !renderingOverride )
        return false;

    return renderingOverride->BuildRenderPipeline(oRenderFunction, iParents, RenderContext);
#else
    UTexture2D* srcTexture2D = nullptr;
    int frameIndex = GetFrameIndexAtFrame(Frame.Value);
    if (frameIndex != INDEX_NONE)
    {
        if (Frames[frameIndex].Texture)
            srcTexture2D = Frames[frameIndex].Texture;
    }

    if (!srcTexture2D)
        return false;

    oRenderFunction = [srcTexture2D](
        FRDGBuilder& iGraphBuilder,
        ERHIFeatureLevel::Type iFeatureLevel,
        FRDGTextureRef iDestinationTexture,
        const FIntRect& iSrcRect,
        const FIntRect& iDstRect,
        const FMatrix& iSrcTransform
        )
    {
        AddClearRenderTargetPass(iGraphBuilder, iDestinationTexture, FLinearColor::Transparent, iDstRect);

        FRDGTextureRef sourceTexture = iGraphBuilder.RegisterExternalTexture(CreateRenderTarget(srcTexture2D->GetResource()->TextureRHI, TEXT("UOdysseyAnimation::sourceTexture")));

        AddDrawTexturePass(
            iGraphBuilder,
            FScreenPassViewInfo(),
            sourceTexture,
            iDestinationTexture,
            iSrcRect.Min,
            iSrcRect.Size(),
            iDstRect.Min,
            iDstRect.Size()
        );
    };

    return true;
#endif
}

UTextureRenderTarget2D*
UOdysseyAnimation::CreateRenderingRenderTarget() const
{
    UTextureRenderTarget2D* renderTarget = NewObject<UTextureRenderTarget2D>();
    ETextureRenderTargetFormat renderTargetFormat = RTF_RGBA8;
    switch(Format)
    {
        case EOdysseyAnimationFormat::BGRA8:
        {
            renderTarget->RenderTargetFormat = RTF_RGBA8_SRGB;
            renderTarget->bForceLinearGamma = false;
        }
        break;

        case EOdysseyAnimationFormat::RGBAF:
        {
            renderTarget->RenderTargetFormat = RTF_RGBA32f;
            renderTarget->bForceLinearGamma = true;
        }
        break;
        default: checkf(false, TEXT("Non implemented format"))
    }
    renderTarget->SRGB = renderTarget->IsSRGB();
    renderTarget->InitAutoFormat(mWidth, mHeight);

    return renderTarget;
}

#if WITH_EDITOR
EOdysseyAnimationBoundMode
UOdysseyAnimation::GetLeftBoundMode() const
{
    return LeftBoundMode;
}

EOdysseyAnimationBoundMode
UOdysseyAnimation::GetRightBoundMode() const
{
    return RightBoundMode;
}

int
UOdysseyAnimation::GetLeftBoundValue() const
{
    switch ( LeftBoundMode )
    {
        case EOdysseyAnimationBoundMode::Automatic:
        {
            const IOdysseyTextureRenderingAbility* source = GetRenderingOverride();
            if ( !source )
                return 0;

            FInt32Range frameRange = source->GetFrameRange();
            return frameRange.GetLowerBoundValue();
        }

        case EOdysseyAnimationBoundMode::Manual:
        {
            return FMath::Max(0, LeftBound);
        }
    }
    return LeftBound;
}

int
UOdysseyAnimation::GetRightBoundValue() const
{
    switch ( RightBoundMode )
    {
        case EOdysseyAnimationBoundMode::Automatic:
        {
            const IOdysseyTextureRenderingAbility* source = GetRenderingOverride();
            if ( !source )
                return 0;

            FInt32Range frameRange = source->GetFrameRange();
            return frameRange.GetUpperBoundValue();
        }

        case EOdysseyAnimationBoundMode::Manual:
        {
            return FMath::Max(0, RightBound);
        }
    }
    return RightBound;
}

void
UOdysseyAnimation::SetLeftBoundMode(EOdysseyAnimationBoundMode iMode)
{
    Modify();
    LeftBoundMode = iMode;

    OnLeftBoundModeChanged();
}

void
UOdysseyAnimation::SetRightBoundMode(EOdysseyAnimationBoundMode iMode)
{
    Modify();
    RightBoundMode = iMode;

    OnRightBoundModeChanged();
}

void
UOdysseyAnimation::SetLeftBoundValue(int iValue)
{
    Modify();
    LeftBound = iValue;

    OnLeftBoundChanged();
}

void
UOdysseyAnimation::SetRightBoundValue(int iValue)
{
    Modify();
    RightBound = iValue;

    OnRightBoundChanged();
}
#endif

#if WITH_EDITOR
void
UOdysseyAnimation::Init(int iWidth, int iHeight, EOdysseyAnimationFormat iFormat, float iFramesPerSecond)
{
    mWidth = iWidth;
    mHeight = iHeight;
    Format = iFormat;
    FramesPerSecond = iFramesPerSecond;
}

void
UOdysseyAnimation::PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent)
{
    Super::PostEditChangeProperty(PropertyChangedEvent);

    if (PropertyChangedEvent.ChangeType & EPropertyChangeType::Interactive)
        return;

    PropertyChanged(PropertyChangedEvent.GetPropertyName());
}

void
UOdysseyAnimation::PostTransacted(const FTransactionObjectEvent& iTransactionEvent)
{
    Super::PostTransacted(iTransactionEvent);

    if ( iTransactionEvent.GetEventType() != ETransactionObjectEventType::UndoRedo )
        return;

    const TArray<FName>& changedPropertyNames = iTransactionEvent.GetChangedProperties();
    for ( const FName& propertyName : changedPropertyNames )
    {
        PropertyChanged(propertyName);
    }
}

void
UOdysseyAnimation::OnLeftBoundModeChanged()
{
    const IOdysseyTextureRenderingAbility* source = GetRenderingOverride();
    if ( !source )
        return;

    FInt32Range frameRange = source->GetFrameRange();
    LeftBound = frameRange.GetLowerBoundValue();
    RightBound = FMath::Max(GetLeftBoundValue(), RightBound);
}

void
UOdysseyAnimation::OnRightBoundModeChanged()
{
    const IOdysseyTextureRenderingAbility* source = GetRenderingOverride();
    if ( !source )
        return;

    FInt32Range frameRange = source->GetFrameRange();
    RightBound = frameRange.GetUpperBoundValue();
    LeftBound = FMath::Min(LeftBound, GetRightBoundValue());
}

void
UOdysseyAnimation::OnLeftBoundChanged()
{
    if (LeftBoundMode == EOdysseyAnimationBoundMode::Automatic)
    {
        const IOdysseyTextureRenderingAbility* source = GetRenderingOverride();
        if ( !source )
            return;

        FInt32Range frameRange = source->GetFrameRange();
        LeftBound = frameRange.GetLowerBoundValue();
    }
    else
    {
        LeftBound = FMath::Clamp(LeftBound, 0, GetRightBoundValue());
    }
}

void
UOdysseyAnimation::OnRightBoundChanged()
{
    if (RightBoundMode == EOdysseyAnimationBoundMode::Automatic)
    {
        const IOdysseyTextureRenderingAbility* source = GetRenderingOverride();
        if ( !source )
            return;

        FInt32Range frameRange = source->GetFrameRange();
        RightBound = frameRange.GetUpperBoundValue();
    }
    else
    {
        RightBound = FMath::Max( RightBound, GetLeftBoundValue() );
    }
}

void
UOdysseyAnimation::PropertyChanged(const FName& iPropertyName)
{
    if ( iPropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyAnimation, LeftBoundMode) )
    {
        OnLeftBoundModeChanged();
    }

    if ( iPropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyAnimation, RightBoundMode) )
    {
        OnRightBoundModeChanged();
    }

    if ( iPropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyAnimation, LeftBound) )
    {
        OnLeftBoundChanged();
    }

    if ( iPropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyAnimation, RightBound) )
    {
        OnRightBoundChanged();
    }

    if ( iPropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyAnimation, bLinearCompositing) )
    {
        // Blending changes every pixel but not the composition ids, so a composition change would not refresh views.
        RenderingChanged(false);
    }
}

void
UOdysseyAnimation::GetAssetRegistryTags( FAssetRegistryTagsContext ioContext ) const
{
    Super::GetAssetRegistryTags( ioContext );

    ioContext.AddTag( { "Image Size", FString::Printf(TEXT("%dx%d"), mWidth, mHeight), FAssetRegistryTag::TT_Alphabetical } );

    // don't display the decimal part if none
    if( ((int)FramesPerSecond) == FramesPerSecond )
        ioContext.AddTag( { "Frame Rate", FString::Printf(TEXT("%d fps"), (int)FramesPerSecond), FAssetRegistryTag::TT_Alphabetical } );
    else
        ioContext.AddTag( { "Frame Rate", FString::Printf(TEXT("%.2f fps"), FramesPerSecond), FAssetRegistryTag::TT_Alphabetical } );
}

void
UOdysseyAnimation::GetAssetRegistryTagMetadata( TMap<FName, FAssetRegistryTagMetadata>& OutMetadata ) const
{
    Super::GetAssetRegistryTagMetadata( OutMetadata );

    OutMetadata.Add(
        "Image Size",
        FAssetRegistryTagMetadata()
        .SetDisplayName( NSLOCTEXT( "OdysseyAnimation", "ImageSize_Label", "Image Size" ) )
        .SetTooltip( NSLOCTEXT( "OdysseyAnimation", "ImageSize_Tooltip", "Image size" ) )
    );

    OutMetadata.Add(
        "Frame Rate",
        FAssetRegistryTagMetadata()
        .SetDisplayName( NSLOCTEXT( "OdysseyAnimation", "FrameRate_Label", "Frame Rate" ) )
        .SetTooltip( NSLOCTEXT( "OdysseyAnimation", "FrameRate_Tooltip", "Frame Rate" ) )
    );
}

void
UOdysseyAnimation::PreSave(FObjectPreSaveContext SaveContext)
{
    Super::PreSave(SaveContext);

    if ( SaveContext.IsCooking() )
        return;

    if( !FApp::CanEverRender() ) //Returns false while packaging a Game, in which case any rendering is forbidden and Render_GameThread would fail
        return;

    BakedFrames = FOdysseyAnimationFrameBaker::Bake(*this, this, BakedFrames);

    // Frames a cook-on-the-side built from the previous pixels must not outlive them.
    CookedFrames.ReleaseAll(Frames);
}

void
UOdysseyAnimation::CollectSaveOverrides(FObjectCollectSaveOverridesContext SaveContext)
{
    Super::CollectSaveOverrides(SaveContext);

    if (SaveContext.IsCooking())
    {
        return;
    }

    // Only cooked packages hold frames: an editor save during a cook-on-the-side must not write them.
    FObjectSaveOverride ObjectOverride;
    FPropertySaveOverride& FramesOverride = ObjectOverride.PropOverrides.AddDefaulted_GetRef();
    UClass* AnimationClass = StaticClass();
    FProperty* FramesProperty = FindFProperty<FProperty>(AnimationClass, GET_MEMBER_NAME_CHECKED(UOdysseyAnimation, Frames));
    FramesOverride.PropertyPath = FFieldPath(FramesProperty);
    FramesOverride.bMarkTransient = true;
    SaveContext.AddSaveOverride(this, MoveTemp(ObjectOverride));
}

void
UOdysseyAnimation::BeginCacheForCookedPlatformData(const ITargetPlatform* TargetPlatform)
{
    Super::BeginCacheForCookedPlatformData(TargetPlatform);

    if (BakedFrames.IsEmpty() && GetFrameCount() > 0)
    {
        UE_LOGF(LogOdysseyAnimation, Error, "%ls has no baked frames and would play nothing once cooked: open and save it in the editor.", *GetPathName());
    }

    CookedFrames.Acquire(TargetPlatform, this, BakedFrames, Frames);
}

void
UOdysseyAnimation::ClearCachedCookedPlatformData(const ITargetPlatform* TargetPlatform)
{
    CookedFrames.Release(TargetPlatform, Frames);

    Super::ClearCachedCookedPlatformData(TargetPlatform);
}

void
UOdysseyAnimation::ClearAllCachedCookedPlatformData()
{
    CookedFrames.ReleaseAll(Frames);

    Super::ClearAllCachedCookedPlatformData();
}

UTexture2D*
UOdysseyAnimation::CreateExportTexture( const FString& iAssetName, const FString& iPackagePath, UClass* iAssetClass, UFactory* iFactory ) //override
{
    IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>( "AssetTools" ).Get();
    UObject* object = AssetTools.CreateAsset(
        iAssetName,
        iPackagePath,
        iAssetClass,
        iFactory
    );

    UTexture2D* texture = Cast<UTexture2D>( object );
    if( !ensure( texture ) )
        return nullptr;

    switch( Format )
    {
        case EOdysseyAnimationFormat::BGRA8:
        {
            texture->PreEditChange( nullptr );
            texture->Source.Init( mWidth, mHeight, 1, 1, TSF_BGRA8 );
            texture->SRGB = true;
            texture->PostEditChange();
        }
        break;

        case EOdysseyAnimationFormat::RGBAF:
        {
            texture->PreEditChange( nullptr );
            texture->Source.Init( mWidth, mHeight, 1, 1, TSF_RGBA32F );
            texture->SRGB = false;
            texture->PostEditChange();
        }
        break;
        default: checkf( false, TEXT( "Non implemented format" ) )
    }

    return texture;
}

void
UOdysseyAnimation::OnRefreshReferencedPalette(UOdysseyPalette* iPalette)
{
    //CanEverRender() returns false while packaging a Game, in which case any rendering is forbidden
    //Refreshing cells palette, leads to rendering, so we don't want that
    //Also if this function is called during Palette's PreSave
    //And we ABSOLUTELY don't want SavePackage() to be called at this moment
    //because it leads to assets file handles to be locked on windows, preventing any Game Packaging to succeed
    if( !FApp::CanEverRender() )
        return;

    for (UAssetUserData* userData : AssetUserData)
    {
        IOdysseyPaletteReferencer* referencer = Cast<IOdysseyPaletteReferencer>(userData);
        if (referencer)
            referencer->OnRefreshReferencedPalette(iPalette);
    }
}

UOdysseyAnimation::FOnLegacyEditorDataLoaded&
UOdysseyAnimation::OnLegacyEditorDataLoaded()
{
    static FOnLegacyEditorDataLoaded delegate;
    return delegate;
}

#endif

#if WITH_EDITOR
const IOdysseyTextureRenderingAbility*
UOdysseyAnimation::GetRenderingOverride() const
{
    for (UAssetUserData* userData : AssetUserData)
    {
        const IOdysseyAnimationRenderingOverride* renderingOverride = Cast<IOdysseyAnimationRenderingOverride>(userData);
        const IOdysseyTextureRenderingAbility* overridingAbility = renderingOverride ? renderingOverride->GetAnimationRenderingOverride() : nullptr;
        if (overridingAbility)
            return overridingAbility;
    }

    return nullptr;
}
#endif

#if WITH_EDITORONLY_DATA
bool
UOdysseyAnimation::HasLegacyEditorData() const
{
    return HasLegacyLayerStack() || HasLegacyPalettes() || HasLegacyToolCollections();
}

bool
UOdysseyAnimation::HasLegacyLayerStack() const
{
    return mLayerStack_DEPRECATED != nullptr;
}

bool
UOdysseyAnimation::HasLegacyPalettes() const
{
    return !Palettes_DEPRECATED.IsEmpty();
}

bool
UOdysseyAnimation::HasLegacyToolCollections() const
{
    return !ToolCollections_DEPRECATED.IsEmpty();
}

UObject*
UOdysseyAnimation::TakeLegacyLayerStack()
{
    UObject* layerStack = mLayerStack_DEPRECATED;
    mLayerStack_DEPRECATED = nullptr;
    return layerStack;
}

TArray<UOdysseyPaletteSet*>
UOdysseyAnimation::TakeLegacyPalettes()
{
    TArray<UOdysseyPaletteSet*> palettes = MoveTemp(Palettes_DEPRECATED);
    Palettes_DEPRECATED.Reset();
    return palettes;
}

TArray<FSoftObjectPath>
UOdysseyAnimation::TakeLegacyToolCollections()
{
    TArray<FSoftObjectPath> toolCollections = MoveTemp(ToolCollections_DEPRECATED);
    ToolCollections_DEPRECATED.Reset();
    return toolCollections;
}
#endif

namespace
{
/** Custom version of UOdysseyAnimation. */
struct FOdysseyAnimationObjectVersion
{
    enum Type
    {
        // Before any version changes were made: layers were blended with linear colors
        BeforeCustomVersionWasAdded,

        // Layers are blended with sRGB encoded colors unless bLinearCompositing is set
        EncodedCompositingByDefault,

        // Editor saves bake frames as editor-only pixels instead of frame textures, which only cooks build
        FramesBakedAsEditorPixels,

        // -----<new versions can be added above this line>-------------------------------------------------
        VersionPlusOne,
        LatestVersion = VersionPlusOne - 1
    };

    // The GUID for this custom version number
    const static FGuid GUID;
};

const FGuid FOdysseyAnimationObjectVersion::GUID(0x6A2F43C1, 0x8B0E4D27, 0x9C5A1E73, 0x40D8B612);
FDevVersionRegistration GRegisterOdysseyAnimationObjectVersion(FOdysseyAnimationObjectVersion::GUID, FOdysseyAnimationObjectVersion::LatestVersion, TEXT("OdysseyAnimation"));
}

#if WITH_EDITOR
bool
UOdysseyAnimation::UsesLinearCompositing() const
{
    return bLinearCompositing;
}

void
UOdysseyAnimation::SetLinearCompositing(bool bValue)
{
    Modify();
    bLinearCompositing = bValue;
    PropertyChanged(GET_MEMBER_NAME_CHECKED(UOdysseyAnimation, bLinearCompositing));
}
#endif

void
UOdysseyAnimation::Serialize(FArchive& Ar)
{
    Super::Serialize(Ar);
    Ar.UsingCustomVersion(FOdysseyAnimationObjectVersion::GUID);

#if WITH_EDITORONLY_DATA
    // Only package files carry baked frames: they are rebaked at each save, never edited, undone or duplicated.
    if (Ar.IsPersistent() && !Ar.IsFilterEditorOnly() && Ar.CustomVer(FOdysseyAnimationObjectVersion::GUID) >= FOdysseyAnimationObjectVersion::FramesBakedAsEditorPixels)
    {
        SerializeBakedFrames(Ar);
    }
#endif
}

#if WITH_EDITORONLY_DATA
void
UOdysseyAnimation::SerializeBakedFrames(FArchive& Ar)
{
    int32 NumFrames = BakedFrames.Num();
    Ar << NumFrames;
    if (Ar.IsLoading())
    {
        BakedFrames.SetNum(NumFrames);
    }

    for (FOdysseyAnimationBakedFrame& BakedFrame : BakedFrames)
    {
        BakedFrame.Serialize(Ar, this);
    }
}

void
UOdysseyAnimation::MigrateLegacyFrameTextures()
{
    BakedFrames.Reset(Frames.Num());
    for (int32 FrameIndex = 0; FrameIndex < Frames.Num(); FrameIndex++)
    {
        const FOdysseyAnimationFrame& Frame = Frames[FrameIndex];
        if (Frame.Texture)
        {
            Frame.Texture->ConditionalPostLoad();
        }

        TOptional<FOdysseyAnimationBakedFrame> BakedFrame = FOdysseyAnimationBakedFrame::CreateFromLegacyFrame(this, Frame);
        if (BakedFrame.IsSet())
        {
            BakedFrames.Add(MoveTemp(*BakedFrame));
        }
        else
        {
            UE_LOGF(LogOdysseyAnimation, Warning, "%ls: legacy frame %d is dropped; save the animation in the editor to bake it again.", *GetPathName(), FrameIndex);
        }

        // Released at once rather than at the next garbage collection: a long animation holds hundreds of frame textures.
        if (Frame.Texture)
        {
            Odyssey::TextureHelper::ReleaseLegacyTexture(Frame.Texture);
        }
    }

    Frames.Empty();
}

TConstArrayView<FOdysseyAnimationBakedFrame>
UOdysseyAnimation::GetBakedFrames() const
{
    return BakedFrames;
}
#endif

void
UOdysseyAnimation::PostLoad()
{
    Super::PostLoad();

#if WITH_EDITORONLY_DATA
    // Keep the colors of animations created when layers were blended with linear colors.
    if (GetLinkerCustomVersion(FOdysseyAnimationObjectVersion::GUID) < FOdysseyAnimationObjectVersion::EncodedCompositingByDefault)
    {
        bLinearCompositing = true;
    }

    // Older editor saves stored frame textures, which the editor no longer keeps.
    const UPackage* Package = GetPackage();
    const bool bIsCooked = Package->HasAnyPackageFlags(PKG_Cooked);
    const int32 Version = GetLinkerCustomVersion(FOdysseyAnimationObjectVersion::GUID);
    if (!bIsCooked && Version < FOdysseyAnimationObjectVersion::FramesBakedAsEditorPixels)
    {
        MigrateLegacyFrameTextures();
    }
#endif

#if WITH_EDITOR
    if (HasLegacyEditorData())
        OnLegacyEditorDataLoaded().Broadcast(this);
#endif
}

void
UOdysseyAnimation::AddAssetUserData(UAssetUserData* InUserData)
{
    if (!InUserData)
        return;

    UAssetUserData* existingData = GetAssetUserDataOfClass(InUserData->GetClass());
    if (existingData)
        AssetUserData.Remove(existingData);

    AssetUserData.Add(InUserData);
}

void
UOdysseyAnimation::RemoveUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass)
{
    for (int32 dataIndex = AssetUserData.Num() - 1; dataIndex >= 0; dataIndex--)
    {
        UAssetUserData* userData = AssetUserData[dataIndex];
        if (userData && userData->IsA(InUserDataClass))
            AssetUserData.RemoveAt(dataIndex);
    }
}

UAssetUserData*
UOdysseyAnimation::GetAssetUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass)
{
    for (UAssetUserData* userData : AssetUserData)
    {
        if (userData && userData->IsA(InUserDataClass))
            return userData;
    }

    return nullptr;
}

const TArray<UAssetUserData*>*
UOdysseyAnimation::GetAssetUserDataArray() const
{
    return &ToRawPtrTArrayUnsafe(AssetUserData);
}


#undef LOCTEXT_NAMESPACE
