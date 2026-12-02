// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileGPUCache.h"

#include "PooledRenderTarget.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "RHICommandList.h"
#include "RHIResources.h"

#include "OdysseyTileUtils.h"
#include "TileManager/OdysseyTileAtlasTexture.h"
#include "TileManager/OdysseyTileManagerStats.h"
#include "TileManager/OdysseyTileTextureHandle.h"

FOdysseyTileGPUCache::FOdysseyTileGPUCache(FOdysseyTileManagerStats& InStats)
    : Stats(InStats)
{
}

TSharedPtr<FOdysseyTileTextureHandle>
FOdysseyTileGPUCache::Find(const FKey& InKey)
{
    FScopeLock Lock(&Mutex);
    if (FCachedTile* Tile = Textures.Find(InKey))
    {
        Tile->LastUsed = ++UseCounter;
        return Tile->Handle;
    }
    return nullptr;
}


TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>
FOdysseyTileGPUCache::FindPending(const FKey& InKey) const
{
    FScopeLock Lock(&Mutex);
    if (const TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>* Pending = PendingTextures.Find(InKey))
    {
        return *Pending;
    }
    return TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>();
}

void
FOdysseyTileGPUCache::AddPending(const FKey& InKey, TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>> InFuture)
{
    FScopeLock Lock(&Mutex);
    PendingTextures.Add(InKey, MoveTemp(InFuture));
}

void
FOdysseyTileGPUCache::UploadBatch(uint32 InTileSize, EPixelFormat InFormat, TArray<FUpload> InUploads)
{
    ENQUEUE_RENDER_COMMAND(FOdysseyTileGPUCache_UploadBatch)(
        [
            this,
            TileSize = InTileSize,
            PixelFormat = InFormat,
            Uploads = MoveTemp(InUploads)
        ](FRHICommandListImmediate& RHICmdList) mutable -> void
        {
            // One render command uploads the batch into new atlases, caches it and maintains the cache before fulfilling the promises.
            TRACE_CPUPROFILER_EVENT_SCOPE(Odyssey::GetTileTextures_UploadRenderThread);

            const uint32 MaxTilesPerAtlas = GetMaxTilesPerAtlas(TileSize, PixelFormat);
            const uint32 NumAtlases = (Uploads.Num() + MaxTilesPerAtlas - 1) / MaxTilesPerAtlas;
            TArray<TSharedPtr<FOdysseyTileTextureHandle>> Handles;
            Handles.Reserve(Uploads.Num());
            FRDGBuilder GraphBuilder(RHICmdList);
            for (uint32 AtlasIndex = 0; AtlasIndex < NumAtlases; AtlasIndex++)
            {
                const uint32 NumTilesInAtlas = FMath::Min(MaxTilesPerAtlas, Uploads.Num() - AtlasIndex * MaxTilesPerAtlas);
                const TSharedRef<FOdysseyTileAtlasTexture> Atlas = MakeShared<FOdysseyTileAtlasTexture>(RHICmdList, TileSize, PixelFormat, NumTilesInAtlas);
                const TRefCountPtr<IPooledRenderTarget> AtlasTarget = CreateRenderTarget(Atlas->GetTexture(), TEXT("FOdysseyTileManager::TileAtlasTexture"));
                FRDGTextureRef AtlasTexture = GraphBuilder.RegisterExternalTexture(AtlasTarget);

                for (uint32 TileIndex = 0; TileIndex < NumTilesInAtlas; TileIndex++)
                {
                    const int32 UploadIndex = AtlasIndex * MaxTilesPerAtlas + TileIndex;
                    TSharedPtr<FOdysseyTileTextureHandle> TileTextureHandle = MakeShared<FOdysseyTileTextureHandle>(Atlas, TileIndex);
                    Handles.Add(TileTextureHandle);
                    Stats.AddGPUUploads(1);

                    const FIntPoint TilePosition = TileTextureHandle->GetPositionInTexture();
                    AddWriteTilePass(GraphBuilder, AtlasTexture, TilePosition, TileSize, Uploads[UploadIndex].Buffer);
                }
            }

            GraphBuilder.Execute();
            for (int32 Index = 0; Index < Handles.Num(); ++Index)
            {
                Add(Uploads[Index].Key, Handles[Index]);
            }
            Maintain(RHICmdList);
            for (int32 Index = 0; Index < Handles.Num(); ++Index)
            {
                TSharedPtr<FOdysseyTileTextureHandle> Result = Find(Uploads[Index].Key);
                if (!Result)
                {
                    Result = Handles[Index];
                }
                Uploads[Index].Promise.SetValue(MoveTemp(Result));
            }
        }
    );
}

void
FOdysseyTileGPUCache::UpdateStats()
{
    Atlases.Reset();
    AtlasBytes = 0;
    for (const TPair<FKey, FCachedTile>& Pair : Textures)
    {
        const TSharedPtr<FOdysseyTileAtlasTexture>& Atlas = Pair.Value.Handle->GetAtlas();
        if (!Atlases.Contains(Atlas.Get()))
        {
            AtlasBytes += Atlas->GetSizeInBytes();
            Atlases.Add(Atlas.Get(), Atlas);
        }
    }
    Stats.SetGPUCacheStats(Textures.Num(), AtlasBytes);
}

void
FOdysseyTileGPUCache::Add(const FKey& InKey, TSharedPtr<FOdysseyTileTextureHandle> InHandle)
{
    // Filled on the render thread only, so that a maintenance publishing its repacked textures replaces no newer entry.
    check(IsInRenderingThread());
    FScopeLock Lock(&Mutex);
    PendingTextures.Remove(InKey);
    if (!InHandle || BudgetBytes == 0)
    {
        return;
    }

    if (FCachedTile* Existing = Textures.Find(InKey))
    {
        Existing->LastUsed = ++UseCounter;
        return;
    }
    const TSharedPtr<FOdysseyTileAtlasTexture> Atlas = InHandle->GetAtlas();
    Textures.Add(InKey, {MoveTemp(InHandle), ++UseCounter});
    if (!Atlases.Contains(Atlas.Get()))
    {
        Atlases.Add(Atlas.Get(), Atlas);
        AtlasBytes += Atlas->GetSizeInBytes();
    }
    bDirty = true;
    Stats.SetGPUCacheStats(Textures.Num(), AtlasBytes);
}

void
FOdysseyTileGPUCache::Clear()
{
    FScopeLock Lock(&Mutex);
    Textures.Reset();
    Atlases.Reset();
    AtlasBytes = 0;
    bDirty = false;
    ++Revision;
    Stats.SetGPUCacheStats(0, 0);
}

void
FOdysseyTileGPUCache::SetBudget(uint64 InBytes)
{
    {
        FScopeLock Lock(&Mutex);
        if (BudgetBytes != InBytes)
        {
            BudgetBytes = InBytes;
            bDirty = true;
            ++Revision;
        }
    }

    if (InBytes == 0)
    {
        Clear();
    }
    else
    {
        RequestMaintenance();
    }
}

void
FOdysseyTileGPUCache::RequestMaintenance()
{
    if (bMaintenanceQueued.Exchange(true))
    {
        return;
    }
    ENQUEUE_RENDER_COMMAND(OdysseyMaintainGPUCache)([this](FRHICommandListImmediate& RHICmdList)
    {
        bMaintenanceQueued = false;
        Maintain(RHICmdList);
    });
}

void
FOdysseyTileGPUCache::Maintain(FRHICommandListImmediate& RHICmdList)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileGPUCache::Maintain);
    check(IsInRenderingThread());
    struct FItem
    {
        FKey Key;
        FCachedTile Tile;
    };
    struct FGroup
    {
        uint32 TileSize;
        EPixelFormat Format;
        uint32 MaxTiles;
        TMap<uint32, uint64> PageSizes;
        TArray<FItem> Items;
    };
    TArray<FItem> Items;
    uint64 Budget;
    uint64 StartRevision;
    {
        FScopeLock Lock(&Mutex);
        if (!bDirty)
        {
            return;
        }
        bDirty = false;
        Budget = BudgetBytes;
        StartRevision = Revision;
        Items.Reserve(Textures.Num());
        for (const TPair<FKey, FCachedTile>& Pair : Textures)
        {
            Items.Add({Pair.Key, Pair.Value});
        }
    }
    // All relocation and RHI work is outside Mutex. Game-thread cache hits stay short.
    Items.Sort([](const FItem& A, const FItem& B) { return A.Tile.LastUsed > B.Tile.LastUsed; });
    auto GroupId = [](const FKey& Key) -> uint64
    {
        return (uint64(Key.TileSize) << 32) | uint32(Key.Format);
    };
    TMap<uint64, FGroup> Groups;
    for (const FItem& Item : Items)
    {
        const uint64 Id = GroupId(Item.Key);
        if (!Groups.Contains(Id))
        {
            const uint64 TileBytes = uint64(Item.Key.TileSize) * Item.Key.TileSize * GPixelFormats[Item.Key.Format].BlockBytes;
            const uint32 MaxTiles = uint32(FMath::RoundDownToPowerOfTwo64(
                FMath::Clamp<uint64>(Odyssey::TileUtils::GPUCachePageBytes / TileBytes, 1, Odyssey::TileUtils::MaxAtlasTiles)));
            Groups.Add(Id, {Item.Key.TileSize, Item.Key.Format, MaxTiles, {}, {}});
        }
    }
    auto PageBytes = [](FGroup& Group, uint32 Count)
    {
        if (const uint64* Found = Group.PageSizes.Find(Count))
        {
            return *Found;
        }
        const FRHITextureCreateDesc Desc = FOdysseyTileAtlasTexture::GetTextureDesc(Group.TileSize, Group.Format, Count, EOdysseyTileAtlasUsage::Cache);
        const uint64 TexelBytes = uint64(Desc.Extent.X) * Desc.Extent.Y * GPixelFormats[Group.Format].BlockBytes;
        const uint64 Bytes = FMath::Max<uint64>(TexelBytes, RHICalcTexturePlatformSize(Desc).Size);
        Group.PageSizes.Add(Count, Bytes);
        return Bytes;
    };
    auto PackedBytes = [&](int32 Count)
    {
        TMap<uint64, uint32> Counts;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            ++Counts.FindOrAdd(GroupId(Items[Index].Key));
        }
        uint64 Bytes = 0;
        for (const auto& Pair : Counts)
        {
            FGroup& Group = Groups.FindChecked(Pair.Key);
            const uint32 FullPages = Pair.Value / Group.MaxTiles;
            const uint32 Tail = Pair.Value % Group.MaxTiles;
            if (FullPages)
            {
                Bytes += uint64(FullPages) * PageBytes(Group, Group.MaxTiles);
            }
            if (Tail)
            {
                Bytes += PageBytes(Group, Tail);
            }
        }
        return Bytes;
    };
    // Keep the most recently used prefix that fits, including the RHI's actual allocation alignment.
    int32 Low = 0;
    int32 High = Items.Num();
    while (Low < High)
    {
        const int32 Mid = Low + (High - Low + 1) / 2;
        if (PackedBytes(Mid) <= Budget)
        {
            Low = Mid;
        }
        else
        {
            High = Mid - 1;
        }
    }
    for (int32 Index = 0; Index < Low; ++Index)
    {
        Groups.FindChecked(GroupId(Items[Index].Key)).Items.Add(Items[Index]);
    }

    TMap<FKey, FCachedTile> Packed;
    Packed.Reserve(Low);
    FRDGBuilder GraphBuilder(RHICmdList);
    for (auto& Pair : Groups)
    {
        FGroup& Group = Pair.Value;
        TMap<FOdysseyTileAtlasTexture*, uint32> Counts;
        for (const FItem& Item : Group.Items)
        {
            const TSharedPtr<FOdysseyTileAtlasTexture>& ItemAtlas = Item.Tile.Handle->GetAtlas();
            ++Counts.FindOrAdd(ItemAtlas.Get());
        }
        TArray<FItem> ToPack;
        for (const FItem& Item : Group.Items)
        {
            const TSharedPtr<FOdysseyTileAtlasTexture>& Atlas = Item.Tile.Handle->GetAtlas();
            if (Atlas->GetUsage() == EOdysseyTileAtlasUsage::Cache && Atlas->GetCapacity() == Group.MaxTiles
                && Counts.FindChecked(Atlas.Get()) == Group.MaxTiles)
            {
                // A full page already has no holes. Leave its handles and texture untouched.
                Packed.Add(Item.Key, Item.Tile);
            }
            else
            {
                ToPack.Add(Item);
            }
        }
        for (int32 Start = 0; Start < ToPack.Num(); Start += Group.MaxTiles)
        {
            const uint32 Count = FMath::Min<uint32>(Group.MaxTiles, ToPack.Num() - Start);
            const FRHITextureCreateDesc Desc = FOdysseyTileAtlasTexture::GetTextureDesc(Group.TileSize, Group.Format, Count, EOdysseyTileAtlasUsage::Cache);
            const TSharedPtr<FOdysseyTileAtlasTexture>& SourceAtlas = ToPack[Start].Tile.Handle->GetAtlas();
            bool bAlreadyPacked = SourceAtlas->GetUsage() == EOdysseyTileAtlasUsage::Cache
                && SourceAtlas->GetTexture()->GetDesc().Extent == Desc.Extent;
            for (uint32 Index = 0; Index < Count && bAlreadyPacked; ++Index)
            {
                bAlreadyPacked = ToPack[Start + Index].Tile.Handle->GetAtlas() == SourceAtlas;
            }
            if (bAlreadyPacked)
            {
                for (uint32 Index = 0; Index < Count; ++Index)
                {
                    const FItem& Item = ToPack[Start + Index];
                    Packed.Add(Item.Key, Item.Tile);
                }
                continue;
            }
            // The last page is sized to its remaining contents, never to a large fixed capacity.
            const TSharedPtr<FOdysseyTileAtlasTexture> Atlas = MakeShared<FOdysseyTileAtlasTexture>(RHICmdList, Group.TileSize, Group.Format, Count, EOdysseyTileAtlasUsage::Cache);
            FRDGTextureRef Destination = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Atlas->GetTexture(), TEXT("OdysseyPackedTileCache")));
            for (uint32 Index = 0; Index < Count; ++Index)
            {
                const FItem& Item = ToPack[Start + Index];
                const TSharedPtr<FOdysseyTileTextureHandle>& OldHandle = Item.Tile.Handle;
                TSharedPtr<FOdysseyTileTextureHandle> NewHandle = MakeShared<FOdysseyTileTextureHandle>(Atlas, Index);
                FRDGTextureRef Source = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(OldHandle->GetTextureRHI(), TEXT("OdysseyTileCacheCopySource")));
                AddCopyTexturePass(GraphBuilder, Source, Destination, OldHandle->GetPositionInTexture(),
                    NewHandle->GetPositionInTexture(), FIntPoint(Group.TileSize, Group.TileSize));
                Packed.Add(Item.Key, {MoveTemp(NewHandle), Item.Tile.LastUsed});
            }
        }
    }
    GraphBuilder.Execute();
    bool bRetry = false;
    {
        FScopeLock Lock(&Mutex);
        if (StartRevision != Revision)
        {
            // A clear or budget change made while copying must never resurrect old cache entries.
            bDirty = true;
            bRetry = true;
        }
        else
        {
            for (auto& Pair : Packed)
            {
                if (const FCachedTile* Current = Textures.Find(Pair.Key))
                {
                    Pair.Value.LastUsed = Current->LastUsed;
                }
            }
            Textures = MoveTemp(Packed);
            UpdateStats();
        }
    }
    if (bRetry)
    {
        RequestMaintenance();
    }
}

uint32
FOdysseyTileGPUCache::GetMaxTilesPerAtlas(uint32 InTileSize, EPixelFormat InFormat) const
{
    FScopeLock Lock(&Mutex);
    const uint64 BytesPerTile = uint64(InTileSize) * InTileSize * GPixelFormats[InFormat].BlockBytes;
    uint32 MaxTiles = uint32(Odyssey::TileUtils::MaxAtlasTiles);
    if (BudgetBytes != 0)
    {
        MaxTiles = uint32(FMath::Clamp<uint64>(BudgetBytes / BytesPerTile, 1, Odyssey::TileUtils::MaxAtlasTiles));
    }
    // Power-of-two batches avoid padding beyond the configured budget.
    return static_cast<uint32>(FMath::RoundDownToPowerOfTwo64(MaxTiles));
}

int32
FOdysseyTileGPUCache::GetNumAtlasesForTests() const
{
    FScopeLock Lock(&Mutex);
    return Atlases.Num();
}

bool
FOdysseyTileGPUCache::IsCompactedForTests() const
{
    FScopeLock Lock(&Mutex);
    for (const TPair<FOdysseyTileAtlasTexture*, TSharedPtr<FOdysseyTileAtlasTexture>>& Pair : Atlases)
    {
        if (Pair.Value->GetUsage() != EOdysseyTileAtlasUsage::Cache)
        {
            return false;
        }
    }
    return true;
}

bool
FOdysseyTileGPUCache::ContainsForTests(const FKey& InKey) const
{
    FScopeLock Lock(&Mutex);
    return Textures.Contains(InKey);
}

BEGIN_SHADER_PARAMETER_STRUCT(FWriteTileParameters, )
    RDG_TEXTURE_ACCESS(Texture, ERHIAccess::CopyDest)
END_SHADER_PARAMETER_STRUCT()

//static
void
FOdysseyTileGPUCache::AddWriteTilePass(FRDGBuilder& GraphBuilder, FRDGTextureRef OutAtlasTexture, FIntPoint InTilePositionInAtlas, uint32 InTileSize, FSharedBuffer InBuffer)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileGPUCache::AddWriteTilePass);

    FWriteTileParameters* Params = GraphBuilder.AllocParameters<FWriteTileParameters>();
    Params->Texture = OutAtlasTexture;

    GraphBuilder.AddPass(
        RDG_EVENT_NAME("UOdysseyTiledImage::AddWriteTilePass"),
        Params,
        ERDGPassFlags::Copy | ERDGPassFlags::NeverCull,
        [OutAtlasTexture, InBuffer, InTilePositionInAtlas, InTileSize](FRHICommandList& RHICmdList) -> void
        {
            const FRDGTextureDesc& Desc = OutAtlasTexture->Desc;
            const FPixelFormatInfo& PixelFormatInfo = GPixelFormats[Desc.Format];
            uint32 BytesPerPixel = PixelFormatInfo.BlockBytes;
            uint32 BufferStride = BytesPerPixel * InTileSize;

            FUpdateTextureRegion2D Region(InTilePositionInAtlas.X, InTilePositionInAtlas.Y, 0, 0, InTileSize, InTileSize);
            RHICmdList.UpdateTexture2D(OutAtlasTexture->GetRHI(), 0, Region, BufferStride, (const uint8*)InBuffer.GetData());
        }
    );
}
