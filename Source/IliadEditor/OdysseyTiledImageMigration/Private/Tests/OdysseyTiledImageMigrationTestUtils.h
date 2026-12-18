// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Transitional: remove these fixtures with the OdysseyTiledImageMigration module.

#pragma once

#include "CoreMinimal.h"
#include "AssetCompilingManager.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "HAL/FileManager.h"
#include "Interfaces/IPluginManager.h"
#include "ISourceControlModule.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "PackageTools.h"
#include "UObject/Package.h"

#include "OdysseyFrameRendererVersion.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace UE::OdysseyTiledImageMigration::Tests
{
/** The flags of the tests of the module. */
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** The tag a texture with raster layers is saved with, as a literal: renaming it makes every converted texture legacy again. */
inline const FName SavedRasterTag(TEXT("OdysseyRasterStorage"));

/** The value of SavedRasterTag, as a literal. */
constexpr FStringView SavedRasterValue = TEXTVIEW("TiledImage");

/** The tag an animation is saved with, as a literal: renaming it makes every converted animation legacy again. */
inline const FName SavedAnimationTag(TEXT("OdysseyAnimationImages"));

/** Returns the value an animation saved by this renderer is tagged with. */
[[nodiscard]] inline FString CreateRendererTagValue()
{
    const FGuid RendererVersion = FOdysseyFrameRendererVersion::GetCurrent();
    return RendererVersion.ToString(EGuidFormats::Digits);
}

/** The legacy brush stamp of the plugin the tests copy, relative to the plugin content directory. */
constexpr FStringView LegacyStampFile = TEXTVIEW("Brushes/_Common/Stamps/RGBA16/Penbrush/T_AAcircle_1024.uasset");

/**
 * The animation of the plugin the tests copy, relative to the plugin content directory. It was saved with one texture
 * per frame. The fixture must stay legacy: resaving it needs a frozen legacy fixture first.
 */
constexpr FStringView LegacyAnimationFile = TEXTVIEW("Animation2D/Crane/Crane_Animation.uasset");

/** Returns the file of a package of a mounted content root, e.g. of the sandbox of the test assets. */
[[nodiscard]] inline FString CreatePackageFilename(FStringView PackageName)
{
    const FString LongPackageName(PackageName);
    const FString& Extension = FPackageName::GetAssetPackageExtension();
    return FPackageName::LongPackageNameToFilename(LongPackageName, Extension);
}

/**
 * The sandbox of the test assets of the module: the folder Saved/Automation/Tmp/OdysseyTiledImageMigrationTests of the
 * project, mounted as a content root of its own for the lifetime of the sandbox, so that what a crashed run left there
 * is never seen as content of the project nor kept by the next test. A test creates its sandbox before the packages it
 * puts in it, and one sandbox at a time.
 */
class FTestAssetSandbox
{
public:
    /** Empties the folder and mounts it; adds an error to the test when the folder cannot be emptied. */
    explicit FTestAssetSandbox(FAutomationTestBase& InTest)
        : Test(InTest)
        , Root(TEXT("/OdysseyTiledImageMigrationTests/"))
        , Directory(CreateDirectoryName())
    {
        const bool bEmptied = EmptyDirectory();
        Test.TestTrue(TEXT("The sandbox of the test assets is empty before the test"), bEmptied);
        FPackageName::RegisterMountPoint(Root, Directory);
    }

    /** Empties the folder, then unmounts it; adds an error to the test when the folder cannot be emptied. */
    ~FTestAssetSandbox()
    {
        // The folder stays: the asset registry watches it until the unmount.
        const bool bEmptied = EmptyDirectory();
        Test.TestTrue(TEXT("The sandbox of the test assets is emptied after the test"), bEmptied);
        // Unmounting makes the asset registry forget the assets and the paths of the content root.
        FPackageName::UnRegisterMountPoint(Root, Directory);
    }

    /** Not copyable: the destructor unmounts the folder. */
    FTestAssetSandbox(const FTestAssetSandbox&) = delete;

    /** Not assignable, see the copy constructor. */
    FTestAssetSandbox& operator=(const FTestAssetSandbox&) = delete;

    /**
     * Returns the long package name of a package of the sandbox.
     * @param RelativeName The name of the package relative to the content root, e.g. "Folder/T_Texture".
     */
    [[nodiscard]] FString CreatePackageName(FStringView RelativeName) const
    {
        return Root + RelativeName;
    }

private:
    /** Returns the absolute folder of the sandbox, with a trailing slash. */
    [[nodiscard]] static FString CreateDirectoryName()
    {
        const FString TransientDirectory = FPaths::AutomationTransientDir();
        const FString RelativeDirectory = FPaths::Combine(TransientDirectory, TEXT("OdysseyTiledImageMigrationTests"));
        const FString FullDirectory = FPaths::ConvertRelativePathToFull(RelativeDirectory);
        return FullDirectory + TEXT("/");
    }

    /** Creates the folder when it does not exist, and deletes what it holds; false when something stays. */
    bool EmptyDirectory() const
    {
        IFileManager& FileManager = IFileManager::Get();
        bool bEmptied = FileManager.MakeDirectory(*Directory, /*Tree*/ true);
        TArray<FString> Files;
        TArray<FString> Subdirectories;
        FileManager.IterateDirectory(*Directory, [&Files, &Subdirectories](const TCHAR* Path, bool bIsDirectory) -> bool
        {
            if (bIsDirectory)
            {
                Subdirectories.Emplace(Path);
            }
            else
            {
                Files.Emplace(Path);
            }
            // Keeps iterating.
            return true;
        });

        for (const FString& File : Files)
        {
            const bool bDeleted = FileManager.Delete(*File, /*RequireExists*/ false, /*EvenReadOnly*/ true);
            bEmptied = bEmptied && bDeleted;
        }

        for (const FString& Subdirectory : Subdirectories)
        {
            const bool bDeleted = FileManager.DeleteDirectory(*Subdirectory, /*RequireExists*/ false, /*Tree*/ true);
            bEmptied = bEmptied && bDeleted;
        }
        return bEmptied;
    }

    /** The test the errors are added to. */
    FAutomationTestBase& Test;

    /** The content root the folder is mounted as, with a trailing slash. */
    const FString Root;

    /** The folder mounted as Root, see CreateDirectoryName(). */
    const FString Directory;
};

/**
 * A file of the content of the Odyssey plugin copied into the sandbox of the test assets as a package of its own
 * folder, and scanned by the asset registry. The copy, its folder and what the asset registry knows of them are
 * removed at destruction: the test unloads the package and deletes the other files of the folder first.
 */
class FCopiedFixturePackage
{
public:
    /**
     * Copies the file and scans the copy; adds an error to the test when the copy fails, see IsCopied().
     * @param Sandbox The sandbox the copy goes to, which must outlive the copy.
     * @param PluginContentFile The file to copy, relative to the content directory of the Odyssey plugin.
     * @param CopyName The package name of the copy relative to the sandbox, in a folder of its own: "Folder/Name".
     */
    FCopiedFixturePackage(FAutomationTestBase& InTest, const FTestAssetSandbox& Sandbox, FStringView PluginContentFile, FStringView CopyName)
        : Test(InTest)
        , PackageName(*Sandbox.CreatePackageName(CopyName))
        , Filename(CreatePackageFilename(PackageName.ToString()))
    {
        IPluginManager& PluginManager = IPluginManager::Get();
        const TSharedPtr<IPlugin> Plugin = PluginManager.FindPlugin(TEXT("Odyssey"));
        if (!Test.TestNotNull(TEXT("The Odyssey plugin is found"), Plugin.Get()))
        {
            return;
        }

        const FString ContentDir = Plugin->GetContentDir();
        const FString SourceFilename = FPaths::Combine(ContentDir, FString(PluginContentFile));
        IFileManager& FileManager = IFileManager::Get();
        const uint32 CopyResult = FileManager.Copy(*Filename, *SourceFilename);
        bCopied = Test.TestEqual(TEXT("The fixture is copied into the sandbox of the test assets"), CopyResult, uint32(COPY_OK));
        if (bCopied)
        {
            IAssetRegistry& Registry = IAssetRegistry::GetChecked();
            const TArray<FString> Filenames = { Filename };
            Registry.ScanFilesSynchronous(Filenames, /*bForceRescan*/ true);
        }
    }

    /** Deletes the copy and its folder, and removes them from the asset registry. */
    ~FCopiedFixturePackage()
    {
        IFileManager& FileManager = IFileManager::Get();
        const bool bFileDeleted = FileManager.Delete(*Filename, /*RequireExists*/ false, /*EvenReadOnly*/ true);
        Test.TestTrue(TEXT("The copy of the fixture is deleted"), bFileDeleted);
        const FString CopyDirectory = FPaths::GetPath(Filename);
        const bool bDirectoryDeleted = FileManager.DeleteDirectory(*CopyDirectory, /*RequireExists*/ false, /*Tree*/ false);
        Test.TestTrue(TEXT("The folder of the copy is deleted"), bDirectoryDeleted);
        IAssetRegistry& Registry = IAssetRegistry::GetChecked();
        const TArray<FString> Filenames = { Filename };
        Registry.ScanModifiedAssetFiles(Filenames);
        const FString LongPackageName = PackageName.ToString();
        const FString CopyPath = FPackageName::GetLongPackagePath(LongPackageName);
        Registry.RemovePath(CopyPath);
    }

    /** Not copyable: the destructor deletes the copy. */
    FCopiedFixturePackage(const FCopiedFixturePackage&) = delete;

    /** Not assignable: the destructor deletes the copy. */
    FCopiedFixturePackage& operator=(const FCopiedFixturePackage&) = delete;

    /** Returns true when the file was copied and scanned. */
    bool IsCopied() const
    {
        return bCopied;
    }

    /** Returns the long package name of the copy. */
    FName GetPackageName() const
    {
        return PackageName;
    }

    /** Returns the file of the copy. */
    const FString& GetFilename() const
    {
        return Filename;
    }

private:
    /** The test the errors are added to. */
    FAutomationTestBase& Test;

    /** Value of GetPackageName(). */
    const FName PackageName;

    /** Value of GetFilename(). */
    const FString Filename;

    /** Value of IsCopied(). */
    bool bCopied = false;
};

/** Returns true when the packages hold the given package name. */
template <typename PackageType>
[[nodiscard]] bool ContainsPackageNamed(TConstArrayView<PackageType> Packages, FName PackageName)
{
    return Packages.ContainsByPredicate([PackageName](const PackageType& Package) -> bool
    {
        return Package.PackageName == PackageName;
    });
}

/**
 * Skips a test that converts a copy of a fixture when source control is enabled: the conversion would check the copy
 * out or mark it for add, and leave it in a changelist once deleted. Adds the warning of the skip to the test.
 * @return True when the test must return without running.
 */
[[nodiscard]] inline bool SkipWhenSourceControlIsEnabled(FAutomationTestBase& Test)
{
    const ISourceControlModule& SourceControl = ISourceControlModule::Get();
    if (!SourceControl.IsEnabled())
    {
        return false;
    }

    Test.AddWarning(TEXT("SKIPPED: source control is enabled, the conversion would check the copy of the fixture out."));
    return true;
}

/** Unloads a package a test loaded or created, discarding its changes; adds an error to the test when it stays loaded. */
inline void UnloadTestPackage(FAutomationTestBase& Test, TNotNull<UPackage*> Package)
{
    // UnloadPackages() refuses dirty packages, and expects no object of the package to compile.
    Package->SetDirtyFlag(false);
    FAssetCompilingManager& CompilingManager = FAssetCompilingManager::Get();
    CompilingManager.FinishAllCompilation();
    CompilingManager.ProcessAsyncTasks();
    const TArray<UPackage*> Packages = { Package };
    UPackageTools::FUnloadPackageParams UnloadParams(Packages);
    UnloadParams.bResetTransBuffer = false;
    const bool bUnloaded = UPackageTools::UnloadPackages(UnloadParams);
    Test.TestTrue(TEXT("The test package is unloaded"), bUnloaded);
}

/**
 * Checks that the conversion unloaded a package it loaded, and unloads it otherwise, for the file of the package to
 * be deleted and for the next test not to find it loaded.
 */
inline void ExpectUnloadedByConversion(FAutomationTestBase& Test, FName PackageName)
{
    const FString LongPackageName = PackageName.ToString();
    UPackage* const Package = FindPackage(nullptr, *LongPackageName);
    Test.TestNull(TEXT("The conversion unloads the package it loaded"), Package);
    if (Package)
    {
        UnloadTestPackage(Test, Package);
    }
}
}

#endif
