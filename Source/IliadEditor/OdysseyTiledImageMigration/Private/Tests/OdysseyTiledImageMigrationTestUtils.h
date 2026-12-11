// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Transitional: remove these fixtures with the OdysseyTiledImageMigration module.

#pragma once

#include "CoreMinimal.h"
#include "AssetCompilingManager.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "HAL/FileManager.h"
#include "Interfaces/IPluginManager.h"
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

/** Returns the file of a package of the project. */
[[nodiscard]] inline FString CreatePackageFilename(FStringView PackageName)
{
    const FString LongPackageName(PackageName);
    const FString& Extension = FPackageName::GetAssetPackageExtension();
    return FPackageName::LongPackageNameToFilename(LongPackageName, Extension);
}

/**
 * A file of the content of the Odyssey plugin copied into the project as a package of its own folder, and scanned by
 * the asset registry. The copy, its folder and what the asset registry knows of them are removed at destruction: the
 * test unloads the package and deletes the other files of the folder first.
 */
class FCopiedFixturePackage
{
public:
    /**
     * Copies the file and scans the copy; adds an error to the test when the copy fails, see IsCopied().
     * @param PluginContentFile The file to copy, relative to the content directory of the Odyssey plugin.
     * @param CopyPackageName The long package name of the copy, in a folder of the project no other content uses.
     */
    FCopiedFixturePackage(FAutomationTestBase& InTest, FStringView PluginContentFile, FStringView CopyPackageName)
        : Test(InTest)
        , PackageName(CopyPackageName)
        , Filename(CreatePackageFilename(CopyPackageName))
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
        bCopied = Test.TestEqual(TEXT("The fixture is copied into the project"), CopyResult, uint32(COPY_OK));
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
