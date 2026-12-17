// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Editing/OdysseyStrokeEdit.h"

#include "Engine/TextureRenderTarget2D.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "TextureResource.h"

#include "Editing/OdysseyBlockTileUpload.h"
#include "Editing/OdysseyRasterEditSession.h"
#include "TileManager/OdysseyTileUtils.h"
#include "OdysseyTiledImage.h"
#include "OdysseyTiledImageBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyStrokeEdit, Log, All);

namespace
{
/** Bounds the transient atlases of one compose pass: 4 atlases of 256 tiles of 64 pixels in RGBA32F take 64 MB. */
constexpr int32 MaxTilesPerBatch = 256;
/** Bounds the tiles a call to Compose() composes, so that a change of the whole canvas spreads over a few calls. */
constexpr int32 MaxTilesPerCompose = 4 * MaxTilesPerBatch;
}

FOdysseyStrokeEdit::~FOdysseyStrokeEdit()
{
    End();
}

FOdysseyStrokeEdit::FOdysseyStrokeEdit(TSharedRef<FOdysseyRasterEditSession> InSession, TNotNull<UOdysseyTiledImage*> InImage,
    const FOdysseyRasterContent::FDescription& InDescription, const EOdysseyRasterComposeAlpha InAlpha)
    : Session(MoveTemp(InSession))
    , Image(InImage)
    , Description(InDescription)
    , Encoding(Odyssey::TiledImage::ComposeEncodingForULISFormat(InDescription.Format, InDescription.bSRGB))
    , Alpha(InAlpha)
    , TileSize(InImage->GetTileSize())
{
}

TSharedPtr<FOdysseyStrokeEdit> FOdysseyStrokeEdit::Begin(FOdysseyRasterContent& Content)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyStrokeEdit::Begin);
    check(IsInGameThread());
    // The compose keeps a locked alpha itself: the session keeps no copy of the original pixels.
    const TSharedPtr<FOdysseyRasterEditSession> Session = Content.BeginEditSession(EOdysseyEditSessionAlpha::OwnedByWriter);
    if (!Session)
    {
        UE_LOGF(LogOdysseyStrokeEdit, Warning, "Cannot begin a stroke edit: the content cannot hold pixels or the rendering is unavailable.");
        return nullptr;
    }

    UOdysseyTiledImage* TiledImage = Content.GetTiledImage();
    if (!TiledImage)
    {
        const FString RenderingId = Session->GetRenderingId().ToString();
        UE_LOGF(LogOdysseyStrokeEdit, Warning, "Cannot begin a stroke edit of content %ls: it has no image.", *RenderingId);
        Session->End();
        return nullptr;
    }

    EOdysseyRasterComposeAlpha ComposeAlpha = EOdysseyRasterComposeAlpha::Blend;
    if (Content.IsAlphaLocked())
    {
        ComposeAlpha = EOdysseyRasterComposeAlpha::KeepBase;
    }
    const FOdysseyRasterContent::FDescription ContentDescription = Content.Describe();
    return MakeShared<FOdysseyStrokeEdit>(Session.ToSharedRef(), TiledImage, ContentDescription, ComposeAlpha);
}

const FOdysseyRasterContent::FDescription& FOdysseyStrokeEdit::GetDescription() const
{
    return Description;
}

const FOdysseyRasterEditSession& FOdysseyStrokeEdit::GetSession() const
{
    return *Session;
}

bool FOdysseyStrokeEdit::IsActive() const
{
    return Session->IsActive() && Image.IsValid();
}

void FOdysseyStrokeEdit::Invalidate(TConstArrayView<FIntRect> PixelRects)
{
    const FIntRect Canvas(FIntPoint::ZeroValue, Description.Size);
    for (FIntRect Rect : PixelRects)
    {
        Rect.Clip(Canvas);
        if (Rect.Width() <= 0 || Rect.Height() <= 0)
        {
            continue;
        }

        const TArray<FIntPoint> TileCoords = Odyssey::TileUtils::GetTileCoordsInRect(TileSize, Rect);
        MarkTiles(TileCoords);
    }
}

void FOdysseyStrokeEdit::MarkTiles(TConstArrayView<FIntPoint> TileCoords)
{
    for (const FIntPoint& Tile : TileCoords)
    {
        bool bAlreadyPending = false;
        PendingTileSet.Add(Tile, &bAlreadyPending);
        if (!bAlreadyPending)
        {
            PendingTiles.Add(Tile);
        }
    }
}

void FOdysseyStrokeEdit::InvalidateEdited()
{
    const TArray<FIntRect> EditedRects = Session->GetEditedRects();
    Invalidate(EditedRects);
}

bool FOdysseyStrokeEdit::HasPendingTiles() const
{
    return !PendingTiles.IsEmpty();
}

bool FOdysseyStrokeEdit::Compose(const ::ULIS::FBlock& Stroke, const ::ULIS::FBlock* Mask, const FOdysseyBlendSettings Blend)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyStrokeEdit::Compose);
    check(IsInGameThread());
    if (!IsActive())
    {
        UE_LOGF(LogOdysseyStrokeEdit, Verbose, "Cannot compose: the stroke edit ended.");
        return false;
    }

    if (!AcceptsBlocks(Stroke, Mask))
    {
        return false;
    }
    return ComposePendingTiles(Stroke, Mask, Blend, MaxTilesPerCompose);
}

bool FOdysseyStrokeEdit::Commit(const ::ULIS::FBlock& Stroke, const ::ULIS::FBlock* Mask, const FOdysseyBlendSettings Blend)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyStrokeEdit::Commit);
    check(IsInGameThread());
    if (!IsActive())
    {
        UE_LOGF(LogOdysseyStrokeEdit, Verbose, "Cannot commit: the stroke edit ended.");
        End();
        return false;
    }

    if (!AcceptsBlocks(Stroke, Mask))
    {
        End();
        return false;
    }

    // The tiles still marked are composed before the tiles are written: the commit holds the whole stroke. Waiting for each
    // group of batches bounds the transient memory the render thread holds; the commit waits for the GPU anyway.
    while (HasPendingTiles())
    {
        if (!ComposePendingTiles(Stroke, Mask, Blend, MaxTilesPerCompose))
        {
            End();
            return false;
        }
        FlushRenderingCommands();
    }
    return Session->Commit();
}

void FOdysseyStrokeEdit::End()
{
    PendingTiles.Reset();
    PendingTileSet.Reset();
    Session->End();
}

bool FOdysseyStrokeEdit::AcceptsBlocks(const ::ULIS::FBlock& Stroke, const ::ULIS::FBlock* Mask) const
{
    const FIntPoint StrokeSize(Stroke.Width(), Stroke.Height());
    if (StrokeSize != Description.Size || Stroke.Format() != Description.Format)
    {
        UE_LOGF(LogOdysseyStrokeEdit, Warning, "Cannot compose a stroke of %dx%d in format %u: the content is %dx%d in format %u.",
            StrokeSize.X, StrokeSize.Y, uint32(Stroke.Format()), Description.Size.X, Description.Size.Y, uint32(Description.Format));
        return false;
    }

    if (Mask && (Mask->Width() != Description.Size.X || Mask->Height() != Description.Size.Y))
    {
        UE_LOGF(LogOdysseyStrokeEdit, Warning, "Cannot compose with a mask of %dx%d: the content is %dx%d.",
            int32(Mask->Width()), int32(Mask->Height()), Description.Size.X, Description.Size.Y);
        return false;
    }

    if (Mask && Mask->Format() != ::ULIS::Format_GF)
    {
        UE_LOGF(LogOdysseyStrokeEdit, Warning, "Cannot compose with a mask in format %u: a mask is a grey float block.", uint32(Mask->Format()));
        return false;
    }
    return true;
}

bool FOdysseyStrokeEdit::ComposePendingTiles(const ::ULIS::FBlock& Stroke, const ::ULIS::FBlock* Mask, const FOdysseyBlendSettings Blend,
    const int32 MaxTiles)
{
    int32 NumComposed = 0;
    while (HasPendingTiles() && NumComposed < MaxTiles)
    {
        const int32 NumTiles = FMath::Min(MaxTilesPerBatch, MaxTiles - NumComposed);
        const TArray<FIntPoint> Batch = TakePendingTiles(NumTiles);
        if (!ComposeBatch(Batch, Stroke, Mask, Blend))
        {
            MarkTiles(Batch);
            return false;
        }
        NumComposed += Batch.Num();
    }
    return true;
}

TArray<FIntPoint> FOdysseyStrokeEdit::TakePendingTiles(const int32 MaxTiles)
{
    const int32 NumTiles = FMath::Min(MaxTiles, PendingTiles.Num());
    const FIntPoint* const PendingData = PendingTiles.GetData();
    TArray<FIntPoint> TileCoords(PendingData, NumTiles);
    PendingTiles.RemoveAt(0, NumTiles, EAllowShrinking::No);
    for (const FIntPoint& Tile : TileCoords)
    {
        PendingTileSet.Remove(Tile);
    }
    return TileCoords;
}

bool FOdysseyStrokeEdit::ComposeBatch(TConstArrayView<FIntPoint> TileCoords, const ::ULIS::FBlock& Stroke, const ::ULIS::FBlock* Mask,
    const FOdysseyBlendSettings Blend)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyStrokeEdit::ComposeBatch);
    check(!TileCoords.IsEmpty());
    UOdysseyTiledImage* TiledImage = Image.Get();
    if (!TiledImage)
    {
        UE_LOGF(LogOdysseyStrokeEdit, Warning, "Cannot compose a batch: the image is gone.");
        return false;
    }

    UTextureRenderTarget2D* Target = Session->GetTarget();
    if (!Target)
    {
        UE_LOGF(LogOdysseyStrokeEdit, Warning, "Cannot compose a batch: the target of the session was released.");
        return false;
    }

    const FOdysseyTileAtlasLayout Layout(TileSize, TileCoords.Num());
    const FOdysseyBlockTileUpload StrokeUpload = FOdysseyBlockTileUpload::Create(Stroke, TileCoords, Layout);
    if (!StrokeUpload.IsValid())
    {
        return false;
    }

    TOptional<FOdysseyBlockTileUpload> MaskUpload;
    if (Mask)
    {
        MaskUpload = FOdysseyBlockTileUpload::Create(*Mask, TileCoords, Layout);
        if (!MaskUpload->IsValid())
        {
            return false;
        }
    }

    UOdysseyTiledImage::FAtlasRenderFunction RenderBase = TiledImage->BuildAtlasRenderFunction(TileCoords, Layout);
    if (!RenderBase)
    {
        return false;
    }

    // Each slot lands on its tile, clipped to the canvas: the tiles of the right and bottom edges are partial.
    const FIntRect Canvas(FIntPoint::ZeroValue, Description.Size);
    TArray<FIntPoint> Origins;
    TArray<FIntRect> Rects;
    Origins.Reserve(TileCoords.Num());
    Rects.Reserve(TileCoords.Num());
    for (const FIntPoint& Tile : TileCoords)
    {
        const FIntPoint Origin = Tile * TileSize;
        FIntRect Rect(Origin, Origin + FIntPoint(TileSize, TileSize));
        Rect.Clip(Canvas);
        Origins.Add(Origin);
        Rects.Add(Rect);
    }

    // The resource is captured now: once the session ends, its release runs on the render thread after this command.
    FTextureRenderTargetResource* const TargetResource = Target->GameThread_GetRenderTargetResource();
    // The atlases take the format of the target, which the copy into it requires.
    const EPixelFormat PixelFormat = Target->GetFormat();
    ENQUEUE_RENDER_COMMAND(OdysseyStrokeEditCompose)(
        [TargetResource, PixelFormat, Layout, Origins, Rects, StrokeUpload, MaskUpload, RenderBase = MoveTemp(RenderBase), Blend,
            Encoding = Encoding, Alpha = Alpha](FRHICommandListImmediate& RHICmdList) -> void
        {
            FRDGBuilder GraphBuilder(RHICmdList);
            const FIntPoint Extent = Layout.GetExtent();
            const FRDGTextureDesc BaseDesc = FRDGTextureDesc::Create2D(Extent, PixelFormat, FClearValueBinding::Transparent,
                TexCreate_RenderTargetable | TexCreate_ShaderResource);
            const FRDGTextureRef BaseAtlas = GraphBuilder.CreateTexture(BaseDesc, TEXT("Odyssey.StrokeEdit.Base"));
            RenderBase(GraphBuilder, BaseAtlas);
            const FRDGTextureDesc OutputDesc = FRDGTextureDesc::Create2D(Extent, PixelFormat, FClearValueBinding::Transparent,
                TexCreate_UAV | TexCreate_ShaderResource);
            const FRDGTextureRef OutputAtlas = GraphBuilder.CreateTexture(OutputDesc, TEXT("Odyssey.StrokeEdit.Output"));

            FOdysseyRasterComposeInputs Inputs;
            Inputs.Base = BaseAtlas;
            Inputs.Stroke = StrokeUpload.AddAtlas(GraphBuilder);
            if (MaskUpload.IsSet())
            {
                Inputs.Mask = MaskUpload->AddAtlas(GraphBuilder);
            }
            Inputs.Output = OutputAtlas;
            Inputs.Layout = &Layout;
            Inputs.TileOrigins = Origins;
            Inputs.Blend = Blend;
            Inputs.Encoding = Encoding;
            Inputs.Alpha = Alpha;
            Odyssey::Rendering::AddRasterComposePass(GraphBuilder, Inputs);

            const FRDGTextureRef TargetTexture = TargetResource->GetRenderTargetTexture(GraphBuilder);
            for (int32 Index = 0; Index < Rects.Num(); ++Index)
            {
                const FIntRect Rect = Rects[Index];
                const FIntPoint Slot = Layout.GetSlotOrigin(Index) + (Rect.Min - Origins[Index]);
                const int32 CopyWidth = Rect.Width();
                const int32 CopyHeight = Rect.Height();
                FRHICopyTextureInfo CopyInfo;
                CopyInfo.SourcePosition = FIntVector(Slot.X, Slot.Y, 0);
                CopyInfo.DestPosition = FIntVector(Rect.Min.X, Rect.Min.Y, 0);
                CopyInfo.Size = FIntVector(CopyWidth, CopyHeight, 1);
                AddCopyTexturePass(GraphBuilder, OutputAtlas, TargetTexture, CopyInfo);
            }
            GraphBuilder.Execute();
        });
    Session->Invalidate(Rects);
    return true;
}
