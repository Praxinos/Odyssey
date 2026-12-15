// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileWriter.h"

#include "GlobalShader.h"
#include "Misc/ScopeLock.h"
#include "PooledRenderTarget.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "RHI.h"
#include "RHIGPUReadback.h"
#include "ScreenPass.h"
#include "TextureResource.h"

#include "OdysseyAreTextureTilesEmptyShader.h"
#include "TileManager/OdysseyTileUtils.h"
#include "TileManager/OdysseyTile.h"
#include "TileManager/OdysseyTileAtlasTexture.h"
#include "TileManager/OdysseyTileData.h"
#include "TileManager/OdysseyTileDataStore.h"
#include "TileManager/OdysseyTileGPUCache.h"
#include "TileManager/OdysseyTileManagerLog.h"
#include "TileManager/OdysseyTileReader.h"
#include "TileManager/OdysseyTileTable.h"
#include "TileManager/OdysseyTileTextureHandle.h"

namespace UE::Odyssey::TileWriter::Private
{
    /**
     * Waits for the empty test of a tile, then returns whether the tile is empty. Blocks the render thread until the GPU has
     * completed the readback copy. Render thread.
     */
    bool IsTileEmpty(FRHICommandListImmediate& InRHICmdList, FRHIGPUMask InGPUMask, const FOdysseyTile::FPartialBufferReadback& InIsEmptyReadback)
    {
        InIsEmptyReadback.Readback->Wait(InRHICmdList, InGPUMask);
        const uint32* Data = static_cast<uint32*>(InIsEmptyReadback.Readback->Lock(InIsEmptyReadback.ResultSize));
        const bool bIsEmpty = Data[InIsEmptyReadback.ResultIndex] != 0;
        InIsEmptyReadback.Readback->Unlock();
        return bIsEmpty;
    }

    /**
     * Waits for the readback of the atlas of a tile, then copies the rows of the tile out of it into a new buffer. Blocks the
     * render thread until the GPU has completed the readback copy. Render thread.
     */
    FSharedBuffer CopyTilePixels(FRHICommandListImmediate& InRHICmdList, FRHIGPUMask InGPUMask, const FOdysseyTile::FPartialTextureReadback& InPixelsReadback)
    {
        InPixelsReadback.Readback->Wait(InRHICmdList, InGPUMask);

        // Lock() is safe once the wait has returned.
        int32 Width = 0;
        int32 Height = 0;
        const void* Data = InPixelsReadback.Readback->Lock(Width, &Height);
        const uint64 BytesPerTextureRow = uint64(Width) * InPixelsReadback.BytesPerPixel;

        const uint64 BufferSize = InPixelsReadback.TileSize * InPixelsReadback.TileSize * InPixelsReadback.BytesPerPixel;
        FUniqueBuffer TileBuffer = FUniqueBuffer::Alloc(BufferSize);
        for (uint32 Row = 0; Row < InPixelsReadback.TileSize; ++Row)
        {
            const uint8* Source =
                static_cast<const uint8*>(Data)
                + (InPixelsReadback.PositionInPixels.Y + Row) * BytesPerTextureRow
                + InPixelsReadback.PositionInPixels.X * InPixelsReadback.BytesPerPixel;
            uint8* Destination = static_cast<uint8*>(TileBuffer.GetData()) + Row * InPixelsReadback.TileSize * InPixelsReadback.BytesPerPixel;
            FMemory::Memcpy(Destination, Source, InPixelsReadback.TileSize * InPixelsReadback.BytesPerPixel);
        }

        InPixelsReadback.Readback->Unlock();
        return TileBuffer.MoveToShared();
    }
}

FOdysseyTileWriter::FOdysseyTileWriter(FOdysseyTileTable& InTable, FOdysseyTileDataStore& InTileDataStore, FOdysseyTileGPUCache& InGPUCache, const FOdysseyTileReader& InReader)
    : Table(InTable)
    , TileDataStore(InTileDataStore)
    , GPUCache(InGPUCache)
    , Reader(InReader)
{
}

TArray<FOdysseyCreatedTile>
FOdysseyTileWriter::CreateOrUpdateTiles(
    const FOdysseyTileWriteSource& InSource,
    TConstArrayView<FIntRect> InRects,
    FIntPoint InOffset,
    uint32 InTileSize,
    EPixelFormat InTileFormat,
    const FOdysseyGetExistingTileId& InGetExistingTileId
)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileWriter::CreateOrUpdateTiles);

    // Checked before the tiles are allocated: once allocated, their render command must complete them.
    if (!InSource.IsValid())
    {
        return {};
    }

    if (!Odyssey::TileUtils::IsValidTileSize(InTileSize))
    {
        UE_LOGF(LogOdysseyTileManager, Warning, "Cannot create tiles of invalid size %u.", InTileSize);
        return {};
    }

    // The rects are split on the game thread so that each tile is created once, in one render graph for every rect.
    const FIntPoint SourceExtent = InSource.GetExtent();
    TArray<FTileToCreate> TilesToCreate = SplitIntoTileDraws(SourceExtent, InRects, InOffset, InTileSize);
    ReadPartialTiles(TilesToCreate, InTileSize, InTileFormat, InGetExistingTileId);
    TArray<FOdysseyCreatedTile> CreatedTiles = AllocateTiles(TilesToCreate);
    if (TilesToCreate.IsEmpty())
    {
        return CreatedTiles;
    }

    ENQUEUE_RENDER_COMMAND(FOdysseyTileWriter_CreateTiles)(
        [
            this,
            Source = InSource,
            TileSize = InTileSize,
            PixelFormat = InTileFormat,
            TilesToCreate = MoveTemp(TilesToCreate)
        ](FRHICommandListImmediate& RHICmdList) mutable -> void
        {
            TRACE_CPUPROFILER_EVENT_SCOPE(Odyssey::CreateOrUpdateTiles_RenderThread);
            CreateTilesRenderThread(RHICmdList, Source, TileSize, PixelFormat, TilesToCreate);
        }
    );

    return CreatedTiles;
}

TArray<FOdysseyTileWriter::FTileToCreate>
FOdysseyTileWriter::SplitIntoTileDraws(FIntPoint InSourceExtent, TConstArrayView<FIntRect> InRects, FIntPoint InOffset, uint32 InTileSize)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileWriter::SplitIntoTileDraws);

    // TileIndices maps each tile coordinate to its entry, so that the rects touching one tile add their draws to it.
    const FIntRect SourceBounds(FIntPoint::ZeroValue, InSourceExtent);
    const int32 TileSizeInPixels = static_cast<int32>(InTileSize);
    const FIntPoint TileExtent(TileSizeInPixels, TileSizeInPixels);
    TArray<FTileToCreate> TilesToCreate;
    TMap<FIntPoint, int32> TileIndices;
    for (FIntRect SourceRect : InRects)
    {
        SourceRect.Clip(SourceBounds);
        if (SourceRect.IsEmpty())
        {
            continue;
        }

        const FIntRect DestinationRect = SourceRect + InOffset;
        const TArray<FIntPoint> RectTileCoords = Odyssey::TileUtils::GetTileCoordsInRect(InTileSize, DestinationRect);
        for (const FIntPoint& TileCoord : RectTileCoords)
        {
            const FIntPoint TileOrigin = TileCoord * TileSizeInPixels;
            FIntRect TileDestinationRect(TileOrigin, TileOrigin + TileExtent);
            TileDestinationRect.Clip(DestinationRect);
            int32& TileIndex = TileIndices.FindOrAdd(TileCoord, INDEX_NONE);
            if (TileIndex == INDEX_NONE)
            {
                TileIndex = TilesToCreate.AddDefaulted();
                TilesToCreate[TileIndex].TileCoord = TileCoord;
            }

            FTileToCreate& TileToCreate = TilesToCreate[TileIndex];
            const FIntPoint DrawSize = TileDestinationRect.Size();
            TileToCreate.bCovered |= DrawSize == TileExtent;
            const FIntPoint SourceMin = TileDestinationRect.Min - InOffset;
            const FTileDraw Draw{ FIntRect(SourceMin, SourceMin + DrawSize), TileDestinationRect.Min - TileOrigin };
            TileToCreate.Draws.Add(Draw);
        }
    }

    return TilesToCreate;
}

void
FOdysseyTileWriter::ReadPartialTiles(TArrayView<FTileToCreate> InOutTilesToCreate, uint32 InTileSize, EPixelFormat InTileFormat, const FOdysseyGetExistingTileId& InGetExistingTileId) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileWriter::ReadPartialTiles);

    // The old pixels are read only for the tiles the draws cover partially, in one request to the reader.
    TArray<FOdysseyTileId> OldTileIds;
    TArray<int32> OldTileIndices;
    OldTileIds.Reserve(InOutTilesToCreate.Num());
    OldTileIndices.Reserve(InOutTilesToCreate.Num());
    for (int32 TileIndex = 0; TileIndex < InOutTilesToCreate.Num(); ++TileIndex)
    {
        const FTileToCreate& TileToCreate = InOutTilesToCreate[TileIndex];
        if (TileToCreate.bCovered)
        {
            continue;
        }

        FOdysseyTileId OldTileId;
        if (InGetExistingTileId.IsBound())
        {
            OldTileId = InGetExistingTileId.Execute(TileToCreate.TileCoord);
        }
        OldTileIds.Add(OldTileId);
        OldTileIndices.Add(TileIndex);
    }

    TArray<TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>> OldTileTextureHandles;
    if (!OldTileIds.IsEmpty())
    {
        OldTileTextureHandles = Reader.GetTileTextures(OldTileIds, InTileSize, InTileFormat);
    }

    for (int32 OldIndex = 0; OldIndex < OldTileIndices.Num(); ++OldIndex)
    {
        const int32 TileIndex = OldTileIndices[OldIndex];
        InOutTilesToCreate[TileIndex].OldTextureHandle = MoveTemp(OldTileTextureHandles[OldIndex]);
    }
}

TArray<FOdysseyCreatedTile>
FOdysseyTileWriter::AllocateTiles(TArrayView<FTileToCreate> InOutTilesToCreate)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileWriter::AllocateTiles);

    TArray<FOdysseyCreatedTile> CreatedTiles;
    CreatedTiles.Reserve(InOutTilesToCreate.Num());
    for (FTileToCreate& TileToCreate : InOutTilesToCreate)
    {
        TSharedPtr<FOdysseyTile> Tile = Table.AllocatePendingTile();
        TileToCreate.Tile = Tile;

        PendingTilesToReadback.Add(Tile);

        FOdysseyCreatedTile CreatedTile;
        CreatedTile.Id = Tile->Id;
        CreatedTile.TileCoord = TileToCreate.TileCoord;
        CreatedTiles.Add(CreatedTile);
    }

    return CreatedTiles;
}

void
FOdysseyTileWriter::CreateTilesRenderThread(FRHICommandListImmediate& InRHICmdList, const FOdysseyTileWriteSource& InSource, uint32 InTileSize, EPixelFormat InPixelFormat, TArrayView<FTileToCreate> InOutTilesToCreate) const
{
    // Each atlas is drawn then read back before the next one, all in one render graph.
    FRDGBuilder GraphBuilder(InRHICmdList);

    const FRDGTextureRef SourceTexture = InSource.RegisterTexture(GraphBuilder);

    const uint32 MaxTilesPerAtlas = GPUCache.GetMaxTilesPerAtlas(InTileSize, InPixelFormat);
    const uint32 NumTiles = static_cast<uint32>(InOutTilesToCreate.Num());
    const uint32 NumAtlases = (NumTiles + MaxTilesPerAtlas - 1) / MaxTilesPerAtlas;
    for (uint32 AtlasIndex = 0; AtlasIndex < NumAtlases; ++AtlasIndex)
    {
        const uint32 FirstTileIndex = AtlasIndex * MaxTilesPerAtlas;
        const uint32 NumTilesInAtlas = FMath::Min(MaxTilesPerAtlas, NumTiles - FirstTileIndex);
        const TArrayView<FTileToCreate> AtlasTiles = InOutTilesToCreate.Slice(static_cast<int32>(FirstTileIndex), static_cast<int32>(NumTilesInAtlas));
        const FDrawnAtlas DrawnAtlas = DrawAtlas(GraphBuilder, InRHICmdList, SourceTexture, AtlasTiles, InTileSize, InPixelFormat);
        AddReadbacks(GraphBuilder, DrawnAtlas, AtlasTiles, InTileSize, InPixelFormat);
    }

    GraphBuilder.Execute();

    PublishCreationTextures(InOutTilesToCreate);

    // Without this flush, the readback buffers are not read properly and Readback->Wait() can hang indefinitely.
    InRHICmdList.ImmediateFlush(EImmediateFlushType::FlushRHIThread);
}

FOdysseyTileWriter::FDrawnAtlas
FOdysseyTileWriter::DrawAtlas(FRDGBuilder& InGraphBuilder, FRHICommandListImmediate& InRHICmdList, FRDGTextureRef InSourceTexture, TArrayView<FTileToCreate> InOutAtlasTiles, uint32 InTileSize, EPixelFormat InPixelFormat)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileWriter::DrawAtlas);

    const uint32 NumTilesInAtlas = static_cast<uint32>(InOutAtlasTiles.Num());
    const TSharedRef<FOdysseyTileAtlasTexture> Atlas = MakeShared<FOdysseyTileAtlasTexture>(InRHICmdList, InTileSize, InPixelFormat, NumTilesInAtlas);
    const FTextureRHIRef AtlasTextureRHI = Atlas->GetTexture();
    const TRefCountPtr<IPooledRenderTarget> AtlasRenderTarget = CreateRenderTarget(AtlasTextureRHI, TEXT("FOdysseyTileWriter::TileAtlasTexture"));
    const FRDGTextureRef AtlasTexture = InGraphBuilder.RegisterExternalTexture(AtlasRenderTarget);

    TArray<FIntPoint> TilePositionsInAtlas;
    TilePositionsInAtlas.Reserve(NumTilesInAtlas);
    for (uint32 TileIndex = 0; TileIndex < NumTilesInAtlas; ++TileIndex)
    {
        FTileToCreate& TileToCreate = InOutAtlasTiles[TileIndex];
        TileToCreate.TextureHandle = MakeShared<FOdysseyTileTextureHandle>(Atlas, TileIndex);
        const FIntPoint TilePositionInAtlas = TileToCreate.TextureHandle->GetPositionInTexture();
        TilePositionsInAtlas.Add(TilePositionInAtlas);
        DrawTile(InGraphBuilder, InSourceTexture, AtlasTexture, TileToCreate, InTileSize);
    }

    return { Atlas, AtlasTexture, MoveTemp(TilePositionsInAtlas) };
}

void
FOdysseyTileWriter::DrawTile(FRDGBuilder& InGraphBuilder, FRDGTextureRef InSourceTexture, FRDGTextureRef InAtlasTexture, const FTileToCreate& InTileToCreate, uint32 InTileSize)
{
    // An uncovered tile keeps its old pixels outside the draws, or is cleared when it has none (see FTileToCreate::bCovered).
    TSharedPtr<FOdysseyTileTextureHandle> OldTileTextureHandle;
    if (InTileToCreate.OldTextureHandle.IsValid())
    {
        OldTileTextureHandle = InTileToCreate.OldTextureHandle.Get();
    }

    if (OldTileTextureHandle.IsValid())
    {
        const FTextureRHIRef OldTextureRHI = OldTileTextureHandle->GetTextureRHI();
        const TRefCountPtr<IPooledRenderTarget> OldRenderTarget = CreateRenderTarget(OldTextureRHI, TEXT("FOdysseyTileWriter::TileOldTexture"));
        const FRDGTextureRef TileOldTexture = InGraphBuilder.RegisterExternalTexture(OldRenderTarget);
        const FIntPoint OldPositionInTexture = OldTileTextureHandle->GetPositionInTexture();
        const FIntPoint PositionInAtlas = InTileToCreate.TextureHandle->GetPositionInTexture();
        AddDrawTexturePass(
            InGraphBuilder,
            FScreenPassViewInfo(),
            TileOldTexture,
            InAtlasTexture,
            OldPositionInTexture,
            FIntPoint(InTileSize, InTileSize),
            PositionInAtlas,
            FIntPoint(InTileSize, InTileSize)
        );
    }
    else if (!InTileToCreate.bCovered)
    {
        FRDGTextureClearInfo ClearInfo;
        ClearInfo.Viewport = InTileToCreate.TextureHandle->GetRectInTexture();
        ClearInfo.ClearColor = FLinearColor::Transparent;
        AddClearRenderTargetPass(InGraphBuilder, InAtlasTexture, ClearInfo);
    }

    // The rects are exactly the areas of the tile, to prevent bleeding on the neighbour tiles in the atlas.
    const FIntPoint TilePositionInAtlas = InTileToCreate.TextureHandle->GetPositionInTexture();
    for (const FTileDraw& Draw : InTileToCreate.Draws)
    {
        const FIntPoint DrawSize = Draw.SourceRect.Size();
        const FIntPoint DrawPosition = Draw.PositionInTile + TilePositionInAtlas;
        AddDrawTexturePass(InGraphBuilder, FScreenPassViewInfo(), InSourceTexture, InAtlasTexture, Draw.SourceRect.Min, DrawSize, DrawPosition, DrawSize);
    }
}

void
FOdysseyTileWriter::AddReadbacks(FRDGBuilder& InGraphBuilder, const FDrawnAtlas& InAtlas, TConstArrayView<FTileToCreate> InAtlasTiles, uint32 InTileSize, EPixelFormat InPixelFormat)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileWriter::AddReadbacks);

    // Every tile of the atlas shares the empty test and the readback of the atlas, each at its own index or position.
    const uint32 NumTilesInAtlas = static_cast<uint32>(InAtlasTiles.Num());
    const TSharedRef<FRHIGPUBufferReadback> GPUIsEmptyReadback = MakeShared<FRHIGPUBufferReadback>(TEXT("FOdysseyTileWriter::GPUIsEmptyReadback"));
    Odyssey::Shaders::AddAreTextureTilesEmptyPass(
        InGraphBuilder,
        GMaxRHIFeatureLevel,
        InAtlas.AtlasTexture,
        InAtlas.TilePositionsInAtlas,
        InTileSize,
        GPUIsEmptyReadback
    );

    const TSharedPtr<FRHIGPUTextureReadback> GPUReadback = MakeShared<FRHIGPUTextureReadback>(TEXT("FOdysseyTileWriter::GPUReadback"));
    AddEnqueueCopyPass(
        InGraphBuilder,
        GPUReadback.Get(),
        InAtlas.AtlasTexture
    );

    const FPixelFormatInfo& PixelFormatInfo = GPixelFormats[InPixelFormat];
    const uint32 BytesPerPixel = PixelFormatInfo.BlockBytes;
    for (uint32 TileIndex = 0; TileIndex < NumTilesInAtlas; ++TileIndex)
    {
        const FTileToCreate& TileToCreate = InAtlasTiles[TileIndex];

        FOdysseyTile::FPartialBufferReadback IsEmptyReadback;
        IsEmptyReadback.Readback = GPUIsEmptyReadback;
        IsEmptyReadback.ResultSize = NumTilesInAtlas * sizeof(uint32);
        IsEmptyReadback.ResultIndex = TileIndex;
        TileToCreate.Tile->GPUIsEmptyReadbackPromise->SetValue(IsEmptyReadback);

        FOdysseyTile::FPartialTextureReadback PixelsReadback;
        PixelsReadback.Readback = GPUReadback;
        PixelsReadback.PositionInPixels = InAtlas.Atlas->GetTilePosition(TileIndex);
        PixelsReadback.BytesPerPixel = BytesPerPixel;
        PixelsReadback.TileSize = InTileSize;
        TileToCreate.Tile->GPUReadbackPromise->SetValue(PixelsReadback);
    }
}

void
FOdysseyTileWriter::PublishCreationTextures(TConstArrayView<FTileToCreate> InTilesToCreate)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileWriter::PublishCreationTextures);

    // Set only once the render graph has executed, so that a texture used right away already holds its pixels.
    for (const FTileToCreate& TileToCreate : InTilesToCreate)
    {
        TileToCreate.Tile->CreationTexturePromise->SetValue(TileToCreate.TextureHandle);
    }
}

void
FOdysseyTileWriter::PollReadbacks()
{
    for (const TSharedPtr<FOdysseyTile>& Tile : PendingTilesToReadback)
    {
        TryStartReadback(Tile);
    }
    RemoveStartedReadbacks();
}

void
FOdysseyTileWriter::StartAllReadbacks()
{
    for (const TSharedPtr<FOdysseyTile>& Tile : PendingTilesToReadback)
    {
        StartReadback(Tile);
    }
    RemoveStartedReadbacks();
}

int64
FOdysseyTileWriter::GetNumPendingReadbacks() const
{
    return PendingTilesToReadback.Num();
}

void
FOdysseyTileWriter::TryStartReadback(TSharedPtr<FOdysseyTile> InTile)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileWriter::TryStartReadback);

    FScopeLock TileLock(&InTile->Mutex);
    if (InTile->GPUReadbackState != FOdysseyTile::EGPUReadbackState::Idle)
    {
        return;
    }

    if (!InTile->GPUIsEmptyReadback.IsReady() || !InTile->GPUReadback.IsReady())
    {
        return;
    }

    const FOdysseyTile::FPartialBufferReadback& IsEmptyReadback = InTile->GPUIsEmptyReadback.Get();
    if (!IsEmptyReadback.Readback.IsValid() || !IsEmptyReadback.Readback->IsReady())
    {
        return;
    }

    const FOdysseyTile::FPartialTextureReadback& PixelsReadback = InTile->GPUReadback.Get();
    if (!PixelsReadback.Readback.IsValid() || !PixelsReadback.Readback->IsReady())
    {
        return;
    }

    // The readback is claimed before the unlock, so no other start can claim it between the unlock and the enqueue.
    InTile->GPUReadbackState = FOdysseyTile::EGPUReadbackState::InProgress;
    TileLock.Unlock();
    EnqueueReadback(InTile);
}

void
FOdysseyTileWriter::StartReadback(TSharedPtr<FOdysseyTile> InTile)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileWriter::StartReadback);

    // Started tiles leave PendingTilesToReadback in bulk, at the next RemoveStartedReadbacks().
    {
        FScopeLock TileLock(&InTile->Mutex);
        if (InTile->GPUReadbackState != FOdysseyTile::EGPUReadbackState::Idle)
        {
            return;
        }

        InTile->GPUReadbackState = FOdysseyTile::EGPUReadbackState::InProgress;
    }

    // The command is queued without the tile mutex: it may run inline and take the store and table locks, which precede it.
    EnqueueReadback(InTile);
}

void
FOdysseyTileWriter::EnqueueReadback(TSharedPtr<FOdysseyTile> InTile)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileWriter::EnqueueReadback);
    ENQUEUE_RENDER_COMMAND(FOdysseyTileWriter_StartReadback)(
        [
            this,
            InTile
        ](FRHICommandListImmediate& RHICmdList) mutable -> void
        {
            TRACE_CPUPROFILER_EVENT_SCOPE(Odyssey::StartReadback_RenderThread);

            const FRHIGPUMask GPUMask = RHICmdList.GetGPUMask();

            const FOdysseyTile::FPartialBufferReadback& IsEmptyReadback = InTile->GPUIsEmptyReadback.Get();
            const bool bIsEmpty = UE::Odyssey::TileWriter::Private::IsTileEmpty(RHICmdList, GPUMask, IsEmptyReadback);
            if (bIsEmpty)
            {
                Table.ReleaseEmptyTile(*InTile);
                return;
            }

            const FOdysseyTile::FPartialTextureReadback& PixelsReadback = InTile->GPUReadback.Get();
            const FSharedBuffer TileBuffer = UE::Odyssey::TileWriter::Private::CopyTilePixels(RHICmdList, GPUMask, PixelsReadback);
            PublishTileData(*InTile, TileBuffer, PixelsReadback.TileSize);
        }
    );
}

void
FOdysseyTileWriter::PublishTileData(FOdysseyTile& InTile, const FSharedBuffer& InTileBuffer, uint32 InTileSize)
{
    // The store scope encloses GPUCache.Add, giving the declaration's guarantee; GPUCache.Add precedes CompleteReadback
    // under the tile mutex, so a reader of this tile sees either the creation texture or the cached data.
    const FMemoryView TileView = InTileBuffer.GetView();
    const FIoHash Hash = FIoHashBuilder::HashBuffer(TileView);

    FOdysseyTileDataStore::FScope StoreScope(TileDataStore);
    const TSharedRef<FOdysseyTileData> TileData = StoreScope.FindOrAddUncompressed(Hash, InTileBuffer);

    FScopeLock TileLock(&InTile.Mutex);
    const TSharedPtr<FOdysseyTileTextureHandle> CreationHandle = InTile.CreationTexture.Get();
    const FTextureRHIRef CreationTextureRHI = CreationHandle->GetTextureRHI();
    const EPixelFormat CreationFormat = CreationTextureRHI->GetFormat();
    GPUCache.Add({ &TileData.Get(), InTileSize, CreationFormat }, CreationHandle);
    InTile.CompleteReadback(TileData);
}

void
FOdysseyTileWriter::RemoveStartedReadbacks()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileWriter::RemoveStartedReadbacks);
    // Only the game thread moves a tile out of Idle, so a tile found started stays started.
    PendingTilesToReadback.RemoveAll([](const TSharedPtr<FOdysseyTile>& Tile) -> bool
    {
        FScopeLock TileLock(&Tile->Mutex);
        return Tile->GPUReadbackState != FOdysseyTile::EGPUReadbackState::Idle;
    });
}
