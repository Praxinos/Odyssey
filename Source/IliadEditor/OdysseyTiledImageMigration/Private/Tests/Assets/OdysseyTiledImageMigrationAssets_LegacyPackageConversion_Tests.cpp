// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Transitional: remove these tests with the OdysseyTiledImageMigration module, once the legacy raster storage is no longer read.

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"

#include "OdysseyLegacyContentRule.h"
#include "OdysseyLegacyPackageConversion.h"
#include "OdysseyLegacyPackageScanner.h"
#include "Tests/OdysseyTiledImageMigrationTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

/** The helpers of the tests of the conversion of the legacy packages saved to disk, local to this file. */
namespace UE::OdysseyTiledImageMigration::AssetsLegacyPackageConversionTests
{
using Tests::ExpectUnloadedByConversion;

/** The package of the copy of the legacy stamp the conversion saves, relative to the sandbox of the test assets. */
constexpr FStringView StampCopyName = TEXTVIEW("StampConversionTest/T_LegacyStamp");

/** The package of the copy of the legacy stamp the listing omits once converted, relative to the sandbox of the test assets. */
constexpr FStringView OmittedStampCopyName = TEXTVIEW("OmitsConvertedTest/T_LegacyStamp");

/**
 * Converts the copy of a legacy stamp, and checks that the conversion unloaded it, which the deletion of the copy needs.
 * @param PackageName The long package name of the copy, scanned by the asset registry.
 * @param Rules The rules the copy must be legacy for.
 * @param OutResult What the conversion did with the copy; unchanged when the function returns false.
 * @return False, with an error added to the test, when the copy is not legacy before the conversion: nothing is converted then.
 */
[[nodiscard]] bool ConvertCopiedStamp(FAutomationTestBase& Test, FName PackageName, TConstArrayView<FOdysseyLegacyContentRule> Rules, FOdysseyLegacyConversionResult& OutResult)
{
    // The fixture must stay legacy: resaving the stamp needs a frozen legacy fixture first.
    const bool bLegacy = Odyssey::TiledImageMigration::IsLegacyPackage(PackageName, Rules);
    if (!Test.TestTrue(TEXT("The copy of the fixture stamp of the Odyssey plugin is legacy before the conversion"), bLegacy))
    {
        return false;
    }

    const FOdysseyLegacyPackage Packages[] = { { PackageName, 0 } };
    OutResult = Odyssey::TiledImageMigration::ConvertLegacyPackages(Packages);
    ExpectUnloadedByConversion(Test, PackageName);
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyConvertLegacyPackagesRasterTagTest, "Odyssey.TiledImageMigration.ConvertLegacyPackages.SavesTextureWithRasterStorageTag", UE::OdysseyTiledImageMigration::Tests::TestFlags)

/** The conversion saves a legacy stamp with the raster storage tag and tiled images: the asset registry sees it as converted. */
bool FOdysseyConvertLegacyPackagesRasterTagTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TiledImageMigration;
    using namespace UE::OdysseyTiledImageMigration::Tests;
    using namespace UE::OdysseyTiledImageMigration::AssetsLegacyPackageConversionTests;
    if (SkipWhenSourceControlIsEnabled(*this))
    {
        return true;
    }

    const FTestAssetSandbox Sandbox(*this);
    const FCopiedFixturePackage Copy(*this, Sandbox, LegacyStampFile, StampCopyName);
    if (!Copy.IsCopied())
    {
        return false;
    }

    const FName PackageName = Copy.GetPackageName();
    const TArray<FOdysseyLegacyContentRule> Rules = GetLegacyContentRules();
    FOdysseyLegacyConversionResult Result;
    if (!ConvertCopiedStamp(*this, PackageName, Rules, Result))
    {
        return false;
    }

    TestFalse(TEXT("The conversion is not canceled"), Result.bCanceled);
    TestEqual(TEXT("The copy is saved"), Result.Count(EOdysseyLegacyConversionOutcome::Saved), 1);

    const bool bStillLegacy = IsLegacyPackage(PackageName, Rules);
    TestFalse(TEXT("The saved copy is not legacy"), bStillLegacy);
    IAssetRegistry& Registry = IAssetRegistry::GetChecked();
    TArray<FAssetData> SavedAssets;
    Registry.GetAssetsByPackageName(PackageName, SavedAssets, /*bIncludeOnlyOnDiskAssets*/ true);
    const bool bTagged = HasTagValue(SavedAssets, SavedRasterTag, SavedRasterValue);
    TestTrue(TEXT("The saved copy has the raster storage tag"), bTagged);
    const TOptional<FAssetPackageData> PackageData = Registry.GetAssetPackageDataCopy(PackageName);
    if (TestTrue(TEXT("The registry knows the saved copy"), PackageData.IsSet()))
    {
        const FName TiledImageClass(TEXT("/Script/OdysseyImaging.OdysseyTiledImage"));
        TestTrue(TEXT("The saved copy holds tiled images"), PackageData->ImportedClasses.Contains(TiledImageClass));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyFindLegacyPackagesConvertedTest, "Odyssey.TiledImageMigration.FindLegacyPackages.OmitsConvertedPackage", UE::OdysseyTiledImageMigration::Tests::TestFlags)

/** A legacy package listed by the asset registry is no longer listed once the conversion saved it. */
bool FOdysseyFindLegacyPackagesConvertedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TiledImageMigration;
    using namespace UE::OdysseyTiledImageMigration::Tests;
    using namespace UE::OdysseyTiledImageMigration::AssetsLegacyPackageConversionTests;
    if (SkipWhenSourceControlIsEnabled(*this))
    {
        return true;
    }

    // Only a converted package on disk both holds owners of a rule and carries its tag, hence the copy and the conversion.
    const FTestAssetSandbox Sandbox(*this);
    const FCopiedFixturePackage Copy(*this, Sandbox, LegacyStampFile, OmittedStampCopyName);
    if (!Copy.IsCopied())
    {
        return false;
    }

    const FName PackageName = Copy.GetPackageName();
    const TArray<FOdysseyLegacyContentRule> Rules = GetLegacyContentRules();
    // Listed before the conversion: its absence afterwards is then the doing of the conversion, not of the scan.
    const TArray<FOdysseyLegacyPackage> PackagesBeforeConversion = FindLegacyPackages(Rules);
    const bool bListedBefore = ContainsPackageNamed<FOdysseyLegacyPackage>(PackagesBeforeConversion, PackageName);
    if (!TestTrue(TEXT("The copy of the fixture stamp of the Odyssey plugin is found as legacy"), bListedBefore))
    {
        return false;
    }

    FOdysseyLegacyConversionResult Result;
    if (!ConvertCopiedStamp(*this, PackageName, Rules, Result))
    {
        return false;
    }

    // What the conversion reports is asserted by Odyssey.TiledImageMigration.ConvertLegacyPackages.SavesTextureWithRasterStorageTag.
    const int32 SavedCount = Result.Count(EOdysseyLegacyConversionOutcome::Saved);
    if (SavedCount != 1)
    {
        AddError(TEXT("The conversion did not save the copy: the listing after it would tell nothing."));
        return false;
    }

    const TArray<FOdysseyLegacyPackage> PackagesAfterConversion = FindLegacyPackages(Rules);
    const bool bStillListed = ContainsPackageNamed<FOdysseyLegacyPackage>(PackagesAfterConversion, PackageName);
    TestFalse(TEXT("The saved copy is not among the legacy packages"), bStillListed);
    return true;
}

#endif
