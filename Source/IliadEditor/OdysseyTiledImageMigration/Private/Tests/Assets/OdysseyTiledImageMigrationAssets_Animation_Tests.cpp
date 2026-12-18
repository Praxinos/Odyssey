// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Transitional: remove these tests with the OdysseyTiledImageMigration module, once the frame textures of animations are no longer read.

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/AssetRegistryTagsContext.h"
#include "UObject/ObjectRedirector.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UObjectHash.h"

#include "OdysseyAnimation.h"
#include "OdysseyLegacyContentRule.h"
#include "OdysseyLegacyPackageConversion.h"
#include "OdysseyLegacyPackageScanner.h"
#include "Tests/OdysseyTiledImageMigrationTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

/** The helpers of the tests of the legacy animations copied, loaded and saved on disk, local to this file. */
namespace UE::OdysseyTiledImageMigration::AssetsAnimationTests
{
using Tests::FCopiedFixturePackage;
using Tests::FTestAssetSandbox;
using Tests::LegacyAnimationFile;
using Tests::UnloadTestPackage;

/** Returns the animation of a loaded package, or null. */
UOdysseyAnimation* FindAnimation(TNotNull<const UPackage*> Package)
{
    UOdysseyAnimation* Animation = nullptr;
    ForEachObjectWithPackage(Package, [&Animation](UObject* Object) -> bool
    {
        Animation = Cast<UOdysseyAnimation>(Object);
        // Stops at the animation.
        return Animation == nullptr;
    });
    return Animation;
}

/** Returns the tags a save of the asset would write, as the subscribers of the extra tags of saved assets add them. */
TMap<FName, UObject::FAssetRegistryTag> GatherExtraSaveTags(TNotNull<const UObject*> Asset)
{
    FAssetRegistryTagsContextData Data(Asset, EAssetRegistryTagsCaller::SavePackage);
    FAssetRegistryTagsContext Context(Data);
    UObject::FAssetRegistryTag::OnGetExtraObjectTagsWithContext.Broadcast(Context);
    return MoveTemp(Data.Tags);
}

/** A copy of the legacy animation of the plugin, loaded, and unloaded at destruction. */
class FLoadedLegacyAnimation
{
public:
    /**
     * Copies the animation into the sandbox and loads it; adds an error to the test when either fails, see Get().
     * @param Sandbox The sandbox the copy goes to, which must outlive the animation.
     * @param CopyName The package name of the copy relative to the sandbox, in a folder of its own: "Folder/Name".
     */
    FLoadedLegacyAnimation(FAutomationTestBase& InTest, const FTestAssetSandbox& Sandbox, FStringView CopyName)
        : Test(InTest)
        , Copy(InTest, Sandbox, LegacyAnimationFile, CopyName)
    {
        if (!Copy.IsCopied())
        {
            return;
        }

        const FName PackageName = Copy.GetPackageName();
        const FString LongPackageName = PackageName.ToString();
        Package = LoadPackage(nullptr, *LongPackageName, LOAD_None);
        if (Test.TestNotNull(TEXT("The copy of the legacy animation is loaded"), Package))
        {
            Animation = FindAnimation(Package);
            Test.TestNotNull(TEXT("The loaded copy holds an animation"), Animation);
        }
    }

    /** Unloads the package, which releases its file before the copy is deleted. */
    ~FLoadedLegacyAnimation()
    {
        if (Package)
        {
            UnloadTestPackage(Test, Package);
        }
    }

    /** Not copyable: the destructor unloads the package. */
    FLoadedLegacyAnimation(const FLoadedLegacyAnimation&) = delete;

    /** Not assignable: the destructor unloads the package. */
    FLoadedLegacyAnimation& operator=(const FLoadedLegacyAnimation&) = delete;

    /** Returns the loaded animation, or null when the copy or the load failed. */
    UOdysseyAnimation* Get() const
    {
        return Animation;
    }

    /** Returns the long package name of the copy. */
    FName GetPackageName() const
    {
        return Copy.GetPackageName();
    }

    /** Unloads the package and loads it again from the file of the copy; adds an error to the test when either fails, see Get(). Requires a loaded animation. */
    void Reload()
    {
        UnloadTestPackage(Test, Package);
        Animation = nullptr;
        const FName PackageName = Copy.GetPackageName();
        const FString LongPackageName = PackageName.ToString();
        Package = LoadPackage(nullptr, *LongPackageName, LOAD_None);
        if (Test.TestNotNull(TEXT("The copy of the animation is loaded again"), Package))
        {
            Animation = FindAnimation(Package);
            Test.TestNotNull(TEXT("The copy loaded again holds an animation"), Animation);
        }
    }

    /** Saves the loaded package to the file of the copy, as the editor does; false when the save fails. Requires a loaded animation. */
    bool Save() const
    {
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        Args.SaveFlags = SAVE_NoError;
        const FString& Filename = Copy.GetFilename();
        return UPackage::SavePackage(Package, Animation, *Filename, Args);
    }

private:
    /** The test the errors are added to. */
    FAutomationTestBase& Test;

    /** The copy of the file, deleted after the package is unloaded. */
    const FCopiedFixturePackage Copy;

    /** The loaded package; null when the copy or the load failed. */
    UPackage* Package = nullptr;

    /** Value of Get(). */
    UOdysseyAnimation* Animation = nullptr;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyLegacyAnimationConversionTest, "Odyssey.TiledImageMigration.Animation.ConversionSavesUpToDateImages", UE::OdysseyTiledImageMigration::Tests::TestFlags)

/** The conversion saves an animation with frame textures with an up to date image per frame: every rule sees it as converted. */
bool FOdysseyLegacyAnimationConversionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TiledImageMigration;
    using namespace UE::OdysseyTiledImageMigration::Tests;
    if (SkipWhenSourceControlIsEnabled(*this))
    {
        return true;
    }

    const FTestAssetSandbox Sandbox(*this);
    const FCopiedFixturePackage Copy(*this, Sandbox, LegacyAnimationFile, TEXTVIEW("ConversionTest/A_LegacyAnimation"));
    if (!Copy.IsCopied())
    {
        return false;
    }

    const FName PackageName = Copy.GetPackageName();
    const FOdysseyLegacyContentRule AnimationRule = CreateAnimationImagesRule();
    const FOdysseyLegacyContentRule AnimationRules[] = { AnimationRule };
    const bool bLegacyBefore = IsLegacyPackage(PackageName, AnimationRules);
    if (!TestTrue(TEXT("The copy is legacy for the animation rule before the conversion"), bLegacyBefore))
    {
        return false;
    }

    const FOdysseyLegacyPackage Packages[] = { { PackageName, 0 } };
    const FOdysseyLegacyConversionResult Result = ConvertLegacyPackages(Packages);
    TestFalse(TEXT("The conversion is not canceled"), Result.bCanceled);
    TestEqual(TEXT("The copy is saved"), Result.Count(EOdysseyLegacyConversionOutcome::Saved), 1);

    ExpectUnloadedByConversion(*this, PackageName);
    const TArray<FOdysseyLegacyContentRule> Rules = GetLegacyContentRules();
    const bool bLegacyAfter = IsLegacyPackage(PackageName, Rules);
    TestFalse(TEXT("The saved copy is not legacy"), bLegacyAfter);

    // The tag and its value are what a later version reads in the saved assets: the name is a literal, the value the renderer.
    const FString RendererValue = CreateRendererTagValue();
    IAssetRegistry& Registry = IAssetRegistry::GetChecked();
    TArray<FAssetData> SavedAssets;
    Registry.GetAssetsByPackageName(PackageName, SavedAssets, /*bIncludeOnlyOnDiskAssets*/ true);
    const bool bTagged = HasTagValue(SavedAssets, SavedAnimationTag, RendererValue);
    TestTrue(TEXT("The saved copy is tagged with the renderer of its images"), bTagged);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyLegacyAnimationLoadTest, "Odyssey.TiledImageMigration.Animation.LoadReportsFrameTextures", UE::OdysseyTiledImageMigration::Tests::TestFlags)

/** Loading an animation saved with one texture per frame reports it once, for the editor to tell the user to save it. */
bool FOdysseyLegacyAnimationLoadTest::RunTest(const FString& Parameters)
{
    using namespace UE::OdysseyTiledImageMigration::Tests;
    using namespace UE::OdysseyTiledImageMigration::AssetsAnimationTests;
    TArray<UOdysseyAnimation*> ReportedAnimations;
    const FDelegateHandle Handle = UOdysseyAnimation::OnLegacyFramesLoaded().AddLambda([&ReportedAnimations](UOdysseyAnimation* Animation) -> void
    {
        ReportedAnimations.Add(Animation);
    });
    ON_SCOPE_EXIT
    {
        UOdysseyAnimation::OnLegacyFramesLoaded().Remove(Handle);
    };

    const FTestAssetSandbox Sandbox(*this);
    const FLoadedLegacyAnimation Loaded(*this, Sandbox, TEXTVIEW("LoadTest/A_LegacyAnimation"));
    UOdysseyAnimation* const Animation = Loaded.Get();
    if (!Animation)
    {
        return false;
    }

    // Only the reports of the copy count: another package may load meanwhile.
    const TArray<UOdysseyAnimation*> ReportsOfCopy = ReportedAnimations.FilterByPredicate([Animation](const UOdysseyAnimation* Reported) -> bool
    {
        return Reported == Animation;
    });
    TestEqual(TEXT("Reports of the loaded animation"), ReportsOfCopy.Num(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyLegacyAnimationSavedLoadTest, "Odyssey.TiledImageMigration.Animation.SavedAnimationLoadsUpToDate", UE::OdysseyTiledImageMigration::Tests::TestFlags)

/** Once an editor save rendered its images, an animation loads with every image up to date and is not reported. */
bool FOdysseyLegacyAnimationSavedLoadTest::RunTest(const FString& Parameters)
{
    using namespace UE::OdysseyTiledImageMigration::Tests;
    using namespace UE::OdysseyTiledImageMigration::AssetsAnimationTests;
    const FTestAssetSandbox Sandbox(*this);
    FLoadedLegacyAnimation Loaded(*this, Sandbox, TEXTVIEW("SavedLoadTest/A_LegacyAnimation"));
    if (!Loaded.Get())
    {
        return false;
    }

    const bool bSaved = Loaded.Save();
    if (!TestTrue(TEXT("The loaded copy is saved"), bSaved))
    {
        return false;
    }

    TArray<UOdysseyAnimation*> ReportedAnimations;
    const FDelegateHandle Handle = UOdysseyAnimation::OnLegacyFramesLoaded().AddLambda([&ReportedAnimations](UOdysseyAnimation* Animation) -> void
    {
        ReportedAnimations.Add(Animation);
    });
    ON_SCOPE_EXIT
    {
        UOdysseyAnimation::OnLegacyFramesLoaded().Remove(Handle);
    };

    Loaded.Reload();
    const UOdysseyAnimation* const Reloaded = Loaded.Get();
    if (!Reloaded)
    {
        return false;
    }

    const bool bReported = ReportedAnimations.Contains(Reloaded);
    TestFalse(TEXT("The saved animation is not reported at load"), bReported);
    const bool bUpToDate = Reloaded->AreAllImagesUpToDate();
    TestTrue(TEXT("Every image of the saved animation is up to date at load"), bUpToDate);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyLegacyAnimationDirtyTagTest, "Odyssey.TiledImageMigration.Animation.DirtyImagesGetNoTag", UE::OdysseyTiledImageMigration::Tests::TestFlags)

/**
 * An animation with an image to render again gets no tag: a save that renders nothing, as a commandlet without GPU
 * does, leaves the package legacy. The tags are gathered as a save gathers them, without saving.
 */
bool FOdysseyLegacyAnimationDirtyTagTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TiledImageMigration;
    using namespace UE::OdysseyTiledImageMigration::Tests;
    using namespace UE::OdysseyTiledImageMigration::AssetsAnimationTests;
    const FTestAssetSandbox Sandbox(*this);
    const FLoadedLegacyAnimation Loaded(*this, Sandbox, TEXTVIEW("DirtyTest/A_LegacyAnimation"));
    UOdysseyAnimation* const Animation = Loaded.Get();
    if (!Animation)
    {
        return false;
    }

    // The save renders every image: the tag gathered then shows that the tags are gathered.
    const bool bSaved = Loaded.Save();
    if (!TestTrue(TEXT("The loaded copy is saved"), bSaved))
    {
        return false;
    }

    const TMap<FName, UObject::FAssetRegistryTag> TagsAfterSave = GatherExtraSaveTags(Animation);
    if (!TestTrue(TEXT("The tag is gathered once the save rendered the images"), TagsAfterSave.Contains(AnimationImagesTag)))
    {
        return false;
    }

    Animation->MarkImagesDirty();
    const TMap<FName, UObject::FAssetRegistryTag> TagsOfDirtyImages = GatherExtraSaveTags(Animation);
    TestFalse(TEXT("The tag is not gathered with images to render again"), TagsOfDirtyImages.Contains(AnimationImagesTag));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyLegacyAnimationReferenceTest, "Odyssey.TiledImageMigration.Animation.ReferencingPackageIsNotLegacy", UE::OdysseyTiledImageMigration::Tests::TestFlags)

/** A package that only references a legacy animation, without holding one, is not legacy. */
bool FOdysseyLegacyAnimationReferenceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TiledImageMigration;
    using namespace UE::OdysseyTiledImageMigration::Tests;
    using namespace UE::OdysseyTiledImageMigration::AssetsAnimationTests;
    const FTestAssetSandbox Sandbox(*this);
    const FLoadedLegacyAnimation Loaded(*this, Sandbox, TEXTVIEW("ReferenceTest/A_LegacyAnimation"));
    UOdysseyAnimation* const Animation = Loaded.Get();
    if (!Animation)
    {
        return false;
    }

    const FString ReferencerLongName = Sandbox.CreatePackageName(TEXTVIEW("ReferenceTest/R_Referencer"));
    const FString ReferencerFilename = CreatePackageFilename(ReferencerLongName);
    UPackage* const ReferencerPackage = CreatePackage(*ReferencerLongName);
    UObjectRedirector* const Referencer = NewObject<UObjectRedirector>(ReferencerPackage, TEXT("R_Referencer"), RF_Public | RF_Standalone);
    Referencer->DestinationObject = Animation;
    IAssetRegistry& Registry = IAssetRegistry::GetChecked();
    const TArray<FString> Filenames = { ReferencerFilename };
    // Runs before the copy of the animation is deleted with the folder.
    ON_SCOPE_EXIT
    {
        Referencer->ClearFlags(RF_Standalone);
        UnloadTestPackage(*this, ReferencerPackage);
        IFileManager& FileManager = IFileManager::Get();
        const bool bDeleted = FileManager.Delete(*ReferencerFilename, /*RequireExists*/ false, /*EvenReadOnly*/ true);
        TestTrue(TEXT("The referencing package is deleted"), bDeleted);
        Registry.ScanModifiedAssetFiles(Filenames);
    };

    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    Args.SaveFlags = SAVE_NoError;
    const bool bSaved = UPackage::SavePackage(ReferencerPackage, Referencer, *ReferencerFilename, Args);
    if (!TestTrue(TEXT("The referencing package is saved"), bSaved))
    {
        return false;
    }

    Registry.ScanFilesSynchronous(Filenames, /*bForceRescan*/ true);
    const FName ReferencerName(*ReferencerLongName);
    const TOptional<FAssetPackageData> PackageData = Registry.GetAssetPackageDataCopy(ReferencerName);
    if (!TestTrue(TEXT("The registry knows the referencing package"), PackageData.IsSet()))
    {
        return false;
    }

    const TArray<FOdysseyLegacyContentRule> Rules = GetLegacyContentRules();
    const FName AnimationPackageName = Loaded.GetPackageName();
    const bool bAnimationLegacy = IsLegacyPackage(AnimationPackageName, Rules);
    const bool bReferencerLegacy = IsLegacyPackage(ReferencerName, Rules);
    TestTrue(TEXT("The referenced animation is legacy"), bAnimationLegacy);
    TestFalse(TEXT("The referencing package is not legacy"), bReferencerLegacy);
    return true;
}

#endif
