// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Transitional: remove these tests with the OdysseyTiledImageMigration module, once the frame textures of animations are no longer read.

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Misc/AutomationTest.h"

#include "OdysseyLegacyContentRule.h"
#include "OdysseyLegacyPackageScanner.h"
#include "Tests/OdysseyTiledImageMigrationTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

/** The helpers of the tests of the legacy animations read in the asset registry, local to this file. */
namespace UE::OdysseyTiledImageMigration::CoreAnimationTests
{
/** The folder of the fixture animation, which the test scans synchronously. */
constexpr FStringView AnimationPath = TEXTVIEW("/Odyssey/Animation2D/Crane");

/**
 * The animation shipped with the plugin, used as fixture in place. It was saved with one texture per frame. The
 * fixture must stay legacy: resaving it needs a frozen legacy fixture first.
 */
const FName LegacyAnimation(TEXT("/Odyssey/Animation2D/Crane/Crane_Animation"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyLegacyAnimationFoundTest, "Odyssey.TiledImageMigration.Animation.FrameTexturesAreLegacy", UE::OdysseyTiledImageMigration::Tests::TestFlags)

/** An animation saved with one texture per frame is legacy for the animation rule. */
bool FOdysseyLegacyAnimationFoundTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TiledImageMigration;
    using namespace UE::OdysseyTiledImageMigration::Tests;
    using namespace UE::OdysseyTiledImageMigration::CoreAnimationTests;
    IAssetRegistry& Registry = IAssetRegistry::GetChecked();
    const TArray<FString> Paths = { FString(AnimationPath) };
    Registry.ScanPathsSynchronous(Paths, /*bForceRescan*/ false);
    // A fixture the registry does not know must not read as a failure of the rule.
    const TOptional<FAssetPackageData> PackageData = Registry.GetAssetPackageDataCopy(LegacyAnimation);
    if (!PackageData.IsSet())
    {
        AddError(TEXT("The registry does not know the fixture animation of the Odyssey plugin"));
        return false;
    }

    const FOdysseyLegacyContentRule AnimationRule = CreateAnimationImagesRule();
    const FOdysseyLegacyContentRule AnimationRules[] = { AnimationRule };
    const bool bLegacy = IsLegacyPackage(LegacyAnimation, AnimationRules);
    TestTrue(TEXT("The fixture animation is legacy for the animation rule"), bLegacy);
    const TArray<FOdysseyLegacyPackage> Packages = FindLegacyPackages(AnimationRules);
    const bool bFound = ContainsPackageNamed<FOdysseyLegacyPackage>(Packages, LegacyAnimation);
    TestTrue(TEXT("The fixture animation is among the legacy packages of the animation rule"), bFound);
    return true;
}

#endif
