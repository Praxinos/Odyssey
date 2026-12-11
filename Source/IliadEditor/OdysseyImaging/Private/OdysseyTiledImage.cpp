// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyTiledImage.h"

#include "Engine/Texture.h"
#include "Engine/TextureRenderTarget2D.h"
#include "RenderGraphUtils.h"
#include "ScreenPass.h"
#include "TextureResource.h"
#include "UObject/Package.h"

#include "OdysseyTileUtils.h"
#include "OdysseyTileManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyTiledImage, Log, All);

namespace UE::Odyssey::TiledImage::Private
{
    /** Returns the delegate giving the tile of InTiles at a tile coordinate, for the writes that keep partial tiles. */
    FOdysseyTileManager::FGetExistingTileId MakeGetExistingTileId(const TMap<FIntPoint, FOdysseyTileId>& InTiles)
    {
        return FOdysseyTileManager::FGetExistingTileId::CreateLambda(
            [&InTiles](const FIntPoint& InTilePosition) -> FOdysseyTileId
            {
                const FOdysseyTileId* TileId = InTiles.Find(InTilePosition);
                if (TileId == nullptr)
                {
                    return FOdysseyTileId();
                }
                return *TileId;
            }
        );
    }

    /** Adds or replaces in OutTiles the entry of each tile a write created. */
    void StoreCreatedTiles(TMap<FIntPoint, FOdysseyTileId>& OutTiles, TConstArrayView<FOdysseyTileManager::FCreatedTile> InCreatedTiles)
    {
        for (const FOdysseyTileManager::FCreatedTile& CreatedTile : InCreatedTiles)
        {
            OutTiles.FindOrAdd(CreatedTile.TileCoord) = CreatedTile.Id;
        }
    }
}

UOdysseyTiledImage::~UOdysseyTiledImage()
{
}

UOdysseyTiledImage::UOdysseyTiledImage()
{
}

void
UOdysseyTiledImage::Initialize(int InTileSize, EOdysseyTiledImageFormat InFormat)
{
    if (!Odyssey::TileUtils::IsValidTileSize(InTileSize)
        || InFormat > EOdysseyTiledImageFormat::RGBA32F)
    {
        UE_LOG(LogOdysseyTiledImage, Warning, TEXT("Invalid tiled image size or format: %d, %d."), InTileSize, int32(InFormat));
        return;
    }

    TileSize = InTileSize;
    Format = InFormat;
    Tiles.Empty();
}

void
UOdysseyTiledImage::RemoveAllTiles()
{
    Modify();
    Tiles.Empty();
}

EOdysseyTiledImageFormat
UOdysseyTiledImage::GetFormat() const
{
    return Format;
}

EPixelFormat
UOdysseyTiledImage::GetPixelFormat() const
{
    switch(Format)
    {
        case EOdysseyTiledImageFormat::RGBA8: return PF_R8G8B8A8;
        case EOdysseyTiledImageFormat::RGBA16F: return PF_FloatRGBA;
        case EOdysseyTiledImageFormat::RGBA32F: return PF_A32B32G32R32F; //Is actually RGBA32F not ABGR32F (not sure why)
    }
    return PF_B8G8R8A8;
}

void
UOdysseyTiledImage::PostEditUndo()
{
    Super::PostEditUndo();
    OnTilesRestoredDelegate.Broadcast();
}

UOdysseyTiledImage::FOnTilesRestored&
UOdysseyTiledImage::OnTilesRestored()
{
    return OnTilesRestoredDelegate;
}

void
UOdysseyTiledImage::CopyFromTexture(UTexture* InTexture, FIntRect InRect, FIntPoint InPosition)
{
    const FIntPoint Offset = InPosition - InRect.Min;
    const TConstArrayView<FIntRect> Rects = MakeConstArrayView(&InRect, 1);
    CopyFromTexture(InTexture, Rects, Offset);
}

void
UOdysseyTiledImage::CopyFromTexture(UTexture* InTexture, TConstArrayView<FIntRect> InRects, FIntPoint InOffset)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyTiledImage::CopyFromTexture);
    if (!InTexture || InRects.IsEmpty() || !Odyssey::TileUtils::IsValidTileSize(TileSize))
    {
        return;
    }
    Modify();

    using namespace UE::Odyssey::TiledImage::Private;
    FOdysseyTileManager& TileManager = FOdysseyTileManager::Get();
    const EPixelFormat PixelFormat = GetPixelFormat();
    const FOdysseyTileManager::FGetExistingTileId GetExistingTileId = MakeGetExistingTileId(Tiles);
    const TArray<FOdysseyTileManager::FCreatedTile> CreatedTiles = TileManager.CreateOrUpdateTiles(
        InTexture,
        InRects,
        InOffset,
        TileSize,
        PixelFormat,
        GetExistingTileId
    );
    StoreCreatedTiles(Tiles, CreatedTiles);
}

bool
UOdysseyTiledImage::CopyFromPixels(FIntPoint InSize, FSharedBuffer InPixels, TConstArrayView<FIntRect> InRects, FIntPoint InOffset)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyTiledImage::CopyFromPixels);
    if (!Odyssey::TileUtils::IsValidTileSize(TileSize))
    {
        UE_LOGF(LogOdysseyTiledImage, Error, "CopyFromPixels: %ls has an invalid tile size %u.", *GetName(), TileSize);
        return false;
    }

    const EPixelFormat PixelFormat = GetPixelFormat();
    const FOdysseyTileWriteSource Source = FOdysseyTileWriteSource::FromPixels(InSize, PixelFormat, MoveTemp(InPixels));
    if (!Source.IsValid())
    {
        return false;
    }

    if (InRects.IsEmpty())
    {
        return true;
    }
    Modify();

    using namespace UE::Odyssey::TiledImage::Private;
    FOdysseyTileManager& TileManager = FOdysseyTileManager::Get();
    const FOdysseyTileManager::FGetExistingTileId GetExistingTileId = MakeGetExistingTileId(Tiles);
    const TArray<FOdysseyTileManager::FCreatedTile> CreatedTiles = TileManager.CreateOrUpdateTiles(
        Source,
        InRects,
        InOffset,
        TileSize,
        PixelFormat,
        GetExistingTileId
    );
    StoreCreatedTiles(Tiles, CreatedTiles);
    return true;
}

void
UOdysseyTiledImage::ReplaceTilesFromPixels(FIntPoint InPosition, FIntPoint InSize, FMemoryView InPixels)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyTiledImage::ReplaceTilesFromPixels);
    if (!Odyssey::TileUtils::IsValidTileSize(TileSize))
    {
        UE_LOGF(LogOdysseyTiledImage, Error, "ReplaceTilesFromPixels: %ls has an invalid tile size %u.", *GetName(), TileSize);
        return;
    }

    const EPixelFormat PixelFormat = GetPixelFormat();
    FOdysseyTileManager& TileManager = FOdysseyTileManager::Get();
    const TArray<FOdysseyTileManager::FCreatedTile> CreatedTiles = TileManager.CreateTilesFromPixels(InPosition, InSize, InPixels, TileSize, PixelFormat);
    for (const FOdysseyTileManager::FCreatedTile& CreatedTile : CreatedTiles)
    {
        if (CreatedTile.Id.IsValid())
        {
            Tiles.Add(CreatedTile.TileCoord, CreatedTile.Id);
        }
        else
        {
            Tiles.Remove(CreatedTile.TileCoord);
        }
    }
}

uint32
UOdysseyTiledImage::GetTileSize() const
{
    return TileSize;
}

FIntRect
UOdysseyTiledImage::GetTileBounds() const
{
    FIntRect Bounds;
    bool bFirst = true;
    for (const TPair<FIntPoint, FOdysseyTileId>& Tile : Tiles)
    {
        const FIntRect TileRect(Tile.Key * int32(TileSize), (Tile.Key + FIntPoint(1, 1)) * int32(TileSize));
        if (bFirst)
        {
            Bounds = TileRect;
            bFirst = false;
        }
        else
        {
            Bounds.Union(TileRect);
        }
    }
    return Bounds;
}

UOdysseyTiledImage::FRenderFunction UOdysseyTiledImage::BuildRenderFunction(FIntRect SourceRect) const
{
    check(IsInGameThread());
    if (!Odyssey::TileUtils::IsValidTileSize(TileSize) || SourceRect.Area() == 0)
    {
        return {};
    }

    TArray<FIntPoint> TilePositions = Odyssey::TileUtils::GetTileCoordsInRect(TileSize, SourceRect);
    TArray<FOdysseyTileId> TileIds;
    TileIds.Reserve(TilePositions.Num());
    for (const FIntPoint& TilePosition : TilePositions)
    {
        const FOdysseyTileId* TileId = Tiles.Find(TilePosition);
        TileIds.Add(TileId ? *TileId : FOdysseyTileId());
    }
    auto TileHandles = FOdysseyTileManager::Get().GetTileTextures(TileIds, TileSize, GetPixelFormat());
    return [TilePositions = MoveTemp(TilePositions), TileHandles = MoveTemp(TileHandles),
        TileSize = TileSize, SourceRect](FRDGBuilder& GraphBuilder, FRDGTextureRef Destination, FIntPoint Position)
    {
        RDG_EVENT_SCOPE(GraphBuilder, "Odyssey.TiledImage.Render");
        FIntRect DestinationRect(Position, Position + SourceRect.Size());
        DestinationRect.Clip(FIntRect(FIntPoint::ZeroValue, Destination->Desc.Extent));
        if (DestinationRect.Area() == 0)
        {
            return;
        }
        for (int32 Index = 0; Index < TilePositions.Num(); ++Index)
        {
            const FIntPoint TileOrigin = TilePositions[Index] * TileSize - SourceRect.Min + Position;
            FIntRect TileDestination(TileOrigin, TileOrigin + FIntPoint(TileSize, TileSize));
            TileDestination.Clip(DestinationRect);
            if (TileDestination.Area() == 0)
            {
                continue;
            }
            const auto Handle = TileHandles[Index].IsValid() ? TileHandles[Index].Get() : nullptr;
            if (Handle && Handle->GetTextureRHI().IsValid())
            {
                FRDGTextureRef TileTexture = GraphBuilder.RegisterExternalTexture(
                    ::CreateRenderTarget(Handle->GetTextureRHI(), TEXT("Odyssey.TiledImage.Tile")));
                AddDrawTexturePass(GraphBuilder, FScreenPassViewInfo(), TileTexture, Destination,
                    TileDestination.Min - TileOrigin + Handle->GetPositionInTexture(), TileDestination.Size(),
                    TileDestination.Min, TileDestination.Size());
            }
            else
            {
                AddClearRenderTargetPass(GraphBuilder, Destination, FLinearColor::Transparent, TileDestination);
            }
        }
    };
}

UOdysseyTiledImage::FAtlasRenderFunction UOdysseyTiledImage::BuildAtlasRenderFunction(TConstArrayView<FIntPoint> InTiles,
    const FOdysseyTileAtlasLayout Layout) const
{
    check(IsInGameThread());
    if (int64(Layout.GetTileSize()) != int64(TileSize) || InTiles.Num() > Layout.GetNumTiles())
    {
        UE_LOGF(LogOdysseyTiledImage, Warning, "Cannot render %d tiles of %u pixels of %ls into an atlas of %d slots of %d pixels.",
            InTiles.Num(), TileSize, *GetPathName(), Layout.GetNumTiles(), Layout.GetTileSize());
        return {};
    }

    TArray<FOdysseyTileId> TileIds;
    TileIds.Reserve(InTiles.Num());
    for (const FIntPoint& Tile : InTiles)
    {
        const FOdysseyTileId* TileId = Tiles.Find(Tile);
        if (TileId)
        {
            TileIds.Add(*TileId);
        }
        else
        {
            TileIds.Add(FOdysseyTileId());
        }
    }

    const EPixelFormat PixelFormat = GetPixelFormat();
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    TArray<TSharedFuture<TSharedPtr<FOdysseyTileManager::FTileTextureHandle>>> TileHandles =
        Manager.GetTileTextures(TileIds, TileSize, PixelFormat);
    return [TileHandles = MoveTemp(TileHandles), Layout](FRDGBuilder& GraphBuilder, FRDGTextureRef Atlas) -> void
    {
        RDG_EVENT_SCOPE(GraphBuilder, "Odyssey.TiledImage.RenderAtlas");
        const int32 AtlasTileSize = Layout.GetTileSize();
        const FIntPoint TileExtent(AtlasTileSize, AtlasTileSize);
        for (int32 Index = 0; Index < TileHandles.Num(); ++Index)
        {
            const FIntPoint Slot = Layout.GetSlotOrigin(Index);
            TSharedPtr<FOdysseyTileManager::FTileTextureHandle> Handle;
            if (TileHandles[Index].IsValid())
            {
                Handle = TileHandles[Index].Get();
            }

            FTextureRHIRef TileRHI;
            if (Handle)
            {
                TileRHI = Handle->GetTextureRHI();
            }

            if (TileRHI.IsValid())
            {
                TRefCountPtr<IPooledRenderTarget> TileTarget = ::CreateRenderTarget(TileRHI, TEXT("Odyssey.TiledImage.Tile"));
                const FRDGTextureRef TileTexture = GraphBuilder.RegisterExternalTexture(TileTarget);
                const FIntPoint SourcePosition = Handle->GetPositionInTexture();
                AddDrawTexturePass(GraphBuilder, FScreenPassViewInfo(), TileTexture, Atlas, SourcePosition, TileExtent, Slot, TileExtent);
            }
            else
            {
                AddClearRenderTargetPass(GraphBuilder, Atlas, FLinearColor::Transparent, FIntRect(Slot, Slot + TileExtent));
            }
        }
    };
}

UTextureRenderTarget2D* UOdysseyTiledImage::CreateRenderTarget(FIntPoint Size, UObject* Outer) const
{
    if (Size.X <= 0 || Size.Y <= 0)
    {
        return nullptr;
    }
    UTextureRenderTarget2D* Target = NewObject<UTextureRenderTarget2D>(Outer ? Outer : GetTransientPackage());
    Target->ClearColor = FLinearColor::Transparent;
    Target->InitCustomFormat(Size.X, Size.Y, GetPixelFormat(), true);
    Target->UpdateResourceImmediate(true);
    return Target;
}

void UOdysseyTiledImage::Render(UTextureRenderTarget2D* Destination, FIntRect Rect, FIntPoint Position) const
{
    if (!Destination)
    {
        return;
    }
    // Clip before preparing handles, so offscreen tiles are not loaded.
    FIntRect DestinationRect(Position, Position + Rect.Size());
    DestinationRect.Clip(FIntRect(0, 0, Destination->GetSurfaceWidth(), Destination->GetSurfaceHeight()));
    if (DestinationRect.Area() == 0)
    {
        return;
    }
    FRenderFunction RenderFunction = BuildRenderFunction(DestinationRect + (Rect.Min - Position));
    if (!RenderFunction)
    {
        return;
    }
    ENQUEUE_RENDER_COMMAND(OdysseyTiledImageRender)(
        [Destination, Position = DestinationRect.Min, RenderFunction = MoveTemp(RenderFunction)]
        (FRHICommandListImmediate& RHICmdList)
        {
            FRDGBuilder GraphBuilder(RHICmdList);
            RenderFunction(GraphBuilder, Destination->GetRenderTargetResource()->GetRenderTargetTexture(GraphBuilder), Position);
            GraphBuilder.Execute();
        });
}

struct FOdysseyTiledImageObjectVersion
{
    enum Type
    {
        // Before any version changes were made
        SerializeTiles,

        // -----<new versions can be added above this line>-------------------------------------------------
        VersionPlusOne,
        LatestVersion = VersionPlusOne - 1
    };

    // The GUID for this custom version number
    const static FGuid GUID;

private:
    FOdysseyTiledImageObjectVersion() {}
};

const FGuid FOdysseyTiledImageObjectVersion::GUID(0x369704bc, 0xd2364b57, 0x8d73527e, 0x2fe77950);
FDevVersionRegistration GRegisterOdysseyTiledImageObjectVersion(FOdysseyTiledImageObjectVersion::GUID, FOdysseyTiledImageObjectVersion::LatestVersion, TEXT("OdysseyTiledImage"));

void
UOdysseyTiledImage::Serialize(FArchive& Ar)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyTiledImage::Serialize);

    Super::Serialize(Ar);

    //We don't need to save Tiles data for undo
    //(even if UOdysseyTiledImage will probably never be cooked)
    if (Ar.IsTransacting() || !Ar.IsPersistent())
        return;

    //As we are doing a custom serialization
    //We use an identifiable version to prevent future problems
    //if this custom serialization is changed
    Ar.UsingCustomVersion(FOdysseyTiledImageObjectVersion::GUID);

    if (!Odyssey::TileUtils::IsValidTileSize(TileSize) || Format > EOdysseyTiledImageFormat::RGBA32F)
    {
        UE_LOG(LogOdysseyTiledImage, Error, TEXT("Cannot serialize tiled image with invalid size or format."));
        Ar.SetError();
        return;
    }

    TArray<FIntPoint> TilePositions;
    TArray<FCompressedBuffer> TileCompressedBuffers;
    TArray<FIoHash> TileHashes;

    if( Ar.IsSaving() )
    {
        for (const auto& Element : Tiles)
        {
            const FIntPoint& TilePosition = Element.Key;
            const FOdysseyTileId& TileId = Element.Value;

            FCompressedBuffer CompressedBuffer;
            if (!FOdysseyTileManager::Get().GetTileCompressedBuffer(TileId, CompressedBuffer))
            {
                UE_LOG(LogOdysseyTiledImage, Error, TEXT("Cannot save tiled image: tile (%d, %d) could not be read."), TilePosition.X, TilePosition.Y);
                Ar.SetError();
                return;
            }
            // Empty tiles have no payload. An unavailable non-empty tile is an error above.
            if (CompressedBuffer.IsNull())
            {
                continue;
            }

            FIoHash Hash;
            if (!FOdysseyTileManager::Get().GetTileHash(TileId, Hash))
            {
                Ar.SetError();
                return;
            }

            TilePositions.Add(TilePosition);
            TileCompressedBuffers.Add(CompressedBuffer);
            TileHashes.Add(Hash);
        }
    }

    Ar << TilePositions;
    Ar << TileCompressedBuffers;
    Ar << TileHashes;

    if( Ar.IsLoading() )
    {
        if (Ar.IsError() || TilePositions.Num() != TileCompressedBuffers.Num() || TilePositions.Num() != TileHashes.Num())
        {
            Ar.SetError();
            return;
        }

        const uint64 ExpectedTileBytes = uint64(TileSize) * TileSize * GPixelFormats[GetPixelFormat()].BlockBytes;
        for (const FCompressedBuffer& Buffer : TileCompressedBuffers)
        {
            if (Buffer.IsNull() || Buffer.GetRawSize() != ExpectedTileBytes)
            {
                Ar.SetError();
                return;
            }
        }

        Tiles.Empty(TilePositions.Num());

        for (int i = 0; i < TilePositions.Num(); i++)
        {
            const FIntPoint& TilePosition = TilePositions[i];
            const FCompressedBuffer& TileCompressedBuffer = TileCompressedBuffers[i];
            const FIoHash& TileHash = TileHashes[i];

            FOdysseyTileId TileId = FOdysseyTileManager::Get().CreateTile(TileHash, TileCompressedBuffer);
            Tiles.Add(TilePosition, TileId);
        }
    }
}
