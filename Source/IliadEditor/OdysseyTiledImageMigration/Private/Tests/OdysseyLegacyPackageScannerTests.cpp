// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Transitional: remove these tests with the OdysseyTiledImageMigration module, once the legacy raster storage is no longer read.

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "HAL/FileManager.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"

#include "OdysseyLegacyAssetGroup.h"
#include "OdysseyLegacyPackageScanner.h"
#include "OdysseyRasterStorageTag.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace UE::OdysseyTiledImageMigration::Tests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
/** The folder the test scans synchronously. */
constexpr FStringView StampsPath = TEXTVIEW("/Odyssey/Brushes/_Common/Stamps/RGBA16/Penbrush");
/** The legacy brush stamps shipped with the plugin, used as fixtures. */
const FName LegacyStampA(TEXT("/Odyssey/Brushes/_Common/Stamps/RGBA16/Penbrush/T_AAcircle_1024"));
const FName LegacyStampB(TEXT("/Odyssey/Brushes/_Common/Stamps/RGBA16/Penbrush/T_noAACircle_1024"));
/** A plain texture of the same folder, without raster layers. */
const FName PlainTexture(TEXT("/Odyssey/Brushes/_Common/Stamps/RGBA16/Penbrush/T_AAcircle_0001"));

/** Returns package data importing the given classes. */
[[nodiscard]] FAssetPackageData CreatePackageData(TConstArrayView<const TCHAR*> ImportedClasses)
{
    FAssetPackageData PackageData;
    PackageData.ImportedClasses.Reserve(ImportedClasses.Num());
    for (const TCHAR* ImportedClass : ImportedClasses)
    {
        PackageData.ImportedClasses.Add(FName(ImportedClass));
    }
    return PackageData;
}

/** Returns the data of a texture asset, with the given tags. */
[[nodiscard]] FAssetData CreateAssetData(FAssetDataTagMap Tags)
{
    const FTopLevelAssetPath TextureClass(TEXT("/Script/Engine"), TEXT("Texture2D"));
    const FName PackageName(TEXT("/Game/Test/T_Asset"));
    const FName PackagePath(TEXT("/Game/Test"));
    const FName AssetName(TEXT("T_Asset"));
    return FAssetData(PackageName, PackagePath, AssetName, TextureClass, MoveTemp(Tags));
}

/** Returns true when the packages hold the given package name. */
bool ContainsPackage(TConstArrayView<FOdysseyLegacyPackage> Packages, FName PackageName)
{
    return Packages.ContainsByPredicate([PackageName](const FOdysseyLegacyPackage& Package) -> bool
    {
        return Package.PackageName == PackageName;
    });
}

/** Returns the legacy package of a list with the given package name, or null. */
const FOdysseyLegacyPackage* FindLegacyPackage(TConstArrayView<FOdysseyLegacyPackage> Packages, FName PackageName)
{
    return Packages.FindByPredicate([PackageName](const FOdysseyLegacyPackage& Package) -> bool
    {
        return Package.PackageName == PackageName;
    });
}

/** Synthetic legacy packages of the project, of the Odyssey plugin, of an engine plugin and of the engine content. */
struct FGroupingFixture
{
    /** The plugin installed in the engine whose content holds a package. */
    TSharedPtr<IPlugin> EnginePlugin;
    /** The Odyssey plugin, whose content holds a package. */
    TSharedPtr<IPlugin> OdysseyPlugin;
    /** The packages to group, unsorted. */
    TArray<FOdysseyLegacyPackage> Packages;
    /** The project package given first in Packages. */
    FName ProjectPackageB;
    /** The project package given last in Packages, whose name sorts before ProjectPackageB. */
    FName ProjectPackageA;
    /** The package of the engine content, under a mount point that is neither the project nor a plugin. */
    FName EnginePackage;
    /** The file size of ProjectPackageB. */
    static constexpr int64 ProjectSizeB = 5;
    /** The file size of ProjectPackageA. */
    static constexpr int64 ProjectSizeA = 10;
    /** The file size of the package of the Odyssey plugin. */
    static constexpr int64 OdysseySize = 7;
    /** The file size of the package of the engine plugin. */
    static constexpr int64 EnginePluginSize = 3;
    /** The file size of EnginePackage. */
    static constexpr int64 EngineSize = 100;
};

/** Returns true when the packages under the mounted content path of a plugin have the plugin name as mount point. */
bool IsMountedUnderItsName(const IPlugin& Plugin)
{
    const FString PackageName = Plugin.GetMountedAssetPath() + TEXT("T_Fixture");
    const FName MountPoint = FPackageName::GetPackageMountPoint(PackageName);
    const FString& PluginName = Plugin.GetName();
    return MountPoint == FName(*PluginName);
}

/** Returns an enabled plugin installed in the engine, with content mounted under its name, other than Odyssey; null when none is. */
TSharedPtr<IPlugin> FindEnginePluginWithContent()
{
    IPluginManager& PluginManager = IPluginManager::Get();
    const TArray<TSharedRef<IPlugin>> Plugins = PluginManager.GetEnabledPluginsWithContent();
    for (const TSharedRef<IPlugin>& Plugin : Plugins)
    {
        const bool bEngine = Plugin->GetLoadedFrom() == EPluginLoadedFrom::Engine;
        const bool bOdyssey = Plugin->GetName() == TEXT("Odyssey");
        if (bEngine && !bOdyssey && IsMountedUnderItsName(*Plugin))
        {
            return Plugin;
        }
    }
    return nullptr;
}

/** Builds the synthetic packages; adds an error and returns false when the plugins they need are not found. */
bool CreateGroupingFixture(FAutomationTestBase& Test, FGroupingFixture& OutFixture)
{
    IPluginManager& PluginManager = IPluginManager::Get();
    OutFixture.OdysseyPlugin = PluginManager.FindPlugin(TEXT("Odyssey"));
    if (!Test.TestNotNull(TEXT("The Odyssey plugin is found"), OutFixture.OdysseyPlugin.Get()))
    {
        return false;
    }

    // The editor always enables engine plugins with content.
    OutFixture.EnginePlugin = FindEnginePluginWithContent();
    if (!Test.TestNotNull(TEXT("An engine plugin with content is enabled"), OutFixture.EnginePlugin.Get()))
    {
        return false;
    }

    OutFixture.ProjectPackageB = FName(TEXT("/Game/OdysseyTests/T_B"));
    OutFixture.ProjectPackageA = FName(TEXT("/Game/OdysseyTests/T_A"));
    OutFixture.EnginePackage = FName(TEXT("/Engine/OdysseyTests/T_Engine"));
    const FString EnginePluginPackage = OutFixture.EnginePlugin->GetMountedAssetPath() + TEXT("T_Fixture");
    const FString OdysseyPackage = OutFixture.OdysseyPlugin->GetMountedAssetPath() + TEXT("T_Fixture");
    // Unsorted, with the project packages out of name order.
    OutFixture.Packages = {
        { OutFixture.ProjectPackageB, FGroupingFixture::ProjectSizeB },
        { FName(*EnginePluginPackage), FGroupingFixture::EnginePluginSize },
        { OutFixture.EnginePackage, FGroupingFixture::EngineSize },
        { FName(*OdysseyPackage), FGroupingFixture::OdysseySize },
        { OutFixture.ProjectPackageA, FGroupingFixture::ProjectSizeA },
    };
    return true;
}

/** Returns the group of a list with the given mount point, or null. */
const FOdysseyLegacyAssetGroup* FindGroup(TConstArrayView<FOdysseyLegacyAssetGroup> Groups, FName MountPoint)
{
    return Groups.FindByPredicate([MountPoint](const FOdysseyLegacyAssetGroup& Group) -> bool
    {
        return Group.MountPoint == MountPoint;
    });
}

/** Returns the mount point of the content of a plugin. */
FName GetMountPoint(const IPlugin& Plugin)
{
    const FString& PluginName = Plugin.GetName();
    return FName(*PluginName);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyHoldsRasterOwnersTest, "Odyssey.TiledImageMigration.HoldsRasterOwners", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A package holds raster owners when it imports a raster layer or cell class, under its current or its redirected name. */
bool FOdysseyHoldsRasterOwnersTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TiledImageMigration;
    using namespace UE::OdysseyTiledImageMigration::Tests;
    const TArray<const UClass*> OwnerClasses = GetRasterOwnerClasses();

    const FAssetPackageData Layer = CreatePackageData({ TEXT("/Script/Engine.Texture2D"), TEXT("/Script/OdysseyTexture.OdysseyTextureLayerImageRaster") });
    TestTrue(TEXT("A package with a raster layer holds raster owners"), HoldsRasterOwners(Layer, OwnerClasses));

    // The cells moved from OdysseyAnimation to OdysseyAnimationEditor; BaseOdyssey.ini redirects the former name.
    const FAssetPackageData OldCell = CreatePackageData({ TEXT("/Script/OdysseyAnimation.OdysseyAnimationCellImageRaster") });
    TestTrue(TEXT("A raster cell saved under its former class name is a raster owner"), HoldsRasterOwners(OldCell, OwnerClasses));

    const FAssetPackageData Plain = CreatePackageData({ TEXT("/Script/Engine.Texture2D"), TEXT("/Script/Engine.AssetImportData") });
    TestFalse(TEXT("A package without raster layer or cell holds no raster owner"), HoldsRasterOwners(Plain, OwnerClasses));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyHasRasterStorageTagTest, "Odyssey.TiledImageMigration.HasRasterStorageTag", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The raster storage tag of one asset marks its whole package. */
bool FOdysseyHasRasterStorageTagTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TiledImageMigration;
    using namespace UE::OdysseyTiledImageMigration::Tests;
    const FAssetData Untagged = CreateAssetData(FAssetDataTagMap());
    // HasRasterStorageTag() only looks for the key: the value written by the tag writer is set here, but any value marks the package.
    FAssetDataTagMap Tags;
    Tags.Add(RasterStorageTag, FString(RasterStorageTiledImage));
    const FAssetData Tagged = CreateAssetData(MoveTemp(Tags));

    const FAssetData UntaggedAssets[] = { Untagged };
    TestFalse(TEXT("A package whose assets lack the tag is not marked"), HasRasterStorageTag(UntaggedAssets));
    const FAssetData MixedAssets[] = { Untagged, Tagged };
    TestTrue(TEXT("A package with one tagged asset is marked"), HasRasterStorageTag(MixedAssets));
    TestFalse(TEXT("A package without asset is not marked"), HasRasterStorageTag({}));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyFindLegacyPackagesTest, "Odyssey.TiledImageMigration.FindLegacyPackages", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The legacy brush stamps of the plugin are found in the asset registry, with their size, and a plain texture is not.
 * The grouping of the packages is tested on synthetic packages by Odyssey.TiledImageMigration.LegacyAssetGroups.
 */
bool FOdysseyFindLegacyPackagesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TiledImageMigration;
    using namespace UE::OdysseyTiledImageMigration::Tests;
    IAssetRegistry& Registry = IAssetRegistry::GetChecked();
    const TArray<FString> Paths = { FString(StampsPath) };
    Registry.ScanPathsSynchronous(Paths, /*bForceRescan*/ false);

    // The fixtures must stay legacy: resaving the stamps needs a frozen legacy fixture for this test first.
    const TArray<const UClass*> OwnerClasses = GetRasterOwnerClasses();
    const bool bStampALegacy = IsLegacyPackage(LegacyStampA, OwnerClasses);
    const bool bStampBLegacy = IsLegacyPackage(LegacyStampB, OwnerClasses);
    const bool bFixtureALegacy = TestTrue(TEXT("The first fixture stamp of the Odyssey plugin is legacy"), bStampALegacy);
    const bool bFixtureBLegacy = TestTrue(TEXT("The second fixture stamp of the Odyssey plugin is legacy"), bStampBLegacy);
    const TOptional<FAssetPackageData> PlainData = Registry.GetAssetPackageDataCopy(PlainTexture);
    const bool bPlainKnown = TestTrue(TEXT("The registry knows the plain fixture texture"), PlainData.IsSet());
    if (!bFixtureALegacy || !bFixtureBLegacy || !bPlainKnown)
    {
        return false;
    }

    TestFalse(TEXT("A plain texture is not legacy"), IsLegacyPackage(PlainTexture, OwnerClasses));
    const TArray<FOdysseyLegacyPackage> Packages = FindLegacyPackages(OwnerClasses);
    const FOdysseyLegacyPackage* const FoundA = FindLegacyPackage(Packages, LegacyStampA);
    TestNotNull(TEXT("The first legacy stamp is found"), FoundA);
    TestTrue(TEXT("The second legacy stamp is found"), ContainsPackage(Packages, LegacyStampB));
    TestFalse(TEXT("A plain texture is not found"), ContainsPackage(Packages, PlainTexture));

    // The size of the package file on disk, read without the registry. An uncooked package is a single .uasset file.
    const FString StampAPackageName = LegacyStampA.ToString();
    const FString& AssetExtension = FPackageName::GetAssetPackageExtension();
    const FString StampAFilename = FPackageName::LongPackageNameToFilename(StampAPackageName, AssetExtension);
    IFileManager& FileManager = IFileManager::Get();
    const int64 StampAFileSize = FileManager.FileSize(*StampAFilename);
    if (FoundA && TestTrue(TEXT("The file of the first legacy stamp exists"), StampAFileSize >= 0))
    {
        TestEqual(TEXT("A found package has the size of its file"), FoundA->DiskSize, StampAFileSize);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyLegacyAssetGroupsOrderTest, "Odyssey.TiledImageMigration.LegacyAssetGroups.ProjectFirstThenPluginsByName", UE::OdysseyTiledImageMigration::Tests::TestFlags)

/** The groups of legacy packages list the project first, then the plugins sorted by display name. */
bool FOdysseyLegacyAssetGroupsOrderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TiledImageMigration;
    using namespace UE::OdysseyTiledImageMigration::Tests;
    FGroupingFixture Fixture;
    if (!CreateGroupingFixture(*this, Fixture))
    {
        return false;
    }

    const TArray<FOdysseyLegacyAssetGroup> Groups = CreateLegacyAssetGroups(Fixture.Packages);
    if (!TestEqual(TEXT("The project and the two plugins have a group each"), Groups.Num(), 3))
    {
        return false;
    }

    TestTrue(TEXT("The project group comes first"), Groups[0].IsProject());
    const FString& OdysseyFriendlyName = Fixture.OdysseyPlugin->GetFriendlyName();
    const FString& EnginePluginFriendlyName = Fixture.EnginePlugin->GetFriendlyName();
    const FText OdysseyName = FText::FromString(OdysseyFriendlyName);
    const FText EnginePluginName = FText::FromString(EnginePluginFriendlyName);
    const bool bOdysseyFirst = OdysseyName.CompareTo(EnginePluginName) < 0;
    FName FirstPlugin = GetMountPoint(*Fixture.EnginePlugin);
    FName SecondPlugin = GetMountPoint(*Fixture.OdysseyPlugin);
    if (bOdysseyFirst)
    {
        Swap(FirstPlugin, SecondPlugin);
    }
    TestEqual(TEXT("The plugin whose name sorts first follows the project"), Groups[1].MountPoint, FirstPlugin);
    TestEqual(TEXT("The plugin whose name sorts last is the last group"), Groups[2].MountPoint, SecondPlugin);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyLegacyAssetGroupsDiskSizeTest, "Odyssey.TiledImageMigration.LegacyAssetGroups.DiskSizeAddsPackageSizes", UE::OdysseyTiledImageMigration::Tests::TestFlags)

/** The size of a group of legacy packages is the sum of the sizes of its packages. */
bool FOdysseyLegacyAssetGroupsDiskSizeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TiledImageMigration;
    using namespace UE::OdysseyTiledImageMigration::Tests;
    FGroupingFixture Fixture;
    if (!CreateGroupingFixture(*this, Fixture))
    {
        return false;
    }

    const TArray<FOdysseyLegacyAssetGroup> Groups = CreateLegacyAssetGroups(Fixture.Packages);
    const FOdysseyLegacyAssetGroup* const ProjectGroup = FindGroup(Groups, FName(TEXT("Game")));
    const FName OdysseyMountPoint = GetMountPoint(*Fixture.OdysseyPlugin);
    const FName EnginePluginMountPoint = GetMountPoint(*Fixture.EnginePlugin);
    const FOdysseyLegacyAssetGroup* const OdysseyGroup = FindGroup(Groups, OdysseyMountPoint);
    const FOdysseyLegacyAssetGroup* const EnginePluginGroup = FindGroup(Groups, EnginePluginMountPoint);
    if (TestNotNull(TEXT("The project has a group"), ProjectGroup))
    {
        TestEqual(TEXT("The project group adds the sizes of its two packages"), ProjectGroup->DiskSize, FGroupingFixture::ProjectSizeA + FGroupingFixture::ProjectSizeB);
    }

    if (TestNotNull(TEXT("The Odyssey plugin has a group"), OdysseyGroup))
    {
        TestEqual(TEXT("The Odyssey group has the size of its package"), OdysseyGroup->DiskSize, FGroupingFixture::OdysseySize);
    }

    if (TestNotNull(TEXT("The engine plugin has a group"), EnginePluginGroup))
    {
        TestEqual(TEXT("The engine plugin group has the size of its package"), EnginePluginGroup->DiskSize, FGroupingFixture::EnginePluginSize);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyLegacyAssetGroupsPackageOrderTest, "Odyssey.TiledImageMigration.LegacyAssetGroups.KeepPackageOrder", UE::OdysseyTiledImageMigration::Tests::TestFlags)

/** A group of legacy packages keeps them in the order it is given them. */
bool FOdysseyLegacyAssetGroupsPackageOrderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TiledImageMigration;
    using namespace UE::OdysseyTiledImageMigration::Tests;
    FGroupingFixture Fixture;
    if (!CreateGroupingFixture(*this, Fixture))
    {
        return false;
    }

    const TArray<FOdysseyLegacyAssetGroup> Groups = CreateLegacyAssetGroups(Fixture.Packages);
    const FOdysseyLegacyAssetGroup* const ProjectGroup = FindGroup(Groups, FName(TEXT("Game")));
    if (!TestNotNull(TEXT("The project has a group"), ProjectGroup))
    {
        return false;
    }

    if (!TestEqual(TEXT("The project group holds the two project packages"), ProjectGroup->Packages.Num(), 2))
    {
        return false;
    }
    TestEqual(TEXT("The first package given comes first"), ProjectGroup->Packages[0].PackageName, Fixture.ProjectPackageB);
    TestEqual(TEXT("The second package given comes second"), ProjectGroup->Packages[1].PackageName, Fixture.ProjectPackageA);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyLegacyAssetGroupsUnknownMountPointTest, "Odyssey.TiledImageMigration.LegacyAssetGroups.IgnoreOtherMountPoints", UE::OdysseyTiledImageMigration::Tests::TestFlags)

/** A legacy package under a mount point that is neither the project nor a plugin, e.g. the engine content, belongs to no group. */
bool FOdysseyLegacyAssetGroupsUnknownMountPointTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TiledImageMigration;
    using namespace UE::OdysseyTiledImageMigration::Tests;
    FGroupingFixture Fixture;
    if (!CreateGroupingFixture(*this, Fixture))
    {
        return false;
    }

    const TArray<FOdysseyLegacyAssetGroup> Groups = CreateLegacyAssetGroups(Fixture.Packages);
    const FOdysseyLegacyAssetGroup* const EngineGroup = FindGroup(Groups, FName(TEXT("Engine")));
    TestNull(TEXT("The engine content has no group"), EngineGroup);
    bool bEnginePackageGrouped = false;
    for (const FOdysseyLegacyAssetGroup& Group : Groups)
    {
        bEnginePackageGrouped |= ContainsPackage(Group.Packages, Fixture.EnginePackage);
    }
    TestFalse(TEXT("The package of the engine content is in no group"), bEnginePackageGrouped);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyLegacyAssetGroupsEnginePluginTest, "Odyssey.TiledImageMigration.LegacyAssetGroups.EnginePluginIsNotConvertible", UE::OdysseyTiledImageMigration::Tests::TestFlags)

/** The group of a plugin installed in the engine, which the project must not modify, is marked so, and the group of the project is not. */
bool FOdysseyLegacyAssetGroupsEnginePluginTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TiledImageMigration;
    using namespace UE::OdysseyTiledImageMigration::Tests;
    FGroupingFixture Fixture;
    if (!CreateGroupingFixture(*this, Fixture))
    {
        return false;
    }

    const TArray<FOdysseyLegacyAssetGroup> Groups = CreateLegacyAssetGroups(Fixture.Packages);
    const FName EnginePluginMountPoint = GetMountPoint(*Fixture.EnginePlugin);
    const FOdysseyLegacyAssetGroup* const EnginePluginGroup = FindGroup(Groups, EnginePluginMountPoint);
    if (!TestNotNull(TEXT("The engine plugin has a group"), EnginePluginGroup))
    {
        return false;
    }
    TestEqual(TEXT("The group of an engine plugin is not convertible"), EnginePluginGroup->State, EOdysseyLegacyAssetGroupState::EnginePlugin);
    TestFalse(TEXT("The group of an engine plugin is not the project"), EnginePluginGroup->IsProject());

    // The marking is specific to engine plugins: the project itself stays writable.
    const FOdysseyLegacyAssetGroup* const ProjectGroup = FindGroup(Groups, FName(TEXT("Game")));
    if (TestNotNull(TEXT("The project has a group"), ProjectGroup))
    {
        TestNotEqual(TEXT("The group of the project is writable"), ProjectGroup->State, EOdysseyLegacyAssetGroupState::EnginePlugin);
    }
    return true;
}

#endif
