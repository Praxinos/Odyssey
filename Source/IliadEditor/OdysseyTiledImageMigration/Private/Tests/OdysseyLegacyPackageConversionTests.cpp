// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Transitional: remove these tests with the OdysseyTiledImageMigration module, once the legacy raster storage is no longer read.

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "ISourceControlModule.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"

#include "OdysseyLegacyContentRule.h"
#include "OdysseyLegacyPackageConversion.h"
#include "OdysseyLegacyPackageScanner.h"

#include "OdysseyTiledImageMigrationTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace UE::OdysseyTiledImageMigration::Tests
{
/** The package of the copy of the legacy stamp. */
constexpr FStringView StampCopyPackageName = TEXTVIEW("/Game/OdysseyTiledImageMigrationTest/T_LegacyStamp");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyConvertLegacyPackagesTest, "Odyssey.TiledImageMigration.ConvertLegacyPackages", UE::OdysseyTiledImageMigration::Tests::TestFlags)

/** A copy of a legacy stamp is found, converted and saved: the asset registry then sees it as converted. */
bool FOdysseyConvertLegacyPackagesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TiledImageMigration;
    using namespace UE::OdysseyTiledImageMigration::Tests;
    // The conversion would check the copy out or mark it for add, and leave it in a changelist once deleted.
    ISourceControlModule& SourceControl = ISourceControlModule::Get();
    if (SourceControl.IsEnabled())
    {
        AddWarning(TEXT("SKIPPED: source control is enabled, the conversion would check the copy of the fixture out."));
        return true;
    }

    const FCopiedFixturePackage Copy(*this, LegacyStampFile, StampCopyPackageName);
    if (!Copy.IsCopied())
    {
        return false;
    }

    const FName PackageName = Copy.GetPackageName();
    const TArray<FOdysseyLegacyContentRule> Rules = GetLegacyContentRules();
    const TArray<FOdysseyLegacyPackage> Candidates = FindLegacyPackages(Rules);
    const FOdysseyLegacyPackage* Candidate = Candidates.FindByPredicate([PackageName](const FOdysseyLegacyPackage& Package) -> bool
    {
        return Package.PackageName == PackageName;
    });

    // The fixture must stay legacy: resaving the stamp needs a frozen legacy fixture for this test first.
    if (!TestNotNull(TEXT("The copy of the fixture stamp of the Odyssey plugin is found as legacy"), Candidate))
    {
        return false;
    }

    const FOdysseyLegacyPackage Packages[] = { *Candidate };
    const FOdysseyLegacyConversionResult Result = ConvertLegacyPackages(Packages);
    TestFalse(TEXT("The conversion is not canceled"), Result.bCanceled);
    TestEqual(TEXT("The copy is saved"), Result.Count(EOdysseyLegacyConversionOutcome::Saved), 1);

    ExpectUnloadedByConversion(*this, PackageName);
    const bool bStillLegacy = IsLegacyPackage(PackageName, Rules);
    TestFalse(TEXT("The saved copy is not legacy"), bStillLegacy);
    const TArray<FOdysseyLegacyPackage> PackagesAfterConversion = FindLegacyPackages(Rules);
    const bool bStillListed = ContainsPackageNamed<FOdysseyLegacyPackage>(PackagesAfterConversion, PackageName);
    TestFalse(TEXT("The saved copy is not among the legacy packages"), bStillListed);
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

#endif
