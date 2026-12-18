// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileDiskCacheFile.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Async/ParallelFor.h"
#include "GenericPlatform/GenericPlatformFile.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

#include "Tests/OdysseyImagingTestUtils.h"

namespace Odyssey::ImagingAssetsTileDiskCacheFileTests
{
using Odyssey::ImagingTests::CreateFilledCompressedBuffer;

constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** True when both buffers hold the same uncompressed bytes. */
bool HaveSameBytes(const FCompressedBuffer& InA, const FCompressedBuffer& InB)
{
    const FSharedBuffer A = InA.Decompress();
    const FSharedBuffer B = InB.Decompress();
    const FMemoryView ViewB = B.GetView();
    return A.GetView().EqualBytes(ViewB);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileDiskCacheFileAppendTest, "Odyssey.Imaging.TileDiskCacheFile.ConcurrentAppendsReadBackIdentical", Odyssey::ImagingAssetsTileDiskCacheFileTests::TestFlags)
/** Buffers appended from several threads are all written, and each one reads back identical at its location, also once the file is closed. */
bool FOdysseyTileDiskCacheFileAppendTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingAssetsTileDiskCacheFileTests;

    // Declared before the cache file, which is closed before the sandbox empties its folder.
    const Odyssey::ImagingTests::FTestAssetSandbox Sandbox;
    const FString FilePath = Sandbox.MakeFilePath(TEXT(".dat"));
    FOdysseyTileDiskCacheFile File(FilePath);

    constexpr int32 NumBuffers = 600;
    TArray<TFuture<FOdysseyTileDiskCacheLocation>> Locations;
    Locations.SetNum(NumBuffers);
    ParallelFor(NumBuffers, [&File, &Locations](int32 Index) -> void
    {
        const FCompressedBuffer Buffer = CreateFilledCompressedBuffer(Index % 200);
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
        const FCompressedBuffer Expected = CreateFilledCompressedBuffer(Index % 200);
        NumRead += !Buffer.IsNull() && HaveSameBytes(Buffer, Expected);
    }
    TestEqual(TEXT("Every buffer appended from several threads reads back identical"), NumRead, NumBuffers);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileDiskCacheFileCloseTest, "Odyssey.Imaging.TileDiskCacheFile.CloseWritesQueuedBuffers", Odyssey::ImagingAssetsTileDiskCacheFileTests::TestFlags)
/** Close() returns once every buffer queued before it is answered, each with a valid location. */
bool FOdysseyTileDiskCacheFileCloseTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingAssetsTileDiskCacheFileTests;

    // Declared before the cache file, which is closed before the sandbox empties its folder.
    const Odyssey::ImagingTests::FTestAssetSandbox Sandbox;
    const FString FilePath = Sandbox.MakeFilePath(TEXT(".dat"));

    TArray<TFuture<FOdysseyTileDiskCacheLocation>> Locations;
    {
        FOdysseyTileDiskCacheFile File(FilePath);
        Locations.Reserve(300);
        for (int32 Index = 0; Index < 300; ++Index)
        {
            const FCompressedBuffer Buffer = CreateFilledCompressedBuffer(Index % 100);
            Locations.Add(File.Append(Buffer));
        }
        File.Close();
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
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileDiskCacheFileFailureTest, "Odyssey.Imaging.TileDiskCacheFile.WriteFailure", Odyssey::ImagingAssetsTileDiskCacheFileTests::TestFlags)
/** When the file cannot be opened for writing, every queued buffer is answered with an invalid location. */
bool FOdysseyTileDiskCacheFileFailureTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingAssetsTileDiskCacheFileTests;

    // Declared before the cache file, which is closed before the sandbox empties its folder.
    const Odyssey::ImagingTests::FTestAssetSandbox Sandbox;
    // A directory with this name makes every open for writing fail.
    const FString FilePath = Sandbox.MakeFilePath(TEXT(".dat"));
    IFileManager::Get().MakeDirectory(*FilePath, true);

    FOdysseyTileDiskCacheFile File(FilePath);
    AddExpectedMessage(TEXT("Failed to cache tile buffers on disk"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);
    TArray<TFuture<FOdysseyTileDiskCacheLocation>> Locations;
    Locations.Reserve(10);
    for (int32 Index = 0; Index < 10; ++Index)
    {
        const FCompressedBuffer Buffer = CreateFilledCompressedBuffer(Index);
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
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileDiskCacheFileRecoveryTest, "Odyssey.Imaging.TileDiskCacheFile.AppendSucceedsAfterWriteFailure", Odyssey::ImagingAssetsTileDiskCacheFileTests::TestFlags)
/** A failed write is not remembered: once the file can be written again, the next buffer appended is written and reads back identical. */
bool FOdysseyTileDiskCacheFileRecoveryTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingAssetsTileDiskCacheFileTests;

    // Declared before the cache file, which is closed before the sandbox empties its folder.
    const Odyssey::ImagingTests::FTestAssetSandbox Sandbox;
    const FString FilePath = Sandbox.MakeFilePath(TEXT(".dat"));
    ON_SCOPE_EXIT
    {
        // Deletes the file even when the test left it read-only, before the sandbox empties its folder.
        IFileManager& FileManager = IFileManager::Get();
        FileManager.Delete(*FilePath, false, true, true);
    };
    FOdysseyTileDiskCacheFile File(FilePath);

    // A first buffer creates the file, so that it can be made read-only. Get() waits for the write.
    const FCompressedBuffer FirstBuffer = CreateFilledCompressedBuffer(1);
    const TFuture<FOdysseyTileDiskCacheLocation> FirstLocation = File.Append(FirstBuffer);
    const FOdysseyTileDiskCacheLocation FirstAnswer = FirstLocation.Get();
    const bool bFirstWritten = FirstAnswer.IsValid();
    if (!bFirstWritten)
    {
        AddError(TEXT("The first buffer is not written: there is no cache file to make read-only."));
        return false;
    }

    FPlatformFileManager& PlatformFileManager = FPlatformFileManager::Get();
    IPlatformFile& PlatformFile = PlatformFileManager.GetPlatformFile();
    const bool bMadeReadOnly = PlatformFile.SetReadOnly(*FilePath, true);
    if (!bMadeReadOnly)
    {
        AddError(TEXT("Cannot make the cache file read-only."));
        return false;
    }

    // A read-only file cannot be opened for writing: the single batch of this buffer fails, with one warning.
    AddExpectedMessage(TEXT("Failed to cache tile buffers on disk"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
    const FCompressedBuffer FailedBuffer = CreateFilledCompressedBuffer(2);
    const TFuture<FOdysseyTileDiskCacheLocation> FailedLocation = File.Append(FailedBuffer);
    const FOdysseyTileDiskCacheLocation FailedAnswer = FailedLocation.Get();
    const bool bFailedWritten = FailedAnswer.IsValid();
    TestFalse(TEXT("A buffer appended to a read-only file gets an invalid location"), bFailedWritten);

    const bool bMadeWritable = PlatformFile.SetReadOnly(*FilePath, false);
    if (!bMadeWritable)
    {
        AddError(TEXT("Cannot make the cache file writable again."));
        return false;
    }

    const FCompressedBuffer NextBuffer = CreateFilledCompressedBuffer(3);
    const TFuture<FOdysseyTileDiskCacheLocation> NextLocation = File.Append(NextBuffer);
    const FOdysseyTileDiskCacheLocation NextAnswer = NextLocation.Get();
    const bool bNextWritten = NextAnswer.IsValid();
    if (!TestTrue(TEXT("A buffer appended once the file is writable again is written"), bNextWritten))
    {
        return false;
    }

    const FCompressedBuffer Reloaded = File.Read(NextAnswer);
    const bool bReloadedIsNull = Reloaded.IsNull();
    if (!TestFalse(TEXT("The buffer written after the failure reads back"), bReloadedIsNull))
    {
        return false;
    }
    const bool bSameBytes = HaveSameBytes(Reloaded, NextBuffer);
    TestTrue(TEXT("The buffer written after the failure reads back identical"), bSameBytes);
    return true;
}

#endif
