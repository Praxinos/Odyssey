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
            TRACE_CPUPROFILER_EVENT_SCOPE(Odyssey::UploadBatch_RenderThread);

            const uint32 MaxTilesPerAtlas = GetMaxTilesPerAtlas(TileSize, PixelFormat);
            const uint32 NumAtlases = (Uploads.Num() + MaxTilesPerAtlas - 1) / MaxTilesPerAtlas;
            TArray<TSharedPtr<FOdysseyTileTextureHandle>> Handles;
            Handles.Reserve(Uploads.Num());
            FRDGBuilder GraphBuilder(RHICmdList);
            for (uint32 AtlasIndex = 0; AtlasIndex < NumAtlases; AtlasIndex++)
            {
                const uint32 NumTilesInAtlas = FMath::Min(MaxTilesPerAtlas, Uploads.Num() - AtlasIndex * MaxTilesPerAtlas);
                const TSharedRef<FOdysseyTileAtlasTexture> Atlas = MakeShared<FOdysseyTileAtlasTexture>(RHICmdList, TileSize, PixelFormat, NumTilesInAtlas);
                const TRefCountPtr<IPooledRenderTarget> AtlasTarget = CreateRenderTarget(Atlas->GetTexture(), TEXT("FOdysseyTileGPUCache::UploadAtlas"));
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
    ENQUEUE_RENDER_COMMAND(FOdysseyTileGPUCache_Maintain)([this](FRHICommandListImmediate& RHICmdList) -> void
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
    FSnapshot CacheSnapshot;
    if (!TryTakeSnapshot(CacheSnapshot))
    {
        return;
    }
    // All relocation and RHI work is outside Mutex, so that game-thread cache hits stay short.
    const FPlan Plan = PlanPacking(CacheSnapshot.Items, CacheSnapshot.Budget);
    TMap<FKey, FCachedTile> Packed = CopyIntoPages(RHICmdList, Plan);
    const bool bPublished = TryPublish(CacheSnapshot.StartRevision, Packed);
    if (!bPublished)
    {
        RequestMaintenance();
    }
}

bool
FOdysseyTileGPUCache::TryTakeSnapshot(FSnapshot& OutSnapshot)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileGPUCache::TryTakeSnapshot);
    FScopeLock Lock(&Mutex);
    if (!bDirty)
    {
        return false;
    }
    bDirty = false;
    OutSnapshot.Budget = BudgetBytes;
    OutSnapshot.StartRevision = Revision;
    OutSnapshot.Items.Reserve(Textures.Num());
    for (const TPair<FKey, FCachedTile>& Pair : Textures)
    {
        OutSnapshot.Items.Add({Pair.Key, Pair.Value});
    }
    return true;
}

//static
FOdysseyTileGPUCache::FPlan
FOdysseyTileGPUCache::PlanPacking(TArray<FItem>& InOutItems, uint64 InBudget)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileGPUCache::PlanPacking);
    InOutItems.Sort([](const FItem& InA, const FItem& InB) -> bool
    {
        return InA.Tile.LastUsed > InB.Tile.LastUsed;
    });
    FPlan Plan;
    Plan.Groups = BuildGroups(InOutItems);
    Plan.NumKept = FindNumKept(InOutItems, Plan.Groups, InBudget);
    AssignKeptItems(InOutItems, Plan.NumKept, Plan.Groups);
    return Plan;
}

//static
uint64
FOdysseyTileGPUCache::GroupId(const FKey& InKey)
{
    return (uint64(InKey.TileSize) << 32) | uint32(InKey.Format);
}

//static
TMap<uint64, FOdysseyTileGPUCache::FGroup>
FOdysseyTileGPUCache::BuildGroups(TConstArrayView<FItem> InItems)
{
    TMap<uint64, FGroup> Groups;
    for (const FItem& Item : InItems)
    {
        const uint64 Id = GroupId(Item.Key);
        if (!Groups.Contains(Id))
        {
            const uint64 TileBytes = uint64(Item.Key.TileSize) * Item.Key.TileSize * GPixelFormats[Item.Key.Format].BlockBytes;
            const uint64 TilesPerPage = FMath::Clamp<uint64>(Odyssey::TileUtils::GPUCachePageBytes / TileBytes, 1, Odyssey::TileUtils::MaxAtlasTiles);
            const uint32 MaxTiles = uint32(FMath::RoundDownToPowerOfTwo64(TilesPerPage));
            Groups.Add(Id, {Item.Key.TileSize, Item.Key.Format, MaxTiles, {}, {}});
        }
    }
    return Groups;
}

//static
uint64
FOdysseyTileGPUCache::PageBytes(FGroup& InOutGroup, uint32 InCount)
{
    // The RHI may allocate more than the texels for alignment; the largest of both counts.
    if (const uint64* Found = InOutGroup.PageSizes.Find(InCount))
    {
        return *Found;
    }
    const FRHITextureCreateDesc Desc = FOdysseyTileAtlasTexture::GetTextureDesc(InOutGroup.TileSize, InOutGroup.Format, InCount, EOdysseyTileAtlasUsage::Cache);
    const uint64 TexelBytes = uint64(Desc.Extent.X) * Desc.Extent.Y * GPixelFormats[InOutGroup.Format].BlockBytes;
    const uint64 PlatformBytes = RHICalcTexturePlatformSize(Desc).Size;
    const uint64 Bytes = FMath::Max<uint64>(TexelBytes, PlatformBytes);
    InOutGroup.PageSizes.Add(InCount, Bytes);
    return Bytes;
}

//static
uint64
FOdysseyTileGPUCache::PackedBytes(TConstArrayView<FItem> InItems, TMap<uint64, FGroup>& InOutGroups, int32 InCount)
{
    // Each group fills full pages of MaxTiles tiles, then one tail page sized to the remaining tiles.
    TMap<uint64, uint32> Counts;
    for (int32 Index = 0; Index < InCount; ++Index)
    {
        const uint64 Id = GroupId(InItems[Index].Key);
        ++Counts.FindOrAdd(Id);
    }
    uint64 Bytes = 0;
    for (const TPair<uint64, uint32>& Pair : Counts)
    {
        FGroup& Group = InOutGroups.FindChecked(Pair.Key);
        const uint32 FullPages = Pair.Value / Group.MaxTiles;
        const uint32 Tail = Pair.Value % Group.MaxTiles;
        if (FullPages != 0)
        {
            Bytes += uint64(FullPages) * PageBytes(Group, Group.MaxTiles);
        }

        if (Tail != 0)
        {
            Bytes += PageBytes(Group, Tail);
        }
    }
    return Bytes;
}

//static
int32
FOdysseyTileGPUCache::FindNumKept(TConstArrayView<FItem> InItems, TMap<uint64, FGroup>& InOutGroups, uint64 InBudget)
{
    // Binary search on the prefix length: the packed bytes grow with it.
    int32 Low = 0;
    int32 High = InItems.Num();
    while (Low < High)
    {
        const int32 Mid = Low + (High - Low + 1) / 2;
        if (PackedBytes(InItems, InOutGroups, Mid) <= InBudget)
        {
            Low = Mid;
        }
        else
        {
            High = Mid - 1;
        }
    }
    return Low;
}

//static
void
FOdysseyTileGPUCache::AssignKeptItems(TConstArrayView<FItem> InItems, int32 InNumKept, TMap<uint64, FGroup>& InOutGroups)
{
    for (int32 Index = 0; Index < InNumKept; ++Index)
    {
        const uint64 Id = GroupId(InItems[Index].Key);
        FGroup& Group = InOutGroups.FindChecked(Id);
        Group.Items.Add(InItems[Index]);
    }
}

//static
TMap<FOdysseyTileGPUCache::FKey, FOdysseyTileGPUCache::FCachedTile>
FOdysseyTileGPUCache::CopyIntoPages(FRHICommandListImmediate& RHICmdList, const FPlan& InPlan)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileGPUCache::CopyIntoPages);
    TMap<FKey, FCachedTile> Packed;
    Packed.Reserve(InPlan.NumKept);
    FRDGBuilder GraphBuilder(RHICmdList);
    for (const TPair<uint64, FGroup>& Pair : InPlan.Groups)
    {
        CopyGroupIntoPages(RHICmdList, GraphBuilder, Pair.Value, Packed);
    }
    GraphBuilder.Execute();
    return Packed;
}

//static
void
FOdysseyTileGPUCache::CopyGroupIntoPages(FRHICommandListImmediate& RHICmdList, FRDGBuilder& GraphBuilder, const FGroup& InGroup, TMap<FKey, FCachedTile>& OutPacked)
{
    const TArray<FItem> ToPack = KeepFullPages(InGroup, OutPacked);
    const int32 NumToPack = ToPack.Num();
    for (int32 Start = 0; Start < NumToPack; Start += InGroup.MaxTiles)
    {
        const uint32 Count = FMath::Min<uint32>(InGroup.MaxTiles, NumToPack - Start);
        if (IsPageAlreadyPacked(InGroup, ToPack, Start, Count))
        {
            KeepPage(ToPack, Start, Count, OutPacked);
        }
        else
        {
            CopyPage(RHICmdList, GraphBuilder, InGroup, ToPack, Start, Count, OutPacked);
        }
    }
}

//static
TArray<FOdysseyTileGPUCache::FItem>
FOdysseyTileGPUCache::KeepFullPages(const FGroup& InGroup, TMap<FKey, FCachedTile>& OutPacked)
{
    // A full cache page has no holes, so its handles and texture stay untouched.
    TMap<FOdysseyTileAtlasTexture*, uint32> Counts;
    for (const FItem& Item : InGroup.Items)
    {
        const TSharedPtr<FOdysseyTileAtlasTexture>& ItemAtlas = Item.Tile.Handle->GetAtlas();
        ++Counts.FindOrAdd(ItemAtlas.Get());
    }
    TArray<FItem> ToPack;
    for (const FItem& Item : InGroup.Items)
    {
        const TSharedPtr<FOdysseyTileAtlasTexture>& Atlas = Item.Tile.Handle->GetAtlas();
        bool bInFullPage = Atlas->GetUsage() == EOdysseyTileAtlasUsage::Cache && Atlas->GetCapacity() == InGroup.MaxTiles;
        if (bInFullPage)
        {
            FOdysseyTileAtlasTexture* AtlasKey = Atlas.Get();
            const uint32 NumInAtlas = Counts.FindChecked(AtlasKey);
            bInFullPage = NumInAtlas == InGroup.MaxTiles;
        }

        if (bInFullPage)
        {
            OutPacked.Add(Item.Key, Item.Tile);
        }
        else
        {
            ToPack.Add(Item);
        }
    }
    return ToPack;
}

//static
bool
FOdysseyTileGPUCache::IsPageAlreadyPacked(const FGroup& InGroup, TConstArrayView<FItem> InToPack, int32 InStart, uint32 InCount)
{
    const FRHITextureCreateDesc Desc = FOdysseyTileAtlasTexture::GetTextureDesc(InGroup.TileSize, InGroup.Format, InCount, EOdysseyTileAtlasUsage::Cache);
    const TSharedPtr<FOdysseyTileAtlasTexture>& SourceAtlas = InToPack[InStart].Tile.Handle->GetAtlas();
    bool bAlreadyPacked = SourceAtlas->GetUsage() == EOdysseyTileAtlasUsage::Cache;
    if (bAlreadyPacked)
    {
        const FTextureRHIRef SourceTextureRHI = SourceAtlas->GetTexture();
        const FRHITextureDesc& SourceDesc = SourceTextureRHI->GetDesc();
        bAlreadyPacked = SourceDesc.Extent == Desc.Extent;
    }
    for (uint32 Index = 0; Index < InCount && bAlreadyPacked; ++Index)
    {
        bAlreadyPacked = InToPack[InStart + Index].Tile.Handle->GetAtlas() == SourceAtlas;
    }
    return bAlreadyPacked;
}

//static
void
FOdysseyTileGPUCache::KeepPage(TConstArrayView<FItem> InToPack, int32 InStart, uint32 InCount, TMap<FKey, FCachedTile>& OutPacked)
{
    for (uint32 Index = 0; Index < InCount; ++Index)
    {
        const FItem& Item = InToPack[InStart + Index];
        OutPacked.Add(Item.Key, Item.Tile);
    }
}

//static
void
FOdysseyTileGPUCache::CopyPage(FRHICommandListImmediate& RHICmdList, FRDGBuilder& GraphBuilder, const FGroup& InGroup, TConstArrayView<FItem> InToPack, int32 InStart, uint32 InCount, TMap<FKey, FCachedTile>& OutPacked)
{
    // The atlas is sized to the tiles of the page, so that the last page never takes a large fixed capacity.
    const TSharedPtr<FOdysseyTileAtlasTexture> Atlas = MakeShared<FOdysseyTileAtlasTexture>(RHICmdList, InGroup.TileSize, InGroup.Format, InCount, EOdysseyTileAtlasUsage::Cache);
    const FTextureRHIRef AtlasTextureRHI = Atlas->GetTexture();
    const TRefCountPtr<IPooledRenderTarget> DestinationTarget = CreateRenderTarget(AtlasTextureRHI, TEXT("OdysseyPackedTileCache"));
    FRDGTextureRef Destination = GraphBuilder.RegisterExternalTexture(DestinationTarget);
    for (uint32 Index = 0; Index < InCount; ++Index)
    {
        const FItem& Item = InToPack[InStart + Index];
        const TSharedPtr<FOdysseyTileTextureHandle>& OldHandle = Item.Tile.Handle;
        TSharedPtr<FOdysseyTileTextureHandle> NewHandle = MakeShared<FOdysseyTileTextureHandle>(Atlas, Index);
        const FTextureRHIRef OldTextureRHI = OldHandle->GetTextureRHI();
        const TRefCountPtr<IPooledRenderTarget> SourceTarget = CreateRenderTarget(OldTextureRHI, TEXT("OdysseyTileCacheCopySource"));
        FRDGTextureRef Source = GraphBuilder.RegisterExternalTexture(SourceTarget);
        const FIntPoint SourcePosition = OldHandle->GetPositionInTexture();
        const FIntPoint DestinationPosition = NewHandle->GetPositionInTexture();
        AddCopyTexturePass(GraphBuilder, Source, Destination, SourcePosition, DestinationPosition, FIntPoint(InGroup.TileSize, InGroup.TileSize));
        OutPacked.Add(Item.Key, {MoveTemp(NewHandle), Item.Tile.LastUsed});
    }
}

bool
FOdysseyTileGPUCache::TryPublish(uint64 InStartRevision, TMap<FKey, FCachedTile>& InOutPacked)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileGPUCache::TryPublish);
    FScopeLock Lock(&Mutex);
    if (InStartRevision != Revision)
    {
        // A clear or budget change made while copying must never resurrect old cache entries.
        bDirty = true;
        return false;
    }

    for (TPair<FKey, FCachedTile>& Pair : InOutPacked)
    {
        if (const FCachedTile* Current = Textures.Find(Pair.Key))
        {
            Pair.Value.LastUsed = Current->LastUsed;
        }
    }
    Textures = MoveTemp(InOutPacked);
    UpdateStats();
    return true;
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
        RDG_EVENT_NAME("FOdysseyTileGPUCache::AddWriteTilePass"),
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
