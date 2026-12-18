// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Legacy/OdysseyLegacyRasterBlock.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "UObject/Package.h"

#include "OdysseyFile.h"

namespace Odyssey::LegacyRasterBlockTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
/** Written after the raster block, to check where the reader stops. */
constexpr uint32 Marker = 0xC0FFEE42;

/** Writes a sub-chunk: its id, its length, then its content. */
void WriteChunk(FArchive& Ar, uint32 Id, TFunctionRef<void(FArchive&)> Content)
{
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes, true);
    Content(Writer);
    uint64 Length = Bytes.Num();
    Ar << Id;
    Ar << Length;
    Ar.Serialize(Bytes.GetData(), Bytes.Num());
}

/** Returns the bytes of a raster block saved in chunks, with an unknown chunk and without bulk data, followed by the marker. */
[[nodiscard]] TArray<uint8> MakeChunkedBlockBytes()
{
    TArray<uint8> Bytes;
    {
        FMemoryWriter Writer(Bytes, true);
        WriteChunk(Writer, FOdysseyFile::RasterBlock::CHUNK_RASTERBLOCK, [](FArchive& Ar) -> void
        {
            WriteChunk(Ar, FOdysseyFile::RasterBlock::CHUNK_RASTERBLOCK_ID, [](FArchive& InAr) -> void
            {
                FGuid Id = FGuid::NewGuid();
                InAr << Id;
            });
            WriteChunk(Ar, FOdysseyFile::RasterBlock::CHUNK_RASTERBLOCK_RESOLUTION, [](FArchive& InAr) -> void
            {
                int32 Width = 8;
                int32 Height = 4;
                InAr << Width;
                InAr << Height;
            });
            WriteChunk(Ar, 0x12345678, [](FArchive& InAr) -> void
            {
                uint32 Unknown = 7;
                InAr << Unknown;
            });
            WriteChunk(Ar, FOdysseyFile::RasterBlock::CHUNK_RASTERBLOCK_FORMAT, [](FArchive& InAr) -> void
            {
                int32 Format = ::ULIS::Format_BGRA8;
                InAr << Format;
            });
        });
        uint32 WrittenMarker = Marker;
        Writer << WrittenMarker;
    }
    return Bytes;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyLegacyRasterBlockChunkedReadTest, "Odyssey.Imaging.LegacyRasterBlock.ChunkedBlockIsReadToItsEnd", Odyssey::LegacyRasterBlockTests::TestFlags)
/**
 * A raster block saved in chunks is read up to its end, unknown chunks included; a block without pixels gives none.
 *
 * The pixels are bulk data loaded from the package file, which a memory archive cannot hold: that path is not covered here.
 */
bool FOdysseyLegacyRasterBlockChunkedReadTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::LegacyRasterBlockTests;
    UObject& Owner = *GetTransientPackage();
    const TArray<uint8> Bytes = MakeChunkedBlockBytes();

    FMemoryReader Reader(Bytes, true);
    const TSharedPtr<::ULIS::FBlock> Pixels = Odyssey::ReadLegacyRasterBlock(Reader, Owner);
    TestNull(TEXT("A raster block without bulk data gives no pixels"), Pixels.Get());
    uint32 ReadMarker = 0;
    Reader << ReadMarker;
    TestEqual(TEXT("The reader stops at the end of the raster block"), ReadMarker, Marker);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyLegacyRasterBlockNonLoadingArchiveTest, "Odyssey.Imaging.LegacyRasterBlock.NonLoadingArchiveIsLeftUntouched", Odyssey::LegacyRasterBlockTests::TestFlags)
/** An archive that does not load a saved object, as it saves or is not persistent, gives no pixels and is left as it is. */
bool FOdysseyLegacyRasterBlockNonLoadingArchiveTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::LegacyRasterBlockTests;
    UObject& Owner = *GetTransientPackage();

    TArray<uint8> Written;
    FMemoryWriter Writer(Written, true);
    const TSharedPtr<::ULIS::FBlock> SavedPixels = Odyssey::ReadLegacyRasterBlock(Writer, Owner);
    TestNull(TEXT("A saving archive gives no pixels"), SavedPixels.Get());
    TestEqual(TEXT("A saving archive is not written"), Written.Num(), 0);

    // A raster block is there to read: only the archive not being persistent keeps it from being read.
    const TArray<uint8> Bytes = MakeChunkedBlockBytes();
    FMemoryReader Transient(Bytes, false);
    const TSharedPtr<::ULIS::FBlock> TransientPixels = Odyssey::ReadLegacyRasterBlock(Transient, Owner);
    TestNull(TEXT("A non-persistent archive gives no pixels"), TransientPixels.Get());
    TestEqual(TEXT("A non-persistent archive is not read"), Transient.Tell(), int64(0));
    return true;
}

#endif
