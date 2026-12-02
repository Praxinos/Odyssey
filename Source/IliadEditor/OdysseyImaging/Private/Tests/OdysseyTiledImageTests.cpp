// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyTiledImage.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/FileManager.h"
#include "HAL/Event.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "RenderingThread.h"
#include "RenderGraphUtils.h"
#include "ScreenPass.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

#include "OdysseyTileManager.h"
#include "OdysseyTileUtils.h"
#include "OdysseyTileManagerSettings.h"
#include "TileManager/OdysseyTileManagerLog.h"

struct FOdysseyTileManagerTestAccess
{
    static uint64 UploadCount()
    {
        const FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        const FOdysseyTileManagerStats& Stats = Manager.GetStats();
        return Stats.GetGPUUploadCount();
    }
    static void Budget(uint64 Bytes)
    {
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        Manager.GPUCache.SetBudget(Bytes);
        FlushRenderingCommands();
    }
    static void EvictCPU()
    {
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        Manager.Eviction.EvictTiles(0, 0);
    }
    static int32 AtlasCount()
    {
        const FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        return Manager.GPUCache.GetNumAtlasesForTests();
    }
    static bool IsCompacted()
    {
        const FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        return Manager.GPUCache.IsCompactedForTests();
    }
    static bool IsCached(FOdysseyTileId Id, uint32 Size = 32, EPixelFormat Format = PF_R8G8B8A8)
    {
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        TSharedPtr<FOdysseyTileManager::FTile> Tile;
        if (Manager.Table.FindTile(Id, Tile) != EOdysseyTileLookup::Found)
        {
            return false;
        }

        FScopeLock TileLock(&Tile->Mutex);
        const TSharedPtr<FOdysseyTileManager::FTileData> Data = Tile->TileData.IsReady() ? Tile->TileData.Get() : nullptr;
        if (!Data)
        {
            return false;
        }

        const FOdysseyTileGPUCache::FKey Key{Data.Get(), Size, Format};
        return Manager.GPUCache.ContainsForTests(Key);
    }
    static void Poll(FOdysseyTileManager& Manager, FOdysseyTileId Id)
    {
        TSharedPtr<FOdysseyTileManager::FTile> Tile;
        if (Manager.Table.FindTile(Id, Tile) == EOdysseyTileLookup::Found)
        {
            Manager.Writer.TryStartReadBack(Tile);
        }
    }
    /** Moves the tile writer's pending readbacks whose GPU copies are ready to started. */
    static void PollReadBacks()
    {
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        Manager.Writer.PollReadBacks();
    }
    /** Returns the number of tiles whose readback has not started. */
    static int64 NumPendingReadBacks()
    {
        const FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        return Manager.Writer.GetNumPendingReadBacks();
    }
    /** Returns the number of live slots in the tile table. */
    static int64 NumLiveSlots()
    {
        const FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        const FOdysseyTileTable::FSlotCounts SlotCounts = Manager.Table.CountSlots();
        return SlotCounts.NumLiveSlots;
    }
    /** Returns the number of distinct tile data in the store. */
    static int64 UniqueTileDataCount()
    {
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        const FOdysseyTileManager::FTileCounts Counts = Manager.CreateTileCounts();
        return Counts.NumUniqueTileData;
    }
    /** Returns whether the data of tile Id is in the compressed list of the residency. */
    static bool IsInCompressedResidency(FOdysseyTileId Id)
    {
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        const TSharedPtr<FOdysseyTileManager::FTileData> Data = FindTileData(Manager, Id);
        if (!Data)
        {
            return false;
        }

        const FOdysseyTileResidency::FScope Scope(Manager.Residency);
        FOdysseyTileResidency::FNode* Node = Manager.Residency.GetLeastRecentCompressed(Scope);
        return ContainsData(Node, Data.Get());
    }
    /** Returns whether the data of tile Id is in the uncompressed list of the residency. */
    static bool IsInUncompressedResidency(FOdysseyTileId Id)
    {
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        const TSharedPtr<FOdysseyTileManager::FTileData> Data = FindTileData(Manager, Id);
        if (!Data)
        {
            return false;
        }

        const FOdysseyTileResidency::FScope Scope(Manager.Residency);
        FOdysseyTileResidency::FNode* Node = Manager.Residency.GetLeastRecentUncompressed(Scope);
        return ContainsData(Node, Data.Get());
    }

private:
    /** Returns the data of tile Id once its readback is done; null otherwise. Releases the tile lock before returning. */
    static TSharedPtr<FOdysseyTileManager::FTileData> FindTileData(FOdysseyTileManager& Manager, FOdysseyTileId Id)
    {
        TSharedPtr<FOdysseyTileManager::FTile> Tile;
        if (Manager.Table.FindTile(Id, Tile) != EOdysseyTileLookup::Found)
        {
            UE_LOGF(LogOdysseyTileManager, Warning, "Test access: tile %llu.%llu is not in the tile table.", Id.Index, Id.Generation);
            return nullptr;
        }

        FScopeLock TileLock(&Tile->Mutex);
        if (!Tile->TileData.IsReady())
        {
            UE_LOGF(LogOdysseyTileManager, Warning, "Test access: tile %llu.%llu has no tile data yet.", Id.Index, Id.Generation);
            return nullptr;
        }
        return Tile->TileData.Get();
    }
    /** Returns whether InData is at InNode or before it, walking towards the most recently used data. */
    static bool ContainsData(FOdysseyTileResidency::FNode* InNode, const FOdysseyTileManager::FTileData* InData)
    {
        for (FOdysseyTileResidency::FNode* Node = InNode; Node; Node = Node->GetPrevNode())
        {
            const TSharedPtr<FOdysseyTileManager::FTileData>& Data = Node->GetValue();
            if (Data.Get() == InData)
            {
                return true;
            }
        }
        return false;
    }
};

namespace Odyssey::TiledImageTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

FColor GetPixel(int32 X, int32 Y, uint8 Seed)
{
    return FColor((X * 7 + Y * 3 + Seed) % 251, (X * 5 + Y * 11 + Seed) % 251, (X + Y * 13 + Seed) % 251, 255);
}

TStrongObjectPtr<UTexture2D> MakeSource(int32 Width, int32 Height, uint8 Seed, bool bEmpty = false)
{
    TStrongObjectPtr<UTexture2D> Texture(UTexture2D::CreateTransient(Width, Height, PF_R8G8B8A8));
    Texture->SRGB = false;
    uint8* Bytes = static_cast<uint8*>(Texture->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
    for (int32 Y = 0; Y < Height; ++Y)
    {
        for (int32 X = 0; X < Width; ++X)
        {
            const FColor Pixel = bEmpty ? FColor::Transparent : GetPixel(X, Y, Seed);
            const int32 Offset = (Y * Width + X) * 4;
            Bytes[Offset] = Pixel.R;
            Bytes[Offset + 1] = Pixel.G;
            Bytes[Offset + 2] = Pixel.B;
            Bytes[Offset + 3] = Pixel.A;
        }
    }
    Texture->GetPlatformData()->Mips[0].BulkData.Unlock();
    Texture->UpdateResource();
    FlushRenderingCommands();
    return Texture;
}

TStrongObjectPtr<UTextureRenderTarget2D> MakeTarget(int32 Width, int32 Height)
{
    TStrongObjectPtr<UTextureRenderTarget2D> Target(NewObject<UTextureRenderTarget2D>());
    Target->ClearColor = FLinearColor::Transparent;
    Target->InitCustomFormat(Width, Height, PF_R8G8B8A8, true);
    Target->UpdateResourceImmediate(true);
    return Target;
}

bool CheckPixels(FAutomationTestBase& Test, UTextureRenderTarget2D* Target, int32 SourceX, int32 SourceY, uint8 Seed, bool bEmpty = false)
{
    FlushRenderingCommands();
    TArray<FColor> Pixels;
    FReadSurfaceDataFlags Flags(RCM_UNorm);
    Flags.SetLinearToGamma(false);
    if (!Test.TestTrue(TEXT("Read rendered pixels"), Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels, Flags)))
    {
        return false;
    }
    for (int32 Y = 0; Y < Target->SizeY; ++Y)
    {
        for (int32 X = 0; X < Target->SizeX; ++X)
        {
            const FColor Expected = bEmpty ? FColor::Transparent : GetPixel(SourceX + X, SourceY + Y, Seed);
            const FColor Actual = Pixels[Y * Target->SizeX + X];
            if (Actual != Expected)
            {
                Test.AddError(FString::Printf(TEXT("Pixel (%d, %d): expected %s, got %s"), X, Y, *Expected.ToString(), *Actual.ToString()));
                return false;
            }
        }
    }
    return true;
}

bool SaveImage(UOdysseyTiledImage* Image, TArray<uint8>& Bytes, FCustomVersionContainer& Versions)
{
    FMemoryWriter Writer(Bytes, true);
    FObjectAndNameAsStringProxyArchive Archive(Writer, false);
    Image->Serialize(Archive);
    Versions = Archive.GetCustomVersions();
    return !Archive.IsError();
}

bool LoadImage(UOdysseyTiledImage* Image, const TArray<uint8>& Bytes, const FCustomVersionContainer& Versions)
{
    FMemoryReader Reader(Bytes, true);
    FObjectAndNameAsStringProxyArchive Archive(Reader, false);
    Archive.SetCustomVersions(Versions);
    Image->Serialize(Archive);
    return !Archive.IsError();
}
}

using namespace Odyssey::TiledImageTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImagePersistenceTest, "Odyssey.Imaging.TiledImage.ReadbackAndPersistence", TestFlags)
bool FOdysseyTiledImagePersistenceTest::RunTest(const FString& Parameters)
{
    const EOdysseyTiledImageFormat Formats[] = { EOdysseyTiledImageFormat::RGBA8, EOdysseyTiledImageFormat::RGBA16F, EOdysseyTiledImageFormat::RGBA32F };
    for (EOdysseyTiledImageFormat Format : Formats)
    {
        // A single 32-pixel RGBA8 tile has a padded D3D12 readback row.
        const int32 Size = Format == EOdysseyTiledImageFormat::RGBA8 ? 32 : 128;
        TStrongObjectPtr<UTexture2D> Source = MakeSource(Size, Size, 23);
        TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
        Image->Initialize(Size, Format);
        Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, Size, Size), FIntPoint(-Size, -Size));
        // Deliberately wait before Tick has had a chance to start the readback.
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        Manager.WaitUntilAllTilesAreCached();

        TArray<uint8> Bytes;
        FCustomVersionContainer Versions;
        TestTrue(TEXT("Save image"), SaveImage(Image.Get(), Bytes, Versions));
        TStrongObjectPtr<UOdysseyTiledImage> Loaded(NewObject<UOdysseyTiledImage>());
        TestTrue(TEXT("Load image"), LoadImage(Loaded.Get(), Bytes, Versions));
        TestEqual(TEXT("Pixel format survives serialization"), Loaded->GetFormat(), Format);
        const FUInt32Property* TileSizeProperty = FindFProperty<FUInt32Property>(UOdysseyTiledImage::StaticClass(), TEXT("TileSize"));
        TestNotNull(TEXT("Tile size is serialized by Unreal"), TileSizeProperty);
        if (TileSizeProperty)
        {
            TestEqual(TEXT("Tile size survives serialization"), TileSizeProperty->GetPropertyValue_InContainer(Loaded.Get()), uint32(Size));
        }
        FOdysseyTileManager::Get().WaitUntilAllTilesAreCached();
        FOdysseyTileManager::Get().EvictAllTiles();
        TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(Size, Size);
        Loaded->Render(Target.Get(), FIntRect(-Size, -Size, 0, 0), FIntPoint::ZeroValue);
        CheckPixels(*this, Target.Get(), 0, 0, 23);
    }

    TStrongObjectPtr<UTexture2D> EmptySource = MakeSource(32, 32, 0, true);
    TStrongObjectPtr<UOdysseyTiledImage> EmptyImage(NewObject<UOdysseyTiledImage>());
    EmptyImage->Initialize(32, EOdysseyTiledImageFormat::RGBA8);
    EmptyImage->CopyFromTexture(EmptySource.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue);
    FOdysseyTileManager::Get().WaitUntilAllTilesAreCached();
    TArray<uint8> Bytes;
    FCustomVersionContainer Versions;
    TestTrue(TEXT("Empty tiles do not cause a save error"), SaveImage(EmptyImage.Get(), Bytes, Versions));
    TStrongObjectPtr<UOdysseyTiledImage> LoadedEmpty(NewObject<UOdysseyTiledImage>());
    TestTrue(TEXT("Load empty image"), LoadImage(LoadedEmpty.Get(), Bytes, Versions));
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(32, 32);
    LoadedEmpty->Render(Target.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue);
    CheckPixels(*this, Target.Get(), 0, 0, 0, true);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageEmptyTileTest, "Odyssey.Imaging.TiledImage.EmptyTileDetection", TestFlags)
/**
 * A tile whose alpha is 0 everywhere is dropped whatever its colors; a single opaque pixel keeps a tile.
 * The opaque pixels sit at positions scanned by different threads of the empty-tile shader.
 */
bool FOdysseyTiledImageEmptyTileTest::RunTest(const FString& Parameters)
{
    constexpr int32 TileSize = 32;
    const FIntPoint OpaquePixels[] = { FIntPoint(0, 0), FIntPoint(13, 29), FIntPoint(31, 31) };
    for (const FIntPoint& OpaquePixel : OpaquePixels)
    {
        // Two tiles: the left one transparent with colors, the right one transparent but for one opaque pixel.
        TStrongObjectPtr<UTexture2D> Source(UTexture2D::CreateTransient(TileSize * 2, TileSize, PF_R8G8B8A8));
        Source->SRGB = false;
        FByteBulkData& BulkData = Source->GetPlatformData()->Mips[0].BulkData;
        void* LockedData = BulkData.Lock(LOCK_READ_WRITE);
        uint8* Bytes = static_cast<uint8*>(LockedData);
        for (int32 PixelY = 0; PixelY < TileSize; ++PixelY)
        {
            for (int32 PixelX = 0; PixelX < TileSize * 2; ++PixelX)
            {
                const int32 Offset = (PixelY * TileSize * 2 + PixelX) * 4;
                Bytes[Offset] = 200;
                Bytes[Offset + 1] = 100;
                Bytes[Offset + 2] = 50;
                Bytes[Offset + 3] = 0;
            }
        }
        Bytes[(OpaquePixel.Y * TileSize * 2 + TileSize + OpaquePixel.X) * 4 + 3] = 255;
        BulkData.Unlock();
        Source->UpdateResource();
        FlushRenderingCommands();

        TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
        Image->Initialize(TileSize, EOdysseyTiledImageFormat::RGBA8);
        Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, TileSize * 2, TileSize), FIntPoint::ZeroValue);
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        Manager.WaitUntilAllTilesAreCached();

        // A dropped tile renders transparent; the kept one renders its opaque pixel.
        TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(TileSize * 2, TileSize);
        Image->Render(Target.Get(), FIntRect(0, 0, TileSize * 2, TileSize), FIntPoint::ZeroValue);
        FlushRenderingCommands();
        TArray<FColor> Pixels;
        FReadSurfaceDataFlags Flags(RCM_UNorm);
        Flags.SetLinearToGamma(false);
        FTextureRenderTargetResource* TargetResource = Target->GameThread_GetRenderTargetResource();
        const bool bRead = TargetResource->ReadPixels(Pixels, Flags);
        if (!TestTrue(TEXT("Read rendered pixels"), bRead))
        {
            return false;
        }
        const FColor Opaque = Pixels[OpaquePixel.Y * TileSize * 2 + TileSize + OpaquePixel.X];
        TestEqual(TEXT("The opaque pixel keeps its tile"), Opaque.A, uint8(255));
        const FColor Dropped = Pixels[OpaquePixel.Y * TileSize * 2 + OpaquePixel.X];
        TestEqual(TEXT("The transparent tile is dropped, its colors with it"), Dropped, FColor::Transparent);

        TArray<uint8> Saved;
        FCustomVersionContainer Versions;
        const bool bSaved = SaveImage(Image.Get(), Saved, Versions);
        TestTrue(TEXT("Save the image"), bSaved);
        TStrongObjectPtr<UOdysseyTiledImage> Loaded(NewObject<UOdysseyTiledImage>());
        const bool bLoaded = LoadImage(Loaded.Get(), Saved, Versions);
        TestTrue(TEXT("Load the image"), bLoaded);
        const FIntRect TileBounds = Loaded->GetTileBounds();
        TestEqual(TEXT("Only the tile with an opaque pixel is kept"), TileBounds, FIntRect(TileSize, 0, TileSize * 2, TileSize));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageSaveStartsReadBacksTest, "Odyssey.Imaging.TiledImage.SaveStartsPendingReadBacks", TestFlags)
/**
 * A save right after a copy starts the readbacks itself, through the facade, while they are still pending; each readback
 * runs once: the empty tile frees its slot once, and the content tile survives the save.
 */
bool FOdysseyTiledImageSaveStartsReadBacksTest::RunTest(const FString& Parameters)
{
    constexpr int32 TileSize = 32;
    constexpr uint8 Seed = 89;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    Manager.WaitUntilAllTilesAreCached();
    const int64 LiveSlotsBefore = FOdysseyTileManagerTestAccess::NumLiveSlots();

    // Two tiles: the left one fully transparent, the right one with content.
    TStrongObjectPtr<UTexture2D> Source(UTexture2D::CreateTransient(TileSize * 2, TileSize, PF_R8G8B8A8));
    Source->SRGB = false;
    FByteBulkData& BulkData = Source->GetPlatformData()->Mips[0].BulkData;
    void* LockedData = BulkData.Lock(LOCK_READ_WRITE);
    uint8* Bytes = static_cast<uint8*>(LockedData);
    for (int32 PixelY = 0; PixelY < TileSize; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < TileSize * 2; ++PixelX)
        {
            FColor Pixel = FColor::Transparent;
            if (PixelX >= TileSize)
            {
                Pixel = GetPixel(PixelX, PixelY, Seed);
            }
            const int32 Offset = (PixelY * TileSize * 2 + PixelX) * 4;
            Bytes[Offset] = Pixel.R;
            Bytes[Offset + 1] = Pixel.G;
            Bytes[Offset + 2] = Pixel.B;
            Bytes[Offset + 3] = Pixel.A;
        }
    }
    BulkData.Unlock();
    Source->UpdateResource();
    FlushRenderingCommands();

    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
    Image->Initialize(TileSize, EOdysseyTiledImageFormat::RGBA8);
    Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, TileSize * 2, TileSize), FIntPoint::ZeroValue);

    // No Tick nor wait: the save finds both readbacks pending and starts them.
    TArray<uint8> Saved;
    FCustomVersionContainer Versions;
    const bool bSaved = SaveImage(Image.Get(), Saved, Versions);
    TestTrue(TEXT("Save the image"), bSaved);

    FOdysseyTileManagerTestAccess::PollReadBacks();
    Manager.WaitUntilAllTilesAreCached();
    const int64 NumPendingReadBacks = FOdysseyTileManagerTestAccess::NumPendingReadBacks();
    TestEqual(TEXT("No readback is left pending"), NumPendingReadBacks, int64(0));
    const int64 LiveSlotsAfter = FOdysseyTileManagerTestAccess::NumLiveSlots();
    TestEqual(TEXT("The empty tile frees its slot exactly once"), LiveSlotsAfter, LiveSlotsBefore + 1);

    TStrongObjectPtr<UOdysseyTiledImage> Loaded(NewObject<UOdysseyTiledImage>());
    const bool bLoaded = LoadImage(Loaded.Get(), Saved, Versions);
    TestTrue(TEXT("Load the image"), bLoaded);
    const FIntRect TileBounds = Loaded->GetTileBounds();
    TestEqual(TEXT("Only the content tile is kept"), TileBounds, FIntRect(TileSize, 0, TileSize * 2, TileSize));

    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(TileSize, TileSize);
    Loaded->Render(Target.Get(), FIntRect(TileSize, 0, TileSize * 2, TileSize), FIntPoint::ZeroValue);
    CheckPixels(*this, Target.Get(), TileSize, 0, Seed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageClippingTest, "Odyssey.Imaging.TiledImage.Clipping", TestFlags)
bool FOdysseyTiledImageClippingTest::RunTest(const FString& Parameters)
{
    TStrongObjectPtr<UTexture2D> Source = MakeSource(96, 80, 41);
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
    Image->Initialize(32, EOdysseyTiledImageFormat::RGBA8);
    Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, 96, 80), FIntPoint::ZeroValue);
    FOdysseyTileManager::Get().WaitUntilAllTilesAreCached();
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(48, 40);
    Image->Render(Target.Get(), FIntRect(3, 5, 96, 80), FIntPoint(-16, -11));
    CheckPixels(*this, Target.Get(), 19, 16, 41);
    Image->Render(Target.Get(), FIntRect(0, 0, 96, 80), FIntPoint(100, 100));
    CheckPixels(*this, Target.Get(), 19, 16, 41);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageBandTest, "Odyssey.Imaging.TiledImage.RenderBandOfTiles", TestFlags)
/**
 * A render function built for the whole image draws into a destination holding a band of it only, as raster layers do
 * for the sampled area of a view. Tiles above, below or beside the band are clipped to a zero height or width: they must
 * be skipped, not copied, which the RHI rejects as out of the destination bounds.
 *
 * The targets keep the pixel format of the RGBA8 tiles: drawing a tile is then a texture copy, the path that failed.
 */
bool FOdysseyTiledImageBandTest::RunTest(const FString& Parameters)
{
    TStrongObjectPtr<UTexture2D> Source = MakeSource(96, 80, 23);
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
    Image->Initialize(32, EOdysseyTiledImageFormat::RGBA8);
    Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, 96, 80), FIntPoint::ZeroValue);
    FOdysseyTileManager::Get().WaitUntilAllTilesAreCached();

    UOdysseyTiledImage::FRenderFunction DrawTiles = Image->BuildRenderFunction(FIntRect(0, 0, 96, 80));
    if (!TestTrue(TEXT("Build the render function of the whole image"), bool(DrawTiles)))
    {
        return false;
    }
    // Rows at the top and in the middle, with tiles below and above them; columns at the left and in the middle, with tiles beside them.
    const FIntRect Bands[] = { FIntRect(0, 0, 96, 20), FIntRect(0, 50, 96, 70), FIntRect(0, 0, 20, 80), FIntRect(50, 0, 70, 80) };
    for (const FIntRect& Band : Bands)
    {
        TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(Band.Width(), Band.Height());
        ENQUEUE_RENDER_COMMAND(OdysseyTiledImageBandTest)(
            [Target = Target.Get(), DrawTiles, Band](FRHICommandListImmediate& RHICmdList)
            {
                FRDGBuilder GraphBuilder(RHICmdList);
                FRDGTextureRef Destination = GraphBuilder.RegisterExternalTexture(
                    CreateRenderTarget(Target->GetRenderTargetResource()->GetRenderTargetTexture(), TEXT("Odyssey.TiledImageTests.Band")));
                DrawTiles(GraphBuilder, Destination, FIntPoint::ZeroValue - Band.Min);
                GraphBuilder.Execute();
            });
        CheckPixels(*this, Target.Get(), Band.Min.X, Band.Min.Y, 23);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageValidationTest, "Odyssey.Imaging.TiledImage.Validation", TestFlags)
bool FOdysseyTiledImageValidationTest::RunTest(const FString& Parameters)
{
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
    Image->Initialize(32, EOdysseyTiledImageFormat::RGBA16F);
    AddExpectedMessage(TEXT("Invalid tiled image size or format"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 4);
    Image->Initialize(0, EOdysseyTiledImageFormat::RGBA8);
    Image->Initialize(-1, EOdysseyTiledImageFormat::RGBA8);
    Image->Initialize(MAX_int32, EOdysseyTiledImageFormat::RGBA8);
    Image->Initialize(32, static_cast<EOdysseyTiledImageFormat>(255));
    TestEqual(TEXT("Invalid initialization preserves valid format"), Image->GetFormat(), EOdysseyTiledImageFormat::RGBA16F);
    TestTrue(TEXT("Zero tile size is rejected by the tile helper"), Odyssey::TileUtils::GetTileCoordsInRect(0, FIntRect(0, 0, 64, 64)).IsEmpty());
    TStrongObjectPtr<UTexture2D> Source = MakeSource(32, 32, 73);
    TestTrue(TEXT("Manager rejects invalid tile size"), FOdysseyTileManager::Get().CreateOrUpdateTiles(Source.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue, 0, PF_R8G8B8A8).IsEmpty());
    Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue);
    FOdysseyTileManager::Get().WaitUntilAllTilesAreCached();
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(32, 32);
    Image->Render(Target.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue);
    CheckPixels(*this, Target.Get(), 0, 0, 73);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileStatsTest, "Odyssey.Imaging.TiledImage.LRUStatistics", TestFlags)
bool FOdysseyTileStatsTest::RunTest(const FString& Parameters)
{
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    Manager.WaitUntilAllTilesAreCached();
    Manager.EvictAllTiles();
    const int64 BaselineUncompressed = Manager.GetStats().GetNumTilesUncompressed();
    const int64 BaselineCompressed = Manager.GetStats().GetNumTilesCompressed();
    FSharedBuffer Raw = FUniqueBuffer::Alloc(32 * 32 * 4).MoveToShared();
    FMemory::Memset(const_cast<void*>(Raw.GetData()), 117, Raw.GetSize());
    const FCompressedBuffer Compressed = FCompressedBuffer::Compress(Raw);
    const FOdysseyTileId Tile = Manager.CreateTile(FIoHashBuilder::HashBuffer(Raw.GetView()), Compressed);
    for (uint8 Seed : { uint8(89), uint8(91) })
    {
        FCompressedBuffer Reloaded;
        TestTrue(TEXT("Retrieve compressed-only tile"), Manager.GetTileCompressedBuffer(Tile, Reloaded));
        TStrongObjectPtr<UTexture2D> Source = MakeSource(32, 32, Seed);
        TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
        Image->Initialize(32, EOdysseyTiledImageFormat::RGBA8);
        Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue);
        Manager.WaitUntilAllTilesAreCached();
        Manager.EvictAllTiles();
        TestEqual(TEXT("Uncompressed count returns to baseline"), Manager.GetStats().GetNumTilesUncompressed(), BaselineUncompressed);
        TestEqual(TEXT("Compressed count returns to baseline"), Manager.GetStats().GetNumTilesCompressed(), BaselineCompressed);
    }
    return true;
}

// Checks the MB-to-byte conversion and cap of the tile manager budget getters.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileManagerSettingsBudgetBytesTest, "Odyssey.Imaging.TiledImage.BudgetBytes", TestFlags)
bool FOdysseyTileManagerSettingsBudgetBytesTest::RunTest(const FString& Parameters)
{
    // Only the settings getters are called: the tile manager is not evicted, so its state is left alone.
    UOdysseyTileManagerSettings* Settings = GetMutableDefault<UOdysseyTileManagerSettings>();
    const uint64 PreviousUncompressed = Settings->MaxUncompressedSize;
    const uint64 PreviousCompressed = Settings->MaxCompressedSize;
    const uint64 PreviousGPU = Settings->MaxGPUSize;
    ON_SCOPE_EXIT
    {
        Settings->MaxUncompressedSize = PreviousUncompressed;
        Settings->MaxCompressedSize = PreviousCompressed;
        Settings->MaxGPUSize = PreviousGPU;
    };

    Settings->MaxUncompressedSize = 512;
    Settings->MaxCompressedSize = 1;
    Settings->MaxGPUSize = 0;
    const uint64 SmallUncompressedBytes = Settings->GetMaxUncompressedBytes();
    const uint64 SmallCompressedBytes = Settings->GetMaxCompressedBytes();
    const uint64 SmallGPUBytes = Settings->GetMaxGPUBytes();
    TestEqual(TEXT("512 MB uncompressed"), SmallUncompressedBytes, uint64(512000000ull));
    TestEqual(TEXT("1 MB compressed"), SmallCompressedBytes, uint64(1000000ull));
    TestEqual(TEXT("0 MB on the GPU"), SmallGPUBytes, uint64(0));

    const uint64 SaturatedBytes = uint64(MAX_int64 / 1000000) * 1000000;
    const uint64 FirstWrappingMegabytes = MAX_uint64 / 1000000 + 1;
    for (const uint64 HugeMegabytes : { MAX_uint64, FirstWrappingMegabytes })
    {
        Settings->MaxUncompressedSize = HugeMegabytes;
        Settings->MaxCompressedSize = HugeMegabytes;
        Settings->MaxGPUSize = HugeMegabytes;
        const uint64 HugeUncompressedBytes = Settings->GetMaxUncompressedBytes();
        const uint64 HugeCompressedBytes = Settings->GetMaxCompressedBytes();
        const uint64 HugeGPUBytes = Settings->GetMaxGPUBytes();
        TestEqual(TEXT("Huge uncompressed budget saturates"), HugeUncompressedBytes, SaturatedBytes);
        TestEqual(TEXT("Huge compressed budget saturates"), HugeCompressedBytes, SaturatedBytes);
        TestEqual(TEXT("Huge GPU budget saturates"), HugeGPUBytes, SaturatedBytes);
    }

    // The same MB count converts to the same bytes on the CPU and the GPU.
    const uint64 SharedMegabytes = MAX_int64 / 1000000 - 7;
    Settings->MaxUncompressedSize = SharedMegabytes;
    Settings->MaxCompressedSize = SharedMegabytes;
    Settings->MaxGPUSize = SharedMegabytes;
    const uint64 SharedUncompressedBytes = Settings->GetMaxUncompressedBytes();
    const uint64 SharedCompressedBytes = Settings->GetMaxCompressedBytes();
    const uint64 SharedGPUBytes = Settings->GetMaxGPUBytes();
    TestEqual(TEXT("Uncompressed and GPU budgets agree"), SharedUncompressedBytes, SharedGPUBytes);
    TestEqual(TEXT("Compressed and GPU budgets agree"), SharedCompressedBytes, SharedGPUBytes);
    TestEqual(TEXT("Unsaturated budget is exact"), SharedGPUBytes, SharedMegabytes * 1000000);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileWaitDoesNotEvictTest, "Odyssey.Imaging.TiledImage.WaitDoesNotEvict", TestFlags)
/**
 * WaitUntilAllTilesAreCached() leaves the tiles over the uncompressed budget; EvictTiles() then applies the budget, and the
 * evicted tiles still render from their cached data. No Tick runs inside the test, so nothing else evicts.
 */
bool FOdysseyTileWaitDoesNotEvictTest::RunTest(const FString& Parameters)
{
    constexpr int32 Size = 1024;
    constexpr int32 TileSize = 128;
    constexpr uint8 Seed = 97;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    Manager.WaitUntilAllTilesAreCached();
    Manager.EvictAllTiles();

    UOdysseyTileManagerSettings* Settings = GetMutableDefault<UOdysseyTileManagerSettings>();
    const uint64 PreviousUncompressed = Settings->MaxUncompressedSize;
    ON_SCOPE_EXIT
    {
        Settings->MaxUncompressedSize = PreviousUncompressed;
        Manager.EvictAllTiles();
        Manager.EvictTiles();
    };
    Settings->MaxUncompressedSize = 1;
    const int64 BudgetBytes = int64(Settings->GetMaxUncompressedBytes());

    // About 4 MB of uncompressed RGBA8 tiles, four times the budget.
    const TStrongObjectPtr<UTexture2D> Source = MakeSource(Size, Size, Seed);
    UOdysseyTiledImage* const NewImage = NewObject<UOdysseyTiledImage>();
    const TStrongObjectPtr<UOdysseyTiledImage> Image(NewImage);
    Image->Initialize(TileSize, EOdysseyTiledImageFormat::RGBA8);
    Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, Size, Size), FIntPoint::ZeroValue);

    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    Manager.WaitUntilAllTilesAreCached();
    const int64 WaitedUncompressed = Stats.GetSizeUncompressed();
    TestTrue(TEXT("The wait leaves the tiles over the uncompressed budget"), WaitedUncompressed > BudgetBytes);

    Manager.EvictTiles();
    const int64 EvictedUncompressed = Stats.GetSizeUncompressed();
    TestTrue(TEXT("EvictTiles applies the uncompressed budget"), EvictedUncompressed <= BudgetBytes);

    const TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(Size, Size);
    Image->Render(Target.Get(), FIntRect(0, 0, Size, Size), FIntPoint::ZeroValue);
    CheckPixels(*this, Target.Get(), 0, 0, Seed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileCacheFailureTest, "Odyssey.Imaging.TiledImage.CacheFailures", TestFlags)
bool FOdysseyTileCacheFailureTest::RunTest(const FString& Parameters)
{
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    Manager.WaitUntilAllTilesAreCached();
    TStrongObjectPtr<UTexture2D> Source = MakeSource(32, 32, 151);
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
    Image->Initialize(32, EOdysseyTiledImageFormat::RGBA8);
    Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue);
    Manager.WaitUntilAllTilesAreCached();
    Manager.EvictAllTiles();

    IFileManager& Files = IFileManager::Get();
    const FString CachePath = Manager.GetCacheOnDiskPath();
    const FString BackupPath = CachePath + TEXT(".test-backup");
    if (!TestTrue(TEXT("Temporarily hide this session's cache"), Files.Move(*BackupPath, *CachePath)))
    {
        return false;
    }
    ON_SCOPE_EXIT
    {
        FPlatformFileManager::Get().GetPlatformFile().SetReadOnly(*CachePath, false);
        if (Files.FileExists(*BackupPath))
        {
            Files.Move(*CachePath, *BackupPath, true, true);
        }
    };
    TArray<uint8> Bytes;
    FCustomVersionContainer Versions;
    AddExpectedError(TEXT("Cannot save tiled image"), EAutomationExpectedErrorFlags::Contains, 1);
    AddExpectedMessage(TEXT("to read a tile buffer"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);
    AddExpectedMessage(TEXT("from the disk cache"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);
    TestFalse(TEXT("A missing cached tile fails the save instead of dropping pixels"), SaveImage(Image.Get(), Bytes, Versions));
    TestTrue(TEXT("Restore cache"), Files.Move(*CachePath, *BackupPath));
    Bytes.Reset();
    TestTrue(TEXT("Save recovers after restoring the cache"), SaveImage(Image.Get(), Bytes, Versions));

    if (!TestTrue(TEXT("Make cache read-only"), FPlatformFileManager::Get().GetPlatformFile().SetReadOnly(*CachePath, true)))
    {
        return false;
    }
    AddExpectedMessage(TEXT("Failed to cache tile"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
    FSharedBuffer Raw = FUniqueBuffer::Alloc(32 * 32 * 4).MoveToShared();
    FMemory::Memset(const_cast<void*>(Raw.GetData()), 173, Raw.GetSize());
    const FOdysseyTileId Tile = Manager.CreateTile(FIoHashBuilder::HashBuffer(Raw.GetView()), FCompressedBuffer::Compress(Raw));
    Manager.WaitUntilAllTilesAreCached();
    TestTrue(TEXT("Restore cache write access"), FPlatformFileManager::Get().GetPlatformFile().SetReadOnly(*CachePath, false));
    Manager.EvictAllTiles();
    FCompressedBuffer Retained;
    TestTrue(TEXT("A failed disk write keeps the tile resident"), Manager.GetTileCompressedBuffer(Tile, Retained));
    TestTrue(TEXT("Retained tile preserves its bytes"), Retained.Decompress().GetView().EqualBytes(Raw.GetView()));

    FUniqueBuffer NextUniqueRaw = FUniqueBuffer::Alloc(32 * 32 * 4);
    FMemory::Memset(NextUniqueRaw.GetData(), 174, NextUniqueRaw.GetSize());
    const FSharedBuffer NextRaw = NextUniqueRaw.MoveToShared();
    const FMemoryView NextRawView = NextRaw.GetView();
    const FIoHash NextHash = FIoHashBuilder::HashBuffer(NextRawView);
    const FCompressedBuffer NextCompressed = FCompressedBuffer::Compress(NextRaw);
    const FOdysseyTileId NextTile = Manager.CreateTile(NextHash, NextCompressed);
    Manager.WaitUntilAllTilesAreCached();
    FOdysseyTileManagerStats& Stats = Manager.GetStats();
    const int64 NumTilesCompressedBefore = Stats.GetNumTilesCompressed();
    Manager.EvictAllTiles();
    const int64 NumTilesCompressedAfter = Stats.GetNumTilesCompressed();
    TestTrue(TEXT("A tile cached once write access returns can be evicted"), NumTilesCompressedAfter < NumTilesCompressedBefore);
    FCompressedBuffer Reloaded;
    const bool bReloaded = Manager.GetTileCompressedBuffer(NextTile, Reloaded);
    TestTrue(TEXT("The tile cached after the failure reloads from disk"), bReloaded);
    const FSharedBuffer ReloadedRaw = Reloaded.Decompress();
    const FMemoryView ReloadedView = ReloadedRaw.GetView();
    TestTrue(TEXT("Reloaded tile preserves its bytes"), ReloadedView.EqualBytes(NextRawView));
    return true;
}

// A data whose disk write failed releases its uncompressed buffer, keeps its compressed one and leaves the compressed list.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileFailedDiskWriteTest, "Odyssey.Imaging.TiledImage.FailedDiskWriteEviction", TestFlags)
bool FOdysseyTileFailedDiskWriteTest::RunTest(const FString& Parameters)
{
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    Manager.WaitUntilAllTilesAreCached();
    Manager.EvictAllTiles();
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    const int64 BaselineUncompressed = Stats.GetNumTilesUncompressed();
    const int64 BaselineCompressed = Stats.GetNumTilesCompressed();

    const FString CachePath = Manager.GetCacheOnDiskPath();
    FPlatformFileManager& PlatformFileManager = FPlatformFileManager::Get();
    IPlatformFile& PlatformFile = PlatformFileManager.GetPlatformFile();
    if (!TestTrue(TEXT("Make cache read-only"), PlatformFile.SetReadOnly(*CachePath, true)))
    {
        return false;
    }
    ON_SCOPE_EXIT
    {
        PlatformFile.SetReadOnly(*CachePath, false);
    };
    AddExpectedMessage(TEXT("Failed to cache tile"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);

    constexpr int32 TileSize = 32;
    constexpr uint8 Seed = 229;
    const TStrongObjectPtr<UTexture2D> Source = MakeSource(TileSize, TileSize, Seed);
    const TArray<FOdysseyTileManager::FCreatedTile> Tiles = Manager.CreateOrUpdateTiles(
        Source.Get(), FIntRect(0, 0, TileSize, TileSize), FIntPoint::ZeroValue, TileSize, PF_R8G8B8A8);
    if (!TestEqual(TEXT("One tile created"), Tiles.Num(), 1))
    {
        return false;
    }
    const FOdysseyTileId Id = Tiles[0].Id;
    Manager.WaitUntilAllTilesAreCached();
    TestEqual(TEXT("The new tile holds an uncompressed buffer"), Stats.GetNumTilesUncompressed(), BaselineUncompressed + 1);
    TestTrue(TEXT("The new tile is in the uncompressed list"), FOdysseyTileManagerTestAccess::IsInUncompressedResidency(Id));
    Manager.EvictAllTiles();

    TestEqual(TEXT("The uncompressed buffer of a failed write is evicted"), Stats.GetNumTilesUncompressed(), BaselineUncompressed);
    TestEqual(TEXT("The compressed buffer of a failed write is kept"), Stats.GetNumTilesCompressed(), BaselineCompressed + 1);
    TestFalse(TEXT("A failed write leaves the compressed list"), FOdysseyTileManagerTestAccess::IsInCompressedResidency(Id));
    TestFalse(TEXT("An evicted uncompressed buffer leaves the uncompressed list"), FOdysseyTileManagerTestAccess::IsInUncompressedResidency(Id));

    TArray<uint8> Expected;
    Expected.Reserve(TileSize * TileSize * 4);
    for (int32 Row = 0; Row < TileSize; ++Row)
    {
        for (int32 Column = 0; Column < TileSize; ++Column)
        {
            const FColor Pixel = GetPixel(Column, Row, Seed);
            Expected.Add(Pixel.R);
            Expected.Add(Pixel.G);
            Expected.Add(Pixel.B);
            Expected.Add(Pixel.A);
        }
    }
    FCompressedBuffer Retained;
    TestTrue(TEXT("A failed write keeps the compressed buffer"), Manager.GetTileCompressedBuffer(Id, Retained));
    const FSharedBuffer RetainedRaw = Retained.Decompress();
    const FMemoryView RetainedView = RetainedRaw.GetView();
    const FMemoryView ExpectedView = MakeMemoryView(Expected);
    TestTrue(TEXT("The retained buffer holds the source pixels"), RetainedView.EqualBytes(ExpectedView));
    TestFalse(TEXT("A touch does not link a failed write again"), FOdysseyTileManagerTestAccess::IsInCompressedResidency(Id));

    TestTrue(TEXT("Restore cache write access"), PlatformFile.SetReadOnly(*CachePath, false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileCacheSessionTest, "Odyssey.Imaging.TiledImage.SessionIsolation", TestFlags)
bool FOdysseyTileCacheSessionTest::RunTest(const FString& Parameters)
{
    const FString CachePath = FOdysseyTileManager::GetCacheOnDiskPath();
    const bool bCachePathIsEmpty = CachePath.IsEmpty();
    TestFalse(TEXT("The module started the session"), bCachePathIsEmpty);
    const FString SessionDirectory = FPaths::GetPath(CachePath);
    const FString SharedDirectory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Temp"), TEXT("OdysseyTileManager"));
    TestTrue(TEXT("Cache is in a session subdirectory"), FPaths::IsSamePath(FPaths::GetPath(SessionDirectory), SharedDirectory));
    TestTrue(TEXT("Session name includes process id"), FPaths::GetCleanFilename(SessionDirectory).Contains(FString::Printf(TEXT("-%u-"), FPlatformProcess::GetCurrentProcessId())));
    TestEqual(TEXT("Cache path remains stable"), FOdysseyTileManager::GetCacheOnDiskPath(), CachePath);
    FString SentinelPath;
    if (FParse::Value(FCommandLine::Get(), TEXT("OdysseyOtherSessionSentinel="), SentinelPath))
    {
        TestTrue(TEXT("Other session survived initialization"), IFileManager::Get().FileExists(*SentinelPath));
    }
    AddInfo(FString::Printf(TEXT("Session cache: %s"), *CachePath));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImagePendingTest, "Odyssey.Imaging.TiledImage.PendingReadbackDoesNotBlock", TestFlags)
bool FOdysseyTiledImagePendingTest::RunTest(const FString& Parameters)
{
    TStrongObjectPtr<UTexture2D> Source = MakeSource(32, 32, 211);
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    FEvent* Gate = FPlatformProcess::GetSynchEventFromPool(true);
    ON_SCOPE_EXIT
    {
        Gate->Trigger();
        FlushRenderingCommands();
        Manager.WaitUntilAllTilesAreCached();
        FPlatformProcess::ReturnSynchEventToPool(Gate);
    };
    ENQUEUE_RENDER_COMMAND(OdysseyTileTest_HoldProducer)([Gate](FRHICommandListImmediate&)
    {
        Gate->Wait(2000); // Bound a regression's stall rather than hanging the automation process.
    });

    const TArray<FOdysseyTileManager::FCreatedTile> Tiles = Manager.CreateOrUpdateTiles(
        Source.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue, 32, PF_R8G8B8A8);
    if (!TestEqual(TEXT("One tile created"), Tiles.Num(), 1))
    {
        return false;
    }
    const double Start = FPlatformTime::Seconds();
    TArray<TSharedFuture<TSharedPtr<FOdysseyTileManager::FTileTextureHandle>>> First = Manager.GetTileTextures({Tiles[0].Id}, 32, PF_R8G8B8A8);
    TArray<TSharedFuture<TSharedPtr<FOdysseyTileManager::FTileTextureHandle>>> Second = Manager.GetTileTextures({Tiles[0].Id}, 32, PF_R8G8B8A8);
    FOdysseyTileManagerTestAccess::Poll(Manager, Tiles[0].Id);
    TestTrue(TEXT("Texture requests and readback polling return before the producer"), FPlatformTime::Seconds() - Start < 1.0);
    TestFalse(TEXT("First request is pending"), First[0].IsReady());
    TestFalse(TEXT("Second request is independently pending"), Second[0].IsReady());
    Gate->Trigger();
    FlushRenderingCommands();
    TestTrue(TEXT("First texture becomes available"), First[0].IsReady() && First[0].Get().IsValid());
    TestTrue(TEXT("Second texture becomes available"), Second[0].IsReady() && Second[0].Get().IsValid());
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
    Image->Initialize(32, EOdysseyTiledImageFormat::RGBA8);
    Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue);
    Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, 16, 16), FIntPoint::ZeroValue);
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(32, 32);
    Image->Render(Target.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue);
    CheckPixels(*this, Target.Get(), 0, 0, 211);
    return true;
}

namespace Odyssey::TiledImageTests
{
using FGPUHandle = TSharedPtr<FOdysseyTileManager::FTileTextureHandle>;

struct FGPUCacheTestScope
{
    uint64 PreviousBudget = GetMutableDefault<UOdysseyTileManagerSettings>()->MaxGPUSize;
    FGPUCacheTestScope()
    {
        FlushRenderingCommands();
        GetMutableDefault<UOdysseyTileManagerSettings>()->MaxGPUSize = 4;
        FOdysseyTileManager::Get().EvictAllTiles();
        FOdysseyTileManager::Get().EvictTiles();
    }
    ~FGPUCacheTestScope()
    {
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        Manager.WaitUntilAllTilesAreCached();
        FlushRenderingCommands();
        GetMutableDefault<UOdysseyTileManagerSettings>()->MaxGPUSize = PreviousBudget;
        FOdysseyTileManager::Get().EvictAllTiles();
        FOdysseyTileManager::Get().EvictTiles();
    }
};

FGPUHandle GetHandle(FOdysseyTileId Id, uint32 Size = 32, EPixelFormat Format = PF_R8G8B8A8)
{
    TArray<TSharedFuture<FGPUHandle>> Handles = FOdysseyTileManager::Get().GetTileTextures({Id}, Size, Format);
    FlushRenderingCommands();
    return Handles[0].Get();
}

void DrawHandle(UTextureRenderTarget2D* Target, FGPUHandle Handle)
{
    FTextureRenderTargetResource* Resource = Target->GameThread_GetRenderTargetResource();
    ENQUEUE_RENDER_COMMAND(OdysseyGPUCacheTest_Draw)([Resource, Handle](FRHICommandListImmediate& RHICmdList)
    {
        FRDGBuilder GraphBuilder(RHICmdList);
        FRDGTextureRef Source = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Handle->GetTextureRHI(), TEXT("OdysseyGPUCacheTestSource")));
        FRDGTextureRef Destination = Resource->GetRenderTargetTexture(GraphBuilder);
        const FIntRect Rect = Handle->GetRectInTexture();
        AddDrawTexturePass(GraphBuilder, FScreenPassViewInfo(), Source, Destination,
            Rect.Min, Rect.Size(), FIntPoint::ZeroValue, Rect.Size());
        GraphBuilder.Execute();
    });
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheReuseTest, "Odyssey.Imaging.GPUCache.ReuseAfterReadback", TestFlags)
bool FOdysseyGPUCacheReuseTest::RunTest(const FString& Parameters)
{
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    TStrongObjectPtr<UTexture2D> Source = MakeSource(96, 64, 47);
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
    Image->Initialize(32, EOdysseyTiledImageFormat::RGBA8);
    Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, 96, 64), FIntPoint::ZeroValue);
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    TestEqual(TEXT("Six tiles remain cached after readback"), Manager.GetStats().GetNumTilesOnGPU(), int64(6));
    TestEqual(TEXT("The six tiles share one cached atlas"), FOdysseyTileManagerTestAccess::AtlasCount(), 1);
    TestTrue(TEXT("GPU accounting includes at least all atlas texels"), Manager.GetStats().GetSizeOnGPU() >= 96 * 64 * 4);
    FOdysseyTileManagerTestAccess::EvictCPU();
    const uint64 Before = FOdysseyTileManagerTestAccess::UploadCount();
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(96, 64);
    for (int32 RenderIndex = 0; RenderIndex < 3; ++RenderIndex)
    {
        Image->Render(Target.Get(), FIntRect(0, 0, 96, 64), FIntPoint::ZeroValue);
        CheckPixels(*this, Target.Get(), 0, 0, 47);
    }
    TestEqual(TEXT("Repeated renders do not upload CPU pixels"), FOdysseyTileManagerTestAccess::UploadCount(), Before);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCachePendingTest, "Odyssey.Imaging.GPUCache.SharedUploadsAndFormats", TestFlags)
bool FOdysseyGPUCachePendingTest::RunTest(const FString& Parameters)
{
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    FSharedBuffer Raw = FUniqueBuffer::Alloc(32 * 32 * 4).MoveToShared();
    FMemory::Memset(const_cast<void*>(Raw.GetData()), 63, Raw.GetSize());
    FOdysseyTileId Id = Manager.CreateTile(FIoHashBuilder::HashBuffer(Raw.GetView()), FCompressedBuffer::Compress(Raw));
    FOdysseyTileId OtherId = Manager.CreateTile(FIoHashBuilder::HashBuffer(Raw.GetView()), FCompressedBuffer::Compress(Raw));
    TestTrue(TEXT("Identical content still has distinct tile IDs"), Id != OtherId);
    Manager.WaitUntilAllTilesAreCached();
    FEvent* Gate = FPlatformProcess::GetSynchEventFromPool(true);
    ON_SCOPE_EXIT
    {
        Gate->Trigger();
        FlushRenderingCommands();
        FPlatformProcess::ReturnSynchEventToPool(Gate);
    };
    ENQUEUE_RENDER_COMMAND(OdysseyGPUCacheTest_HoldUpload)([Gate](FRHICommandListImmediate&) { Gate->Wait(2000); });
    const uint64 Before = FOdysseyTileManagerTestAccess::UploadCount();
    TArray<TSharedFuture<FGPUHandle>> First = Manager.GetTileTextures({Id, OtherId}, 32, PF_R8G8B8A8);
    TArray<TSharedFuture<FGPUHandle>> Second = Manager.GetTileTextures({OtherId}, 32, PF_R8G8B8A8);
    TestFalse(TEXT("Cold upload stays asynchronous"), First[0].IsReady());
    Gate->Trigger();
    FlushRenderingCommands();
    TestEqual(TEXT("Concurrent requests upload the tile once"), FOdysseyTileManagerTestAccess::UploadCount(), Before + 1);
    TestTrue(TEXT("Different IDs with identical content share the uploaded handle"), First[0].Get() == First[1].Get() && First[0].Get() == Second[0].Get());
    const int64 FirstAtlasBytes = Manager.GetStats().GetSizeOnGPU();
    TestEqual(TEXT("A repeated tile is accounted once"), Manager.GetStats().GetNumTilesOnGPU(), int64(1));
    FGPUHandle OtherFormat = GetHandle(Id, 32, PF_B8G8R8A8);
    FGPUHandle OtherSize = GetHandle(Id, 16, PF_A32B32G32R32F);
    TestTrue(TEXT("Different formats do not alias"), OtherFormat != First[0].Get());
    TestEqual(TEXT("Requested pixel format is preserved"), OtherFormat->GetTextureRHI()->GetFormat(), PF_B8G8R8A8);
    TestEqual(TEXT("Requested tile size is preserved"), OtherSize->GetRectInTexture().Size(), FIntPoint(16, 16));
    TestTrue(TEXT("Each atlas allocation is charged"), Manager.GetStats().GetSizeOnGPU() >= FirstAtlasBytes * 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheMismatchedTileBytesTest, "Odyssey.Imaging.GPUCache.MismatchedTileBytes", TestFlags)
bool FOdysseyGPUCacheMismatchedTileBytesTest::RunTest(const FString& Parameters)
{
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    FUniqueBuffer UniqueRaw = FUniqueBuffer::Alloc(32 * 32 * 4);
    FMemory::Memset(UniqueRaw.GetData(), 63, UniqueRaw.GetSize());
    const FSharedBuffer Raw = UniqueRaw.MoveToShared();
    const FMemoryView RawView = Raw.GetView();
    const FIoHash RawHash = FIoHashBuilder::HashBuffer(RawView);
    const FCompressedBuffer Compressed = FCompressedBuffer::Compress(Raw);
    const FOdysseyTileId Id = Manager.CreateTile(RawHash, Compressed);
    Manager.WaitUntilAllTilesAreCached();
    AddExpectedError(TEXT("do not hold the"), EAutomationExpectedErrorFlags::Contains, 2);
    const uint64 Before = FOdysseyTileManagerTestAccess::UploadCount();
    const FGPUHandle TooShort = GetHandle(Id, 64, PF_R8G8B8A8);
    const FGPUHandle TooLong = GetHandle(Id, 16, PF_R8G8B8A8);
    TestFalse(TEXT("A buffer shorter than the requested tile is not uploaded"), TooShort.IsValid());
    TestFalse(TEXT("A buffer longer than the requested tile is not uploaded"), TooLong.IsValid());
    TestEqual(TEXT("Mismatched requests upload nothing"), FOdysseyTileManagerTestAccess::UploadCount(), Before);
    TestFalse(TEXT("A too large geometry is not cached"), FOdysseyTileManagerTestAccess::IsCached(Id, 64, PF_R8G8B8A8));
    TestFalse(TEXT("A too small geometry is not cached"), FOdysseyTileManagerTestAccess::IsCached(Id, 16, PF_R8G8B8A8));
    const FGPUHandle Matching = GetHandle(Id, 32, PF_R8G8B8A8);
    TestTrue(TEXT("A matching geometry is uploaded"), Matching.IsValid());
    TestEqual(TEXT("A matching geometry uploads once"), FOdysseyTileManagerTestAccess::UploadCount(), Before + 1);
    if (Matching.IsValid())
    {
        TestEqual(TEXT("A matching geometry keeps its tile size"), Matching->GetRectInTexture().Size(), FIntPoint(32, 32));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheMismatchedCreationTextureTest, "Odyssey.Imaging.GPUCache.MismatchedCreationTexture", TestFlags)
/** A tile still in its creation texture is returned only at the size and format it was drawn at, pending or ready. */
bool FOdysseyGPUCacheMismatchedCreationTextureTest::RunTest(const FString& Parameters)
{
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    const TStrongObjectPtr<UTexture2D> Source = MakeSource(32, 32, 83);
    FEvent* Gate = FPlatformProcess::GetSynchEventFromPool(true);
    ON_SCOPE_EXIT
    {
        Gate->Trigger();
        FlushRenderingCommands();
        FPlatformProcess::ReturnSynchEventToPool(Gate);
    };
    ENQUEUE_RENDER_COMMAND(OdysseyGPUCacheTest_HoldProducer)([Gate](FRHICommandListImmediate&) -> void
    {
        Gate->Wait(2000); // Bound a regression's stall rather than hanging the automation process.
    });

    const int64 PendingReadBacksBefore = FOdysseyTileManagerTestAccess::NumPendingReadBacks();
    const TArray<FOdysseyTileManager::FCreatedTile> Tiles = Manager.CreateOrUpdateTiles(
        Source.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue, 32, PF_R8G8B8A8);
    if (!TestEqual(TEXT("One tile created"), Tiles.Num(), 1))
    {
        return false;
    }

    const FOdysseyTileId Id = Tiles[0].Id;
    AddExpectedError(TEXT("a tile is drawn in a texture of another size or format"), EAutomationExpectedErrorFlags::Contains, 2);
    AddExpectedError(TEXT("tiles are drawn in textures of another size or format"), EAutomationExpectedErrorFlags::Contains, 2);
    const uint64 Before = FOdysseyTileManagerTestAccess::UploadCount();

    const TArray<TSharedFuture<FGPUHandle>> PendingOtherSize = Manager.GetTileTextures({Id}, 16, PF_R8G8B8A8);
    const TArray<TSharedFuture<FGPUHandle>> PendingOtherFormat = Manager.GetTileTextures({Id}, 32, PF_B8G8R8A8);
    const TArray<TSharedFuture<FGPUHandle>> PendingMatching = Manager.GetTileTextures({Id}, 32, PF_R8G8B8A8);
    TestFalse(TEXT("The creation texture is still pending"), PendingMatching[0].IsReady());
    Gate->Trigger();
    FlushRenderingCommands();
    const bool bOtherSizeReady = PendingOtherSize[0].IsReady();
    TestTrue(TEXT("A pending creation texture of another size is ready"), bOtherSizeReady);
    if (bOtherSizeReady)
    {
        const FGPUHandle OtherSizeHandle = PendingOtherSize[0].Get();
        TestFalse(TEXT("A pending creation texture of another size gives a null handle"), OtherSizeHandle.IsValid());
    }

    const bool bOtherFormatReady = PendingOtherFormat[0].IsReady();
    TestTrue(TEXT("A pending creation texture of another format is ready"), bOtherFormatReady);
    if (bOtherFormatReady)
    {
        const FGPUHandle OtherFormatHandle = PendingOtherFormat[0].Get();
        TestFalse(TEXT("A pending creation texture of another format gives a null handle"), OtherFormatHandle.IsValid());
    }

    if (!TestTrue(TEXT("A pending creation texture of the same geometry is ready"), PendingMatching[0].IsReady()))
    {
        return false;
    }
    const FGPUHandle CreationHandle = PendingMatching[0].Get();
    if (!TestTrue(TEXT("A pending creation texture of the same geometry is returned"), CreationHandle.IsValid()))
    {
        return false;
    }
    const FIntRect CreationRect = CreationHandle->GetRectInTexture();
    const FIntPoint CreationSize = CreationRect.Size();
    TestEqual(TEXT("The creation texture keeps its tile size"), CreationSize, FIntPoint(32, 32));

    // The creation texture is ready, but no Tick polled the readback yet.
    TestEqual(TEXT("The readback has not started"), FOdysseyTileManagerTestAccess::NumPendingReadBacks(), PendingReadBacksBefore + 1);
    const FGPUHandle ReadyOtherSize = GetHandle(Id, 16, PF_R8G8B8A8);
    const FGPUHandle ReadyOtherFormat = GetHandle(Id, 32, PF_B8G8R8A8);
    const FGPUHandle ReadyMatching = GetHandle(Id, 32, PF_R8G8B8A8);
    TestFalse(TEXT("A ready creation texture of another size gives a null handle"), ReadyOtherSize.IsValid());
    TestFalse(TEXT("A ready creation texture of another format gives a null handle"), ReadyOtherFormat.IsValid());
    TestTrue(TEXT("A ready creation texture of the same geometry is returned"), ReadyMatching == CreationHandle);
    TestEqual(TEXT("Creation textures upload nothing"), FOdysseyTileManagerTestAccess::UploadCount(), Before);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileCreateFromPixelsDedupTest, "Odyssey.Imaging.TiledImage.CreateTilesFromPixelsDeduplicates", TestFlags)
/** Identical tiles from CreateTilesFromPixels, within one call and across calls, share one tile data and one GPU upload. */
bool FOdysseyTileCreateFromPixelsDedupTest::RunTest(const FString& Parameters)
{
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();

    // Two 32x32 tiles of identical opaque bytes, seeded per run so that no other test created the same content.
    constexpr int32 TileSize = 32;
    constexpr int32 AreaWidth = TileSize * 2;
    const FGuid Seed = FGuid::NewGuid();
    const uint32 SeedValue = GetTypeHash(Seed);
    TArray<uint8> Pixels;
    Pixels.SetNumZeroed(AreaWidth * TileSize * 4);
    for (int32 PixelY = 0; PixelY < TileSize; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < TileSize; ++PixelX)
        {
            const uint32 PixelIndex = uint32(PixelY * TileSize + PixelX);
            for (int32 TileX = 0; TileX < 2; ++TileX)
            {
                uint8* Pixel = &Pixels[((PixelY * AreaWidth) + TileX * TileSize + PixelX) * 4];
                Pixel[0] = uint8(SeedValue + PixelIndex);
                Pixel[1] = uint8((SeedValue >> 8) + PixelIndex * 3);
                Pixel[2] = uint8((SeedValue >> 16) + PixelIndex * 7);
                Pixel[3] = 255;
            }
        }
    }
    const FMemoryView PixelsView = MakeMemoryView(Pixels);
    const FIntPoint AreaSize(AreaWidth, TileSize);

    const int64 DataBefore = FOdysseyTileManagerTestAccess::UniqueTileDataCount();
    const TArray<FOdysseyTileManager::FCreatedTile> First = Manager.CreateTilesFromPixels(FIntPoint::ZeroValue, AreaSize, PixelsView, TileSize, PF_R8G8B8A8);
    const int32 NumFirstTiles = First.Num();
    if (!TestEqual(TEXT("The area creates two tiles"), NumFirstTiles, 2))
    {
        return false;
    }
    const bool bFirstValid = First[0].Id.IsValid();
    const bool bSecondValid = First[1].Id.IsValid();
    TestTrue(TEXT("Both tiles are valid"), bFirstValid && bSecondValid);
    TestTrue(TEXT("Identical tiles still have distinct ids"), First[0].Id != First[1].Id);
    const int64 DataAfterFirst = FOdysseyTileManagerTestAccess::UniqueTileDataCount();
    TestEqual(TEXT("Identical tiles of one call share one data"), DataAfterFirst, DataBefore + 1);

    const TArray<FOdysseyTileManager::FCreatedTile> Second = Manager.CreateTilesFromPixels(FIntPoint::ZeroValue, AreaSize, PixelsView, TileSize, PF_R8G8B8A8);
    const int32 NumSecondTiles = Second.Num();
    if (!TestEqual(TEXT("The second call creates two tiles"), NumSecondTiles, 2))
    {
        return false;
    }
    const int64 DataAfterSecond = FOdysseyTileManagerTestAccess::UniqueTileDataCount();
    TestEqual(TEXT("A second call with the same pixels adds no data"), DataAfterSecond, DataAfterFirst);

    const uint64 UploadsBefore = FOdysseyTileManagerTestAccess::UploadCount();
    const TArray<FOdysseyTileId> Ids = {First[0].Id, First[1].Id, Second[0].Id, Second[1].Id};
    const TArray<TSharedFuture<FGPUHandle>> Handles = Manager.GetTileTextures(Ids, TileSize, PF_R8G8B8A8);
    FlushRenderingCommands();
    const uint64 UploadsAfter = FOdysseyTileManagerTestAccess::UploadCount();
    TestEqual(TEXT("The four tiles upload their shared data once"), UploadsAfter, UploadsBefore + 1);
    const FGPUHandle FirstHandle = Handles[0].Get();
    TestTrue(TEXT("The shared data is uploaded"), FirstHandle.IsValid());
    for (int32 HandleIndex = 1; HandleIndex < Handles.Num(); ++HandleIndex)
    {
        const FGPUHandle Handle = Handles[HandleIndex].Get();
        TestTrue(TEXT("The four tiles share one handle"), Handle == FirstHandle);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheIdenticalCopiesTest, "Odyssey.Imaging.GPUCache.IdenticalCopies", TestFlags)
bool FOdysseyGPUCacheIdenticalCopiesTest::RunTest(const FString& Parameters)
{
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    TStrongObjectPtr<UTexture2D> Source = MakeSource(96, 64, 61);
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
    Image->Initialize(32, EOdysseyTiledImageFormat::RGBA8);
    const FIntRect Rect(0, 0, 96, 64);
    Image->CopyFromTexture(Source.Get(), Rect, FIntPoint::ZeroValue);
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    const int64 InitialBytes = Manager.GetStats().GetSizeOnGPU();
    const uint64 InitialUploads = FOdysseyTileManagerTestAccess::UploadCount();
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(96, 64);
    for (int32 CopyIndex = 0; CopyIndex < 4; ++CopyIndex)
    {
        Image->CopyFromTexture(Source.Get(), Rect, FIntPoint::ZeroValue);
        Manager.WaitUntilAllTilesAreCached();
        FlushRenderingCommands();
        TestEqual(TEXT("Identical copies retain six unique GPU tiles"), Manager.GetStats().GetNumTilesOnGPU(), int64(6));
        TestEqual(TEXT("Identical copies do not grow GPU memory"), Manager.GetStats().GetSizeOnGPU(), InitialBytes);
        TestEqual(TEXT("Duplicate atlases are released"), FOdysseyTileManagerTestAccess::AtlasCount(), 1);
        Image->Render(Target.Get(), Rect, FIntPoint::ZeroValue);
        CheckPixels(*this, Target.Get(), 0, 0, 61);
    }

    TStrongObjectPtr<UOdysseyTiledImage> OtherImage(NewObject<UOdysseyTiledImage>());
    OtherImage->Initialize(32, EOdysseyTiledImageFormat::RGBA8);
    OtherImage->CopyFromTexture(Source.Get(), Rect, FIntPoint::ZeroValue);
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    TestEqual(TEXT("Identical images share GPU memory"), Manager.GetStats().GetSizeOnGPU(), InitialBytes);

    TStrongObjectPtr<UTexture2D> Changed = MakeSource(32, 32, 63);
    Image->CopyFromTexture(Changed.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue);
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    TestEqual(TEXT("Changed content keeps its own GPU entry"), Manager.GetStats().GetNumTilesOnGPU(), int64(7));
    OtherImage->Render(Target.Get(), Rect, FIntPoint::ZeroValue);
    CheckPixels(*this, Target.Get(), 0, 0, 61);
    TStrongObjectPtr<UTextureRenderTarget2D> ChangedTarget = MakeTarget(32, 32);
    Image->Render(ChangedTarget.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue);
    CheckPixels(*this, ChangedTarget.Get(), 0, 0, 63);
    TestEqual(TEXT("Shared contents do not require CPU uploads"), FOdysseyTileManagerTestAccess::UploadCount(), InitialUploads);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCachePendingCopiesTest, "Odyssey.Imaging.GPUCache.PendingIdenticalCopies", TestFlags)
bool FOdysseyGPUCachePendingCopiesTest::RunTest(const FString& Parameters)
{
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    TStrongObjectPtr<UTexture2D> Source = MakeSource(64, 32, 67);
    TArray<FOdysseyTileId> FirstTileIds;
    TArray<TSharedFuture<FGPUHandle>> Pinned;
    for (int32 CopyIndex = 0; CopyIndex < 8; ++CopyIndex)
    {
        const TArray<FOdysseyTileManager::FCreatedTile> Created = Manager.CreateOrUpdateTiles(
            Source.Get(), FIntRect(0, 0, 64, 32), FIntPoint::ZeroValue, 32, PF_R8G8B8A8);
        FirstTileIds.Add(Created[0].Id);
        if (CopyIndex == 1)
        {
            Pinned = Manager.GetTileTextures({Created[0].Id}, 32, PF_R8G8B8A8);
        }
    }
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    TestEqual(TEXT("Pending copies resolve to two unique tiles"), Manager.GetStats().GetNumTilesOnGPU(), int64(2));
    TestEqual(TEXT("Only one atlas remains cached after all readbacks"), FOdysseyTileManagerTestAccess::AtlasCount(), 1);
    const FGPUHandle SharedHandle = GetHandle(FirstTileIds[0]);
    for (FOdysseyTileId Id : FirstTileIds)
    {
        TestTrue(TEXT("All versions reuse the same content handle"), GetHandle(Id) == SharedHandle);
    }
    const FGPUHandle OldHandle = Pinned[0].Get();
    TestTrue(TEXT("A duplicate atlas can remain pinned outside the cache"), OldHandle->GetTextureRHI() != SharedHandle->GetTextureRHI());
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(32, 32);
    DrawHandle(Target.Get(), OldHandle);
    CheckPixels(*this, Target.Get(), 0, 0, 67);

    // The first tile is already cached; the second has different pixels in the same new atlas.
    TStrongObjectPtr<UTexture2D> OtherSource = MakeSource(32, 32, 69);
    TStrongObjectPtr<UTextureRenderTarget2D> MixedSource = MakeTarget(64, 32);
    ENQUEUE_RENDER_COMMAND(OdysseyGPUCacheTest_MixedSource)(
        [MixedResource = MixedSource->GameThread_GetRenderTargetResource(), SourceTexture = Source->GetResource()->TextureRHI,
            OtherTexture = OtherSource->GetResource()->TextureRHI](FRHICommandListImmediate& RHICmdList)
        {
            FRDGBuilder GraphBuilder(RHICmdList);
            FRDGTextureRef Destination = MixedResource->GetRenderTargetTexture(GraphBuilder);
            FRDGTextureRef First = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(SourceTexture, TEXT("OdysseyGPUCacheMixedFirst")));
            FRDGTextureRef Second = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(OtherTexture, TEXT("OdysseyGPUCacheMixedSecond")));
            AddDrawTexturePass(GraphBuilder, FScreenPassViewInfo(), First, Destination,
                FIntPoint::ZeroValue, FIntPoint(32, 32), FIntPoint::ZeroValue, FIntPoint(32, 32));
            AddDrawTexturePass(GraphBuilder, FScreenPassViewInfo(), Second, Destination,
                FIntPoint::ZeroValue, FIntPoint(32, 32), FIntPoint(32, 0), FIntPoint(32, 32));
            GraphBuilder.Execute();
        });
    const TArray<FOdysseyTileManager::FCreatedTile> Mixed = Manager.CreateOrUpdateTiles(
        MixedSource.Get(), FIntRect(0, 0, 64, 32), FIntPoint::ZeroValue, 32, PF_R8G8B8A8);
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    TestEqual(TEXT("New content is compacted into the shared atlas"), FOdysseyTileManagerTestAccess::AtlasCount(), 1);
    TestEqual(TEXT("Mixed atlas deduplicates only identical pixels"), Manager.GetStats().GetNumTilesOnGPU(), int64(3));
    TestTrue(TEXT("Different IDs still share their relocated content"), GetHandle(Mixed[0].Id) == GetHandle(FirstTileIds[0]));
    DrawHandle(Target.Get(), SharedHandle);
    CheckPixels(*this, Target.Get(), 0, 0, 67);
    DrawHandle(Target.Get(), GetHandle(Mixed[1].Id));
    CheckPixels(*this, Target.Get(), 0, 0, 69);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheSmallUpdatesTest, "Odyssey.Imaging.GPUCache.SmallUpdatesMemoryAccounting", TestFlags)
bool FOdysseyGPUCacheSmallUpdatesTest::RunTest(const FString& Parameters)
{
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    constexpr int64 TileBytes = 64 * 64 * 4;
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
    Image->Initialize(64, EOdysseyTiledImageFormat::RGBA8);
    TStrongObjectPtr<UTextureRenderTarget2D> FloatSource(NewObject<UTextureRenderTarget2D>());
    FloatSource->InitCustomFormat(256, 64, PF_FloatRGBA, true);
    FloatSource->UpdateResourceImmediate(true);
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(64, 64);

    auto UpdateFloatSource = [&FloatSource](UTexture2D* Source)
    {
        ENQUEUE_RENDER_COMMAND(OdysseyGPUCacheTest_FloatSource)(
            [SourceTexture = Source->GetResource()->TextureRHI,
                DestinationResource = FloatSource->GameThread_GetRenderTargetResource()](FRHICommandListImmediate& RHICmdList)
            {
                FRDGBuilder GraphBuilder(RHICmdList);
                FRDGTextureRef SourceTextureRDG = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(SourceTexture, TEXT("OdysseyGPUCacheFloatSource")));
                FRDGTextureRef Destination = DestinationResource->GetRenderTargetTexture(GraphBuilder);
                AddDrawTexturePass(GraphBuilder, FScreenPassViewInfo(), SourceTextureRDG, Destination,
                    FIntPoint::ZeroValue, SourceTextureRDG->Desc.Extent, FIntPoint::ZeroValue, SourceTextureRDG->Desc.Extent);
                GraphBuilder.Execute();
            });
    };

    int64 SeparateAtlasBytes = 0;
    for (uint8 UpdateIndex = 0; UpdateIndex < 4; ++UpdateIndex)
    {
        const uint8 Seed = 197 + UpdateIndex;
        TStrongObjectPtr<UTexture2D> Source = MakeSource(64, 64, Seed);
        UpdateFloatSource(Source.Get());
        const int64 BeforeCPU = Manager.GetStats().GetSizeUncompressed();
        const int64 BeforeGPU = Manager.GetStats().GetSizeOnGPU();
        Image->CopyFromTexture(FloatSource.Get(), FIntRect(0, 0, 64, 64), FIntPoint::ZeroValue);
        Manager.WaitUntilAllTilesAreCached();
        TestTrue(TEXT("Explicit synchronization completes GPU cache compaction"), FOdysseyTileManagerTestAccess::IsCompacted());
        const int64 AddedCPU = Manager.GetStats().GetSizeUncompressed() - BeforeCPU;
        const int64 AddedGPU = Manager.GetStats().GetSizeOnGPU() - BeforeGPU;
        SeparateAtlasBytes += AddedGPU;
        TestEqual(TEXT("A new RGBA8 tile stores four bytes per pixel after conversion"), AddedCPU, TileBytes);
        TestTrue(TEXT("GPU accounting includes all retained pixels"), Manager.GetStats().GetSizeOnGPU() >= TileBytes * (UpdateIndex + 1));
        Image->Render(Target.Get(), FIntRect(0, 0, 64, 64), FIntPoint::ZeroValue);
        CheckPixels(*this, Target.Get(), 0, 0, Seed);
        AddInfo(FString::Printf(TEXT("64x64 RGBA16F -> RGBA8 update: CPU +%lld bytes; GPU cache +%lld bytes"), AddedCPU, AddedGPU));
    }
    TestEqual(TEXT("Each modified version keeps one distinct GPU tile"), Manager.GetStats().GetNumTilesOnGPU(), int64(4));

    TStrongObjectPtr<UTexture2D> GroupedSource = MakeSource(256, 64, 207);
    UpdateFloatSource(GroupedSource.Get());
    const int64 BeforeGrouped = Manager.GetStats().GetSizeOnGPU();
    Image->CopyFromTexture(FloatSource.Get(), FIntRect(0, 0, 256, 64), FIntPoint::ZeroValue);
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    const int64 GroupedAtlasBytes = Manager.GetStats().GetSizeOnGPU() - BeforeGrouped;
    TestEqual(TEXT("Four newly modified tiles retain four distinct entries"), Manager.GetStats().GetNumTilesOnGPU(), int64(8));
    TestTrue(TEXT("All versions fit in one shared atlas"), FOdysseyTileManagerTestAccess::AtlasCount() == 1);
    TestTrue(TEXT("Packed allocation contains all eight tiles"), Manager.GetStats().GetSizeOnGPU() >= TileBytes * 8);
    TStrongObjectPtr<UTextureRenderTarget2D> GroupedTarget = MakeTarget(256, 64);
    Image->Render(GroupedTarget.Get(), FIntRect(0, 0, 256, 64), FIntPoint::ZeroValue);
    CheckPixels(*this, GroupedTarget.Get(), 0, 0, 207);
    AddInfo(FString::Printf(TEXT("Four 64x64 RGBA8 tiles: separate atlas allocations = %lld bytes; grouped atlas = %lld bytes"), SeparateAtlasBytes, GroupedAtlasBytes));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheCompactionTest, "Odyssey.Imaging.GPUCache.PackingAndSparseAtlasReclamation", TestFlags)
bool FOdysseyGPUCacheCompactionTest::RunTest(const FString& Parameters)
{
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    GetMutableDefault<UOdysseyTileManagerSettings>()->MaxGPUSize = 16;
    Manager.EvictTiles();
    FlushRenderingCommands();
    constexpr int32 NumTiles = 717;
    constexpr int32 TileSize = 64;
    constexpr int64 TileBytes = TileSize * TileSize * 4;
    TArray<FOdysseyTileId> Ids;
    for (int32 Start = 0; Start < NumTiles; Start += 17)
    {
        TArray<FOdysseyTileId> Batch;
        for (int32 Index = Start; Index < FMath::Min(Start + 17, NumTiles); ++Index)
        {
            FSharedBuffer Raw = FUniqueBuffer::Alloc(TileBytes).MoveToShared();
            uint8* Data = static_cast<uint8*>(const_cast<void*>(Raw.GetData()));
            for (int32 Pixel = 0; Pixel < TileSize * TileSize; ++Pixel)
            {
                Data[Pixel * 4] = uint8(Index & 255);
                Data[Pixel * 4 + 1] = uint8(Index >> 8);
                Data[Pixel * 4 + 2] = 173;
                Data[Pixel * 4 + 3] = 255;
            }
            const FOdysseyTileId Id = Manager.CreateTile(FIoHashBuilder::HashBuffer(Raw.GetView()), FCompressedBuffer::Compress(Raw));
            Ids.Add(Id);
            Batch.Add(Id);
        }
        // Distinct calls model successive small updates; no image-wide upload is needed for sharing.
        TArray<TSharedFuture<FGPUHandle>> Uploaded = Manager.GetTileTextures(Batch, TileSize, PF_R8G8B8A8);
        FlushRenderingCommands();
        for (const auto& Future : Uploaded)
        {
            TestTrue(TEXT("Packed upload resolves a valid handle"), Future.Get().IsValid());
        }
    }
    const int64 PackedBytes = Manager.GetStats().GetSizeOnGPU();
    TestEqual(TEXT("All 717 unique tiles remain cached"), Manager.GetStats().GetNumTilesOnGPU(), int64(NumTiles));
    TestEqual(TEXT("717 updates occupy three compact atlases"), FOdysseyTileManagerTestAccess::AtlasCount(), 3);
    TestTrue(TEXT("Packing overhead stays below ten percent of useful pixel bytes"), PackedBytes <= NumTiles * TileBytes * 11 / 10);
    AddInfo(FString::Printf(TEXT("717 RGBA8 64x64 tiles: useful pixels = %lld bytes; packed GPU cache = %lld bytes"), NumTiles * TileBytes, PackedBytes));

    // Keep a hot tile from each page. Shrinking must move them, rather than pin all three pages.
    const FGPUHandle OldA = GetHandle(Ids[0], TileSize);
    const FGPUHandle OldB = GetHandle(Ids[256], TileSize);
    const FGPUHandle OldC = GetHandle(Ids[512], TileSize);
    FOdysseyTileManagerTestAccess::Budget(32 * TileBytes);
    TestEqual(TEXT("Eviction is per tile across all source pages"), Manager.GetStats().GetNumTilesOnGPU(), int64(32));
    TestEqual(TEXT("Sparse pages are replaced by one smaller atlas"), FOdysseyTileManagerTestAccess::AtlasCount(), 1);
    TestTrue(TEXT("Actual retained allocation respects the reduced budget"), Manager.GetStats().GetSizeOnGPU() <= 32 * TileBytes);
    TestTrue(TEXT("Hot tile from the first page survives"), FOdysseyTileManagerTestAccess::IsCached(Ids[0], TileSize));
    TestTrue(TEXT("Hot tile from the second page survives"), FOdysseyTileManagerTestAccess::IsCached(Ids[256], TileSize));
    TestTrue(TEXT("Hot tile from the third page survives"), FOdysseyTileManagerTestAccess::IsCached(Ids[512], TileSize));
    TestFalse(TEXT("Cold contents are evicted individually"), FOdysseyTileManagerTestAccess::IsCached(Ids[100], TileSize));
    const uint64 Before = FOdysseyTileManagerTestAccess::UploadCount();
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(TileSize, TileSize);
    auto CheckSolid = [this, &Target](const FGPUHandle& Handle, int32 Index)
    {
        DrawHandle(Target.Get(), Handle);
        FlushRenderingCommands();
        TArray<FColor> Pixels;
        FReadSurfaceDataFlags Flags(RCM_UNorm);
        Flags.SetLinearToGamma(false);
        if (TestTrue(TEXT("Read relocated tile pixels"), Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels, Flags)))
        {
            const FColor Expected(uint8(Index & 255), uint8(Index >> 8), 173, 255);
            for (const FColor& Pixel : Pixels)
            {
                if (Pixel != Expected)
                {
                    AddError(TEXT("Relocation changed tile pixels"));
                    break;
                }
            }
        }
    };
    CheckSolid(OldA, 0);
    CheckSolid(OldB, 256);
    CheckSolid(OldC, 512);
    CheckSolid(GetHandle(Ids[0], TileSize), 0);
    CheckSolid(GetHandle(Ids[256], TileSize), 256);
    CheckSolid(GetHandle(Ids[512], TileSize), 512);
    TestEqual(TEXT("Compaction never reuploads pixels from the CPU"), FOdysseyTileManagerTestAccess::UploadCount(), Before);
    FOdysseyTileManagerTestAccess::Budget(TileBytes);
    TestEqual(TEXT("One hot tile does not retain a large atlas"), Manager.GetStats().GetNumTilesOnGPU(), int64(1));
    TestTrue(TEXT("The final atlas is sized for one tile"), Manager.GetStats().GetSizeOnGPU() <= TileBytes);
    CheckSolid(GetHandle(Ids[512], TileSize), 512);
    CheckSolid(OldA, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheBudgetTest, "Odyssey.Imaging.GPUCache.BudgetLRUAndPinnedHandles", TestFlags)
bool FOdysseyGPUCacheBudgetTest::RunTest(const FString& Parameters)
{
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    TStrongObjectPtr<UTexture2D> A = MakeSource(32, 32, 51);
    TStrongObjectPtr<UTexture2D> B = MakeSource(32, 32, 53);
    TStrongObjectPtr<UTexture2D> C = MakeSource(32, 32, 55);
    const FOdysseyTileId IdA = Manager.CreateOrUpdateTiles(A.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue, 32, PF_R8G8B8A8)[0].Id;
    Manager.WaitUntilAllTilesAreCached();
    const FGPUHandle HandleA = GetHandle(IdA);
    const uint64 AtlasBytes = Manager.GetStats().GetSizeOnGPU();
    FOdysseyTileManagerTestAccess::Budget(AtlasBytes * 2);
    const FOdysseyTileId IdB = Manager.CreateOrUpdateTiles(B.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue, 32, PF_R8G8B8A8)[0].Id;
    Manager.WaitUntilAllTilesAreCached();
    const FGPUHandle HandleB = GetHandle(IdB);
    GetHandle(IdA); // A is now more recent than B.
    const FOdysseyTileId IdC = Manager.CreateOrUpdateTiles(C.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue, 32, PF_R8G8B8A8)[0].Id;
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    TestTrue(TEXT("Recently used atlas survives"), FOdysseyTileManagerTestAccess::IsCached(IdA));
    TestFalse(TEXT("Least recently used atlas is evicted"), FOdysseyTileManagerTestAccess::IsCached(IdB));
    TestTrue(TEXT("New atlas is cached"), FOdysseyTileManagerTestAccess::IsCached(IdC));
    TestTrue(TEXT("Cache respects its atlas budget"), uint64(Manager.GetStats().GetSizeOnGPU()) <= AtlasBytes * 2);
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(32, 32);
    DrawHandle(Target.Get(), HandleB);
    CheckPixels(*this, Target.Get(), 0, 0, 53);
    const uint64 Before = FOdysseyTileManagerTestAccess::UploadCount();
    const FGPUHandle ReloadedB = GetHandle(IdB);
    TestEqual(TEXT("An evicted tile is uploaded again"), FOdysseyTileManagerTestAccess::UploadCount(), Before + 1);
    TestTrue(TEXT("Reload uses a new atlas while the old handle is pinned"), ReloadedB->GetTextureRHI() != HandleB->GetTextureRHI());
    DrawHandle(Target.Get(), ReloadedB);
    CheckPixels(*this, Target.Get(), 0, 0, 53);

    UOdysseyTileManagerSettings* Settings = GetMutableDefault<UOdysseyTileManagerSettings>();
    Settings->MaxGPUSize = 0;
    FPropertyChangedEvent Change(FindFProperty<FProperty>(Settings->GetClass(), TEXT("MaxGPUSize")));
    Settings->PostEditChangeProperty(Change);
    TestEqual(TEXT("Disabling the cache immediately releases its entries"), Manager.GetStats().GetNumTilesOnGPU(), int64(0));
    TestEqual(TEXT("Disabling the cache clears the byte budget usage"), Manager.GetStats().GetSizeOnGPU(), int64(0));
    const uint64 DisabledBefore = FOdysseyTileManagerTestAccess::UploadCount();
    GetHandle(IdC);
    GetHandle(IdC);
    TestEqual(TEXT("Disabled cache does not retain uploads"), FOdysseyTileManagerTestAccess::UploadCount(), DisabledBefore + 2);
    DrawHandle(Target.Get(), HandleA);
    CheckPixels(*this, Target.Get(), 0, 0, 51);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheEmptyTest, "Odyssey.Imaging.GPUCache.EmptyTilesAndGenerations", TestFlags)
bool FOdysseyGPUCacheEmptyTest::RunTest(const FString& Parameters)
{
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    TStrongObjectPtr<UTexture2D> Empty = MakeSource(32, 32, 0, true);
    const FOdysseyTileId OldId = Manager.CreateOrUpdateTiles(Empty.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue, 32, PF_R8G8B8A8)[0].Id;
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    TestEqual(TEXT("Empty tile does not retain a GPU atlas"), Manager.GetStats().GetSizeOnGPU(), int64(0));
    TStrongObjectPtr<UTexture2D> Source = MakeSource(32, 32, 57);
    const FOdysseyTileId NewId = Manager.CreateOrUpdateTiles(Source.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue, 32, PF_R8G8B8A8)[0].Id;
    Manager.WaitUntilAllTilesAreCached();
    TestFalse(TEXT("Old empty identity cannot retrieve a reused tile"), GetHandle(OldId).IsValid());
    const FGPUHandle NewHandle = GetHandle(NewId);
    TestTrue(TEXT("New generation retrieves its own pixels"), NewHandle.IsValid());
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(32, 32);
    DrawHandle(Target.Get(), NewHandle);
    CheckPixels(*this, Target.Get(), 0, 0, 57);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageManyRectsTest, "Odyssey.Imaging.TiledImage.CopyManyRects", TestFlags)
/**
 * A copy of many areas writes each of them and keeps the other pixels; it reads the old pixels of the tiles it covers
 * partially only, and areas that share a tile are all written into it.
 */
bool FOdysseyTiledImageManyRectsTest::RunTest(const FString& Parameters)
{
    constexpr int32 TileSize = 32;
    constexpr int32 Width = 4 * TileSize;
    constexpr int32 Height = 3 * TileSize;
    constexpr uint8 OldSeed = 11;
    constexpr uint8 NewSeed = 77;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    const FIntRect Canvas(0, 0, Width, Height);
    const TStrongObjectPtr<UTexture2D> OldSource = MakeSource(Width, Height, OldSeed);
    const TStrongObjectPtr<UTexture2D> NewSource = MakeSource(Width, Height, NewSeed);
    const TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
    Image->Initialize(TileSize, EOdysseyTiledImageFormat::RGBA8);
    Image->CopyFromTexture(OldSource.Get(), Canvas, FIntPoint::ZeroValue);
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();

    // Whole tiles in a checkerboard, as a fragmented commit, and two areas in one tile.
    const FIntPoint WholeTiles[] = { FIntPoint(0, 0), FIntPoint(2, 0), FIntPoint(1, 1), FIntPoint(3, 1), FIntPoint(0, 2) };
    TArray<FIntRect> Rects;
    Rects.Reserve(UE_ARRAY_COUNT(WholeTiles) + 2);
    for (const FIntPoint& Tile : WholeTiles)
    {
        const FIntPoint Origin = Tile * TileSize;
        Rects.Add(FIntRect(Origin, Origin + FIntPoint(TileSize, TileSize)));
    }
    const FIntPoint SharedOrigin(2 * TileSize, 2 * TileSize);
    Rects.Add(FIntRect(SharedOrigin + FIntPoint(2, 3), SharedOrigin + FIntPoint(10, 9)));
    Rects.Add(FIntRect(SharedOrigin + FIntPoint(20, 20), SharedOrigin + FIntPoint(30, 28)));
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    const uint64 RequestsBefore = Stats.GetTileTextureRequestCount();
    Image->CopyFromTexture(NewSource.Get(), Rects, FIntPoint::ZeroValue);
    const uint64 RequestsAfter = Stats.GetTileTextureRequestCount();
    TestEqual(TEXT("Only the tile covered partially reads its old pixels"), RequestsAfter - RequestsBefore, uint64(1));
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();

    const TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(Width, Height);
    Image->Render(Target.Get(), Canvas, FIntPoint::ZeroValue);
    FlushRenderingCommands();
    TArray<FColor> Pixels;
    FReadSurfaceDataFlags Flags(RCM_UNorm);
    Flags.SetLinearToGamma(false);
    FTextureRenderTargetResource* const Resource = Target->GameThread_GetRenderTargetResource();
    const bool bRead = Resource->ReadPixels(Pixels, Flags);
    if (!TestTrue(TEXT("Read the rendered pixels"), bRead))
    {
        return false;
    }

    if (!TestEqual(TEXT("Rendered pixel count"), Pixels.Num(), Width * Height))
    {
        return false;
    }

    int32 NumWrong = 0;
    for (int32 PixelY = 0; PixelY < Height; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Width; ++PixelX)
        {
            const FIntPoint Pixel(PixelX, PixelY);
            const bool bCopied = Rects.ContainsByPredicate([Pixel](FIntRect Rect) -> bool
            {
                return Rect.Contains(Pixel);
            });
            uint8 Seed = OldSeed;
            if (bCopied)
            {
                Seed = NewSeed;
            }
            const FColor Expected = GetPixel(PixelX, PixelY, Seed);
            NumWrong += Pixels[PixelY * Width + PixelX] != Expected;
        }
    }
    TestEqual(TEXT("The copied areas hold the new pixels and the others the old ones"), NumWrong, 0);

    // Into an empty image, at negative tile coordinates, with an area clipped by the texture.
    const FIntPoint Offset(-50, -20);
    const FIntRect OffsetRects[] = { FIntRect(0, 0, 40, 30), FIntRect(120, 90, 200, 200) };
    const TStrongObjectPtr<UOdysseyTiledImage> OffsetImage(NewObject<UOdysseyTiledImage>());
    OffsetImage->Initialize(TileSize, EOdysseyTiledImageFormat::RGBA8);
    OffsetImage->CopyFromTexture(NewSource.Get(), OffsetRects, Offset);
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    const FIntRect Shown(-64, -32, 96, 96);
    const TStrongObjectPtr<UTextureRenderTarget2D> OffsetTarget = MakeTarget(Shown.Width(), Shown.Height());
    OffsetImage->Render(OffsetTarget.Get(), Shown, FIntPoint::ZeroValue);
    FlushRenderingCommands();
    TArray<FColor> OffsetPixels;
    FTextureRenderTargetResource* const OffsetResource = OffsetTarget->GameThread_GetRenderTargetResource();
    const bool bOffsetRead = OffsetResource->ReadPixels(OffsetPixels, Flags);
    if (!TestTrue(TEXT("Read the pixels at negative coordinates"), bOffsetRead))
    {
        return false;
    }

    if (!TestEqual(TEXT("Rendered pixel count at negative coordinates"), OffsetPixels.Num(), Shown.Area()))
    {
        return false;
    }

    const FIntRect SourceBounds(0, 0, Width, Height);
    int32 NumWrongOffset = 0;
    for (int32 PixelY = 0; PixelY < Shown.Height(); ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Shown.Width(); ++PixelX)
        {
            const FIntPoint SourcePixel = FIntPoint(PixelX, PixelY) + Shown.Min - Offset;
            const bool bCopied = SourceBounds.Contains(SourcePixel) && (OffsetRects[0].Contains(SourcePixel) || OffsetRects[1].Contains(SourcePixel));
            FColor Expected = FColor::Transparent;
            if (bCopied)
            {
                Expected = GetPixel(SourcePixel.X, SourcePixel.Y, NewSeed);
            }
            NumWrongOffset += OffsetPixels[PixelY * Shown.Width() + PixelX] != Expected;
        }
    }
    TestEqual(TEXT("An offset copy lands at its position, clipped by the texture, and leaves the rest empty"), NumWrongOffset, 0);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
