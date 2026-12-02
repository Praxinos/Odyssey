// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileWriter.h"

#include "Engine/Texture.h"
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
#include "OdysseyTileUtils.h"
#include "TileManager/OdysseyTile.h"
#include "TileManager/OdysseyTileAtlasTexture.h"
#include "TileManager/OdysseyTileData.h"
#include "TileManager/OdysseyTileDataStore.h"
#include "TileManager/OdysseyTileGPUCache.h"
#include "TileManager/OdysseyTileReader.h"
#include "TileManager/OdysseyTileTable.h"
#include "TileManager/OdysseyTileTextureHandle.h"

FOdysseyTileWriter::FOdysseyTileWriter(FOdysseyTileTable& InTable, FOdysseyTileDataStore& InTileDataStore, FOdysseyTileGPUCache& InGPUCache, const FOdysseyTileReader& InReader)
    : Table(InTable)
    , TileDataStore(InTileDataStore)
    , GPUCache(InGPUCache)
    , Reader(InReader)
{
}

TArray<FOdysseyCreatedTile>
FOdysseyTileWriter::CreateOrUpdateTiles(
    UTexture* InTexture,
    TConstArrayView<FIntRect> InRects,
    FIntPoint InOffset,
    uint32 InTileSize,
    EPixelFormat InTileFormat,
    const FOdysseyGetExistingTileId& InGetExistingTileId
)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileWriter::CreateOrUpdateTiles);

    if (!InTexture || !Odyssey::TileUtils::IsValidTileSize(InTileSize))
    {
        return {};
    }

    /** One area of the source drawn into a tile. */
    struct FTileDraw
    {
        /** The area of the source, in source pixels. */
        FIntRect SourceRect;
        /** Where it goes, relative to the origin of the tile. */
        FIntPoint PositionInTile;
    };

    /** A tile the rects touch, and how its new version is drawn. */
    struct FTileToCreate
    {
        FIntPoint TileCoord;
        TSharedPtr<FOdysseyTile> Tile;
        /** The areas of the source drawn into the tile, in the order of the rects. */
        TArray<FTileDraw> Draws;
        /** True when one draw covers the whole tile: neither the old pixels nor a clear are needed. */
        bool bCovered = false;
        FRDGTextureRef RDGTexture;
        TSharedPtr<FOdysseyTileTextureHandle> TextureHandle;
        TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>> OldTextureHandle;
    };

    // Split the rects into tile draws, on the game thread, so that each tile is created once, in one render graph for every rect.
    const int32 TextureWidth = static_cast<int32>(InTexture->GetSurfaceWidth());
    const int32 TextureHeight = static_cast<int32>(InTexture->GetSurfaceHeight());
    const FIntRect TextureRect(0, 0, TextureWidth, TextureHeight);
    const int32 TileSizeInPixels = static_cast<int32>(InTileSize);
    const FIntPoint TileExtent(TileSizeInPixels, TileSizeInPixels);
    TArray<FTileToCreate> TilesToCreate;
    TMap<FIntPoint, int32> TileIndices;
    for (FIntRect SourceRect : InRects)
    {
        SourceRect.Clip(TextureRect);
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

    // The old pixels are read only for the tiles the draws cover partially.
    TArray<FOdysseyTileId> OldTileIds;
    TArray<int32> OldTileIndices;
    OldTileIds.Reserve(TilesToCreate.Num());
    OldTileIndices.Reserve(TilesToCreate.Num());
    for (int32 Index = 0; Index < TilesToCreate.Num(); ++Index)
    {
        const FTileToCreate& TileToCreate = TilesToCreate[Index];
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
        OldTileIndices.Add(Index);
    }

    TArray<TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>> OldTileTextureHandles;
    if (!OldTileIds.IsEmpty())
    {
        OldTileTextureHandles = Reader.GetTileTextures(OldTileIds, InTileSize, InTileFormat);
    }

    for (int32 OldIndex = 0; OldIndex < OldTileIndices.Num(); ++OldIndex)
    {
        const int32 Index = OldTileIndices[OldIndex];
        TilesToCreate[Index].OldTextureHandle = MoveTemp(OldTileTextureHandles[OldIndex]);
    }

    TArray<FOdysseyCreatedTile> CreatedTiles;
    CreatedTiles.Reserve(TilesToCreate.Num());
    for (int32 Index = 0; Index < TilesToCreate.Num(); ++Index)
    {
        FTileToCreate& TileToCreate = TilesToCreate[Index];

        //Create a new tile representing the new version of the updated tile
        TSharedPtr<FOdysseyTile> Tile = Table.AllocatePendingTile();
        TileToCreate.Tile = Tile;

        PendingTilesToReadBack.Add(Tile);

        FOdysseyCreatedTile CreatedTile;
        CreatedTile.Id = Tile->Id;
        CreatedTile.TileCoord = TileToCreate.TileCoord;
        CreatedTiles.Add(CreatedTile);
    }

    if (TilesToCreate.IsEmpty())
    {
        return CreatedTiles;
    }

    ENQUEUE_RENDER_COMMAND(FOdysseyTileWriter_CreateTiles)(
        [
            this,
            Source = InTexture,
            TileSize = InTileSize,
            PixelFormat = InTileFormat,
            TilesToCreate = MoveTemp(TilesToCreate)
        ](FRHICommandListImmediate& RHICmdList) mutable
        {
            TRACE_CPUPROFILER_EVENT_SCOPE(Odyssey::CreateOrUpdateTiles_RenderThread);
            //Step1 :
            // - Create the Tile Textures
            // - Draw in the Tile Textures
            FRDGBuilder GraphBuilder(RHICmdList);

            FRDGTextureRef SourceTexture = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Source->GetResource()->TextureRHI, TEXT("FOdysseyTileManager::CreateTiles")));

            const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
            TMap<FRDGTextureRef, TArray<int>> ReadBackParams;

            const uint32 MaxTilesPerAtlas = GPUCache.GetMaxTilesPerAtlas(TileSize, PixelFormat);
            uint32 NumAtlases = (TilesToCreate.Num() + MaxTilesPerAtlas - 1) / MaxTilesPerAtlas;
            for (uint32 AtlasIndex = 0; AtlasIndex < NumAtlases; AtlasIndex++)
            {
                //Create an Atlas Texture containing the new tiles
                uint32 NumTilesInAtlas = FMath::Min(MaxTilesPerAtlas, TilesToCreate.Num() - AtlasIndex * MaxTilesPerAtlas);
                const TSharedRef<FOdysseyTileAtlasTexture> Atlas = MakeShared<FOdysseyTileAtlasTexture>(RHICmdList, TileSize, PixelFormat, NumTilesInAtlas);
                FRDGTextureRef AtlasTexture = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Atlas->GetTexture(), TEXT("FOdysseyTileManager::TileAtlasTexture")));

                TArray<FIntPoint> TilePositionsInAtlas;
                TilePositionsInAtlas.Reserve(NumTilesInAtlas);
                for (uint32 TileIndex = 0; TileIndex < NumTilesInAtlas; TileIndex++)
                {
                    int TileToCreateIndex = AtlasIndex * MaxTilesPerAtlas + TileIndex;
                    FTileToCreate& TileToCreate = TilesToCreate[TileToCreateIndex];

                    //Reserve the tile in the tile atlas
                    TileToCreate.TextureHandle = MakeShared<FOdysseyTileTextureHandle>(Atlas, TileIndex);
                    TilePositionsInAtlas.Add(TileToCreate.TextureHandle->GetPositionInTexture());

                    TSharedPtr<FOdysseyTileTextureHandle> OldTileTextureHandle;
                    if (TileToCreate.OldTextureHandle.IsValid())
                        OldTileTextureHandle = TileToCreate.OldTextureHandle.Get();

                    //Draw in the Tile Texture; a covered tile has no old pixels to keep and needs no clear
                    if (OldTileTextureHandle.IsValid())
                    {
                        //First we draw the Old pixels in the tile
                        //This is needed, as the new pixels can occupy a partial amount of the tile
                        FRDGTextureRef TileOldTexture = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(OldTileTextureHandle->GetTextureRHI(), TEXT("FOdysseyTileManager::TileOldTexture")));

                        AddDrawTexturePass(
                            GraphBuilder,
                            FScreenPassViewInfo(),
                            TileOldTexture,
                            AtlasTexture,
                            OldTileTextureHandle->GetPositionInTexture(),
                            FIntPoint(TileSize, TileSize),
                            TileToCreate.TextureHandle->GetPositionInTexture(),
                            FIntPoint(TileSize, TileSize)
                        );
                    }
                    else if (!TileToCreate.bCovered)
                    {
                        //First we clear the Tile
                        FRDGTextureClearInfo ClearInfo;

                        ClearInfo.Viewport = TileToCreate.TextureHandle->GetRectInTexture();
                        ClearInfo.ClearColor = FLinearColor::Transparent;

                        AddClearRenderTargetPass(GraphBuilder, AtlasTexture, ClearInfo);
                    }

                    //The rects are exactly the areas of the tile, to prevent bleeding on the neighbour tiles in the atlas
                    const FIntPoint TilePositionInAtlas = TileToCreate.TextureHandle->GetPositionInTexture();
                    for (const FTileDraw& Draw : TileToCreate.Draws)
                    {
                        const FIntPoint DrawSize = Draw.SourceRect.Size();
                        const FIntPoint DrawPosition = Draw.PositionInTile + TilePositionInAtlas;
                        AddDrawTexturePass(GraphBuilder, FScreenPassViewInfo(), SourceTexture, AtlasTexture, Draw.SourceRect.Min, DrawSize,
                            DrawPosition, DrawSize);
                    }
                }

                //Initiate Is Altas Texture Empty Readback
                TSharedRef<FRHIGPUBufferReadback> GPUIsEmptyReadBack = MakeShared<FRHIGPUBufferReadback>(TEXT("FOdysseyTileManager::FTile::GPUIsEmptyReadBack"));
                Odyssey::Shaders::AddAreTextureTilesEmptyPass(
                    GraphBuilder,
                    GMaxRHIFeatureLevel,
                    AtlasTexture,
                    TilePositionsInAtlas,
                    TileSize,
                    GPUIsEmptyReadBack
                );

                //Initiate Altas Texture Readback
                TSharedPtr<FRHIGPUTextureReadback> GPUReadBack = MakeShared<FRHIGPUTextureReadback>(TEXT("FOdysseyTileManager::FTile::GPUReadBack"));
                AddEnqueueCopyPass(
                    GraphBuilder,
                    GPUReadBack.Get(),
                    AtlasTexture
                );

                const FPixelFormatInfo& PixelFormatInfo = GPixelFormats[PixelFormat];
                uint32 BytesPerPixel = PixelFormatInfo.BlockBytes;

                for (uint32 TileIndex = 0; TileIndex < NumTilesInAtlas; TileIndex++)
                {
                    int TileToCreateIndex = AtlasIndex * MaxTilesPerAtlas + TileIndex;
                    FTileToCreate& TileToCreate = TilesToCreate[TileToCreateIndex];

                    //IsEmpty ReadBack
                    FOdysseyTile::FPartialBufferReadBack IsEmptyReadBack;
                    IsEmptyReadBack.ReadBack = GPUIsEmptyReadBack;
                    IsEmptyReadBack.ResultSize = NumTilesInAtlas * sizeof(uint32);
                    IsEmptyReadBack.ResultIndex = TileIndex;

                    TileToCreate.Tile->GPUIsEmptyReadBackPromise->SetValue(IsEmptyReadBack);

                    //Pixels ReadBack
                    FOdysseyTile::FPartialTextureReadBack PixelsReadBack;
                    PixelsReadBack.ReadBack = GPUReadBack;
                    PixelsReadBack.PositionInPixels = Atlas->GetTilePosition(TileIndex);
                    PixelsReadBack.BytesPerPixel = BytesPerPixel;
                    PixelsReadBack.TileSize = TileSize;

                    TileToCreate.Tile->GPUReadBackPromise->SetValue(PixelsReadBack);
                }
            }

            GraphBuilder.Execute();

            //Step 3 : Fullfil the TileTexture Promises
            for (FTileToCreate& TileToCreate : TilesToCreate)
            {
                //We only validate the TileTexture once the GraphBuilder has been executed
                //It ensures the TileTexture will be filled with the right pixels data
                //even if the texture is immediately used
                TileToCreate.Tile->CreationTexturePromise->SetValue(TileToCreate.TextureHandle);
            }

            //Needed for the readback buffers to be read properly
            //Otherwise, ReadBack->Wait() can hang indefinitely
            RHICmdList.ImmediateFlush(EImmediateFlushType::FlushRHIThread);
        }
    );

    return CreatedTiles;
}

void
FOdysseyTileWriter::PollReadBacks()
{
    for (const TSharedPtr<FOdysseyTile>& Tile : PendingTilesToReadBack)
    {
        TryStartReadBack(Tile);
    }
    RemoveStartedReadBacks();
}

void
FOdysseyTileWriter::StartAllReadBacks()
{
    for (const TSharedPtr<FOdysseyTile>& Tile : PendingTilesToReadBack)
    {
        StartReadBack(Tile);
    }
    RemoveStartedReadBacks();
}

int64
FOdysseyTileWriter::GetNumPendingReadBacks() const
{
    return PendingTilesToReadBack.Num();
}

void
FOdysseyTileWriter::TryStartReadBack(TSharedPtr<FOdysseyTile> InTile)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileWriter::TryStartReadBack);

    FScopeLock TileLock(&InTile->Mutex);
    if (InTile->GPUReadBackState != FOdysseyTile::EGPUReadBackState::Idle)
        return;

    if (!InTile->GPUIsEmptyReadBack.IsReady() || !InTile->GPUReadBack.IsReady())
        return;

    const FOdysseyTile::FPartialBufferReadBack& IsEmptyReadBack = InTile->GPUIsEmptyReadBack.Get();
    if (!IsEmptyReadBack.ReadBack.IsValid() || !IsEmptyReadBack.ReadBack->IsReady())
        return;

    const FOdysseyTile::FPartialTextureReadBack& PixelsReadBack = InTile->GPUReadBack.Get();
    if (!PixelsReadBack.ReadBack.IsValid() || !PixelsReadBack.ReadBack->IsReady())
        return;

    TileLock.Unlock();
    StartReadBack(InTile);
}

void
FOdysseyTileWriter::StartReadBack(TSharedPtr<FOdysseyTile> InTile)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileWriter::StartReadBack);

    // Started tiles leave PendingTilesToReadBack in bulk, at the next RemoveStartedReadBacks().
    if (InTile->GPUReadBackState != FOdysseyTile::EGPUReadBackState::Idle)
        return;

    InTile->GPUReadBackState = FOdysseyTile::EGPUReadBackState::InProgress;

    ENQUEUE_RENDER_COMMAND(FOdysseyTileWriter_StartReadBack)(
        [
            this, //To access Table, TileDataStore and GPUCache
            InTile
        ](FRHICommandListImmediate& RHICmdList) mutable
        {
            TRACE_CPUPROFILER_EVENT_SCOPE(Odyssey::LoadTileFromReadBack_RenderThread);

            const FRHIGPUMask GPUMask = RHICmdList.GetGPUMask();

            //Is Empty ReadBack
            {
                // This blocks the render thread until the GPU has completed
                // the readback copy.
                const FOdysseyTile::FPartialBufferReadBack& IsEmptyReadBack = InTile->GPUIsEmptyReadBack.Get();
                IsEmptyReadBack.ReadBack->Wait(RHICmdList, GPUMask);
                uint32* Data = static_cast<uint32*>(IsEmptyReadBack.ReadBack->Lock(IsEmptyReadBack.ResultSize));
                bool IsEmpty = Data[IsEmptyReadBack.ResultIndex] != 0;

                IsEmptyReadBack.ReadBack->Unlock();

                if (IsEmpty) //Is Empty
                {
                    Table.ReleaseEmptyTile(*InTile);
                    return;
                }
            }

            //Tile Data ReadBack
            {
                const FOdysseyTile::FPartialTextureReadBack& PixelsReadBack = InTile->GPUReadBack.Get();
                // This blocks the render thread until the GPU has completed
                // the readback copy.
                PixelsReadBack.ReadBack->Wait(RHICmdList, GPUMask);

                // At this point Lock() is safe.
                int32 Width = 0;
                int32 Height = 0;

                void* Data = PixelsReadBack.ReadBack->Lock(Width, &Height);
                const uint64 BytesPerTextureRow = uint64(Width) * PixelsReadBack.BytesPerPixel;

                uint64 BufferSize = PixelsReadBack.TileSize * PixelsReadBack.TileSize * PixelsReadBack.BytesPerPixel;
                FSharedBuffer TileBuffer = FUniqueBuffer::Alloc(BufferSize).MoveToShared();

                for (uint32 Y = 0; Y < PixelsReadBack.TileSize; ++Y)
                {
                    const uint8* Src =
                        (const uint8*)Data
                        + (PixelsReadBack.PositionInPixels.Y + Y) * BytesPerTextureRow
                        + PixelsReadBack.PositionInPixels.X * PixelsReadBack.BytesPerPixel;

                    uint8* Dst = (uint8*)TileBuffer.GetData() + Y * PixelsReadBack.TileSize * PixelsReadBack.BytesPerPixel;

                    FMemory::Memcpy(Dst, Src, PixelsReadBack.TileSize * PixelsReadBack.BytesPerPixel);
                }

                PixelsReadBack.ReadBack->Unlock();

                //Compare Buffer to other buffers
                FIoHash Hash = FIoHashBuilder::HashBuffer(TileBuffer.GetView());

                {
                    FOdysseyTileDataStore::FScope StoreScope(TileDataStore);
                    const TSharedRef<FOdysseyTileData> TileData = StoreScope.FindOrAddUncompressed(Hash, TileBuffer);

                    {
                        FScopeLock TileLock(&InTile->Mutex);
                        const TSharedPtr<FOdysseyTileTextureHandle> CreationHandle = InTile->CreationTexture.Get();
                        const FTextureRHIRef CreationTextureRHI = CreationHandle->GetTextureRHI();
                        const EPixelFormat CreationFormat = CreationTextureRHI->GetFormat();
                        GPUCache.Add({&TileData.Get(), PixelsReadBack.TileSize, CreationFormat}, CreationHandle);
                        InTile->CompleteReadBack(TileData);
                    }
                }
            }
        }
    );
}

void
FOdysseyTileWriter::RemoveStartedReadBacks()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileWriter::RemoveStartedReadBacks);
    // Only the game thread moves a tile out of Idle, in StartReadBack(), so the state read here is stable.
    PendingTilesToReadBack.RemoveAll([](const TSharedPtr<FOdysseyTile>& Tile) -> bool
    {
        return Tile->GPUReadBackState != FOdysseyTile::EGPUReadBackState::Idle;
    });
}
