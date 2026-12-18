// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileManager.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/PlatformProcess.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"

namespace Odyssey::ImagingCoreTileCacheSessionTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileCacheModuleSessionTest, "Odyssey.Imaging.TileCacheSession.ModuleStartsSession", Odyssey::ImagingCoreTileCacheSessionTests::TestFlags)
/** The module starts the cache session of this process, in a directory of its own under Saved/Temp/OdysseyTileManager. */
bool FOdysseyTileCacheModuleSessionTest::RunTest(const FString& Parameters)
{
    const FString CachePath = FOdysseyTileManager::GetDiskCachePath();
    if (!TestFalse(TEXT("The module started the session"), CachePath.IsEmpty()))
    {
        return false;
    }

    const FString SessionDirectory = FPaths::GetPath(CachePath);
    const FString SavedDirectory = FPaths::ProjectSavedDir();
    const FString SharedDirectory = FPaths::Combine(SavedDirectory, TEXT("Temp"), TEXT("OdysseyTileManager"));
    TestTrue(TEXT("The cache is in a session subdirectory"), FPaths::IsSamePath(FPaths::GetPath(SessionDirectory), SharedDirectory));
    const uint32 CurrentProcessId = FPlatformProcess::GetCurrentProcessId();
    const FString ProcessId = FString::Printf(TEXT("-%u-"), CurrentProcessId);
    TestTrue(TEXT("The session name holds the process id"), FPaths::GetCleanFilename(SessionDirectory).Contains(ProcessId));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
