// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileDiskCacheDirectory.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

#include "Tests/OdysseyImagingTestUtils.h"
#include "Tests/OdysseyTileCacheSessionTestWorker.h"

struct FOdysseyTileCacheSessionTestAccess
{
    static void DisableLocking(FOdysseyTileDiskCacheDirectory& Session)
    {
        Session.AcquireLock = [](const FString&) -> TUniquePtr<UE::FPlatformSystemWideMutex>
        {
            return nullptr;
        };
    }
};

namespace Odyssey::TileCacheTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

// Test-only subprocess mode runs before the editor starts ticking. The parent can kill it without running destructors.
bool RunWorkerIfRequested()
{
    FString Root;
    if (!FParse::Value(FCommandLine::Get(), TEXT("OdysseyTileCacheWorkerRoot="), Root))
    {
        return false;
    }

    FOdysseyTileDiskCacheDirectory Session(Root);
    Session.Initialize();
    if (!Session.HasSessionLock())
    {
        FPlatformMisc::RequestExitWithStatus(true, 2);
        return true;
    }

    const FString ReadyFile = FPaths::Combine(Root, TEXT("Worker.ready"));
    const FString PendingReadyFile = ReadyFile + TEXT(".pending");
    if (!FFileHelper::SaveStringToFile(TEXT("cache payload"), *Session.GetCacheFilePath())
        || !FFileHelper::SaveStringToFile(Session.GetCacheFilePath(), *PendingReadyFile)
        || !IFileManager::Get().Move(*ReadyFile, *PendingReadyFile))
    {
        FPlatformMisc::RequestExitWithStatus(true, 3);
        return true;
    }

    // The parent kills the worker; the deadline only bounds an orphaned worker.
    const double Deadline = FPlatformTime::Seconds() + 120.0;
    while (FPlatformTime::Seconds() < Deadline)
    {
        FPlatformProcess::Sleep(0.02f);
    }
    FPlatformMisc::RequestExitWithStatus(true, 0);
    return true;
}

class FSessionFixture
{
public:
    /**
     * Creates the root of the sessions of a test: a new folder of the sandbox, whose path is absolute as the worker
     * process needs. The sandbox must outlive this fixture, which stops its worker before the folder is emptied.
     */
    explicit FSessionFixture(const Odyssey::ImagingTests::FTestAssetSandbox& Sandbox)
    {
        const FGuid RootGuid = FGuid::NewGuid();
        const FString RootName = RootGuid.ToString(EGuidFormats::Digits);
        Root = Sandbox.MakeSubfolder(RootName);
    }

    ~FSessionFixture()
    {
        StopWorker();
        IFileManager::Get().DeleteDirectory(*Root, false, true);
    }

    bool StartWorker(FAutomationTestBase& Test)
    {
        const FString Args = FString::Printf(
            TEXT("\"%s\" -unattended -nullrhi -nosound -nosplash -nop4 -NoAssetRegistryCache -OdysseyTileCacheWorkerRoot=\"%s\" -abslog=\"%s\""),
            *FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath()), *Root, *FPaths::Combine(Root, TEXT("Worker.log")));
        Worker = FPlatformProcess::CreateProc(FPlatformProcess::ExecutablePath(), *Args, false, true, true,
            nullptr, 0, nullptr, nullptr);
        if (!Test.TestTrue(TEXT("Start cache worker"), Worker.IsValid()))
        {
            return false;
        }

        const FString ReadyFile = FPaths::Combine(Root, TEXT("Worker.ready"));
        const double Deadline = FPlatformTime::Seconds() + 45.0;
        bool bReady = false;
        while (FPlatformProcess::IsProcRunning(Worker) && FPlatformTime::Seconds() < Deadline)
        {
            if (IFileManager::Get().FileExists(*ReadyFile)
                && FFileHelper::LoadFileToString(WorkerCachePath, *ReadyFile) && !WorkerCachePath.IsEmpty())
            {
                bReady = true;
                break;
            }
            FPlatformProcess::Sleep(0.02f);
        }
        if (!bReady)
        {
            FString WorkerLog;
            FFileHelper::LoadFileToString(WorkerLog, *FPaths::Combine(Root, TEXT("Worker.log")));
            Test.AddError(TEXT("Cache worker failed to become ready. Log tail:\n") + WorkerLog.Right(6000));
        }
        return Test.TestTrue(TEXT("Worker acquired its lock and published its cache"), bReady);
    }

    void StopWorker()
    {
        if (Worker.IsValid())
        {
            FPlatformProcess::TerminateProc(Worker);
            FPlatformProcess::WaitForProc(Worker);
            FPlatformProcess::CloseProc(Worker);
            Worker.Reset();
        }
    }

    FString Root;
    FString WorkerCachePath;
    FProcHandle Worker;
};

/**
 * Creates, under the root of a fixture, an unlocked directory with the name of a managed session: what a session that
 * ended without cleaning up leaves behind.
 * @return The path of the directory, empty with an error on the test when it cannot be created.
 */
[[nodiscard]] FString MakeAbandonedSessionDirectory(FAutomationTestBase& Test, const FString& Root)
{
    const FGuid SessionGuid = FGuid::NewGuid();
    const FString Guid = SessionGuid.ToString(EGuidFormats::Digits);
    const FString Directory = FPaths::Combine(Root, TEXT("Session-v1-0-") + Guid);
    IFileManager& FileManager = IFileManager::Get();
    FileManager.MakeDirectory(*Directory, true);
    if (!FileManager.DirectoryExists(*Directory))
    {
        Test.AddError(FString::Printf(TEXT("Cannot create the abandoned session directory %s"), *Directory));
        return FString();
    }
    return Directory;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileCacheLiveSessionTest, "Odyssey.Imaging.TileCacheSession.CleanupPreservesLiveSession", Odyssey::TileCacheTests::TestFlags)
/** The cleanup a session runs when it starts keeps the cache of every session still alive, of another process or of this one. */
bool FOdysseyTileCacheLiveSessionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TileCacheTests;
    const Odyssey::ImagingTests::FTestAssetSandbox Sandbox;
    FSessionFixture Fixture(Sandbox);
    if (!Fixture.StartWorker(*this))
    {
        return false;
    }

    // A session cleans up only when it owns its lock: without it, the caches would survive for the wrong reason.
    FOdysseyTileDiskCacheDirectory FirstCleaner(Fixture.Root);
    FirstCleaner.Initialize();
    if (!TestTrue(TEXT("Parent acquired a session lock"), FirstCleaner.HasSessionLock()))
    {
        return false;
    }
    TestTrue(TEXT("A running process's cache survives cleanup"), IFileManager::Get().FileExists(*Fixture.WorkerCachePath));

    const FString FirstCleanerCachePath = FirstCleaner.GetCacheFilePath();
    const bool bPayloadSaved = FFileHelper::SaveStringToFile(TEXT("live parent"), *FirstCleanerCachePath);
    if (!TestTrue(TEXT("Create parent cache payload"), bPayloadSaved))
    {
        return false;
    }
    FOdysseyTileDiskCacheDirectory SecondCleaner(Fixture.Root);
    SecondCleaner.Initialize();
    const bool bSecondCleanerHasLock = SecondCleaner.HasSessionLock();
    if (!TestTrue(TEXT("A second session of this process acquired a session lock"), bSecondCleanerHasLock))
    {
        return false;
    }
    IFileManager& FileManager = IFileManager::Get();
    const bool bFirstCleanerCacheExists = FileManager.FileExists(*FirstCleanerCachePath);
    TestTrue(TEXT("Cleanup preserves another live session"), bFirstCleanerCacheExists);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileCacheCrashedSessionTest, "Odyssey.Imaging.TileCacheSession.NextSessionRemovesCrashedSession", Odyssey::TileCacheTests::TestFlags)
/** The next session to start removes the directory a killed process left behind. */
bool FOdysseyTileCacheCrashedSessionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TileCacheTests;
    const Odyssey::ImagingTests::FTestAssetSandbox Sandbox;
    FSessionFixture Fixture(Sandbox);
    if (!Fixture.StartWorker(*this))
    {
        return false;
    }

    Fixture.StopWorker(); // No Finalize, destructors or crash callbacks execute in the child.
    IFileManager& FileManager = IFileManager::Get();
    const bool bCrashLeftCache = FileManager.FileExists(*Fixture.WorkerCachePath);
    if (!bCrashLeftCache)
    {
        AddError(TEXT("Crash leaves a cache to reclaim: the cache file of the killed worker is missing, so there is nothing for the next session to remove."));
        return false;
    }

    // A session cleans up only when it owns its lock.
    FOdysseyTileDiskCacheDirectory NextSession(Fixture.Root);
    NextSession.Initialize();
    const bool bNextSessionHasLock = NextSession.HasSessionLock();
    if (!TestTrue(TEXT("The next session acquired a session lock"), bNextSessionHasLock))
    {
        return false;
    }
    const FString WorkerDirectory = FPaths::GetPath(Fixture.WorkerCachePath);
    const bool bWorkerDirectoryExists = FileManager.DirectoryExists(*WorkerDirectory);
    TestFalse(TEXT("Next launch removes the crashed process's directory"), bWorkerDirectoryExists);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileCacheLockFailureTest, "Odyssey.Imaging.TileCacheSession.LockFailureGivesUnmanagedSession", Odyssey::TileCacheTests::TestFlags)
/** A session whose lock fails owns nothing: it is named as unmanaged and it reclaims no abandoned directory. */
bool FOdysseyTileCacheLockFailureTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TileCacheTests;
    const Odyssey::ImagingTests::FTestAssetSandbox Sandbox;
    FSessionFixture Fixture(Sandbox);
    const FString AbandonedDirectory = MakeAbandonedSessionDirectory(*this, Fixture.Root);
    if (AbandonedDirectory.IsEmpty())
    {
        return false;
    }

    FOdysseyTileDiskCacheDirectory Unmanaged(Fixture.Root);
    FOdysseyTileCacheSessionTestAccess::DisableLocking(Unmanaged);
    AddExpectedMessage(TEXT("Interprocess locking unavailable"), ELogVerbosity::Warning);
    Unmanaged.Initialize();
    TestFalse(TEXT("Failed locking does not claim ownership"), Unmanaged.HasSessionLock());
    TestTrue(TEXT("Failed locking preserves abandoned directories"), IFileManager::Get().DirectoryExists(*AbandonedDirectory));
    TestTrue(TEXT("Unmanaged session is explicitly marked"), FPaths::GetCleanFilename(FPaths::GetPath(Unmanaged.GetCacheFilePath())).StartsWith(TEXT("Unmanaged-v1-")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileCacheAbandonedCleanupTest, "Odyssey.Imaging.TileCacheSession.CleanupRemovesAbandonedManagedSessionsOnly", Odyssey::TileCacheTests::TestFlags)
/**
 * The cleanup of a session that owns its lock removes the abandoned directories of managed sessions only: a directory
 * with another name and the directory of an unmanaged session stay.
 */
bool FOdysseyTileCacheAbandonedCleanupTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TileCacheTests;
    const Odyssey::ImagingTests::FTestAssetSandbox Sandbox;
    FSessionFixture Fixture(Sandbox);
    const FString AbandonedDirectory = MakeAbandonedSessionDirectory(*this, Fixture.Root);
    if (AbandonedDirectory.IsEmpty())
    {
        return false;
    }
    IFileManager& FileManager = IFileManager::Get();
    const FString LegacyDirectory = FPaths::Combine(Fixture.Root, TEXT("old-session-without-ownership-protocol"));
    FileManager.MakeDirectory(*LegacyDirectory, true);

    // A session whose lock failed: its directory is not the one of a managed session.
    FOdysseyTileDiskCacheDirectory Unmanaged(Fixture.Root);
    FOdysseyTileCacheSessionTestAccess::DisableLocking(Unmanaged);
    AddExpectedMessage(TEXT("Interprocess locking unavailable"), ELogVerbosity::Warning);
    Unmanaged.Initialize();
    const FString& UnmanagedCachePath = Unmanaged.GetCacheFilePath();
    const FString UnmanagedDirectory = FPaths::GetPath(UnmanagedCachePath);

    FOdysseyTileDiskCacheDirectory Cleaner(Fixture.Root);
    Cleaner.Initialize();
    if (!TestTrue(TEXT("Platform supports interprocess locking"), Cleaner.HasSessionLock()))
    {
        return false;
    }
    const bool bAbandonedDirectoryExists = FileManager.DirectoryExists(*AbandonedDirectory);
    TestFalse(TEXT("Owned cleanup removes abandoned managed directories"), bAbandonedDirectoryExists);
    const bool bLegacyDirectoryExists = FileManager.DirectoryExists(*LegacyDirectory);
    TestTrue(TEXT("Cleanup preserves legacy directories"), bLegacyDirectoryExists);
    const bool bUnmanagedDirectoryExists = FileManager.DirectoryExists(*UnmanagedDirectory);
    TestTrue(TEXT("Cleanup preserves unlocked unmanaged sessions"), bUnmanagedDirectoryExists);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileCacheFinalizeTest, "Odyssey.Imaging.TileCacheSession.FinalizeRemovesOwnDirectory", Odyssey::TileCacheTests::TestFlags)
/** Finalize() removes the directory the session created when it was initialized. */
bool FOdysseyTileCacheFinalizeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TileCacheTests;
    const Odyssey::ImagingTests::FTestAssetSandbox Sandbox;
    FSessionFixture Fixture(Sandbox);
    FOdysseyTileDiskCacheDirectory Session(Fixture.Root);
    Session.Initialize();
    if (!TestTrue(TEXT("Platform supports interprocess locking"), Session.HasSessionLock()))
    {
        return false;
    }

    const FString& SessionCachePath = Session.GetCacheFilePath();
    const FString SessionDirectory = FPaths::GetPath(SessionCachePath);
    IFileManager& FileManager = IFileManager::Get();
    if (!FileManager.DirectoryExists(*SessionDirectory))
    {
        AddError(FString::Printf(TEXT("The session did not create its directory %s: there is nothing for Finalize() to remove."), *SessionDirectory));
        return false;
    }

    Session.Finalize();
    const bool bSessionDirectoryExists = FileManager.DirectoryExists(*SessionDirectory);
    TestFalse(TEXT("Normal cleanup removes its own directory"), bSessionDirectoryExists);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
