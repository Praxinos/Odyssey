// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileDiskCacheFile.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Async/ParallelFor.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"

namespace Odyssey::TileDiskCacheFileTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** Returns a unique file path under Saved/Temp, whose directory exists; creates no file. */
FString CreateTestFilePath()
{
    const FString Directory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Temp"), TEXT("OdysseyTileDiskCacheFileTests"));
    IFileManager::Get().MakeDirectory(*Directory, true);
    const FString FileName = FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".dat");
    return FPaths::Combine(Directory, FileName);
}

/** A compressed buffer whose bytes all equal InValue, which also sets its size. */
FCompressedBuffer CreateBuffer(int32 InValue)
{
    FUniqueBuffer Raw = FUniqueBuffer::Alloc(1024 + InValue * 16);
    FMemory::Memset(Raw.GetData(), static_cast<uint8>(InValue), Raw.GetSize());
    const FSharedBuffer SharedRaw = Raw.MoveToShared();
    return FCompressedBuffer::Compress(SharedRaw);
}

/** True when both buffers hold the same uncompressed bytes. */
bool HaveSameBytes(const FCompressedBuffer& InA, const FCompressedBuffer& InB)
{
    const FSharedBuffer A = InA.Decompress();
    const FSharedBuffer B = InB.Decompress();
    const FMemoryView ViewB = B.GetView();
    return A.GetView().EqualBytes(ViewB);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileDiskCacheFileAppendTest, "Odyssey.Imaging.TileDiskCacheFile.AppendAndRead", Odyssey::TileDiskCacheFileTests::TestFlags)
bool FOdysseyTileDiskCacheFileAppendTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TileDiskCacheFileTests;

    const FString FilePath = CreateTestFilePath();
    ON_SCOPE_EXIT { IFileManager::Get().Delete(*FilePath, false, false, true); };
    FOdysseyTileDiskCacheFile File(FilePath);

    constexpr int32 NumBuffers = 600;
    TArray<TFuture<FOdysseyTileDiskCacheLocation>> Locations;
    Locations.SetNum(NumBuffers);
    ParallelFor(NumBuffers, [&File, &Locations](int32 Index) -> void
    {
        const FCompressedBuffer Buffer = CreateBuffer(Index % 200);
        Locations[Index] = File.Append(Buffer);
    });
    // Reads remain possible once the file is closed.
    File.Close();

    int32 NumRead = 0;
    for (int32 Index = 0; Index < NumBuffers; ++Index)
    {
        if (!Locations[Index].IsReady())
        {
            AddError(FString::Printf(TEXT("Buffer %d is not written after Close"), Index));
            continue;
        }

        const FOdysseyTileDiskCacheLocation Location = Locations[Index].Get();
        const FCompressedBuffer Buffer = File.Read(Location);
        const FCompressedBuffer Expected = CreateBuffer(Index % 200);
        NumRead += !Buffer.IsNull() && HaveSameBytes(Buffer, Expected);
    }
    TestEqual(TEXT("Every buffer appended from several threads reads back identical"), NumRead, NumBuffers);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileDiskCacheFileCloseTest, "Odyssey.Imaging.TileDiskCacheFile.Close", Odyssey::TileDiskCacheFileTests::TestFlags)
/** Close() writes every buffer queued before it, and an append after Close() is answered at once with an invalid location. */
bool FOdysseyTileDiskCacheFileCloseTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TileDiskCacheFileTests;

    const FString FilePath = CreateTestFilePath();
    ON_SCOPE_EXIT { IFileManager::Get().Delete(*FilePath, false, false, true); };

    TArray<TFuture<FOdysseyTileDiskCacheLocation>> Locations;
    TFuture<FOdysseyTileDiskCacheLocation> LateLocation;
    {
        FOdysseyTileDiskCacheFile File(FilePath);
        Locations.Reserve(300);
        for (int32 Index = 0; Index < 300; ++Index)
        {
            const FCompressedBuffer Buffer = CreateBuffer(Index % 100);
            Locations.Add(File.Append(Buffer));
        }
        File.Close();

        AddExpectedMessage(TEXT("is closed"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
        const FCompressedBuffer LateBuffer = CreateBuffer(1);
        LateLocation = File.Append(LateBuffer);
    }

    int32 NumNotReady = 0;
    int32 NumInvalid = 0;
    for (const TFuture<FOdysseyTileDiskCacheLocation>& Location : Locations)
    {
        if (!Location.IsReady())
        {
            ++NumNotReady;
            continue;
        }
        const FOdysseyTileDiskCacheLocation Answer = Location.Get();
        NumInvalid += !Answer.IsValid();
    }
    TestEqual(TEXT("Close answers every buffer queued before it"), NumNotReady, 0);
    TestEqual(TEXT("Close writes every buffer queued before it"), NumInvalid, 0);
    const bool bLateReady = LateLocation.IsReady();
    TestTrue(TEXT("An append after Close is answered at once"), bLateReady);
    if (bLateReady)
    {
        TestFalse(TEXT("An append after Close fails"), LateLocation.Get().IsValid());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileDiskCacheFileNullBufferTest, "Odyssey.Imaging.TileDiskCacheFile.AppendRefusesNullBuffer", Odyssey::TileDiskCacheFileTests::TestFlags)
/** Append() answers a null buffer at once with an invalid location, and writes nothing. */
bool FOdysseyTileDiskCacheFileNullBufferTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TileDiskCacheFileTests;

    const FString FilePath = CreateTestFilePath();
    ON_SCOPE_EXIT
    {
        IFileManager& FileManager = IFileManager::Get();
        FileManager.Delete(*FilePath, false, false, true);
    };

    FOdysseyTileDiskCacheFile File(FilePath);
    AddExpectedMessage(TEXT("its buffer is null"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
    const FCompressedBuffer NullBuffer;
    const TFuture<FOdysseyTileDiskCacheLocation> NullLocation = File.Append(NullBuffer);
    const bool bReady = NullLocation.IsReady();
    TestTrue(TEXT("A null buffer is answered at once"), bReady);
    if (bReady)
    {
        TestFalse(TEXT("A null buffer is refused"), NullLocation.Get().IsValid());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileDiskCacheFileFailureTest, "Odyssey.Imaging.TileDiskCacheFile.WriteFailure", Odyssey::TileDiskCacheFileTests::TestFlags)
bool FOdysseyTileDiskCacheFileFailureTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TileDiskCacheFileTests;

    // A directory with this name makes every open for writing fail.
    const FString FilePath = CreateTestFilePath();
    IFileManager::Get().MakeDirectory(*FilePath, true);
    ON_SCOPE_EXIT { IFileManager::Get().DeleteDirectory(*FilePath, false, true); };

    FOdysseyTileDiskCacheFile File(FilePath);
    AddExpectedMessage(TEXT("Failed to cache tile buffers on disk"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);
    AddExpectedMessage(TEXT("invalid location"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
    TArray<TFuture<FOdysseyTileDiskCacheLocation>> Locations;
    Locations.Reserve(10);
    for (int32 Index = 0; Index < 10; ++Index)
    {
        const FCompressedBuffer Buffer = CreateBuffer(Index);
        Locations.Add(File.Append(Buffer));
    }
    File.Close();

    int32 NumNotReady = 0;
    int32 NumValid = 0;
    for (const TFuture<FOdysseyTileDiskCacheLocation>& Location : Locations)
    {
        if (!Location.IsReady())
        {
            ++NumNotReady;
            continue;
        }
        const FOdysseyTileDiskCacheLocation Answer = Location.Get();
        NumValid += Answer.IsValid();
    }
    TestEqual(TEXT("A failed write answers every queued buffer"), NumNotReady, 0);
    TestEqual(TEXT("A failed write answers every queued buffer with an invalid location"), NumValid, 0);
    const FCompressedBuffer InvalidRead = File.Read(FOdysseyTileDiskCacheLocation());
    TestTrue(TEXT("Reading an invalid location returns a null buffer"), InvalidRead.IsNull());
    return true;
}

#endif
