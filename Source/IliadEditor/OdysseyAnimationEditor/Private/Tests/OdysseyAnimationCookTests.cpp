// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "EditorValidatorSubsystem.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationCompression.h"
#include "OdysseyAnimationCookSettings.h"
#include "OdysseyAnimationCookedImageDesc.h"
#include "OdysseyAnimationCookedImages.h"
#include "OdysseyAnimationImage.h"
#include "OdysseyAnimationImageState.h"
#include "OdysseyRasterContentBlocks.h"
#include "OdysseyTextureHelper.h"

#include "OdysseyAnimationEditorTestUtils.h"

namespace Odyssey::AnimationCookTests
{
using namespace Odyssey::AnimationEditorTests;

/** The content root of the packages these tests save. */
inline constexpr const TCHAR* MountName = TEXT("/OdysseyAnimationCookTest/");

/** Returns the bytes of the pixels of an image of an animation. */
TArray<uint8> PixelBytes(const FOdysseyAnimationImage& Image)
{
    const FSharedBuffer Pixels = Image.GetPixels();
    const uint8* PixelData = static_cast<const uint8*>(Pixels.GetData());
    const int64 NumBytes = static_cast<int64>(Pixels.GetSize());
    return TArray<uint8>(PixelData, NumBytes);
}

/** Returns the number of images a cook in progress built for a platform; INDEX_NONE when it built none. */
int32 CountCookedImages(const TNotNull<const UOdysseyAnimation*> Animation, const TNotNull<const ITargetPlatform*> Platform)
{
    const FOdysseyAnimationCookedImages* const CookedImages = Animation->FindCookedImages(Platform);
    if (CookedImages == nullptr)
    {
        return INDEX_NONE;
    }
    return CookedImages->Num();
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookPerPlatformDataTest, "Odyssey.Animation.Cook.PerPlatformData", Odyssey::AnimationEditorTests::Flags)
/** A cook holds the images of each of its platforms apart: releasing those of a platform keeps those of the others. */
bool FOdysseyAnimationCookPerPlatformDataTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    const ITargetPlatform* const WindowsClient = FindOptionalPlatform(*this, TEXTVIEW("WindowsClient"));
    if (Windows == nullptr || WindowsClient == nullptr)
    {
        return Windows != nullptr;
    }

    const FGuid Guid = FGuid::NewGuid();
    const FString Id = Guid.ToString(EGuidFormats::Digits);
    const FScopedTestMountPoint MountPoint(MountName);
    const FString PackageName = MountPoint.Mount + Id;
    UPackage* const Package = CreatePackage(*PackageName);
    UOdysseyAnimation* const NewAnimation = MakeAnimation(Package, EOdysseyAnimationFormat::BGRA8);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    const FString Filename = MountPoint.Directory / (Id + TEXT(".uasset"));
    IFileManager& FileManager = IFileManager::Get();
    FileManager.MakeDirectory(*MountPoint.Directory, true);
    ON_SCOPE_EXIT
    {
        FileManager.Delete(*Filename);
    };
    const FSavePackageArgs Args = MakeTestSaveArgs();
    const bool bSaved = UPackage::SavePackage(Package, NewAnimation, *Filename, Args);
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    NewAnimation->BeginCacheForCookedPlatformData(Windows);
    ON_SCOPE_EXIT
    {
        NewAnimation->ClearAllCachedCookedPlatformData();
    };
    const int32 NumWindowsImages = CountCookedImages(NewAnimation, Windows);
    const int32 NumClientImagesBefore = CountCookedImages(NewAnimation, WindowsClient);
    TestEqual(TEXT("The first platform gets one image per saved image"), NumWindowsImages, 2);
    TestEqual(TEXT("A platform that was not cooked has no image"), NumClientImagesBefore, static_cast<int32>(INDEX_NONE));

    NewAnimation->BeginCacheForCookedPlatformData(WindowsClient);
    NewAnimation->ClearCachedCookedPlatformData(Windows);
    const int32 NumReleasedImages = CountCookedImages(NewAnimation, Windows);
    const int32 NumClientImagesAfter = CountCookedImages(NewAnimation, WindowsClient);
    TestEqual(TEXT("A released platform has no image"), NumReleasedImages, static_cast<int32>(INDEX_NONE));
    TestEqual(TEXT("The other platform keeps its images"), NumClientImagesAfter, 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookNoTextureObjectsTest, "Odyssey.Animation.Cook.NoTextureObjects", Odyssey::AnimationEditorTests::Flags)
/** A cook builds the images of an animation without creating a texture object in its package. */
bool FOdysseyAnimationCookNoTextureObjectsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    const FGuid Guid = FGuid::NewGuid();
    const FString Id = Guid.ToString(EGuidFormats::Digits);
    const FScopedTestMountPoint MountPoint(MountName);
    const FString PackageName = MountPoint.Mount + Id;
    UPackage* const Package = CreatePackage(*PackageName);
    UOdysseyAnimation* const NewAnimation = MakeAnimation(Package, EOdysseyAnimationFormat::BGRA8);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    const FString Filename = MountPoint.Directory / (Id + TEXT(".uasset"));
    IFileManager& FileManager = IFileManager::Get();
    FileManager.MakeDirectory(*MountPoint.Directory, true);
    ON_SCOPE_EXIT
    {
        FileManager.Delete(*Filename);
    };
    const FSavePackageArgs Args = MakeTestSaveArgs();
    const bool bSaved = UPackage::SavePackage(Package, NewAnimation, *Filename, Args);
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    const int32 NumTexturesBefore = CountTextures(Package);
    NewAnimation->BeginCacheForCookedPlatformData(Windows);
    ON_SCOPE_EXIT
    {
        NewAnimation->ClearAllCachedCookedPlatformData();
    };
    const int32 NumCookedImages = CountCookedImages(NewAnimation, Windows);
    const int32 NumTexturesAfter = CountTextures(Package);
    TestEqual(TEXT("The cook builds both images"), NumCookedImages, 2);
    TestEqual(TEXT("The cook creates no texture in the package"), NumTexturesAfter - NumTexturesBefore, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookBuiltOnceTest, "Odyssey.Animation.Cook.ImagesAreBuiltOnce", Odyssey::AnimationEditorTests::Flags)
/** The cooker asks for the data of a platform until it is cached: the second call keeps the images of the first. */
bool FOdysseyAnimationCookBuiltOnceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    const FGuid Guid = FGuid::NewGuid();
    const FString Id = Guid.ToString(EGuidFormats::Digits);
    const FScopedTestMountPoint MountPoint(MountName);
    const FString PackageName = MountPoint.Mount + Id;
    UPackage* const Package = CreatePackage(*PackageName);
    UOdysseyAnimation* const NewAnimation = MakeAnimation(Package, EOdysseyAnimationFormat::BGRA8);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    const FString Filename = MountPoint.Directory / (Id + TEXT(".uasset"));
    IFileManager& FileManager = IFileManager::Get();
    FileManager.MakeDirectory(*MountPoint.Directory, true);
    ON_SCOPE_EXIT
    {
        FileManager.Delete(*Filename);
    };
    const FSavePackageArgs Args = MakeTestSaveArgs();
    const bool bSaved = UPackage::SavePackage(Package, NewAnimation, *Filename, Args);
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    NewAnimation->BeginCacheForCookedPlatformData(Windows);
    ON_SCOPE_EXIT
    {
        NewAnimation->ClearAllCachedCookedPlatformData();
    };
    const FOdysseyAnimationCookedImages* const FirstImages = NewAnimation->FindCookedImages(Windows);
    NewAnimation->BeginCacheForCookedPlatformData(Windows);
    const FOdysseyAnimationCookedImages* const SecondImages = NewAnimation->FindCookedImages(Windows);
    TestNotNull(TEXT("The first call builds the images"), FirstImages);
    TestTrue(TEXT("The second call keeps the images of the first"), SecondImages == FirstImages);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookNeverSavedTest, "Odyssey.Animation.Cook.NeverSavedAnimationIsAnError", Odyssey::AnimationEditorTests::Flags)
/** An animation with frames that no editor save gave an image to is an error, logged once, and cooks no image. */
bool FOdysseyAnimationCookNeverSavedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookTests;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    UPackage* const Package = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(Package, EOdysseyAnimationFormat::BGRA8);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    AddExpectedError(TEXT("has no image and would play nothing once cooked"), EAutomationExpectedErrorFlags::Contains, 1);

    NewAnimation->BeginCacheForCookedPlatformData(Windows);
    NewAnimation->BeginCacheForCookedPlatformData(Windows);
    ON_SCOPE_EXIT
    {
        NewAnimation->ClearAllCachedCookedPlatformData();
    };
    const int32 NumCookedImages = CountCookedImages(NewAnimation, Windows);
    TestEqual(TEXT("The cook holds no image for the platform"), NumCookedImages, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookProjectEntryTest, "Odyssey.Animation.Cook.ProjectEntryAppliesToItsPlatform", Odyssey::AnimationEditorTests::Flags)
/** An animation without entry of its own is cooked, on a platform the project settings list, with the compression of the project. */
bool FOdysseyAnimationCookProjectEntryTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookTests;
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

    const FGuid Guid = FGuid::NewGuid();
    const FString Id = Guid.ToString(EGuidFormats::Digits);
    const FScopedTestMountPoint MountPoint(MountName);
    const FString PackageName = MountPoint.Mount + Id;
    UPackage* const Package = CreatePackage(*PackageName);
    UOdysseyAnimation* const NewAnimation = MakeAnimation(Package, EOdysseyAnimationFormat::BGRA8);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    const FString Filename = MountPoint.Directory / (Id + TEXT(".uasset"));
    IFileManager& FileManager = IFileManager::Get();
    FileManager.MakeDirectory(*MountPoint.Directory, true);
    ON_SCOPE_EXIT
    {
        FileManager.Delete(*Filename);
    };
    const FSavePackageArgs Args = MakeTestSaveArgs();
    const bool bSaved = UPackage::SavePackage(Package, NewAnimation, *Filename, Args);
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    NewAnimation->BeginCacheForCookedPlatformData(Windows);
    ON_SCOPE_EXIT
    {
        NewAnimation->ClearAllCachedCookedPlatformData();
    };
    const FOdysseyAnimationCookedImages* const CookedImages = NewAnimation->FindCookedImages(Windows);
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
    using namespace Odyssey::AnimationCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    const FGuid Guid = FGuid::NewGuid();
    const FString Id = Guid.ToString(EGuidFormats::Digits);
    const FScopedTestMountPoint MountPoint(MountName);
    const FString PackageName = MountPoint.Mount + Id;
    UPackage* const Package = CreatePackage(*PackageName);
    UOdysseyAnimation* const NewAnimation = MakeAnimation(Package, EOdysseyAnimationFormat::BGRA8);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    const FString Filename = MountPoint.Directory / (Id + TEXT(".uasset"));
    IFileManager& FileManager = IFileManager::Get();
    FileManager.MakeDirectory(*MountPoint.Directory, true);
    ON_SCOPE_EXIT
    {
        FileManager.Delete(*Filename);
    };
    const FSavePackageArgs Args = MakeTestSaveArgs();
    const bool bSaved = UPackage::SavePackage(Package, NewAnimation, *Filename, Args);
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    NewAnimation->BeginCacheForCookedPlatformData(Windows);
    ON_SCOPE_EXIT
    {
        NewAnimation->ClearAllCachedCookedPlatformData();
    };
    const int32 NumCookedImages = CountCookedImages(NewAnimation, Windows);
    TestEqual(TEXT("A cook holds cooked images"), NumCookedImages, 2);

    const bool bSavedDuringCook = UPackage::SavePackage(Package, NewAnimation, *Filename, Args);
    if (!TestTrue(TEXT("Save animation during the cook"), bSavedDuringCook))
    {
        return false;
    }

    const int32 NumImagesAfterSave = CountCookedImages(NewAnimation, Windows);
    TestEqual(TEXT("The save discards the cooked images"), NumImagesAfterSave, static_cast<int32>(INDEX_NONE));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookEditorSaveTest, "Odyssey.Animation.Cook.EditorSaveWritesNoTexture", Odyssey::AnimationEditorTests::Flags)
/** An editor save writes the images of an animation as pixels: its file holds no texture. */
bool FOdysseyAnimationCookEditorSaveTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FGuid Guid = FGuid::NewGuid();
    const FString Id = Guid.ToString(EGuidFormats::Digits);
    const FScopedTestMountPoint MountPoint(MountName);
    const FString PackageName = MountPoint.Mount + Id;
    UPackage* const Package = CreatePackage(*PackageName);
    UOdysseyAnimation* const NewAnimation = MakeAnimation(Package, EOdysseyAnimationFormat::BGRA8);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    const FString AssetName = NewAnimation->GetName();
    const FString Filename = MountPoint.Directory / (Id + TEXT(".uasset"));
    IFileManager& FileManager = IFileManager::Get();
    FileManager.MakeDirectory(*MountPoint.Directory, true);
    ON_SCOPE_EXIT
    {
        FileManager.Delete(*Filename);
    };
    const FSavePackageArgs Args = MakeTestSaveArgs();
    const bool bSaved = UPackage::SavePackage(Package, NewAnimation, *Filename, Args);
    if (!TestTrue(TEXT("Save animation"), bSaved))
    {
        return false;
    }

    const FString OriginalPackageName = PackageName + TEXT("_Original");
    Package->Rename(*OriginalPackageName, nullptr, REN_DontCreateRedirectors | REN_NonTransactional);
    UPackage* const LoadedPackage = LoadPackage(nullptr, *PackageName, LOAD_None);
    if (!TestNotNull(TEXT("Reload animation package"), LoadedPackage))
    {
        return false;
    }

    const UOdysseyAnimation* const Loaded = FindObject<UOdysseyAnimation>(LoadedPackage, *AssetName);
    if (!TestNotNull(TEXT("Reload animation"), Loaded))
    {
        return false;
    }

    const TConstArrayView<FOdysseyAnimationImage> LoadedImages = Loaded->GetImages();
    const int32 NumSavedTextures = CountTextures(LoadedPackage);
    TestEqual(TEXT("The saved animation keeps its images"), LoadedImages.Num(), 2);
    TestEqual(TEXT("No frame texture is saved"), NumSavedTextures, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLegacyFrameTest, "Odyssey.Animation.Frames.Legacy.TextureBecomesDirtyImage", Odyssey::AnimationEditorTests::Flags)
/** A frame saved as a texture by older editors becomes a dirty image with its pixels, which outlive the release of the texture. */
bool FOdysseyAnimationLegacyFrameTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookTests;
    UPackage* const AnimationPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = NewObject<UOdysseyAnimation>(AnimationPackage);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    const int32 NumColors = Width * Height;
    TArray<FColor> Colors;
    Colors.Reserve(NumColors);
    for (int32 Index = 0; Index < NumColors; Index++)
    {
        const FColor Color = FillColor(FirstSeed, Index % Width, Index / Width);
        Colors.Add(Color);
    }

    const uint8* ColorBytes = reinterpret_cast<const uint8*>(Colors.GetData());
    UTexture2D* Texture = NewObject<UTexture2D>(NewAnimation, NAME_None, RF_Public | RF_Standalone);
    Texture->Source.Init(Width, Height, 1, 1, TSF_BGRA8, ColorBytes);
    // As a loaded legacy texture, it builds its platform data and holds a resource.
    Texture->PostEditChange();

    FOdysseyAnimationFrame LegacyFrame;
    LegacyFrame.Texture = Texture;
    LegacyFrame.Exposure = 3;
    LegacyFrame.RenderingComposition = {FGuid::NewGuid()};

    const TOptional<FOdysseyAnimationImage> Image = FOdysseyAnimationImage::CreateFromLegacyFrame(NewAnimation, LegacyFrame);
    if (!TestTrue(TEXT("A BGRA8 legacy frame converts"), Image.IsSet()))
    {
        return false;
    }

    const FIntPoint ImageSize = Image->GetSize();
    const EOdysseyAnimationImageState ImageState = Image->GetState();
    TestTrue(TEXT("Legacy size"), ImageSize == FIntPoint(Width, Height));
    TestTrue(TEXT("A legacy image is dirty"), ImageState == EOdysseyAnimationImageState::Dirty);

    // Released as the migration does, with no garbage collection: the texture must cost nothing from now on.
    Odyssey::TextureHelper::ReleaseLegacyTexture(Texture);
    const bool bIsValid = IsValid(Texture);
    const FTextureResource* const Resource = Texture->GetResource();
    const bool bHasSource = Texture->Source.IsValid();
    const bool bIsCompiling = Texture->IsCompiling();
    const UObject* const Outer = Texture->GetOuter();
    const UPackage* const TransientPackage = GetTransientPackage();
    const bool bIsSaved = Texture->HasAnyFlags(RF_Public | RF_Standalone);
    TestFalse(TEXT("The released texture is garbage"), bIsValid);
    TestNull(TEXT("The released texture has no resource"), Resource);
    TestFalse(TEXT("The released texture has no source"), bHasSource);
    TestFalse(TEXT("The released texture is not compiling"), bIsCompiling);
    TestTrue(TEXT("The released texture left the animation"), Outer == TransientPackage);
    TestFalse(TEXT("The released texture is never saved"), bIsSaved);

    // The image owns a copy of the pixels, not the freed source.
    const TArray<uint8> ImageBytes = PixelBytes(*Image);
    const TArray<uint8> ExpectedBytes(ColorBytes, Colors.Num() * sizeof(FColor));
    TestTrue(TEXT("Legacy pixels"), ImageBytes == ExpectedBytes);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLegacyFrameAlphaTest, "Odyssey.Animation.Frames.Legacy.TransparentTextureGivesImageWithAlpha", Odyssey::AnimationEditorTests::Flags)
/** A frame saved as a texture with one transparent pixel becomes an image that tells it has alpha. */
bool FOdysseyAnimationLegacyFrameAlphaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookTests;
    UPackage* const AnimationPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = NewObject<UOdysseyAnimation>(AnimationPackage);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    TArray<FColor> Colors;
    Colors.Init(FColor(40, 20, 30, 255), 4 * 4);
    Colors[5].A = 128;
    const uint8* ColorBytes = reinterpret_cast<const uint8*>(Colors.GetData());
    UTexture2D* Texture = NewObject<UTexture2D>(NewAnimation);
    Texture->Source.Init(4, 4, 1, 1, TSF_BGRA8, ColorBytes);

    FOdysseyAnimationFrame LegacyFrame;
    LegacyFrame.Texture = Texture;
    LegacyFrame.Exposure = 1;
    const TOptional<FOdysseyAnimationImage> Image = FOdysseyAnimationImage::CreateFromLegacyFrame(NewAnimation, LegacyFrame);
    if (!TestTrue(TEXT("A BGRA8 legacy frame converts"), Image.IsSet()))
    {
        return false;
    }

    const bool bHasAlpha = Image->HasAlpha();
    TestTrue(TEXT("The legacy image has alpha"), bHasAlpha);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationSavedAlphaTest, "Odyssey.Animation.Frames.Save.AlphaOfEachImageSurvivesReload", Odyssey::AnimationEditorTests::Flags)
/** An animation saved with an opaque cell then a cell with a transparent pixel loads with an opaque image then an image with alpha. */
bool FOdysseyAnimationSavedAlphaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(MountName);
    const FSavedAnimation Animation(MountPoint, [](UPackage* InPackage) -> UOdysseyAnimation*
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
    using namespace Odyssey::AnimationCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    const FScopedTestMountPoint MountPoint(MountName);
    const FSavedAnimation Animation(MountPoint);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookUnsavedEditTest, "Odyssey.Animation.Cook.UnsavedEditIsAnError", Odyssey::AnimationEditorTests::Flags)
/** An animation edited since its last save is an error, and cooks no image: its saved images show the content of before the edit. */
bool FOdysseyAnimationCookUnsavedEditTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    const FScopedTestMountPoint MountPoint(MountName);
    const FSavedAnimation Animation(MountPoint);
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
    using namespace Odyssey::AnimationCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    const FScopedTestMountPoint MountPoint(MountName);
    const FSavedAnimation Animation(MountPoint);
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
    using namespace Odyssey::AnimationCookTests;
    FScopedDisableValidateOnSave DisableValidation;
    const ITargetPlatform* const Windows = FindWindowsPlatform(*this);
    if (Windows == nullptr)
    {
        return false;
    }

    const FScopedTestMountPoint MountPoint(MountName);
    const FSavedAnimation Animation(MountPoint);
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
