// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyAnimation.h"

#include "Algo/Count.h"
#include "CanvasTypes.h"
#include "Engine/AssetUserData.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/FeedbackContext.h"
#include "Misc/PackageName.h"
#include "Misc/TransactionObjectEvent.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "UObject/DevObjectVersion.h"
#include "UObject/ObjectSaveContext.h"
#include "UObject/SavePackage.h"
#include "UObject/UObjectHash.h"

#if WITH_EDITOR
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "Interfaces/ITargetPlatform.h"
#endif

#include "OdysseyAnimationCookFormatResolver.h"
#include "OdysseyAnimationCookSettings.h"
#include "OdysseyAnimationCooker.h"
#include "OdysseyAnimationImageRenderer.h"
#include "OdysseyAnimationImageTexture.h"
#include "OdysseyAnimationLog.h"
#include "OdysseyAnimationRenderContext.h"
#include "OdysseyAnimationSource.h"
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
    return RunTable.GetFrameRange();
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
    const int32 RunIndex = RunTable.FindRun(iFrame);
    if (RunIndex == INDEX_NONE)
    {
        return INDEX_NONE;
    }

    const TConstArrayView<FOdysseyAnimationRun> Runs = RunTable.GetRuns();
    return Runs[RunIndex].ImageIndex;
}

const FOdysseyAnimationRunTable&
UOdysseyAnimation::GetRunTable() const
{
    return RunTable;
}

void
UOdysseyAnimation::SetRunTableForTests(FOdysseyAnimationRunTable InRunTable)
{
    RunTable = MoveTemp(InRunTable);
}

const FOdysseyAnimationCookedImages&
UOdysseyAnimation::GetCookedImages() const
{
    return CookedImages;
}

#if WITH_EDITOR
const FOdysseyAnimationCookedImages*
UOdysseyAnimation::FindCookedImages(const ITargetPlatform* TargetPlatform) const
{
    return CookCache.Find(TargetPlatform);
}
#endif

TArray<FOdysseyRenderingCompositionEntry>
UOdysseyAnimation::GetRenderingComposition(EOdysseyRenderingType iRenderType, int iFrameIndex) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyAnimation::GetRenderingComposition);
    TArray<FOdysseyRenderingCompositionEntry> idComposition = { GetRenderingCompositionEntry() };

#if WITH_EDITOR
    const IOdysseyTextureRenderingAbility* source = GetSourceRenderingAbility();
    if (source)
    {
        idComposition.Append(source->GetRenderingComposition(iRenderType, iFrameIndex));
        return idComposition;
    }
#endif

    const int32 ImageIndex = GetFrameIndexAtFrame(iFrameIndex);
    const int32 NumCookedImages = CookedImages.Num();
    if (ImageIndex < 0 || ImageIndex >= NumCookedImages)
    {
        return idComposition;
    }

    // The same id at each load: a reader only compares it with the ids of the other images of the animation.
    const FGuid ImageId = FGuid::NewDeterministicGuid(TEXTVIEW("OdysseyAnimationImage"), ImageIndex);
    const TArray<FGuid> ImageIds = { ImageId };
    const TArray<FOdysseyRenderingCompositionEntry> ImageComposition = UE::OdysseyRendering::MakeUnrevisedComposition(ImageIds);
    idComposition.Append(ImageComposition);
    return idComposition;
}

FIntRect
UOdysseyAnimation::GetDefaultRenderRect() const
{
    return FIntRect(0, 0, GetWidth(), GetHeight());
}

bool
UOdysseyAnimation::BuildContentRenderFunction(
    const FOdysseyRenderContext& RenderContext, IOdysseyTextureRenderingAbility::FRenderFunction& oRenderFunction
) const
{
    const FOdysseyAnimationRenderContext* AnimationContext = RenderContext.GetExtension<FOdysseyAnimationRenderContext>();
    const FFrameNumber Frame = AnimationContext ? AnimationContext->Frame.Get(FFrameNumber(0)) : FFrameNumber(0);
#if WITH_EDITOR
    const IOdysseyTextureRenderingAbility* source = GetSourceRenderingAbility();
    if (source)
    {
        return source->BuildRenderFunction(RenderContext, oRenderFunction);
    }
#endif

    // Without editable content, the animation plays its cooked images.
    const int32 ImageIndex = GetFrameIndexAtFrame(Frame.Value);
    const int32 NumCookedImages = CookedImages.Num();
    if (ImageIndex < 0 || ImageIndex >= NumCookedImages)
    {
        return false;
    }

    TSharedPtr<const FOdysseyAnimationImageTexture> CookedImage;
    if (AnimationContext)
    {
        CookedImage = AnimationContext->CookedImage;
    }

    if (!CookedImage.IsValid())
    {
        // The reads of the images belong to the readers: nothing is read here on their behalf.
        UE_LOGF(LogOdysseyAnimation, Warning, "%ls: frame %d is rendered without its cooked image, which the reader has to acquire from its image stream.", *GetPathName(), Frame.Value);
        return false;
    }

    oRenderFunction = [CookedImage](
        FRDGBuilder& iGraphBuilder,
        EShaderPlatform iShaderPlatform,
        FRDGTextureRef iDestinationTexture,
        const FIntRect& iSrcRect,
        const FIntRect& iDstRect,
        const FMatrix& iSrcTransform
        ) -> void
    {
        AddClearRenderTargetPass(iGraphBuilder, iDestinationTexture, FLinearColor::Transparent, iDstRect);
        CookedImage->AddDrawPass(iGraphBuilder, iDestinationTexture, iSrcRect, iDstRect);
    };

    return true;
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
            const IOdysseyTextureRenderingAbility* source = GetSourceRenderingAbility();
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
            const IOdysseyTextureRenderingAbility* source = GetSourceRenderingAbility();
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
    const IOdysseyTextureRenderingAbility* source = GetSourceRenderingAbility();
    if ( !source )
        return;

    FInt32Range frameRange = source->GetFrameRange();
    LeftBound = frameRange.GetLowerBoundValue();
    RightBound = FMath::Max(GetLeftBoundValue(), RightBound);
}

void
UOdysseyAnimation::OnRightBoundModeChanged()
{
    const IOdysseyTextureRenderingAbility* source = GetSourceRenderingAbility();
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
        const IOdysseyTextureRenderingAbility* source = GetSourceRenderingAbility();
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
        const IOdysseyTextureRenderingAbility* source = GetSourceRenderingAbility();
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
        RenderingChanged(EOdysseyRenderingChangeType::Pixels);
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

    // Without the editable content, nothing tells what the frames show: the saved images and runs stay.
    if (GetSourceRenderingAbility() == nullptr)
    {
        return;
    }

    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyAnimation::UpdateImagesAtSave);
    const double StartSeconds = FPlatformTime::Seconds();
    const FOdysseyAnimationRunChanges Changes = Images.FindChangedRuns(*this, RunTable);

    // A procedural save writes no file the user opens, and a commandlet may run without a GPU.
    const bool bCanRender = FApp::CanEverRender() && !SaveContext.IsProceduralSave();
    const int32 NumRuns = Changes.Runs.Num();
    TArray<FSharedBuffer> RenderedPixels;
    RenderedPixels.SetNum(NumRuns);
    if (bCanRender)
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyAnimation::RenderChangedImages);
        RenderedPixels = FOdysseyAnimationImageRenderer::Update(this, *this, Changes);
    }

    const int32 NumRenderedAtSave = Algo::CountIf(RenderedPixels, [](const FSharedBuffer& Pixels) -> bool
    {
        return !Pixels.IsNull();
    });
    NumRenderedImages += NumRenderedAtSave;
    RunTable = Images.UpdateRuns(this, Changes, RenderedPixels);
    const double ElapsedSeconds = FPlatformTime::Seconds() - StartSeconds;
    UE_LOGF(LogOdysseyAnimation, Log, "%ls: the save rendered %d images for %d runs in %.2f s.", *GetPathName(), NumRenderedAtSave, NumRuns, ElapsedSeconds);

    // Images a cook-on-the-side built from the previous pixels must not outlive them.
    CookCache.ReleaseAll();
}

void
UOdysseyAnimation::PostDuplicate(bool bDuplicateForPIE)
{
    Super::PostDuplicate(bDuplicateForPIE);

    RunTable = FOdysseyAnimationRunTable();
}

void
UOdysseyAnimation::BeginCacheForCookedPlatformData(const ITargetPlatform* TargetPlatform)
{
    Super::BeginCacheForCookedPlatformData(TargetPlatform);

    if (TargetPlatform == nullptr)
    {
        return;
    }

    // A platform that keeps editor-only data is saved with the images themselves. The cooker calls this again until
    // the data is cached: it is built once.
    const bool bKeepsImages = TargetPlatform->HasEditorOnlyData();
    const bool bIsCached = CookCache.Find(TargetPlatform) != nullptr;
    if (bKeepsImages || bIsCached)
    {
        return;
    }

    const FString OwnerName = GetPathName();
    const TConstArrayView<FOdysseyAnimationImage> SavedImages = Images.GetImages();
    // A server shows no image: any animation cooks for it.
    const bool bShowsImages = TargetPlatform->AllowAudioVisualData();
    if (bShowsImages && SavedImages.IsEmpty() && GetFrameCount() > 0)
    {
        UE_LOGF(LogOdysseyAnimation, Error, "%ls has no image and would play nothing once cooked: open and save it in the editor.", *OwnerName);
        TUniquePtr<FOdysseyAnimationCookedImages> NoImages = MakeUnique<FOdysseyAnimationCookedImages>();
        CookCache.Cache(TargetPlatform, MoveTemp(NoImages));
        return;
    }

    if (bShowsImages && !AreImagesOfContent())
    {
        UE_LOGF(LogOdysseyAnimation, Error, "%ls cannot be cooked: its content changed since its images were saved. Save it in the editor.", *OwnerName);
        TUniquePtr<FOdysseyAnimationCookedImages> NoImages = MakeUnique<FOdysseyAnimationCookedImages>();
        CookCache.Cache(TargetPlatform, MoveTemp(NoImages));
        return;
    }

    const UOdysseyAnimationCookSettings* const CookSettings = GetDefault<UOdysseyAnimationCookSettings>();
    const FOdysseyAnimationCookFormatResolver FormatResolver(DefaultCompression, PlatformCompression, CookSettings->PlatformCompression);
    TUniquePtr<FOdysseyAnimationCookedImages> PlatformImages = FOdysseyAnimationCooker::Cook(OwnerName, SavedImages, RunTable, FormatResolver, TargetPlatform);
    CookCache.Cache(TargetPlatform, MoveTemp(PlatformImages));
}

void
UOdysseyAnimation::ClearCachedCookedPlatformData(const ITargetPlatform* TargetPlatform)
{
    CookCache.Release(TargetPlatform);

    Super::ClearCachedCookedPlatformData(TargetPlatform);
}

void
UOdysseyAnimation::ClearAllCachedCookedPlatformData()
{
    CookCache.ReleaseAll();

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

    UObject* sourceObject = Source.GetObject();
    IOdysseyPaletteReferencer* sourceReferencer = Cast<IOdysseyPaletteReferencer>(sourceObject);
    if (sourceReferencer)
        sourceReferencer->OnRefreshReferencedPalette(iPalette);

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

UOdysseyAnimation::FOnLegacyFramesLoaded&
UOdysseyAnimation::OnLegacyFramesLoaded()
{
    static FOnLegacyFramesLoaded Delegate;
    return Delegate;
}

#endif

#if WITH_EDITOR
int32
UOdysseyAnimation::GetNumRenderedImages() const
{
    return NumRenderedImages;
}

void
UOdysseyAnimation::MarkImagesDirty()
{
    Images.MarkImagesDirty();
    MarkPackageDirty();
}

bool
UOdysseyAnimation::AreAllImagesUpToDate() const
{
    const TConstArrayView<FOdysseyAnimationImage> SavedImages = Images.GetImages();
    const EOdysseyAnimationSavedImagesStatus Status = FOdysseyAnimationCooker::FindSavedImagesStatus(SavedImages, RunTable);
    return Status == EOdysseyAnimationSavedImagesStatus::UpToDate;
}

void
UOdysseyAnimation::InitializeImageReferences()
{
    // An object of the content may revise what it renders in its own PostLoad, and nothing orders it before this one.
    TArray<UObject*> ContentObjects;
    GetObjectsWithOuter(this, ContentObjects, EGetObjectsFlags::IncludeNestedObjects);
    for (UObject* const ContentObject : ContentObjects)
    {
        ContentObject->ConditionalPostLoad();
    }

    if (GetSourceRenderingAbility() == nullptr)
    {
        return;
    }

    Images.InitializeReferencesFromRuns(*this, RunTable);
}

bool
UOdysseyAnimation::AreImagesOfContent() const
{
    // Without the editable content, the states of the saved images are all there is to check, and the cooker checks them.
    if (GetSourceRenderingAbility() == nullptr)
    {
        return true;
    }

    const FOdysseyAnimationRunChanges Changes = Images.FindChangedRuns(*this, RunTable);
    const TConstArrayView<FOdysseyAnimationRun> SavedRuns = RunTable.GetRuns();
    const FInt32Range SavedRange = RunTable.GetFrameRange();
    const int32 SavedFirstFrame = SavedRange.GetLowerBoundValue();
    if (Changes.Runs.Num() != SavedRuns.Num() || Changes.FirstFrame != SavedFirstFrame)
    {
        return false;
    }

    const UPackage* const Package = GetPackage();
    const bool bIsEdited = Package->IsDirty();
    for (int32 RunIndex = 0; RunIndex < SavedRuns.Num(); RunIndex++)
    {
        const FOdysseyAnimationRunChanges::FRun& Run = Changes.Runs[RunIndex];
        const FOdysseyAnimationRun& SavedRun = SavedRuns[RunIndex];
        if (Run.Exposure != SavedRun.Exposure)
        {
            return false;
        }

        const bool bIsMatched = Run.Status == EOdysseyAnimationRunImageStatus::Matched && Run.ReusedImageIndex == SavedRun.ImageIndex;
        // An image nothing vouches for is the one saved with the content as long as the package was not edited.
        const bool bIsTrusted = Run.Status == EOdysseyAnimationRunImageStatus::NoReference && !bIsEdited;
        // The cooker reports the dirty and the missing images.
        const bool bIsLeftToCooker = Run.Status == EOdysseyAnimationRunImageStatus::Dirty || Run.Status == EOdysseyAnimationRunImageStatus::NoImage;
        if (!bIsMatched && !bIsTrusted && !bIsLeftToCooker)
        {
            return false;
        }
    }
    return true;
}

IOdysseyAnimationSource*
UOdysseyAnimation::GetSource() const
{
    return Source.GetInterface();
}

void
UOdysseyAnimation::SetSource(TScriptInterface<IOdysseyAnimationSource> InSource)
{
    Source = MoveTemp(InSource);
    RenderingChanged(EOdysseyRenderingChangeType::Composition);
}

const IOdysseyTextureRenderingAbility*
UOdysseyAnimation::GetSourceRenderingAbility() const
{
    const IOdysseyAnimationSource* source = GetSource();
    return source ? source->GetRenderingAbility() : nullptr;
}

void
UOdysseyAnimation::MigrateLegacyLayerStack()
{
    UObject* legacyLayerStack = mLayerStack_DEPRECATED;
    if (!legacyLayerStack)
        return;

    mLayerStack_DEPRECATED = nullptr;
    const FString animationPath = GetPathName();
    const FString legacyLayerStackName = legacyLayerStack->GetName();
    if (GetSource())
    {
        UE_LOGF(LogOdysseyAnimation, Warning, "%ls: legacy layer stack %ls is dropped: the animation already has a source", *animationPath, *legacyLayerStackName);
        return;
    }

    if (!legacyLayerStack->Implements<UOdysseyAnimationSource>())
    {
        UE_LOGF(LogOdysseyAnimation, Warning, "%ls: legacy layer stack %ls is not an animation source and is dropped", *animationPath, *legacyLayerStackName);
        return;
    }

    SetSource(legacyLayerStack);
}
#endif

#if WITH_EDITORONLY_DATA
bool
UOdysseyAnimation::HasLegacyEditorData() const
{
    return HasLegacyPalettes() || HasLegacyToolCollections();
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

        // Editor saves store each distinct image once, as editor-only pixels with whether they have alpha, with the
        // runs of frames showing them, instead of one texture per frame
        FramesStoredAsImagesAndRuns,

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

FOdysseyCompositingColors
UOdysseyAnimation::GetCompositingColors() const
{
    const EOdysseyCompositingMode mode = bLinearCompositing ? EOdysseyCompositingMode::Linear : EOdysseyCompositingMode::Encoded;
    const ETextureSourceFormat sourceFormat = Format == EOdysseyAnimationFormat::BGRA8 ? TSF_BGRA8 : TSF_RGBA32F;
    return Odyssey::Rendering::MakeCompositingColors(EOdysseyColorEncoding::SRGB, mode, EOdysseyColorEncoding::Linear, sourceFormat);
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
    SerializeImages(Ar);
#endif
    SerializeCookedImages(Ar);
}

void
UOdysseyAnimation::SerializeCookedImages(FArchive& Ar)
{
    // The archives SerializeImages() skips among those of package files.
    if (!Ar.IsPersistent() || !Ar.IsFilterEditorOnly())
    {
        return;
    }

    if (Ar.IsLoading())
    {
        CookedImages.Serialize(Ar, this);
        return;
    }

    if (!Ar.IsSaving())
    {
        return;
    }

#if WITH_EDITOR
    const ITargetPlatform* const TargetPlatform = Ar.CookingTarget();
    FOdysseyAnimationCookedImages* const PlatformImages = CookCache.Find(TargetPlatform);
    if (PlatformImages != nullptr)
    {
        PlatformImages->Serialize(Ar, this);
        return;
    }

    // Only the archive that writes the file has a linker: the one that collects the references of the package says nothing.
    if (TargetPlatform != nullptr && Ar.GetLinker() != nullptr)
    {
        UE_LOGF(LogOdysseyAnimation, Error, "%ls is saved for %ls without its cooked images, which BeginCacheForCookedPlatformData() builds: it plays nothing there.", *GetPathName(), *TargetPlatform->PlatformName());
    }
#endif

    // Always written, for a load to find them: a save that built no image writes none.
    FOdysseyAnimationCookedImages NoImages;
    NoImages.Serialize(Ar, this);
}

#if WITH_EDITORONLY_DATA
void
UOdysseyAnimation::SerializeImages(FArchive& Ar)
{
    // Images are rendered at a save: they are never edited, undone or duplicated.
    const bool bIsDuplicating = (Ar.GetPortFlags() & PPF_Duplicate) != 0;
    if (!Ar.IsPersistent() || Ar.IsFilterEditorOnly() || bIsDuplicating)
    {
        return;
    }

    const int32 Version = Ar.CustomVer(FOdysseyAnimationObjectVersion::GUID);
    if (Version >= FOdysseyAnimationObjectVersion::FramesStoredAsImagesAndRuns)
    {
        Images.Serialize(Ar, this);
    }
}

void
UOdysseyAnimation::MigrateLegacyFrameTextures()
{
    Images.Empty();
    TArray<FOdysseyAnimationRun> Runs;
    Runs.Reserve(Frames.Num());
    for (int32 FrameIndex = 0; FrameIndex < Frames.Num(); FrameIndex++)
    {
        const FOdysseyAnimationFrame& Frame = Frames[FrameIndex];
        if (Frame.Texture)
        {
            Frame.Texture->ConditionalPostLoad();
        }

        int32 ImageIndex = INDEX_NONE;
        TOptional<FOdysseyAnimationImage> Image = FOdysseyAnimationImage::CreateFromLegacyFrame(this, Frame);
        if (Image.IsSet())
        {
            ImageIndex = Images.AddImage(MoveTemp(*Image));
        }
        else
        {
            UE_LOGF(LogOdysseyAnimation, Warning, "%ls: legacy frame %d has no image; save the animation in the editor to render it again.", *GetPathName(), FrameIndex);
        }

        Runs.Emplace(ImageIndex, Frame.Exposure);

        // Released at once rather than at the next garbage collection: a long animation holds hundreds of frame textures.
        if (Frame.Texture)
        {
            Odyssey::TextureHelper::ReleaseLegacyTexture(Frame.Texture);
        }
    }

    Frames.Empty();

    // These saves numbered their frames from 0.
    RunTable = FOdysseyAnimationRunTable(0, MoveTemp(Runs));
}

TConstArrayView<FOdysseyAnimationImage>
UOdysseyAnimation::GetImages() const
{
    return Images.GetImages();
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
    const bool bHasLegacyFrames = !bIsCooked && Version < FOdysseyAnimationObjectVersion::FramesStoredAsImagesAndRuns;
    if (bHasLegacyFrames)
    {
        MigrateLegacyFrameTextures();
    }
#endif

#if WITH_EDITOR
    MigrateLegacyLayerStack();
    if (HasLegacyEditorData())
        OnLegacyEditorDataLoaded().Broadcast(this);

    // Last: the legacy editor data, once moved, is content like any other.
    InitializeImageReferences();

    if (bHasLegacyFrames)
    {
        OnLegacyFramesLoaded().Broadcast(this);
    }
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
