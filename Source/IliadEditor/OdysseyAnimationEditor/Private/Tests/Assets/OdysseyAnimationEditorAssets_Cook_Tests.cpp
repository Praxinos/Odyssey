// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "EditorValidatorSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationCompression.h"
#include "OdysseyAnimationCookSettings.h"
#include "OdysseyAnimationCookedImageDesc.h"
#include "OdysseyAnimationCookedImages.h"
#include "OdysseyAnimationImage.h"
#include "OdysseyRasterContentBlocks.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

/** The cook of animations saved to packages of the sandbox, and what an editor save writes for it. */
namespace Odyssey::AnimationEditorAssetsCookTests
{
using namespace Odyssey::AnimationEditorTests;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookPerPlatformDataTest, "Odyssey.Animation.Cook.PerPlatformData", Odyssey::AnimationEditorTests::Flags)
/** A cook holds the images of each of its platforms apart: releasing those of a platform keeps those of the others. */
bool FOdysseyAnimationCookPerPlatformDataTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    const ITargetPlatform* const WindowsClient = FindOptionalPlatform(*this, TEXTVIEW("WindowsClient"));
    if (Windows == nullptr || WindowsClient == nullptr)
    {
        return Windows != nullptr;
    }

    FTestAssetSandbox Sandbox;
    const FSavedAnimation Animation(Sandbox);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    SavedAnimation->BeginCacheForCookedPlatformData(Windows);
    ON_SCOPE_EXIT
    {
        SavedAnimation->ClearAllCachedCookedPlatformData();
    };
    const int32 NumWindowsImages = CountCookedImages(SavedAnimation, Windows);
    const int32 NumClientImagesBefore = CountCookedImages(SavedAnimation, WindowsClient);
    TestEqual(TEXT("The first platform gets one image per saved image"), NumWindowsImages, 2);
    TestEqual(TEXT("A platform that was not cooked has no image"), NumClientImagesBefore, static_cast<int32>(INDEX_NONE));

    SavedAnimation->BeginCacheForCookedPlatformData(WindowsClient);
    SavedAnimation->ClearCachedCookedPlatformData(Windows);
    const int32 NumReleasedImages = CountCookedImages(SavedAnimation, Windows);
    const int32 NumClientImagesAfter = CountCookedImages(SavedAnimation, WindowsClient);
    TestEqual(TEXT("A released platform has no image"), NumReleasedImages, static_cast<int32>(INDEX_NONE));
    TestEqual(TEXT("The other platform keeps its images"), NumClientImagesAfter, 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookNoTextureObjectsTest, "Odyssey.Animation.Cook.NoTextureObjects", Odyssey::AnimationEditorTests::Flags)
/** A cook builds the images of an animation without creating a texture object in its package. */
bool FOdysseyAnimationCookNoTextureObjectsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    FTestAssetSandbox Sandbox;
    const FSavedAnimation Animation(Sandbox);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    UPackage* const Package = SavedAnimation->GetPackage();
    const int32 NumTexturesBefore = CountTextures(Package);
    SavedAnimation->BeginCacheForCookedPlatformData(Windows);
    ON_SCOPE_EXIT
    {
        SavedAnimation->ClearAllCachedCookedPlatformData();
    };
    const int32 NumCookedImages = CountCookedImages(SavedAnimation, Windows);
    const int32 NumTexturesAfter = CountTextures(Package);
    TestEqual(TEXT("The cook builds both images"), NumCookedImages, 2);
    TestEqual(TEXT("The cook creates no texture in the package"), NumTexturesAfter - NumTexturesBefore, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookBuiltOnceTest, "Odyssey.Animation.Cook.ImagesAreBuiltOnce", Odyssey::AnimationEditorTests::Flags)
/** The cooker asks for the data of a platform until it is cached: the second call keeps the images of the first. */
bool FOdysseyAnimationCookBuiltOnceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    FTestAssetSandbox Sandbox;
    const FSavedAnimation Animation(Sandbox);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    SavedAnimation->BeginCacheForCookedPlatformData(Windows);
    ON_SCOPE_EXIT
    {
        SavedAnimation->ClearAllCachedCookedPlatformData();
    };
    const FOdysseyAnimationCookedImages* const FirstImages = SavedAnimation->FindCookedImages(Windows);
    SavedAnimation->BeginCacheForCookedPlatformData(Windows);
    const FOdysseyAnimationCookedImages* const SecondImages = SavedAnimation->FindCookedImages(Windows);
    TestNotNull(TEXT("The first call builds the images"), FirstImages);
    TestTrue(TEXT("The second call keeps the images of the first"), SecondImages == FirstImages);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookProjectEntryTest, "Odyssey.Animation.Cook.ProjectEntryAppliesToItsPlatform", Odyssey::AnimationEditorTests::Flags)
/** An animation without entry of its own is cooked, on a platform the project settings list, with the compression of the project. */
bool FOdysseyAnimationCookProjectEntryTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    // The project asks for uncompressed images on Windows, where the default compression of an animation gives BC blocks.
    FOdysseyAnimationCompression Uncompressed;
    Uncompressed.CompressionSettings = TC_EditorIcon;
    TMap<FName, FOdysseyAnimationCompression> ProjectEntries;
    ProjectEntries.Add(TEXT("Windows"), Uncompressed);
    UOdysseyAnimationCookSettings* const CookSettings = GetMutableDefault<UOdysseyAnimationCookSettings>();
    const TGuardValue<TMap<FName, FOdysseyAnimationCompression>> EntriesGuard(CookSettings->PlatformCompression, ProjectEntries);

    FTestAssetSandbox Sandbox;
    const FSavedAnimation Animation(Sandbox);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    SavedAnimation->BeginCacheForCookedPlatformData(Windows);
    ON_SCOPE_EXIT
    {
        SavedAnimation->ClearAllCachedCookedPlatformData();
    };
    const FOdysseyAnimationCookedImages* const CookedImages = SavedAnimation->FindCookedImages(Windows);
    if (!TestNotNull(TEXT("The cook builds the images"), CookedImages))
    {
        return false;
    }

    if (!TestEqual(TEXT("Number of cooked images"), CookedImages->Num(), 2))
    {
        return false;
    }

    const FOdysseyAnimationCookedImageDesc Desc = CookedImages->GetImageDesc(0);
    const FString FormatName = GetPixelFormatString(Desc.PixelFormat);
    const FString ExpectedFormatName(TEXT("PF_B8G8R8A8"));
    TestEqual(TEXT("Pixel format of the cooked images"), FormatName, ExpectedFormatName);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookSaveDiscardsTest, "Odyssey.Animation.Cook.SaveDiscardsCookedImages", Odyssey::AnimationEditorTests::Flags)
/** An editor save discards the images a cook in progress built, which showed the pixels of the save before. */
bool FOdysseyAnimationCookSaveDiscardsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    FTestAssetSandbox Sandbox;
    const FSavedAnimation Animation(Sandbox);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    SavedAnimation->BeginCacheForCookedPlatformData(Windows);
    ON_SCOPE_EXIT
    {
        SavedAnimation->ClearAllCachedCookedPlatformData();
    };
    const int32 NumCookedImages = CountCookedImages(SavedAnimation, Windows);
    TestEqual(TEXT("A cook holds cooked images"), NumCookedImages, 2);

    const bool bSavedDuringCook = Animation.Save();
    if (!TestTrue(TEXT("Save animation during the cook"), bSavedDuringCook))
    {
        return false;
    }

    const int32 NumImagesAfterSave = CountCookedImages(SavedAnimation, Windows);
    TestEqual(TEXT("The save discards the cooked images"), NumImagesAfterSave, static_cast<int32>(INDEX_NONE));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookEditorSaveTest, "Odyssey.Animation.Cook.EditorSaveWritesNoTexture", Odyssey::AnimationEditorTests::Flags)
/** An editor save writes the images of an animation as pixels: its file holds no texture. */
bool FOdysseyAnimationCookEditorSaveTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    FTestAssetSandbox Sandbox;
    const FSavedAnimation Animation(Sandbox);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    const FReloadedAnimation Reloaded(SavedAnimation);
    const UOdysseyAnimation* const Loaded = Reloaded.Get();
    if (!TestNotNull(TEXT("Reload animation"), Loaded))
    {
        return false;
    }

    UPackage* const LoadedPackage = Loaded->GetPackage();
    const TConstArrayView<FOdysseyAnimationImage> LoadedImages = Loaded->GetImages();
    const int32 NumSavedTextures = CountTextures(LoadedPackage);
    TestEqual(TEXT("The saved animation keeps its images"), LoadedImages.Num(), 2);
    TestEqual(TEXT("No frame texture is saved"), NumSavedTextures, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationSavedAlphaTest, "Odyssey.Animation.Frames.Save.AlphaOfEachImageSurvivesReload", Odyssey::AnimationEditorTests::Flags)
/** An animation saved with an opaque cell then a cell with a transparent pixel loads with an opaque image then an image with alpha. */
bool FOdysseyAnimationSavedAlphaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    FTestAssetSandbox Sandbox;
    const FSavedAnimation Animation(Sandbox, [](UPackage* InPackage) -> UOdysseyAnimation*
    {
        UOdysseyAnimation* const NewAnimation = MakeAnimation(InPackage, EOdysseyAnimationFormat::BGRA8);
        UOdysseyAnimationCellImageRaster* const SecondCell = Cell(NewAnimation, 1);
        FOdysseyRasterContent& RasterContent = SecondCell->GetRasterContent();
        Odyssey::RasterContentBlocks::EditBlock(RasterContent, [](ULIS::FBlock& Block) -> void
        {
            const ULIS::FColor Transparent(ULIS::Format_RGBA8, {0, 0, 0, 0});
            Block.SetPixel(3, 2, Transparent);
        });
        return NewAnimation;
    });
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    const FReloadedAnimation Reloaded(SavedAnimation);
    const UOdysseyAnimation* const Loaded = Reloaded.Get();
    if (!TestNotNull(TEXT("Reload the animation"), Loaded))
    {
        return false;
    }

    const TConstArrayView<FOdysseyAnimationImage> LoadedImages = Loaded->GetImages();
    if (!TestEqual(TEXT("Loaded image count"), LoadedImages.Num(), 2))
    {
        return false;
    }

    const bool bFirstHasAlpha = LoadedImages[0].HasAlpha();
    const bool bSecondHasAlpha = LoadedImages[1].HasAlpha();
    TestFalse(TEXT("The image of the opaque cell has alpha"), bFirstHasAlpha);
    TestTrue(TEXT("The image of the cell with a transparent pixel has alpha"), bSecondHasAlpha);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookLoadedTest, "Odyssey.Animation.Cook.LoadedAnimationCooks", Odyssey::AnimationEditorTests::Flags)
/** A loaded animation nothing edited cooks one image per saved image. */
bool FOdysseyAnimationCookLoadedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    FTestAssetSandbox Sandbox;
    const FSavedAnimation Animation(Sandbox);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    const FReloadedAnimation Reloaded(SavedAnimation);
    UOdysseyAnimation* const Loaded = Reloaded.Get();
    if (!TestNotNull(TEXT("Reload the animation"), Loaded))
    {
        return false;
    }

    Loaded->BeginCacheForCookedPlatformData(Windows);
    ON_SCOPE_EXIT
    {
        Loaded->ClearAllCachedCookedPlatformData();
    };
    const int32 NumCookedImages = CountCookedImages(Loaded, Windows);
    TestEqual(TEXT("The cook holds one image per saved image"), NumCookedImages, 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookTrimmedTest, "Odyssey.Animation.Cook.TrimmedAnimationCooks", Odyssey::AnimationEditorTests::Flags)
/** An animation saved with manual bounds that trim the frames of its cells cooks one image per saved image. */
bool FOdysseyAnimationCookTrimmedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    FTestAssetSandbox Sandbox;
    const FSavedAnimation Animation(Sandbox);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    // Frames 1 to 3 of the cells exposed on frames 0-1 and 2-4: both cells keep a frame, so both images are saved.
    SavedAnimation->SetLeftBoundMode(EOdysseyAnimationBoundMode::Manual);
    SavedAnimation->SetRightBoundMode(EOdysseyAnimationBoundMode::Manual);
    SavedAnimation->SetLeftBoundValue(1);
    SavedAnimation->SetRightBoundValue(3);
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save animation with editor bounds"), bSaved))
    {
        return false;
    }

    SavedAnimation->BeginCacheForCookedPlatformData(Windows);
    ON_SCOPE_EXIT
    {
        SavedAnimation->ClearAllCachedCookedPlatformData();
    };
    const FOdysseyAnimationCookedImages* const CookedImages = SavedAnimation->FindCookedImages(Windows);
    if (!TestNotNull(TEXT("A cook builds the images of the trimmed animation"), CookedImages))
    {
        return false;
    }

    TestEqual(TEXT("A cook builds a cooked image per image"), CookedImages->Num(), 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookUnsavedEditTest, "Odyssey.Animation.Cook.UnsavedEditIsAnError", Odyssey::AnimationEditorTests::Flags)
/** An animation edited since its last save is an error, and cooks no image: its saved images show the content of before the edit. */
bool FOdysseyAnimationCookUnsavedEditTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    FTestAssetSandbox Sandbox;
    const FSavedAnimation Animation(Sandbox);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    UOdysseyAnimationCellImageRaster* const EditedCell = Cell(SavedAnimation, 0);
    Fill(EditedCell, EditSeed);
    AddExpectedError(TEXT("its content changed since its images were saved"), EAutomationExpectedErrorFlags::Contains, 1);

    SavedAnimation->BeginCacheForCookedPlatformData(Windows);
    ON_SCOPE_EXIT
    {
        SavedAnimation->ClearAllCachedCookedPlatformData();
    };
    const int32 NumCookedImages = CountCookedImages(SavedAnimation, Windows);
    TestEqual(TEXT("The cook holds no image for the platform"), NumCookedImages, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookUnsavedExposureTest, "Odyssey.Animation.Cook.UnsavedExposureEditIsAnError", Odyssey::AnimationEditorTests::Flags)
/** An animation whose cell changed exposure since its last save is an error, and cooks no image: its saved runs are those of before. */
bool FOdysseyAnimationCookUnsavedExposureTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    FTestAssetSandbox Sandbox;
    const FSavedAnimation Animation(Sandbox);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    UOdysseyAnimationCellImageRaster* const FirstCell = Cell(SavedAnimation, 0);
    FirstCell->SetExposure(4);
    AddExpectedError(TEXT("its content changed since its images were saved"), EAutomationExpectedErrorFlags::Contains, 1);

    SavedAnimation->BeginCacheForCookedPlatformData(Windows);
    ON_SCOPE_EXIT
    {
        SavedAnimation->ClearAllCachedCookedPlatformData();
    };
    const int32 NumCookedImages = CountCookedImages(SavedAnimation, Windows);
    TestEqual(TEXT("The cook holds no image for the platform"), NumCookedImages, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookMarkImagesDirtyRequestTest, "Odyssey.Animation.Cook.MarkImagesDirtyRequestIsAnError", Odyssey::AnimationEditorTests::Flags)
/** An animation asked to render its images again, and not saved since, is an error, and cooks no image. */
bool FOdysseyAnimationCookMarkImagesDirtyRequestTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    FTestAssetSandbox Sandbox;
    const FSavedAnimation Animation(Sandbox);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    SavedAnimation->MarkImagesDirty();
    AddExpectedError(TEXT("its saved images do not show its content"), EAutomationExpectedErrorFlags::Contains, 1);

    SavedAnimation->BeginCacheForCookedPlatformData(Windows);
    ON_SCOPE_EXIT
    {
        SavedAnimation->ClearAllCachedCookedPlatformData();
    };
    const int32 NumCookedImages = CountCookedImages(SavedAnimation, Windows);
    TestEqual(TEXT("The cook holds no image for the platform"), NumCookedImages, 0);
    return true;
}

#endif
