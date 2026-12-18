// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationImage.h"
#include "OdysseyTextureHelper.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

/** A cook of an animation no editor save gave images to, and the images made from the frames older editors saved as textures. */
namespace Odyssey::AnimationEditorCoreCookTests
{
using namespace Odyssey::AnimationEditorTests;

/** Returns the bytes of the pixels of an image of an animation. */
TArray<uint8> PixelBytes(const FOdysseyAnimationImage& Image)
{
    const FSharedBuffer Pixels = Image.GetPixels();
    const uint8* PixelData = static_cast<const uint8*>(Pixels.GetData());
    const int64 NumBytes = static_cast<int64>(Pixels.GetSize());
    return TArray<uint8>(PixelData, NumBytes);
}

/** Returns the colors Fill() writes with FirstSeed, row by row, for an image of the size of the animations of MakeAnimation(). */
TArray<FColor> MakeLegacyColors()
{
    const int32 NumColors = Width * Height;
    TArray<FColor> Colors;
    Colors.Reserve(NumColors);
    for (int32 Index = 0; Index < NumColors; Index++)
    {
        const FColor Color = FillColor(FirstSeed, Index % Width, Index / Width);
        Colors.Add(Color);
    }
    return Colors;
}

/**
 * Creates, in an owner, a texture as older editors saved a frame of an animation: public and standalone,
 * of Width x Height pixels, with Colors (Width * Height colors) as its BGRA8 source.
 */
UTexture2D* MakeLegacyTexture(const TNotNull<UObject*> Owner, const TConstArrayView<FColor> Colors)
{
    const uint8* const ColorBytes = reinterpret_cast<const uint8*>(Colors.GetData());
    UObject* const Outer = Owner;
    UTexture2D* const Texture = NewObject<UTexture2D>(Outer, NAME_None, RF_Public | RF_Standalone);
    Texture->Source.Init(Width, Height, 1, 1, TSF_BGRA8, ColorBytes);
    return Texture;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookNeverSavedTest, "Odyssey.Animation.Cook.NeverSavedAnimationIsAnError", Odyssey::AnimationEditorTests::Flags)
/** An animation with frames that no editor save gave an image to is an error, logged once, and cooks no image. */
bool FOdysseyAnimationCookNeverSavedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreCookTests;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLegacyFrameTest, "Odyssey.Animation.Frames.Legacy.TextureBecomesDirtyImage", Odyssey::AnimationEditorTests::Flags)
/** A frame saved as a texture by older editors becomes a dirty image of its size, holding a copy of its pixels: they outlive the release of the texture. */
// Remove with FOdysseyAnimationImage::CreateFromLegacyFrame, when animations saved before FOdysseyAnimationObjectVersion::FramesStoredAsImagesAndRuns can no longer be loaded.
bool FOdysseyAnimationLegacyFrameTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreCookTests;
    UPackage* const AnimationPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = NewObject<UOdysseyAnimation>(AnimationPackage);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    const TArray<FColor> Colors = MakeLegacyColors();
    UTexture2D* const Texture = MakeLegacyTexture(NewAnimation, Colors);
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

    // The source is freed as the migration does once the image is created: an image showing the source, not a copy, would lose its pixels.
    Odyssey::TextureHelper::ReleaseLegacyTexture(Texture);
    const TArray<uint8> ImageBytes = PixelBytes(*Image);
    const uint8* const ColorBytes = reinterpret_cast<const uint8*>(Colors.GetData());
    const TArray<uint8> ExpectedBytes(ColorBytes, Colors.Num() * sizeof(FColor));
    TestTrue(TEXT("Legacy pixels"), ImageBytes == ExpectedBytes);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLegacyTextureReleaseTest, "Odyssey.Animation.Frames.Legacy.ReleasedTextureIsFreed", Odyssey::AnimationEditorTests::Flags)
/** A texture older editors saved a frame as, once released with no garbage collection, costs nothing: it is garbage, without resource, source nor build in progress. */
// Remove with Odyssey::TextureHelper::ReleaseLegacyTexture, when animations saved before FOdysseyAnimationObjectVersion::FramesStoredAsImagesAndRuns can no longer be loaded.
bool FOdysseyAnimationLegacyTextureReleaseTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreCookTests;
    UPackage* const AnimationPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = NewObject<UOdysseyAnimation>(AnimationPackage);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    const TArray<FColor> Colors = MakeLegacyColors();
    UTexture2D* const Texture = MakeLegacyTexture(NewAnimation, Colors);
    // As a loaded legacy texture, it builds its platform data and holds a resource.
    Texture->PostEditChange();

    Odyssey::TextureHelper::ReleaseLegacyTexture(Texture);
    const bool bIsValid = IsValid(Texture);
    const FTextureResource* const Resource = Texture->GetResource();
    const bool bHasSource = Texture->Source.IsValid();
    const bool bIsCompiling = Texture->IsCompiling();
    TestFalse(TEXT("The released texture is garbage"), bIsValid);
    TestNull(TEXT("The released texture has no resource"), Resource);
    TestFalse(TEXT("The released texture has no source"), bHasSource);
    TestFalse(TEXT("The released texture is not compiling"), bIsCompiling);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLegacyFrameAlphaTest, "Odyssey.Animation.Frames.Legacy.TransparentTextureGivesImageWithAlpha", Odyssey::AnimationEditorTests::Flags)
/** A frame saved as a texture with one transparent pixel becomes an image that tells it has alpha. */
// Remove with FOdysseyAnimationImage::CreateFromLegacyFrame, when animations saved before FOdysseyAnimationObjectVersion::FramesStoredAsImagesAndRuns can no longer be loaded.
bool FOdysseyAnimationLegacyFrameAlphaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreCookTests;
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

#endif
