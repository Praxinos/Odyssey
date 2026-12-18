// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileManager.h"

#if WITH_DEV_AUTOMATION_TESTS

// These tests need a real RHI (GPU readbacks and render targets): they cannot run with -nullrhi.

#include "Compression/CompressedBuffer.h"
#include "Engine/Texture2D.h"
#include "IO/IoHash.h"
#include "Memory/MemoryView.h"
#include "Memory/SharedBuffer.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "UObject/StrongObjectPtr.h"

#include "Tests/OdysseyImagingTestUtils.h"
#include "TileManager/OdysseyTileManagerStats.h"

namespace Odyssey::ImagingAssetsTiledImageTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** Returns the bytes of an RGBA8 tile that no other test creates, so that the tile manager stores and writes a new data for them. */
FSharedBuffer CreateUniqueTileBytes(int32 TileSize)
{
    const FGuid UniqueId = FGuid::NewGuid();
    const uint32 SeedValue = GetTypeHash(UniqueId);
    FUniqueBuffer Raw = FUniqueBuffer::Alloc(uint64(TileSize) * uint64(TileSize) * 4);
    uint8* const Bytes = static_cast<uint8*>(Raw.GetData());
    for (uint64 Index = 0; Index < Raw.GetSize(); ++Index)
    {
        Bytes[Index] = uint8((SeedValue >> ((Index % 4) * 8)) + Index / 4);
    }
    return Raw.MoveToShared();
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileFailedDiskWriteTest, "Odyssey.Imaging.TileManager.FailedDiskWriteKeepsCompressedBuffer", Odyssey::ImagingAssetsTiledImageTests::TestFlags)
/**
 * A tile created from a texture, whose write to the disk cache failed, releases its uncompressed buffer at an eviction and
 * keeps its compressed buffer, the only copy of its pixels, also once this buffer was read.
 */
bool FOdysseyTileFailedDiskWriteTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingAssetsTiledImageTests;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    Manager.WaitUntilAllTilesAreCached();
    Manager.EvictAllTiles();
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    const int64 BaselineUncompressed = Stats.GetNumTilesUncompressed();
    const int64 BaselineCompressed = Stats.GetNumTilesCompressed();

    // The folder of the failing cache file, declared first: the file is put away before the folder is emptied.
    const Odyssey::ImagingTests::FTestAssetSandbox Sandbox;
    // Until the end of the test, the tile manager writes to a cache file that cannot be opened: the cache file of the
    // session is left untouched.
    const Odyssey::ImagingTests::FScopedFailingDiskCacheFile UnwritableCache(Odyssey::ImagingTests::EDiskCacheFailure::UnwritableFile, &Sandbox);
    // The failed write of the tile.
    AddExpectedMessage(TEXT("Failed to cache tile"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);

    constexpr int32 TileSize = 32;
    constexpr uint8 Seed = 229;
    const TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(TileSize, TileSize, Seed);
    const TArray<FOdysseyTileManager::FCreatedTile> Tiles = Manager.CreateOrUpdateTiles(
        Source.Get(), FIntRect(0, 0, TileSize, TileSize), FIntPoint::ZeroValue, TileSize, PF_R8G8B8A8);
    if (!TestEqual(TEXT("One tile created"), Tiles.Num(), 1))
    {
        return false;
    }
    const FOdysseyTileId Id = Tiles[0].Id;
    Manager.WaitUntilAllTilesAreCached();
    TestEqual(TEXT("The new tile holds an uncompressed buffer"), Stats.GetNumTilesUncompressed(), BaselineUncompressed + 1);
    Manager.EvictAllTiles();

    TestEqual(TEXT("The uncompressed buffer of a failed write is evicted"), Stats.GetNumTilesUncompressed(), BaselineUncompressed);
    TestEqual(TEXT("The compressed buffer of a failed write is kept"), Stats.GetNumTilesCompressed(), BaselineCompressed + 1);

    TArray<uint8> Expected;
    Expected.Reserve(TileSize * TileSize * 4);
    for (int32 Row = 0; Row < TileSize; ++Row)
    {
        for (int32 Column = 0; Column < TileSize; ++Column)
        {
            const FColor Pixel = Odyssey::ImagingTests::SourcePatternColor(Column, Row, Seed);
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

    // Reading the buffer touched the data: the buffer must survive another eviction.
    Manager.EvictAllTiles();
    const int64 NumCompressedOnceRead = Stats.GetNumTilesCompressed();
    TestEqual(TEXT("The compressed buffer of a failed write is kept once read"), NumCompressedOnceRead, BaselineCompressed + 1);
    FCompressedBuffer RetainedAgain;
    const bool bRetainedAgain = Manager.GetTileCompressedBuffer(Id, RetainedAgain);
    TestTrue(TEXT("A failed write keeps the compressed buffer once read"), bRetainedAgain);
    if (bRetainedAgain)
    {
        const FSharedBuffer RetainedAgainRaw = RetainedAgain.Decompress();
        const FMemoryView RetainedAgainView = RetainedAgainRaw.GetView();
        const bool bRetainedAgainEqual = RetainedAgainView.EqualBytes(ExpectedView);
        TestTrue(TEXT("The buffer retained once read holds the source pixels"), bRetainedAgainEqual);
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileFailedDiskWriteOfCreatedTileTest, "Odyssey.Imaging.TileManager.FailedDiskWriteKeepsBufferOfTileCreatedFromCompressedBuffer", Odyssey::ImagingAssetsTiledImageTests::TestFlags)
/**
 * A tile created from a compressed buffer only, as a load creates it, whose write to the disk cache failed, keeps this
 * buffer at an eviction and still gives its bytes.
 */
bool FOdysseyTileFailedDiskWriteOfCreatedTileTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingAssetsTiledImageTests;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    Manager.WaitUntilAllTilesAreCached();
    Manager.EvictAllTiles();
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    const int64 BaselineCompressed = Stats.GetNumTilesCompressed();

    // The folder of the failing cache file, declared first: the file is put away before the folder is emptied.
    const Odyssey::ImagingTests::FTestAssetSandbox Sandbox;
    // Until the end of the test, the tile manager writes to a cache file that cannot be opened: the cache file of the
    // session is left untouched.
    const Odyssey::ImagingTests::FScopedFailingDiskCacheFile UnwritableCache(Odyssey::ImagingTests::EDiskCacheFailure::UnwritableFile, &Sandbox);
    // The failed write of the tile.
    AddExpectedMessage(TEXT("Failed to cache tile"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);

    // Content no other test creates, so that the tile manager stores and writes a new data for it.
    constexpr int32 TileSize = 32;
    const FSharedBuffer CreatedRaw = CreateUniqueTileBytes(TileSize);
    const FMemoryView CreatedRawView = CreatedRaw.GetView();
    const FIoHash CreatedHash = FIoHashBuilder::HashBuffer(CreatedRawView);
    const FCompressedBuffer CreatedCompressed = FCompressedBuffer::Compress(CreatedRaw);
    const FOdysseyTileId CreatedId = Manager.CreateTile(CreatedHash, CreatedCompressed);
    Manager.WaitUntilAllTilesAreCached();
    Manager.EvictAllTiles();
    const int64 NumCompressedAfterEviction = Stats.GetNumTilesCompressed();
    TestEqual(TEXT("The compressed buffer of a created tile whose write failed is kept"), NumCompressedAfterEviction, BaselineCompressed + 1);
    FCompressedBuffer CreatedRetained;
    const bool bCreatedRetained = Manager.GetTileCompressedBuffer(CreatedId, CreatedRetained);
    TestTrue(TEXT("A failed disk write keeps a created tile resident"), bCreatedRetained);
    if (bCreatedRetained)
    {
        const FSharedBuffer CreatedRetainedRaw = CreatedRetained.Decompress();
        const FMemoryView CreatedRetainedView = CreatedRetainedRaw.GetView();
        const bool bCreatedRetainedEqual = CreatedRetainedView.EqualBytes(CreatedRawView);
        TestTrue(TEXT("A created tile whose write failed preserves its bytes"), bCreatedRetainedEqual);
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
