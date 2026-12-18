// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyTiledImage.h"

#if WITH_DEV_AUTOMATION_TESTS

// These tests need a real RHI (GPU readbacks and render targets): they cannot run with -nullrhi.

#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/Event.h"
#include "HAL/PlatformProcess.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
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

#include "TileManager/OdysseyTileAtlasTexture.h"
#include "TileManager/OdysseyTileManager.h"
#include "TileManager/OdysseyTileTextureHandle.h"
#include "TileManager/OdysseyTileUtils.h"
#include "TileManager/OdysseyTileManagerSettings.h"
#include "Tests/OdysseyImagingTestUtils.h"

namespace Odyssey::ImagingCoreTiledImageTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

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
    TArray<FColor> Pixels;
    const bool bRead = ImagingTests::ReadColorPixels(Target, Pixels);
    if (!Test.TestTrue(TEXT("Read rendered pixels"), bRead))
    {
        return false;
    }
    for (int32 Y = 0; Y < Target->SizeY; ++Y)
    {
        for (int32 X = 0; X < Target->SizeX; ++X)
        {
            const FColor Expected = bEmpty ? FColor::Transparent : Odyssey::ImagingTests::SourcePatternColor(SourceX + X, SourceY + Y, Seed);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImagePersistenceTest, "Odyssey.Imaging.TiledImage.SaveLoadKeepsPixels", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** An image of each tile format, saved then loaded, keeps its format, its tile size and every pixel, also once its tiles were evicted. */
bool FOdysseyTiledImagePersistenceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    const EOdysseyTiledImageFormat Formats[] = { EOdysseyTiledImageFormat::RGBA8, EOdysseyTiledImageFormat::RGBA16F, EOdysseyTiledImageFormat::RGBA32F };
    for (EOdysseyTiledImageFormat Format : Formats)
    {
        // A single 32-pixel RGBA8 tile has a padded D3D12 readback row.
        const int32 Size = Format == EOdysseyTiledImageFormat::RGBA8 ? 32 : 128;
        TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(Size, Size, 23);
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
        const int32 LoadedTileSize = Loaded->GetTileSize();
        TestEqual(TEXT("Tile size survives serialization"), LoadedTileSize, Size);
        FOdysseyTileManager::Get().WaitUntilAllTilesAreCached();
        FOdysseyTileManager::Get().EvictAllTiles();
        TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(Size, Size);
        Loaded->Render(Target.Get(), FIntRect(-Size, -Size, 0, 0), FIntPoint::ZeroValue);
        CheckPixels(*this, Target.Get(), 0, 0, 23);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageEmptyPersistenceTest, "Odyssey.Imaging.TiledImage.SaveLoadOfEmptyImageRendersTransparent", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** An image whose only tile is transparent saves without error, loads, and renders transparent. */
bool FOdysseyTiledImageEmptyPersistenceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    TStrongObjectPtr<UTexture2D> EmptySource = Odyssey::ImagingTests::MakeSourceTexture(32, 32, 0, true);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageEmptyTileTest, "Odyssey.Imaging.TiledImage.EmptyTileDetection", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/**
 * A tile whose alpha is 0 everywhere is dropped whatever its colors; a single opaque pixel keeps a tile.
 * The opaque pixels sit at positions scanned by different threads of the empty-tile shader.
 */
bool FOdysseyTiledImageEmptyTileTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    constexpr int32 TileSize = 32;
    const FIntPoint OpaquePixels[] = { FIntPoint(0, 0), FIntPoint(13, 29), FIntPoint(31, 31) };
    for (const FIntPoint& OpaquePixel : OpaquePixels)
    {
        // Two tiles: the left one transparent with colors, the right one transparent but for one opaque pixel.
        const FIntPoint OpaqueInSource(TileSize + OpaquePixel.X, OpaquePixel.Y);
        const TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::CreatePatternTexture(FIntPoint(TileSize * 2, TileSize),
            [OpaqueInSource](int32 PixelX, int32 PixelY) -> FColor
            {
                uint8 Alpha = 0;
                if (FIntPoint(PixelX, PixelY) == OpaqueInSource)
                {
                    Alpha = 255;
                }
                return FColor(200, 100, 50, Alpha);
            });

        TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
        Image->Initialize(TileSize, EOdysseyTiledImageFormat::RGBA8);
        Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, TileSize * 2, TileSize), FIntPoint::ZeroValue);
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        Manager.WaitUntilAllTilesAreCached();

        // A dropped tile renders transparent; the kept one renders every pixel of its source.
        TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(TileSize * 2, TileSize);
        Image->Render(Target.Get(), FIntRect(0, 0, TileSize * 2, TileSize), FIntPoint::ZeroValue);
        TArray<FColor> Pixels;
        const bool bRead = Odyssey::ImagingTests::ReadColorPixels(Target.Get(), Pixels);
        if (!TestTrue(TEXT("Read rendered pixels"), bRead))
        {
            return false;
        }
        // Expected image, from the source: the left tile is dropped, so the cleared target shows through; the right tile is
        // copied byte for byte (AddDrawTexturePass copies the texture when the formats and the sizes match, as between the
        // RGBA8 source, tile and target), so it keeps the colors of the source under a zero alpha, and its single opaque pixel.
        int32 NumWrongInDroppedTile = 0;
        int32 NumWrongInKeptTile = 0;
        for (int32 PixelY = 0; PixelY < TileSize; ++PixelY)
        {
            for (int32 PixelX = 0; PixelX < TileSize * 2; ++PixelX)
            {
                const FColor Actual = Pixels[PixelY * TileSize * 2 + PixelX];
                if (PixelX < TileSize)
                {
                    if (Actual != FColor::Transparent)
                    {
                        ++NumWrongInDroppedTile;
                    }
                    continue;
                }

                FColor Expected(200, 100, 50, 0);
                if (FIntPoint(PixelX, PixelY) == OpaqueInSource)
                {
                    Expected.A = 255;
                }

                if (Actual != Expected)
                {
                    ++NumWrongInKeptTile;
                }
            }
        }
        TestEqual(TEXT("The transparent tile is dropped, its colors with it"), NumWrongInDroppedTile, 0);
        TestEqual(TEXT("The opaque pixel keeps its tile, which renders every pixel of its source"), NumWrongInKeptTile, 0);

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageSaveStartsReadbacksTest, "Odyssey.Imaging.TiledImage.SaveStartsPendingReadbacks", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/**
 * A save right after a copy starts the readbacks itself, through the facade, while they are still pending; each readback
 * runs once: the empty tile frees its slot once, and the content tile survives the save.
 */
bool FOdysseyTiledImageSaveStartsReadbacksTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    constexpr int32 TileSize = 32;
    constexpr uint8 Seed = 89;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    Manager.WaitUntilAllTilesAreCached();
    const int64 LiveSlotsBefore = FOdysseyTileManagerTestAccess::NumLiveSlots();

    // Two tiles: the left one fully transparent, the right one with content.
    const TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::CreatePatternTexture(FIntPoint(TileSize * 2, TileSize),
        [=](int32 PixelX, int32 PixelY) -> FColor
        {
            if (PixelX >= TileSize)
            {
                return Odyssey::ImagingTests::SourcePatternColor(PixelX, PixelY, Seed);
            }
            return FColor::Transparent;
        });

    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
    Image->Initialize(TileSize, EOdysseyTiledImageFormat::RGBA8);
    Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, TileSize * 2, TileSize), FIntPoint::ZeroValue);

    // No Tick nor wait: the save finds both readbacks pending and starts them.
    TArray<uint8> Saved;
    FCustomVersionContainer Versions;
    const bool bSaved = SaveImage(Image.Get(), Saved, Versions);
    TestTrue(TEXT("Save the image"), bSaved);

    FOdysseyTileManagerTestAccess::PollReadbacks();
    Manager.WaitUntilAllTilesAreCached();
    const int64 NumPendingReadbacks = FOdysseyTileManagerTestAccess::NumPendingReadbacks();
    TestEqual(TEXT("No readback is left pending"), NumPendingReadbacks, int64(0));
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageClippingTest, "Odyssey.Imaging.TiledImage.Clipping", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/**
 * A render clips its source area to the destination: the area from (3, 5) drawn at (-16, -11) shows the image from
 * (3 + 16, 5 + 11) = (19, 16) at the destination origin. A render entirely outside the destination leaves it untouched.
 */
bool FOdysseyTiledImageClippingTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(96, 80, 41);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageBandTest, "Odyssey.Imaging.TiledImage.RenderBandOfTiles", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/**
 * A render function built for the whole image draws into a destination holding a band of it only, as raster layers do
 * for the sampled area of a view. Tiles above, below or beside the band are clipped to a zero height or width: they must
 * be skipped, not copied, which the RHI rejects as out of the destination bounds.
 *
 * The targets keep the pixel format of the RGBA8 tiles: drawing a tile is then a texture copy, the path that failed.
 */
bool FOdysseyTiledImageBandTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(96, 80, 23);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageValidationTest, "Odyssey.Imaging.TiledImage.InitializeRejectsInvalidArguments", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** Initialize() rejects an invalid tile size or format with a warning, and keeps the tile size and format the image had. */
bool FOdysseyTiledImageValidationTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
    Image->Initialize(32, EOdysseyTiledImageFormat::RGBA16F);
    AddExpectedMessage(TEXT("Invalid tiled image size or format"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 4);
    Image->Initialize(0, EOdysseyTiledImageFormat::RGBA8);
    Image->Initialize(-1, EOdysseyTiledImageFormat::RGBA8);
    Image->Initialize(MAX_int32, EOdysseyTiledImageFormat::RGBA8);
    Image->Initialize(32, static_cast<EOdysseyTiledImageFormat>(255));
    TestEqual(TEXT("Invalid initialization preserves valid format"), Image->GetFormat(), EOdysseyTiledImageFormat::RGBA16F);
    TestEqual(TEXT("Invalid initialization preserves valid tile size"), Image->GetTileSize(), 32);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileUtilsZeroTileSizeTest, "Odyssey.Imaging.TileUtils.ZeroTileSizeGivesNoTile", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** GetTileCoordsInRect() gives no tile for a tile size of zero, rather than dividing by it. */
bool FOdysseyTileUtilsZeroTileSizeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    TestTrue(TEXT("Zero tile size is rejected by the tile helper"), Odyssey::TileUtils::GetTileCoordsInRect(0, FIntRect(0, 0, 64, 64)).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileManagerZeroTileSizeTest, "Odyssey.Imaging.TileManager.CreateOrUpdateTilesRejectsZeroTileSize", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** CreateOrUpdateTiles() creates no tile for a tile size of zero. */
bool FOdysseyTileManagerZeroTileSizeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(32, 32, 73);
    TestTrue(TEXT("Manager rejects invalid tile size"), FOdysseyTileManager::Get().CreateOrUpdateTiles(Source.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue, 0, PF_R8G8B8A8).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileStatsTest, "Odyssey.Imaging.TileManager.EvictAllRestoresTileCounts", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/**
 * EvictAllTiles() brings the uncompressed and compressed tile counts back to their baseline, also once a compressed-only
 * tile was reloaded from the disk and evicted again. These counts drive the eviction budgets: a count left behind would
 * make the evictor release too much, or too little.
 */
bool FOdysseyTileStatsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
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
        TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(32, 32, Seed);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileManagerSettingsBudgetBytesTest, "Odyssey.Imaging.TileManagerSettings.GettersConvertTheirOwnBudget", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** Each budget getter converts its own setting from MB of 1,000,000 bytes to bytes. */
bool FOdysseyTileManagerSettingsBudgetBytesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    // A settings object of the test: the default object, which the tile manager reads, is left alone.
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyTileManagerSettings* const NewSettings = NewObject<UOdysseyTileManagerSettings>(TransientPackage);
    const TStrongObjectPtr<UOdysseyTileManagerSettings> Settings(NewSettings);
    Settings->MaxUncompressedSize = 512;
    Settings->MaxCompressedSize = 1;
    Settings->MaxGPUSize = 0;
    TestEqual(TEXT("512 MB uncompressed"), Settings->GetMaxUncompressedBytes(), uint64(512000000ull));
    TestEqual(TEXT("1 MB compressed"), Settings->GetMaxCompressedBytes(), uint64(1000000ull));
    TestEqual(TEXT("0 MB on the GPU"), Settings->GetMaxGPUBytes(), uint64(0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileManagerSettingsSaturationTest, "Odyssey.Imaging.TileManagerSettings.BudgetBytesSaturate", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/**
 * A budget in bytes is exact up to MAX_int64 rounded down to a whole MB, and saturates there instead of wrapping around.
 * The three getters share the conversion: the table runs through one of them.
 */
bool FOdysseyTileManagerSettingsSaturationTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    /** A budget in MB and the bytes it must give. */
    struct FBudgetCase
    {
        /** The budget, in MB. */
        uint64 Megabytes;
        /** The budget in bytes. */
        uint64 Bytes;
        /** Names the case in the failures. */
        const TCHAR* Name;
    };
    // MAX_int64 = 9,223,372,036,854,775,807: the largest whole MB count below it is 9,223,372,036,854.
    constexpr uint64 SaturatedBytes = 9223372036854000000ull;
    const FBudgetCase Cases[] = {
        { 0, 0, TEXT("0 MB") },
        { 1, 1000000ull, TEXT("1 MB") },
        { 512, 512000000ull, TEXT("512 MB") },
        { 9223372036854ull, SaturatedBytes, TEXT("The largest exact budget") },
        { 9223372036855ull, SaturatedBytes, TEXT("One MB above the largest exact budget") },
        { MAX_uint64 / 1000000 + 1, SaturatedBytes, TEXT("The first MB count whose bytes wrap a uint64") },
        { MAX_uint64, SaturatedBytes, TEXT("MAX_uint64 MB") },
    };

    // A settings object of the test: the default object, which the tile manager reads, is left alone.
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyTileManagerSettings* const NewSettings = NewObject<UOdysseyTileManagerSettings>(TransientPackage);
    const TStrongObjectPtr<UOdysseyTileManagerSettings> Settings(NewSettings);
    for (const FBudgetCase& Case : Cases)
    {
        Settings->MaxGPUSize = Case.Megabytes;
        TestEqual(Case.Name, Settings->GetMaxGPUBytes(), Case.Bytes);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileWaitDoesNotEvictTest, "Odyssey.Imaging.TiledImage.WaitDoesNotEvict", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/**
 * WaitUntilAllTilesAreCached() leaves the tiles over the uncompressed budget; EvictTiles() then applies the budget, and the
 * evicted tiles still render from their cached data. No Tick runs inside the test, so nothing else evicts.
 */
bool FOdysseyTileWaitDoesNotEvictTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    constexpr int32 Size = 1024;
    constexpr int32 TileSize = 128;
    constexpr uint8 Seed = 97;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    Manager.WaitUntilAllTilesAreCached();
    Manager.EvictAllTiles();

    ON_SCOPE_EXIT
    {
        Manager.EvictAllTiles();
        Manager.EvictTiles();
    };
    // Declared after the scope exit above: the guard restores the budget first, so that the last EvictTiles() applies the
    // budget of the session.
    UOdysseyTileManagerSettings* const Settings = GetMutableDefault<UOdysseyTileManagerSettings>();
    const TGuardValue<uint64> UncompressedBudgetGuard(Settings->MaxUncompressedSize, 1);
    const int64 BudgetBytes = int64(Settings->GetMaxUncompressedBytes());

    // About 4 MB of uncompressed RGBA8 tiles, four times the budget.
    const TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(Size, Size, Seed);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileCacheFailureTest, "Odyssey.Imaging.TiledImage.SaveFailsWhenDiskCacheIsMissing", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** A save that cannot read a tile back from the disk cache fails with an error instead of dropping its pixels, and succeeds again once the cache is back. */
bool FOdysseyTileCacheFailureTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    Manager.WaitUntilAllTilesAreCached();
    TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(32, 32, 151);
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
    Image->Initialize(32, EOdysseyTiledImageFormat::RGBA8);
    Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue);
    Manager.WaitUntilAllTilesAreCached();
    Manager.EvictAllTiles();

    TArray<uint8> Bytes;
    FCustomVersionContainer Versions;
    AddExpectedError(TEXT("Cannot save tiled image"), EAutomationExpectedErrorFlags::Contains, 1);
    AddExpectedMessage(TEXT("to read a tile buffer"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);
    AddExpectedMessage(TEXT("from the disk cache"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);
    {
        // The tile manager reads from a cache file that does not exist, around the failing save only: the cache file of
        // the session is left untouched, and nothing is written meanwhile.
        const Odyssey::ImagingTests::FScopedFailingDiskCacheFile MissingCache(Odyssey::ImagingTests::EDiskCacheFailure::MissingFile);
        const bool bSavedWithoutCache = SaveImage(Image.Get(), Bytes, Versions);
        TestFalse(TEXT("A missing cached tile fails the save instead of dropping pixels"), bSavedWithoutCache);
    }
    Bytes.Reset();
    TestTrue(TEXT("Save recovers after restoring the cache"), SaveImage(Image.Get(), Bytes, Versions));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImagePendingTest, "Odyssey.Imaging.TiledImage.PendingReadbackDoesNotBlock", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/**
 * While the render thread is held, texture requests and readback polling return pending futures instead of waiting for it;
 * two requests are independent, and both resolve once the render thread runs. A blocking call would only return after the
 * gate times out, with its future ready.
 */
bool FOdysseyTiledImagePendingTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(32, 32, 211);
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
    TArray<TSharedFuture<TSharedPtr<FOdysseyTileManager::FTileTextureHandle>>> First = Manager.GetTileTextures({Tiles[0].Id}, 32, PF_R8G8B8A8);
    TArray<TSharedFuture<TSharedPtr<FOdysseyTileManager::FTileTextureHandle>>> Second = Manager.GetTileTextures({Tiles[0].Id}, 32, PF_R8G8B8A8);
    FOdysseyTileManagerTestAccess::Poll(Manager, Tiles[0].Id);
    TestFalse(TEXT("First request is pending"), First[0].IsReady());
    TestFalse(TEXT("Second request is independently pending"), Second[0].IsReady());
    Gate->Trigger();
    FlushRenderingCommands();
    const bool bFirstReady = First[0].IsReady();
    TestTrue(TEXT("First request resolves once the render thread runs"), bFirstReady);
    if (bFirstReady)
    {
        TestTrue(TEXT("First texture becomes available"), First[0].Get().IsValid());
    }
    const bool bSecondReady = Second[0].IsReady();
    TestTrue(TEXT("Second request resolves once the render thread runs"), bSecondReady);
    if (bSecondReady)
    {
        TestTrue(TEXT("Second texture becomes available"), Second[0].Get().IsValid());
    }
    return true;
}

namespace Odyssey::ImagingCoreTiledImageTests
{
using FGPUHandle = TSharedPtr<FOdysseyTileManager::FTileTextureHandle>;

/** The budget FGPUCacheTestScope gives the GPU cache, in bytes: the 4 MB the GPU cache tests were written for. */
constexpr uint64 GPUCacheTestBudgetBytes = 4 * 1000 * 1000;

/**
 * While it lives, the GPU cache starts empty with a budget of GPUCacheTestBudgetBytes, set on the cache itself: the
 * settings of the session are left untouched. FOdysseyTileManager::EvictTiles() applies the budget of the settings again,
 * so a test that needs another budget sets it with FOdysseyTileManagerTestAccess::Budget().
 */
struct FGPUCacheTestScope
{
    /** Empties the GPU cache and gives it the budget of the tests. */
    FGPUCacheTestScope()
    {
        FlushRenderingCommands();
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        Manager.EvictAllTiles();
        Manager.EvictTiles();
        // Last: EvictTiles() above applies the budget of the settings.
        FOdysseyTileManagerTestAccess::Budget(GPUCacheTestBudgetBytes);
    }
    /** Empties the GPU cache and gives it the budget of the settings again. */
    ~FGPUCacheTestScope()
    {
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        Manager.WaitUntilAllTilesAreCached();
        FlushRenderingCommands();
        Manager.EvictAllTiles();
        // Applies the budget of the settings again.
        Manager.EvictTiles();
    }
};

FGPUHandle GetHandle(FOdysseyTileId Id, int32 Size = 32, EPixelFormat Format = PF_R8G8B8A8)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheReuseTest, "Odyssey.Imaging.GPUCache.ReuseAfterReadback", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** The tiles of an image stay in one atlas of the GPU cache after their readback, and renders reuse them without an upload. */
bool FOdysseyGPUCacheReuseTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(96, 64, 47);
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
    Image->Initialize(32, EOdysseyTiledImageFormat::RGBA8);
    Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, 96, 64), FIntPoint::ZeroValue);
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    const int64 NumTilesOnGPU = Stats.GetNumTilesOnGPU();
    TestEqual(TEXT("Six tiles remain cached after readback"), NumTilesOnGPU, int64(6));
    TestEqual(TEXT("The six tiles share one cached atlas"), FOdysseyTileManagerTestAccess::AtlasCount(), 1);
    // The atlas holds six 32x32 RGBA8 tiles: 96 * 64 * 4 = 24576 bytes of texels. Only a lower bound can be derived: the
    // RHI may allocate more than the texels (FOdysseyTileAtlasTexture::GetSizeInBytes), never less.
    constexpr int64 AtlasTexelBytes = 96 * 64 * 4;
    const int64 SizeOnGPU = Stats.GetSizeOnGPU();
    const bool bAllTexelsCharged = SizeOnGPU >= AtlasTexelBytes;
    TestTrue(TEXT("GPU accounting includes at least all atlas texels"), bAllTexelsCharged);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCachePendingTest, "Odyssey.Imaging.GPUCache.ConcurrentRequestsOfIdenticalContentShareOneUpload", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** Requests made while the upload is pending, for tiles of identical content, upload the content once and share one handle. */
bool FOdysseyGPUCachePendingTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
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
    TestTrue(TEXT("Different IDs with identical content share the uploaded handle"), First[0].Get() == First[1].Get());
    TestTrue(TEXT("A concurrent request of identical content shares the uploaded handle"), First[0].Get() == Second[0].Get());
    TestEqual(TEXT("A repeated tile is accounted once"), Manager.GetStats().GetNumTilesOnGPU(), int64(1));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheOtherGeometryTest, "Odyssey.Imaging.GPUCache.OtherFormatOrSizeGetsOwnHandle", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** A tile requested in another pixel format or in another tile size gets a handle of the requested geometry and a cache entry of its own. */
bool FOdysseyGPUCacheOtherGeometryTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    // 4096 bytes: a tile of 32x32 pixels of 4 bytes, and as well a tile of 16x16 pixels of 16 bytes.
    FUniqueBuffer UniqueRaw = FUniqueBuffer::Alloc(32 * 32 * 4);
    void* const UniqueRawData = UniqueRaw.GetData();
    const uint64 UniqueRawSize = UniqueRaw.GetSize();
    FMemory::Memset(UniqueRawData, 63, UniqueRawSize);
    const FSharedBuffer Raw = UniqueRaw.MoveToShared();
    const FMemoryView RawView = Raw.GetView();
    const FIoHash Hash = FIoHashBuilder::HashBuffer(RawView);
    const FCompressedBuffer Compressed = FCompressedBuffer::Compress(Raw);
    const FOdysseyTileId Id = Manager.CreateTile(Hash, Compressed);
    Manager.WaitUntilAllTilesAreCached();
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    const int64 BaselineTilesOnGPU = Stats.GetNumTilesOnGPU();

    const FGPUHandle Handle = GetHandle(Id);
    const FGPUHandle OtherFormat = GetHandle(Id, 32, PF_B8G8R8A8);
    const FGPUHandle OtherSize = GetHandle(Id, 16, PF_A32B32G32R32F);
    const bool bHandleValid = Handle.IsValid();
    const bool bOtherFormatValid = OtherFormat.IsValid();
    const bool bOtherSizeValid = OtherSize.IsValid();
    TestTrue(TEXT("The tile is uploaded in its own format"), bHandleValid);
    TestTrue(TEXT("The tile is uploaded in another format"), bOtherFormatValid);
    TestTrue(TEXT("The tile is uploaded in another size"), bOtherSizeValid);
    if (!bHandleValid || !bOtherFormatValid || !bOtherSizeValid)
    {
        return false;
    }

    TestTrue(TEXT("Different formats do not alias"), OtherFormat != Handle);
    const FTextureRHIRef OtherFormatTexture = OtherFormat->GetTextureRHI();
    const EPixelFormat OtherFormatPixelFormat = OtherFormatTexture->GetFormat();
    TestEqual(TEXT("Requested pixel format is preserved"), OtherFormatPixelFormat, PF_B8G8R8A8);
    const FIntRect OtherSizeRect = OtherSize->GetRectInTexture();
    const FIntPoint OtherSizeExtent = OtherSizeRect.Size();
    TestEqual(TEXT("Requested tile size is preserved"), OtherSizeExtent, FIntPoint(16, 16));
    // The cache keys its entries by tile data, tile size and pixel format: three requests of one data that differ by the
    // format or the size are three entries.
    const int64 NumTilesOnGPU = Stats.GetNumTilesOnGPU();
    TestEqual(TEXT("Each requested format and size has its own cache entry"), NumTilesOnGPU, BaselineTilesOnGPU + 3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheAtlasBytesTest, "Odyssey.Imaging.GPUCache.EachAtlasIsCharged", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** The GPU size the cache publishes grows by the size of each atlas it allocates: one per pixel format and tile size. */
bool FOdysseyGPUCacheAtlasBytesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    // 4096 bytes: a tile of 32x32 pixels of 4 bytes, and as well a tile of 16x16 pixels of 16 bytes.
    FUniqueBuffer UniqueRaw = FUniqueBuffer::Alloc(32 * 32 * 4);
    void* const UniqueRawData = UniqueRaw.GetData();
    const uint64 UniqueRawSize = UniqueRaw.GetSize();
    FMemory::Memset(UniqueRawData, 63, UniqueRawSize);
    const FSharedBuffer Raw = UniqueRaw.MoveToShared();
    const FMemoryView RawView = Raw.GetView();
    const FIoHash Hash = FIoHashBuilder::HashBuffer(RawView);
    const FCompressedBuffer Compressed = FCompressedBuffer::Compress(Raw);
    const FOdysseyTileId Id = Manager.CreateTile(Hash, Compressed);
    Manager.WaitUntilAllTilesAreCached();
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    const int64 BaselineBytes = Stats.GetSizeOnGPU();

    // Each request uploads the tile into the cache, which may then move its tiles to other atlases: the handles to
    // measure are fetched once the three geometries are cached, when a request only returns the cached handle.
    GetHandle(Id);
    GetHandle(Id, 32, PF_B8G8R8A8);
    GetHandle(Id, 16, PF_A32B32G32R32F);
    const FGPUHandle Handle = GetHandle(Id);
    const FGPUHandle OtherFormat = GetHandle(Id, 32, PF_B8G8R8A8);
    const FGPUHandle OtherSize = GetHandle(Id, 16, PF_A32B32G32R32F);
    const bool bHandleValid = Handle.IsValid();
    const bool bOtherFormatValid = OtherFormat.IsValid();
    const bool bOtherSizeValid = OtherSize.IsValid();
    if (!bHandleValid || !bOtherFormatValid || !bOtherSizeValid)
    {
        AddError(TEXT("Cannot get the tile in its three formats and sizes: there is no atlas to measure."));
        return false;
    }

    const TSharedPtr<FOdysseyTileAtlasTexture>& Atlas = Handle->GetAtlas();
    const TSharedPtr<FOdysseyTileAtlasTexture>& OtherFormatAtlas = OtherFormat->GetAtlas();
    const TSharedPtr<FOdysseyTileAtlasTexture>& OtherSizeAtlas = OtherSize->GetAtlas();
    const bool bAtlasValid = Atlas.IsValid();
    const bool bOtherFormatAtlasValid = OtherFormatAtlas.IsValid();
    const bool bOtherSizeAtlasValid = OtherSizeAtlas.IsValid();
    if (!bAtlasValid || !bOtherFormatAtlasValid || !bOtherSizeAtlasValid)
    {
        AddError(TEXT("A handle of the cache has no atlas to measure."));
        return false;
    }

    // An atlas has one pixel format and one tile size: the three handles are in three atlases, the only ones of the cache.
    const int32 NumAtlases = FOdysseyTileManagerTestAccess::AtlasCount();
    if (!TestEqual(TEXT("The cache holds one atlas per format and size"), NumAtlases, 3))
    {
        return false;
    }

    // The expected bytes are the sizes the atlases report themselves, added here and not by the cache. They are at least
    // the texels, 32*32*4 + 32*32*4 + 16*16*16 = 3 * 4096 bytes, but the RHI may allocate more: no literal is exact.
    const uint64 AtlasBytes = Atlas->GetSizeInBytes();
    const uint64 OtherFormatAtlasBytes = OtherFormatAtlas->GetSizeInBytes();
    const uint64 OtherSizeAtlasBytes = OtherSizeAtlas->GetSizeInBytes();
    const int64 ExpectedBytes = static_cast<int64>(AtlasBytes + OtherFormatAtlasBytes + OtherSizeAtlasBytes);
    const int64 SizeOnGPU = Stats.GetSizeOnGPU();
    const int64 ChargedBytes = SizeOnGPU - BaselineBytes;
    TestEqual(TEXT("Each atlas allocation is charged"), ChargedBytes, ExpectedBytes);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheMismatchedTileBytesTest, "Odyssey.Imaging.GPUCache.MismatchedTileBytes", Odyssey::ImagingCoreTiledImageTests::TestFlags)
bool FOdysseyGPUCacheMismatchedTileBytesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheMismatchedCreationTextureTest, "Odyssey.Imaging.GPUCache.MismatchedCreationTexture", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** A tile still in its creation texture is returned only at the size and format it was drawn at, pending or ready. */
bool FOdysseyGPUCacheMismatchedCreationTextureTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    const TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(32, 32, 83);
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

    const int64 PendingReadbacksBefore = FOdysseyTileManagerTestAccess::NumPendingReadbacks();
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
    TestEqual(TEXT("The readback has not started"), FOdysseyTileManagerTestAccess::NumPendingReadbacks(), PendingReadbacksBefore + 1);
    const FGPUHandle ReadyOtherSize = GetHandle(Id, 16, PF_R8G8B8A8);
    const FGPUHandle ReadyOtherFormat = GetHandle(Id, 32, PF_B8G8R8A8);
    const FGPUHandle ReadyMatching = GetHandle(Id, 32, PF_R8G8B8A8);
    TestFalse(TEXT("A ready creation texture of another size gives a null handle"), ReadyOtherSize.IsValid());
    TestFalse(TEXT("A ready creation texture of another format gives a null handle"), ReadyOtherFormat.IsValid());
    TestTrue(TEXT("A ready creation texture of the same geometry is returned"), ReadyMatching == CreationHandle);
    TestEqual(TEXT("Creation textures upload nothing"), FOdysseyTileManagerTestAccess::UploadCount(), Before);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileCreateFromPixelsDedupTest, "Odyssey.Imaging.TiledImage.CreateTilesFromPixelsDeduplicates", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** Identical tiles from CreateTilesFromPixels, within one call and across calls, share one tile data and one GPU upload. */
bool FOdysseyTileCreateFromPixelsDedupTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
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
    TestTrue(TEXT("The first tile is valid"), bFirstValid);
    const bool bSecondValid = First[1].Id.IsValid();
    TestTrue(TEXT("The second tile is valid"), bSecondValid);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheIdenticalCopiesTest, "Odyssey.Imaging.GPUCache.IdenticalCopies", Odyssey::ImagingCoreTiledImageTests::TestFlags)
bool FOdysseyGPUCacheIdenticalCopiesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(96, 64, 61);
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

    TStrongObjectPtr<UTexture2D> Changed = Odyssey::ImagingTests::MakeSourceTexture(32, 32, 63);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCachePendingCopiesTest, "Odyssey.Imaging.GPUCache.PendingIdenticalCopiesShareOneContent", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/**
 * Copies of the same pixels created while their readbacks are pending resolve to one content in one cached atlas, and a
 * handle of a duplicate atlas kept outside the cache still draws its pixels.
 */
bool FOdysseyGPUCachePendingCopiesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(64, 32, 67);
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
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheMixedAtlasTest, "Odyssey.Imaging.GPUCache.MixedAtlasDeduplicatesIdenticalTileOnly", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/**
 * Tiles created from a texture that holds a tile already cached and a new one are compacted into the shared atlas: the
 * identical tile shares the cached content, and only the new one adds an entry to the cache.
 */
bool FOdysseyGPUCacheMixedAtlasTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    const TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(64, 32, 67);
    const TArray<FOdysseyTileManager::FCreatedTile> Cached = Manager.CreateOrUpdateTiles(
        Source.Get(), FIntRect(0, 0, 64, 32), FIntPoint::ZeroValue, 32, PF_R8G8B8A8);
    if (!TestEqual(TEXT("The source creates two tiles"), Cached.Num(), 2))
    {
        return false;
    }
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    const int64 BaselineTilesOnGPU = Stats.GetNumTilesOnGPU();
    // Taken before the mixed tiles exist: it must still draw its pixels after the compaction.
    const FGPUHandle SharedHandle = GetHandle(Cached[0].Id);
    if (!TestTrue(TEXT("The cached tile has a handle"), SharedHandle.IsValid()))
    {
        return false;
    }

    // The first tile is already cached; the second has different pixels in the same new atlas.
    const TStrongObjectPtr<UTexture2D> OtherSource = Odyssey::ImagingTests::MakeSourceTexture(32, 32, 69);
    const TStrongObjectPtr<UTextureRenderTarget2D> MixedSource = MakeTarget(64, 32);
    FTextureRenderTargetResource* const MixedResource = MixedSource->GameThread_GetRenderTargetResource();
    const FTextureResource* const SourceResource = Source->GetResource();
    const FTextureRHIRef SourceTexture = SourceResource->TextureRHI;
    const FTextureResource* const OtherResource = OtherSource->GetResource();
    const FTextureRHIRef OtherTexture = OtherResource->TextureRHI;
    ENQUEUE_RENDER_COMMAND(OdysseyGPUCacheTest_MixedSource)(
        [MixedResource, SourceTexture, OtherTexture](FRHICommandListImmediate& RHICmdList) -> void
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
    if (!TestEqual(TEXT("The mixed texture creates two tiles"), Mixed.Num(), 2))
    {
        return false;
    }
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    TestEqual(TEXT("New content is compacted into the shared atlas"), FOdysseyTileManagerTestAccess::AtlasCount(), 1);
    // The first mixed tile has the pixels of the first cached tile and shares its entry; the second one has pixels no
    // cached tile has: one entry more.
    const int64 NumTilesOnGPUAfterMixed = Stats.GetNumTilesOnGPU();
    TestEqual(TEXT("Mixed atlas deduplicates only identical pixels"), NumTilesOnGPUAfterMixed, BaselineTilesOnGPU + 1);
    const FGPUHandle MixedFirstHandle = GetHandle(Mixed[0].Id);
    const FGPUHandle CachedFirstHandle = GetHandle(Cached[0].Id);
    TestTrue(TEXT("Different IDs still share their relocated content"), MixedFirstHandle == CachedFirstHandle);
    const TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(32, 32);
    DrawHandle(Target.Get(), SharedHandle);
    CheckPixels(*this, Target.Get(), 0, 0, 67);
    const FGPUHandle MixedSecondHandle = GetHandle(Mixed[1].Id);
    DrawHandle(Target.Get(), MixedSecondHandle);
    CheckPixels(*this, Target.Get(), 0, 0, 69);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageCopyConvertsFormatTest, "Odyssey.Imaging.TiledImage.CopyConvertsFormat", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** A copy of an RGBA16F render target into RGBA8 tiles converts its pixels and stores four bytes a pixel, one tile or several at a time. */
bool FOdysseyTiledImageCopyConvertsFormatTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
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

    // Successive versions of one tile.
    for (uint8 UpdateIndex = 0; UpdateIndex < 4; ++UpdateIndex)
    {
        const uint8 Seed = 197 + UpdateIndex;
        TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(64, 64, Seed);
        UpdateFloatSource(Source.Get());
        const int64 BeforeCPU = Manager.GetStats().GetSizeUncompressed();
        Image->CopyFromTexture(FloatSource.Get(), FIntRect(0, 0, 64, 64), FIntPoint::ZeroValue);
        Manager.WaitUntilAllTilesAreCached();
        const int64 AddedCPU = Manager.GetStats().GetSizeUncompressed() - BeforeCPU;
        TestEqual(TEXT("A new RGBA8 tile stores four bytes per pixel after conversion"), AddedCPU, TileBytes);
        Image->Render(Target.Get(), FIntRect(0, 0, 64, 64), FIntPoint::ZeroValue);
        CheckPixels(*this, Target.Get(), 0, 0, Seed);
    }

    // Four tiles in one copy.
    TStrongObjectPtr<UTexture2D> GroupedSource = Odyssey::ImagingTests::MakeSourceTexture(256, 64, 207);
    UpdateFloatSource(GroupedSource.Get());
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    const int64 BeforeGroupedCPU = Stats.GetSizeUncompressed();
    Image->CopyFromTexture(FloatSource.Get(), FIntRect(0, 0, 256, 64), FIntPoint::ZeroValue);
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    const int64 AfterGroupedCPU = Stats.GetSizeUncompressed();
    const int64 AddedGroupedCPU = AfterGroupedCPU - BeforeGroupedCPU;
    TestEqual(TEXT("Four new RGBA8 tiles store four bytes per pixel after conversion"), AddedGroupedCPU, TileBytes * 4);
    TStrongObjectPtr<UTextureRenderTarget2D> GroupedTarget = MakeTarget(256, 64);
    Image->Render(GroupedTarget.Get(), FIntRect(0, 0, 256, 64), FIntPoint::ZeroValue);
    CheckPixels(*this, GroupedTarget.Get(), 0, 0, 207);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheWaitCompactsTest, "Odyssey.Imaging.GPUCache.WaitMovesCreationTexturesIntoCache", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** Once WaitUntilAllTilesAreCached() returns, no tile is left in the texture it was created in: the cache atlases hold them all. */
bool FOdysseyGPUCacheWaitCompactsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(96, 64, 71);
    UOdysseyTiledImage* const NewImage = NewObject<UOdysseyTiledImage>();
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewImage);
    Image->Initialize(32, EOdysseyTiledImageFormat::RGBA8);
    Image->CopyFromTexture(Source.Get(), FIntRect(0, 0, 96, 64), FIntPoint::ZeroValue);
    Manager.WaitUntilAllTilesAreCached();
    TestTrue(TEXT("Explicit synchronization completes GPU cache compaction"), FOdysseyTileManagerTestAccess::IsCompacted());
    return true;
}

namespace Odyssey::ImagingCoreTiledImageTests
{
/** The number of tiles CreatePackedTiles() creates. */
constexpr int32 NumPackedTiles = 717;
/** The width and height of the tiles CreatePackedTiles() creates, in pixels. */
constexpr int32 PackedTileSize = 64;
/** The size of one RGBA8 tile of CreatePackedTiles(), in bytes. */
constexpr int64 PackedTileBytes = PackedTileSize * PackedTileSize * 4;
/** The index of the packed tile kept hot in the first page of the cache. */
constexpr int32 PackedHotIndexA = 0;
/** The index of a packed tile that is never requested again, beside the first hot tile. */
constexpr int32 PackedColdIndex = 1;

/** The tiles CreatePackedTiles() created and uploaded. */
struct FPackedTiles
{
    /** The id of each tile, in the order of creation: the tile of index I is solid, of the color GetPackedTileColor(I). */
    TArray<FOdysseyTileId> Ids;
    /** The number of uploads that resolved no handle. */
    int32 NumInvalidHandles = 0;
};

/**
 * Returns the number of tiles of a full page of the GPU cache for the packed tiles, from the constants the cache packs
 * with: the tiles that fit in the bytes of a page, at most those of a full atlas, rounded down to a power of two.
 */
int32 GetNumPackedTilesPerPage()
{
    const uint64 NumTilesInPageBytes = Odyssey::TileUtils::GPUCachePageBytes / uint64(PackedTileBytes);
    const uint64 MaxTilesInPage = FMath::Clamp<uint64>(NumTilesInPageBytes, 1, Odyssey::TileUtils::MaxAtlasTiles);
    const uint64 TilesPerPagePowerOfTwo = FMath::RoundDownToPowerOfTwo64(MaxTilesInPage);
    return int32(TilesPerPagePowerOfTwo);
}

/**
 * Returns true when a page holds at least two tiles and the packed tiles span three pages, as the tests need to take a
 * hot tile in each of the first three pages and a cold one beside the first; otherwise adds an error to the test.
 */
bool CheckPackedTilesSpanThreePages(FAutomationTestBase& Test, int32 TilesPerPage)
{
    if (TilesPerPage < 2 || 2 * TilesPerPage >= NumPackedTiles)
    {
        Test.AddError(FString::Printf(TEXT("The test needs pages of at least two tiles and three pages for its %d tiles; a page holds %d tiles."), NumPackedTiles, TilesPerPage));
        return false;
    }
    return true;
}

/** Returns the color of every pixel of the packed tile of the given index. */
FColor GetPackedTileColor(int32 TileIndex)
{
    return FColor(uint8(TileIndex & 255), uint8(TileIndex >> 8), 173, 255);
}

/**
 * Gives the GPU cache a budget of 16 MB, then creates NumPackedTiles solid RGBA8 tiles of distinct colors and uploads them
 * in batches of 17 tiles, as successive small updates do. The budget is set on the cache itself: the settings of the
 * session are left untouched. Asserts nothing: the caller checks NumInvalidHandles.
 */
[[nodiscard]] FPackedTiles CreatePackedTiles()
{
    constexpr int32 BatchSize = 17;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    FOdysseyTileManagerTestAccess::Budget(16 * 1000 * 1000);
    FPackedTiles Tiles;
    Tiles.Ids.Reserve(NumPackedTiles);
    for (int32 Start = 0; Start < NumPackedTiles; Start += BatchSize)
    {
        const int32 End = FMath::Min(Start + BatchSize, NumPackedTiles);
        TArray<FOdysseyTileId> Batch;
        for (int32 Index = Start; Index < End; ++Index)
        {
            const FColor Color = GetPackedTileColor(Index);
            FUniqueBuffer Raw = FUniqueBuffer::Alloc(uint64(PackedTileBytes));
            uint8* const Data = static_cast<uint8*>(Raw.GetData());
            for (int32 Pixel = 0; Pixel < PackedTileSize * PackedTileSize; ++Pixel)
            {
                Data[Pixel * 4] = Color.R;
                Data[Pixel * 4 + 1] = Color.G;
                Data[Pixel * 4 + 2] = Color.B;
                Data[Pixel * 4 + 3] = Color.A;
            }
            const FSharedBuffer Shared = Raw.MoveToShared();
            const FMemoryView View = Shared.GetView();
            const FIoHash Hash = FIoHashBuilder::HashBuffer(View);
            const FCompressedBuffer Compressed = FCompressedBuffer::Compress(Shared);
            const FOdysseyTileId Id = Manager.CreateTile(Hash, Compressed);
            Tiles.Ids.Add(Id);
            Batch.Add(Id);
        }
        // Distinct calls model successive small updates; no image-wide upload is needed for sharing.
        const TArray<TSharedFuture<FGPUHandle>> Uploaded = Manager.GetTileTextures(Batch, PackedTileSize, PF_R8G8B8A8);
        FlushRenderingCommands();
        for (const TSharedFuture<FGPUHandle>& Future : Uploaded)
        {
            const FGPUHandle Handle = Future.Get();
            if (!Handle.IsValid())
            {
                ++Tiles.NumInvalidHandles;
            }
        }
    }
    return Tiles;
}

/** Draws a handle of the packed tile of the given index into the target, and adds an error to the test unless every pixel has the color of the tile. */
void CheckSolidTile(FAutomationTestBase& Test, TNotNull<UTextureRenderTarget2D*> Target, const FGPUHandle& Handle, int32 TileIndex)
{
    DrawHandle(Target, Handle);
    TArray<FColor> Pixels;
    const bool bRead = Odyssey::ImagingTests::ReadColorPixels(Target, Pixels);
    if (!Test.TestTrue(TEXT("Read relocated tile pixels"), bRead))
    {
        return;
    }

    const FColor Expected = GetPackedTileColor(TileIndex);
    for (const FColor& Pixel : Pixels)
    {
        if (Pixel != Expected)
        {
            Test.AddError(TEXT("Relocation changed tile pixels"));
            break;
        }
    }
}

/** Creates the single tile of a 32x32 texture in the tile manager and returns its id; an invalid id, with the reason logged, when no tile is created. */
FOdysseyTileId CreateSingleTile(TNotNull<UTexture2D*> Source)
{
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    UTexture2D* const SourceTexture = Source;
    const TArray<FOdysseyTileManager::FCreatedTile> Created = Manager.CreateOrUpdateTiles(SourceTexture, FIntRect(0, 0, 32, 32), FIntPoint::ZeroValue, 32, PF_R8G8B8A8);
    if (Created.IsEmpty())
    {
        UE_LOGF(LogTemp, Error, "Cannot create the tile of %ls.", *SourceTexture->GetName());
        return FOdysseyTileId();
    }
    return Created[0].Id;
}

/** The seed of the pixels of the tile A of FLeastRecentlyUsedTiles. */
constexpr uint8 LeastRecentlyUsedSeedA = 51;
/** The seed of the pixels of the tile B of FLeastRecentlyUsedTiles. */
constexpr uint8 LeastRecentlyUsedSeedB = 53;
/** The seed of the pixels of the tile C of FLeastRecentlyUsedTiles. */
constexpr uint8 LeastRecentlyUsedSeedC = 55;

/**
 * Three tiles of distinct pixels in a GPU cache whose budget holds two of them: B, the least recently used, left the
 * cache when C entered it. Declare it after FGPUCacheTestScope, so that its handles are released before the scope ends.
 */
struct FLeastRecentlyUsedTiles
{
    /** The texture the tile A was created from. */
    TStrongObjectPtr<UTexture2D> SourceA;
    /** The texture the tile B was created from. */
    TStrongObjectPtr<UTexture2D> SourceB;
    /** The texture the tile C was created from. */
    TStrongObjectPtr<UTexture2D> SourceC;
    /** The first tile, requested again after B: the most recently used when C is created. */
    FOdysseyTileId IdA;
    /** The second tile, the least recently used when C is created. */
    FOdysseyTileId IdB;
    /** The last tile. */
    FOdysseyTileId IdC;
    /** A handle of A taken while it was alone in the cache. */
    FGPUHandle HandleA;
    /** A handle of B taken before C was created: it pins the atlas B was in. */
    FGPUHandle HandleB;
    /** The size of the atlas of one tile, in bytes; the budget of the cache is twice this size. */
    uint64 AtlasBytes = 0;
};

/** Creates the tiles of FLeastRecentlyUsedTiles in the order A, B, a request of A, C, with a budget of two atlases set on the cache itself. Asserts nothing. */
[[nodiscard]] FLeastRecentlyUsedTiles CreateLeastRecentlyUsedTiles()
{
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    FLeastRecentlyUsedTiles Tiles;
    Tiles.SourceA = Odyssey::ImagingTests::MakeSourceTexture(32, 32, LeastRecentlyUsedSeedA);
    Tiles.SourceB = Odyssey::ImagingTests::MakeSourceTexture(32, 32, LeastRecentlyUsedSeedB);
    Tiles.SourceC = Odyssey::ImagingTests::MakeSourceTexture(32, 32, LeastRecentlyUsedSeedC);
    Tiles.IdA = CreateSingleTile(Tiles.SourceA.Get());
    Manager.WaitUntilAllTilesAreCached();
    Tiles.HandleA = GetHandle(Tiles.IdA);
    Tiles.AtlasBytes = uint64(Stats.GetSizeOnGPU());
    FOdysseyTileManagerTestAccess::Budget(Tiles.AtlasBytes * 2);
    Tiles.IdB = CreateSingleTile(Tiles.SourceB.Get());
    Manager.WaitUntilAllTilesAreCached();
    Tiles.HandleB = GetHandle(Tiles.IdB);
    GetHandle(Tiles.IdA); // A is now more recent than B.
    Tiles.IdC = CreateSingleTile(Tiles.SourceC.Get());
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    return Tiles;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCachePackingTest, "Odyssey.Imaging.GPUCache.SmallUploadsPackIntoFullAtlases", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** Tiles uploaded in successive small batches all stay cached, packed into full atlases and one atlas for the remaining tiles. */
bool FOdysseyGPUCachePackingTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FGPUCacheTestScope Scope;
    const int32 TilesPerPage = GetNumPackedTilesPerPage();
    if (!CheckPackedTilesSpanThreePages(*this, TilesPerPage))
    {
        return false;
    }

    const FPackedTiles Tiles = CreatePackedTiles();
    TestEqual(TEXT("Packed upload resolves a valid handle"), Tiles.NumInvalidHandles, 0);
    const FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    const int64 NumTilesOnGPU = Stats.GetNumTilesOnGPU();
    TestEqual(TEXT("All 717 unique tiles remain cached"), NumTilesOnGPU, int64(NumPackedTiles));
    // Full pages, then one page for the remaining tiles.
    const int32 NumExpectedAtlases = FMath::DivideAndRoundUp(NumPackedTiles, TilesPerPage);
    const int32 NumAtlases = FOdysseyTileManagerTestAccess::AtlasCount();
    TestEqual(TEXT("The updates occupy full pages and one page for the remaining tiles"), NumAtlases, NumExpectedAtlases);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheCompactionTest, "Odyssey.Imaging.GPUCache.ReducedBudgetRelocatesHotTilesIntoOneAtlas", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/**
 * A budget reduced to 32 tiles evicts tile by tile across the atlases and moves the kept tiles, the hot one of each atlas
 * among them, into one smaller atlas without uploading their pixels again; the handles taken before still draw their tiles.
 */
bool FOdysseyGPUCacheCompactionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FGPUCacheTestScope Scope;
    const int32 TilesPerPage = GetNumPackedTilesPerPage();
    if (!CheckPackedTilesSpanThreePages(*this, TilesPerPage))
    {
        return false;
    }

    const FPackedTiles Tiles = CreatePackedTiles();
    if (Tiles.NumInvalidHandles != 0)
    {
        AddError(FString::Printf(TEXT("%d of the %d packed uploads resolved no handle."), Tiles.NumInvalidHandles, NumPackedTiles));
        return false;
    }

    const FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    // A hot tile is taken in each of the first three pages, and a cold one beside the first hot tile.
    const FOdysseyTileId HotIdA = Tiles.Ids[PackedHotIndexA];
    const int32 HotIndexB = TilesPerPage;
    const FOdysseyTileId HotIdB = Tiles.Ids[HotIndexB];
    const int32 HotIndexC = 2 * TilesPerPage;
    const FOdysseyTileId HotIdC = Tiles.Ids[HotIndexC];
    const FOdysseyTileId ColdId = Tiles.Ids[PackedColdIndex];

    // Keep a hot tile from each page. Shrinking must move them, rather than pin all three pages.
    const FGPUHandle OldA = GetHandle(HotIdA, PackedTileSize);
    const FGPUHandle OldB = GetHandle(HotIdB, PackedTileSize);
    const FGPUHandle OldC = GetHandle(HotIdC, PackedTileSize);
    FOdysseyTileManagerTestAccess::Budget(32 * PackedTileBytes);
    const int64 NumTilesOnGPU = Stats.GetNumTilesOnGPU();
    TestEqual(TEXT("Eviction is per tile across all source pages"), NumTilesOnGPU, int64(32));
    const int32 NumAtlases = FOdysseyTileManagerTestAccess::AtlasCount();
    TestEqual(TEXT("Sparse pages are replaced by one smaller atlas"), NumAtlases, 1);
    const int64 SizeOnGPU = Stats.GetSizeOnGPU();
    TestTrue(TEXT("Actual retained allocation respects the reduced budget"), SizeOnGPU <= 32 * PackedTileBytes);
    const bool bHotACached = FOdysseyTileManagerTestAccess::IsCached(HotIdA, PackedTileSize);
    TestTrue(TEXT("Hot tile from the first page survives"), bHotACached);
    const bool bHotBCached = FOdysseyTileManagerTestAccess::IsCached(HotIdB, PackedTileSize);
    TestTrue(TEXT("Hot tile from the second page survives"), bHotBCached);
    const bool bHotCCached = FOdysseyTileManagerTestAccess::IsCached(HotIdC, PackedTileSize);
    TestTrue(TEXT("Hot tile from the third page survives"), bHotCCached);
    const bool bColdCached = FOdysseyTileManagerTestAccess::IsCached(ColdId, PackedTileSize);
    TestFalse(TEXT("Cold contents are evicted individually"), bColdCached);
    const uint64 Before = FOdysseyTileManagerTestAccess::UploadCount();
    const TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(PackedTileSize, PackedTileSize);
    UTextureRenderTarget2D* const TargetTexture = Target.Get();
    CheckSolidTile(*this, TargetTexture, OldA, PackedHotIndexA);
    CheckSolidTile(*this, TargetTexture, OldB, HotIndexB);
    CheckSolidTile(*this, TargetTexture, OldC, HotIndexC);
    const FGPUHandle RelocatedA = GetHandle(HotIdA, PackedTileSize);
    CheckSolidTile(*this, TargetTexture, RelocatedA, PackedHotIndexA);
    const FGPUHandle RelocatedB = GetHandle(HotIdB, PackedTileSize);
    CheckSolidTile(*this, TargetTexture, RelocatedB, HotIndexB);
    const FGPUHandle RelocatedC = GetHandle(HotIdC, PackedTileSize);
    CheckSolidTile(*this, TargetTexture, RelocatedC, HotIndexC);
    const uint64 UploadsAfter = FOdysseyTileManagerTestAccess::UploadCount();
    TestEqual(TEXT("Compaction never reuploads pixels from the CPU"), UploadsAfter, Before);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheOneTileBudgetTest, "Odyssey.Imaging.GPUCache.OneTileBudgetKeepsOneTile", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/**
 * A budget of one tile keeps the most recently used tile alone, in an atlas of at most one tile, and this tile still
 * draws its pixels, as does a handle taken before the budget was reduced.
 */
bool FOdysseyGPUCacheOneTileBudgetTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FGPUCacheTestScope Scope;
    const int32 TilesPerPage = GetNumPackedTilesPerPage();
    if (!CheckPackedTilesSpanThreePages(*this, TilesPerPage))
    {
        return false;
    }

    const FPackedTiles Tiles = CreatePackedTiles();
    if (Tiles.NumInvalidHandles != 0)
    {
        AddError(FString::Printf(TEXT("%d of the %d packed uploads resolved no handle."), Tiles.NumInvalidHandles, NumPackedTiles));
        return false;
    }

    const FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    const FOdysseyTileId HotIdA = Tiles.Ids[PackedHotIndexA];
    const FOdysseyTileId HotIdB = Tiles.Ids[TilesPerPage];
    const int32 HotIndexC = 2 * TilesPerPage;
    const FOdysseyTileId HotIdC = Tiles.Ids[HotIndexC];

    // The handles of a hot tile of each page are kept until the end of the test, and the budget is first reduced to 32
    // tiles, then the hot tiles requested again in the order A, B, C: the tile of the third page is the most recently
    // used one when the budget becomes one tile.
    const FGPUHandle OldA = GetHandle(HotIdA, PackedTileSize);
    const FGPUHandle OldB = GetHandle(HotIdB, PackedTileSize);
    const FGPUHandle OldC = GetHandle(HotIdC, PackedTileSize);
    FOdysseyTileManagerTestAccess::Budget(32 * PackedTileBytes);
    GetHandle(HotIdA, PackedTileSize);
    GetHandle(HotIdB, PackedTileSize);
    GetHandle(HotIdC, PackedTileSize);

    FOdysseyTileManagerTestAccess::Budget(PackedTileBytes);
    const int64 NumTilesOnGPU = Stats.GetNumTilesOnGPU();
    TestEqual(TEXT("One hot tile does not retain a large atlas"), NumTilesOnGPU, int64(1));
    const int64 SizeOnGPU = Stats.GetSizeOnGPU();
    TestTrue(TEXT("The final atlas is sized for one tile"), SizeOnGPU <= PackedTileBytes);
    const TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(PackedTileSize, PackedTileSize);
    UTextureRenderTarget2D* const TargetTexture = Target.Get();
    const FGPUHandle KeptC = GetHandle(HotIdC, PackedTileSize);
    CheckSolidTile(*this, TargetTexture, KeptC, HotIndexC);
    CheckSolidTile(*this, TargetTexture, OldA, PackedHotIndexA);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheBudgetTest, "Odyssey.Imaging.GPUCache.BudgetEvictsLeastRecentlyUsedTile", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** When a new tile exceeds the budget of the cache, the least recently used tile leaves it and the others stay. */
bool FOdysseyGPUCacheBudgetTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FGPUCacheTestScope Scope;
    const FLeastRecentlyUsedTiles Tiles = CreateLeastRecentlyUsedTiles();
    const FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    const bool bCachedA = FOdysseyTileManagerTestAccess::IsCached(Tiles.IdA);
    TestTrue(TEXT("Recently used atlas survives"), bCachedA);
    const bool bCachedB = FOdysseyTileManagerTestAccess::IsCached(Tiles.IdB);
    TestFalse(TEXT("Least recently used atlas is evicted"), bCachedB);
    const bool bCachedC = FOdysseyTileManagerTestAccess::IsCached(Tiles.IdC);
    TestTrue(TEXT("New atlas is cached"), bCachedC);
    const int64 SizeOnGPU = Stats.GetSizeOnGPU();
    TestTrue(TEXT("Cache respects its atlas budget"), uint64(SizeOnGPU) <= Tiles.AtlasBytes * 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCachePinnedHandleTest, "Odyssey.Imaging.GPUCache.EvictedTileReloadsBesidePinnedHandle", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** A handle held outside the cache still draws its tile once the tile left the cache, and a new request uploads the tile again into another atlas. */
bool FOdysseyGPUCachePinnedHandleTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FGPUCacheTestScope Scope;
    const FLeastRecentlyUsedTiles Tiles = CreateLeastRecentlyUsedTiles();
    if (!Tiles.HandleB.IsValid())
    {
        AddError(TEXT("The tile B has no handle to pin."));
        return false;
    }

    const TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(32, 32);
    UTextureRenderTarget2D* const TargetTexture = Target.Get();
    DrawHandle(TargetTexture, Tiles.HandleB);
    CheckPixels(*this, TargetTexture, 0, 0, LeastRecentlyUsedSeedB);
    const uint64 Before = FOdysseyTileManagerTestAccess::UploadCount();
    const FGPUHandle ReloadedB = GetHandle(Tiles.IdB);
    TestEqual(TEXT("An evicted tile is uploaded again"), FOdysseyTileManagerTestAccess::UploadCount(), Before + 1);
    if (!ReloadedB.IsValid())
    {
        AddError(TEXT("The evicted tile B resolves no handle when requested again."));
        return false;
    }

    const FTextureRHIRef ReloadedTexture = ReloadedB->GetTextureRHI();
    const FTextureRHIRef PinnedTexture = Tiles.HandleB->GetTextureRHI();
    TestTrue(TEXT("Reload uses a new atlas while the old handle is pinned"), ReloadedTexture != PinnedTexture);
    DrawHandle(Target.Get(), ReloadedB);
    CheckPixels(*this, TargetTexture, 0, 0, LeastRecentlyUsedSeedB);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheZeroBudgetTest, "Odyssey.Imaging.GPUCache.ZeroBudgetSettingDisablesCache", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/**
 * A MaxGPUSize of 0 in the settings empties the cache at once and makes every later request upload its tile again; a
 * handle taken before still draws its tile.
 */
bool FOdysseyGPUCacheZeroBudgetTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FGPUCacheTestScope Scope;
    const FLeastRecentlyUsedTiles Tiles = CreateLeastRecentlyUsedTiles();
    const FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    const int64 NumCachedTilesBefore = Stats.GetNumTilesOnGPU();
    if (NumCachedTilesBefore == 0)
    {
        AddError(TEXT("The cache holds no tile before it is disabled: the test would prove nothing."));
        return false;
    }

    if (!Tiles.HandleA.IsValid())
    {
        AddError(TEXT("The tile A has no handle to draw once the cache is disabled."));
        return false;
    }

    // The test proves that a change of the setting reaches the cache, so it writes the setting itself. The guard is
    // destroyed before Scope, whose last EvictTiles() then applies the budget of the session again.
    UOdysseyTileManagerSettings* const Settings = GetMutableDefault<UOdysseyTileManagerSettings>();
    const TGuardValue<uint64> GPUBudgetGuard(Settings->MaxGPUSize, 0);
    const UClass* const SettingsClass = Settings->GetClass();
    FProperty* const BudgetProperty = FindFProperty<FProperty>(SettingsClass, TEXT("MaxGPUSize"));
    FPropertyChangedEvent Change(BudgetProperty);
    Settings->PostEditChangeProperty(Change);
    const int64 NumCachedTilesAfter = Stats.GetNumTilesOnGPU();
    TestEqual(TEXT("Disabling the cache immediately releases its entries"), NumCachedTilesAfter, int64(0));
    const int64 SizeOnGPUAfter = Stats.GetSizeOnGPU();
    TestEqual(TEXT("Disabling the cache clears the byte budget usage"), SizeOnGPUAfter, int64(0));
    const uint64 DisabledBefore = FOdysseyTileManagerTestAccess::UploadCount();
    GetHandle(Tiles.IdC);
    GetHandle(Tiles.IdC);
    TestEqual(TEXT("Disabled cache does not retain uploads"), FOdysseyTileManagerTestAccess::UploadCount(), DisabledBefore + 2);
    const TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(32, 32);
    UTextureRenderTarget2D* const TargetTexture = Target.Get();
    DrawHandle(TargetTexture, Tiles.HandleA);
    CheckPixels(*this, TargetTexture, 0, 0, LeastRecentlyUsedSeedA);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheEmptyTest, "Odyssey.Imaging.GPUCache.EmptyTileKeepsNoAtlas", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** A tile found empty once its readback is done keeps no atlas in the GPU cache. */
bool FOdysseyGPUCacheEmptyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    const TStrongObjectPtr<UTexture2D> Empty = Odyssey::ImagingTests::MakeSourceTexture(32, 32, 0, true);
    CreateSingleTile(Empty.Get());
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    const int64 SizeOnGPU = Stats.GetSizeOnGPU();
    TestEqual(TEXT("Empty tile does not retain a GPU atlas"), SizeOnGPU, int64(0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGPUCacheStaleIdTest, "Odyssey.Imaging.GPUCache.IdOfEmptyTileDoesNotRetrieveTileReusingItsSlot", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/** The id of a tile found empty, whose slot was freed, retrieves nothing once a new tile was created, and the id of the new tile retrieves its own pixels. */
bool FOdysseyGPUCacheStaleIdTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    FGPUCacheTestScope Scope;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    const TStrongObjectPtr<UTexture2D> Empty = Odyssey::ImagingTests::MakeSourceTexture(32, 32, 0, true);
    const FOdysseyTileId OldId = CreateSingleTile(Empty.Get());
    Manager.WaitUntilAllTilesAreCached();
    FlushRenderingCommands();
    const TStrongObjectPtr<UTexture2D> Source = Odyssey::ImagingTests::MakeSourceTexture(32, 32, 57);
    const FOdysseyTileId NewId = CreateSingleTile(Source.Get());
    Manager.WaitUntilAllTilesAreCached();
    const FGPUHandle OldHandle = GetHandle(OldId);
    TestFalse(TEXT("Old empty identity cannot retrieve a reused tile"), OldHandle.IsValid());
    const FGPUHandle NewHandle = GetHandle(NewId);
    if (!TestTrue(TEXT("New generation retrieves its own pixels"), NewHandle.IsValid()))
    {
        return false;
    }

    const TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeTarget(32, 32);
    DrawHandle(Target.Get(), NewHandle);
    CheckPixels(*this, Target.Get(), 0, 0, 57);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageManyRectsTest, "Odyssey.Imaging.TiledImage.CopyOfManyAreasKeepsOtherPixels", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/**
 * A copy of many areas writes each of them and keeps the other pixels; it reads the old pixels of the tiles it covers
 * partially only, and areas that share a tile are all written into it.
 */
bool FOdysseyTiledImageManyRectsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    constexpr int32 TileSize = 32;
    constexpr int32 Width = 4 * TileSize;
    constexpr int32 Height = 3 * TileSize;
    constexpr uint8 OldSeed = 11;
    constexpr uint8 NewSeed = 77;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    const FIntRect Canvas(0, 0, Width, Height);
    const TStrongObjectPtr<UTexture2D> OldSource = Odyssey::ImagingTests::MakeSourceTexture(Width, Height, OldSeed);
    const TStrongObjectPtr<UTexture2D> NewSource = Odyssey::ImagingTests::MakeSourceTexture(Width, Height, NewSeed);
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
    TArray<FColor> Pixels;
    const bool bRead = Odyssey::ImagingTests::ReadColorPixels(Target.Get(), Pixels);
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
            const FColor Expected = Odyssey::ImagingTests::SourcePatternColor(PixelX, PixelY, Seed);
            NumWrong += Pixels[PixelY * Width + PixelX] != Expected;
        }
    }
    TestEqual(TEXT("The copied areas hold the new pixels and the others the old ones"), NumWrong, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageOffsetRectsTest, "Odyssey.Imaging.TiledImage.CopyAtNegativeOffsetIsClippedByTexture", Odyssey::ImagingCoreTiledImageTests::TestFlags)
/**
 * A copy of several areas into an empty image, at an offset that reaches negative tile coordinates, writes each area at
 * its position, clipped by the bounds of the texture, and leaves every other pixel transparent.
 */
bool FOdysseyTiledImageOffsetRectsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageTests;
    constexpr int32 TileSize = 32;
    constexpr int32 Width = 4 * TileSize;
    constexpr int32 Height = 3 * TileSize;
    constexpr uint8 NewSeed = 77;
    FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    const TStrongObjectPtr<UTexture2D> NewSource = Odyssey::ImagingTests::MakeSourceTexture(Width, Height, NewSeed);

    // The second area exceeds the 128x96 texture: the texture clips it.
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
    TArray<FColor> OffsetPixels;
    const bool bOffsetRead = Odyssey::ImagingTests::ReadColorPixels(OffsetTarget.Get(), OffsetPixels);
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
                Expected = Odyssey::ImagingTests::SourcePatternColor(SourcePixel.X, SourcePixel.Y, NewSeed);
            }
            NumWrongOffset += OffsetPixels[PixelY * Shown.Width() + PixelX] != Expected;
        }
    }
    TestEqual(TEXT("An offset copy lands at its position, clipped by the texture, and leaves the rest empty"), NumWrongOffset, 0);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
