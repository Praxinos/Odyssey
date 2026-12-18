// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileDiskCacheFile.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"

#include "Tests/OdysseyImagingTestUtils.h"

namespace Odyssey::ImagingCoreTileDiskCacheFileTests
{
using Odyssey::ImagingTests::CreateFilledCompressedBuffer;

constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/**
 * Returns a unique file path in the sandbox folder of the module; creates neither the file nor the folder.
 * For the tests that write nothing: a cache file creates its file only when it writes a buffer.
 */
FString MakeUnwrittenFilePath()
{
    const FString Directory = Odyssey::ImagingTests::FTestAssetSandbox::GetDirectoryPath();
    const FGuid UniqueId = FGuid::NewGuid();
    const FString FileName = UniqueId.ToString(EGuidFormats::Digits) + TEXT(".dat");
    return Directory + FileName;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileDiskCacheFileAppendAfterCloseTest, "Odyssey.Imaging.TileDiskCacheFile.AppendAfterCloseIsRefused", Odyssey::ImagingCoreTileDiskCacheFileTests::TestFlags)
/** Append() on a closed file is answered at once with an invalid location, with one warning. */
bool FOdysseyTileDiskCacheFileAppendAfterCloseTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTileDiskCacheFileTests;

    // The file is closed before any append, so it is never created: there is nothing to delete.
    const FString FilePath = MakeUnwrittenFilePath();

    FOdysseyTileDiskCacheFile File(FilePath);
    File.Close();

    AddExpectedMessage(TEXT("is closed"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
    const FCompressedBuffer LateBuffer = CreateFilledCompressedBuffer(1);
    const TFuture<FOdysseyTileDiskCacheLocation> LateLocation = File.Append(LateBuffer);
    const bool bLateReady = LateLocation.IsReady();
    TestTrue(TEXT("An append after Close is answered at once"), bLateReady);
    if (bLateReady)
    {
        const FOdysseyTileDiskCacheLocation LateAnswer = LateLocation.Get();
        const bool bLateWritten = LateAnswer.IsValid();
        TestFalse(TEXT("An append after Close fails"), bLateWritten);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileDiskCacheFileNullBufferTest, "Odyssey.Imaging.TileDiskCacheFile.AppendRefusesNullBuffer", Odyssey::ImagingCoreTileDiskCacheFileTests::TestFlags)
/** Append() answers a null buffer at once with an invalid location, and writes nothing. */
bool FOdysseyTileDiskCacheFileNullBufferTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTileDiskCacheFileTests;

    // A null buffer is never queued, so the file is never created: there is nothing to delete.
    const FString FilePath = MakeUnwrittenFilePath();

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileDiskCacheFileInvalidReadTest, "Odyssey.Imaging.TileDiskCacheFile.ReadOfInvalidLocationReturnsNullBuffer", Odyssey::ImagingCoreTileDiskCacheFileTests::TestFlags)
/** Read() of a default location, which is invalid, returns a null buffer, with one warning. */
bool FOdysseyTileDiskCacheFileInvalidReadTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTileDiskCacheFileTests;

    // Nothing is appended, so the file is never created: there is nothing to delete.
    const FString FilePath = MakeUnwrittenFilePath();
    const FOdysseyTileDiskCacheFile File(FilePath);
    AddExpectedMessage(TEXT("invalid location"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
    const FOdysseyTileDiskCacheLocation InvalidLocation;
    const FCompressedBuffer InvalidRead = File.Read(InvalidLocation);
    const bool bReadIsNull = InvalidRead.IsNull();
    TestTrue(TEXT("Reading an invalid location returns a null buffer"), bReadIsNull);
    return true;
}

#endif
