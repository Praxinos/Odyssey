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
#include "OdysseyAnimationCookedFrames.h"
#include "OdysseyAnimationImage.h"
#include "OdysseyAnimationImageState.h"
#include "OdysseyTextureHelper.h"

#include "OdysseyAnimationEditorTestUtils.h"

namespace Odyssey::AnimationCookedFramesTests
{
using namespace Odyssey::AnimationEditorTests;

/** Returns the bytes of the first mip of the source of a texture; empty when the source cannot be read. */
TArray<uint8> SourceBytes(const TNotNull<UTexture2D*> Texture)
{
    const int64 NumBytes = Texture->Source.CalcMipSize(0);
    const uint8* MipData = Texture->Source.LockMipReadOnly(0);
    if (!MipData)
    {
        return {};
    }

    TArray<uint8> Bytes(MipData, NumBytes);
    Texture->Source.UnlockMip(0);
    return Bytes;
}

/** Returns the linear colors of the BGRA8 sRGB encoded source of a texture; empty when the source cannot be read. */
TArray<FLinearColor> SourcePixels(const TNotNull<UTexture2D*> Texture)
{
    const TArray<uint8> Bytes = SourceBytes(Texture);
    const FColor* ColorData = reinterpret_cast<const FColor*>(Bytes.GetData());
    const int32 NumColors = static_cast<int32>(Bytes.Num() / sizeof(FColor));
    const TConstArrayView<FColor> Colors(ColorData, NumColors);
    TArray<FLinearColor> LinearColors;
    LinearColors.Reserve(Colors.Num());
    for (const FColor Color : Colors)
    {
        const FLinearColor LinearColor = FLinearColor::FromSRGBColor(Color);
        LinearColors.Add(LinearColor);
    }
    return LinearColors;
}

/** Returns the bytes of the pixels of an image of an animation. */
TArray<uint8> PixelBytes(const FOdysseyAnimationImage& Image)
{
    const FSharedBuffer Pixels = Image.GetPixels();
    const uint8* PixelData = static_cast<const uint8*>(Pixels.GetData());
    const int64 NumBytes = static_cast<int64>(Pixels.GetSize());
    return TArray<uint8>(PixelData, NumBytes);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookedFramesLifetimeTest, "Odyssey.Animation.CookedFrames.Lifetime", Odyssey::AnimationEditorTests::Flags)
/**
 * A cook builds the runtime frames from the baked pixels once for all its target platforms,
 * and discards them out of the animation when the last platform releases them.
 */
bool FOdysseyAnimationCookedFramesLifetimeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookedFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FGuid Guid = FGuid::NewGuid();
    const FString Id = Guid.ToString(EGuidFormats::Digits);
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationCookedFramesTest/"));
    UPackage* Package = CreatePackage(*(MountPoint.Mount + Id));
    UOdysseyAnimation* NewAnimation = MakeAnimation(Package, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    const FString Filename = MountPoint.Directory / (Id + TEXT(".uasset"));
    IFileManager& FileManager = IFileManager::Get();
    FileManager.MakeDirectory(*MountPoint.Directory, true);
    ON_SCOPE_EXIT
    {
        FileManager.Delete(*Filename);
    };
    const FSavePackageArgs Args = MakeTestSaveArgs();
    if (!TestTrue(TEXT("Save animation"), UPackage::SavePackage(Package, Animation.Get(), *Filename, Args)))
    {
        return false;
    }

    const TConstArrayView<ITargetPlatform*> Platforms = TargetPlatforms();
    if (!TestTrue(TEXT("The editor has two target platforms"), Platforms.Num() >= 2))
    {
        return false;
    }

    Animation->BeginCacheForCookedPlatformData(Platforms[0]);
    const TConstArrayView<FOdysseyAnimationFrame> AcquiredFrames = RuntimeFrames(Animation.Get());
    const TArray<FOdysseyAnimationFrame> FirstFrames(AcquiredFrames);
    if (!TestEqual(TEXT("The first platform builds one frame per image"), FirstFrames.Num(), 2))
    {
        return false;
    }

    const TConstArrayView<FOdysseyAnimationImage> Images = Animation->GetImages();
    if (!TestEqual(TEXT("The save keeps both images"), Images.Num(), 2))
    {
        return false;
    }

    for (int32 Index = 0; Index < FirstFrames.Num(); Index++)
    {
        UTexture2D* Texture = FirstFrames[Index].Texture;
        if (TestNotNull(TEXT("Cooked frame texture"), Texture))
        {
            TestTrue(TEXT("Cooked frame texture is in the animation"), Texture->GetOuter() == Animation.Get());
            const TArray<uint8> TextureBytes = SourceBytes(Texture);
            const TArray<uint8> ImageBytes = PixelBytes(Images[Index]);
            TestTrue(TEXT("Cooked frame texture holds the pixels of its image"), TextureBytes == ImageBytes);
        }
    }

    Animation->BeginCacheForCookedPlatformData(Platforms[1]);
    Animation->BeginCacheForCookedPlatformData(Platforms[1]);
    const TConstArrayView<FOdysseyAnimationFrame> SharedFrames = RuntimeFrames(Animation.Get());
    TestTrue(TEXT("Other platforms share the frames of the first"), SharedFrames.Num() == 2 && SharedFrames[0].Texture == FirstFrames[0].Texture);

    Animation->ClearCachedCookedPlatformData(Platforms[0]);
    TestEqual(TEXT("Frames outlive a platform another one still uses"), RuntimeFrames(Animation.Get()).Num(), 2);

    Animation->ClearCachedCookedPlatformData(Platforms[1]);
    TestTrue(TEXT("The last platform empties the frames"), RuntimeFrames(Animation.Get()).IsEmpty());
    const UPackage* TransientPackage = GetTransientPackage();
    for (const FOdysseyAnimationFrame& Frame : FirstFrames)
    {
        TestTrue(TEXT("Discarded texture leaves the animation"), Frame.Texture->GetOuter() == TransientPackage);
        TestTrue(TEXT("Discarded texture is never saved"), Frame.Texture->HasAnyFlags(RF_Transient) && !Frame.Texture->HasAnyFlags(RF_Public));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookedFramesFirstFrameTest, "Odyssey.Animation.Frames.Range.FirstFrameSurvivesCook", Odyssey::AnimationEditorTests::Flags)
/** Once cooked, each frame of an animation that does not start at frame 0 finds the texture of the cell it shows. */
bool FOdysseyAnimationCookedFramesFirstFrameTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookedFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FGuid Guid = FGuid::NewGuid();
    const FString Id = Guid.ToString(EGuidFormats::Digits);
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationCookedFramesTest/"));
    const FString PackageName = MountPoint.Mount + Id;
    UPackage* const Package = CreatePackage(*PackageName);
    UOdysseyAnimation* const NewAnimation = MakeAnimation(Package, EOdysseyAnimationFormat::BGRA8);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    // Frames 1 to 3 of the cells exposed on frames 0-1 and 2-4.
    NewAnimation->SetLeftBoundMode(EOdysseyAnimationBoundMode::Manual);
    NewAnimation->SetRightBoundMode(EOdysseyAnimationBoundMode::Manual);
    NewAnimation->SetLeftBoundValue(1);
    NewAnimation->SetRightBoundValue(3);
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

    const TConstArrayView<ITargetPlatform*> Platforms = TargetPlatforms();
    if (!TestFalse(TEXT("The editor has a target platform"), Platforms.IsEmpty()))
    {
        return false;
    }

    const ITargetPlatform* const Platform = Platforms[0];
    NewAnimation->BeginCacheForCookedPlatformData(Platform);
    ON_SCOPE_EXIT
    {
        NewAnimation->ClearCachedCookedPlatformData(Platform);
    };
    const TConstArrayView<FOdysseyAnimationFrame> CookedFrames = RuntimeFrames(NewAnimation);
    const int32 FrameBeforeIndex = NewAnimation->GetFrameIndexAtFrame(0);
    const int32 FrameAfterIndex = NewAnimation->GetFrameIndexAtFrame(4);
    TestEqual(TEXT("Frame 0 is before the animation"), FrameBeforeIndex, static_cast<int32>(INDEX_NONE));
    TestEqual(TEXT("Frame 4 is after the animation"), FrameAfterIndex, static_cast<int32>(INDEX_NONE));

    const uint8 ExpectedSeeds[] = {FirstSeed, SecondSeed, SecondSeed};
    for (int32 Frame = 1; Frame <= 3; ++Frame)
    {
        const FString Label = FString::Printf(TEXT("Cooked texture of frame %d"), Frame);
        const int32 FrameIndex = NewAnimation->GetFrameIndexAtFrame(Frame);
        if (!TestTrue(Label, CookedFrames.IsValidIndex(FrameIndex)))
        {
            continue;
        }

        UTexture2D* const Texture = CookedFrames[FrameIndex].Texture;
        if (!TestNotNull(Label, Texture))
        {
            continue;
        }

        const TArray<FLinearColor> Expected = ExpectedFillPixels(ExpectedSeeds[Frame - 1]);
        const TArray<FLinearColor> Cooked = SourcePixels(Texture);
        ComparePixels(*this, *Label, Expected, Cooked, 0.01f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookedFramesEditorSaveTest, "Odyssey.Animation.CookedFrames.EditorSave", Odyssey::AnimationEditorTests::Flags)
/** An editor save while a cook holds runtime frames writes neither the frames nor their textures. */
bool FOdysseyAnimationCookedFramesEditorSaveTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookedFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FGuid Guid = FGuid::NewGuid();
    const FString Id = Guid.ToString(EGuidFormats::Digits);
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationCookedFramesTest/"));
    const FString PackageName = MountPoint.Mount + Id;
    UPackage* Package = CreatePackage(*PackageName);
    UOdysseyAnimation* NewAnimation = MakeAnimation(Package, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    const FString AssetName = Animation->GetName();
    const FString Filename = MountPoint.Directory / (Id + TEXT(".uasset"));
    IFileManager& FileManager = IFileManager::Get();
    FileManager.MakeDirectory(*MountPoint.Directory, true);
    ON_SCOPE_EXIT
    {
        FileManager.Delete(*Filename);
    };
    const FSavePackageArgs Args = MakeTestSaveArgs();
    if (!TestTrue(TEXT("Save animation"), UPackage::SavePackage(Package, Animation.Get(), *Filename, Args)))
    {
        return false;
    }

    const TConstArrayView<ITargetPlatform*> Platforms = TargetPlatforms();
    if (!TestFalse(TEXT("The editor has a target platform"), Platforms.IsEmpty()))
    {
        return false;
    }

    const ITargetPlatform* Platform = Platforms[0];
    Animation->BeginCacheForCookedPlatformData(Platform);
    TestEqual(TEXT("A cook holds runtime frames"), RuntimeFrames(Animation.Get()).Num(), 2);
    if (!TestTrue(TEXT("Save animation during the cook"), UPackage::SavePackage(Package, Animation.Get(), *Filename, Args)))
    {
        return false;
    }
    Animation->ClearCachedCookedPlatformData(Platform);

    Package->Rename(*(PackageName + TEXT("_Original")), nullptr, REN_DontCreateRedirectors | REN_NonTransactional);
    UPackage* LoadedPackage = LoadPackage(nullptr, *PackageName, LOAD_None);
    if (!TestNotNull(TEXT("Reload animation package"), LoadedPackage))
    {
        return false;
    }

    const UOdysseyAnimation* Loaded = FindObject<UOdysseyAnimation>(LoadedPackage, *AssetName);
    if (!TestNotNull(TEXT("Reload animation"), Loaded))
    {
        return false;
    }

    TestTrue(TEXT("The saved animation has no runtime frame"), RuntimeFrames(Loaded).IsEmpty());
    const TConstArrayView<FOdysseyAnimationImage> LoadedImages = Loaded->GetImages();
    TestEqual(TEXT("The saved animation keeps its images"), LoadedImages.Num(), 2);
    const int32 NumSavedTextures = CountTextures(LoadedPackage);
    TestEqual(TEXT("No frame texture is saved"), NumSavedTextures, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookedFramesLegacyTest, "Odyssey.Animation.CookedFrames.Legacy", Odyssey::AnimationEditorTests::Flags)
/** A frame saved as a texture by older editors becomes a stale image with its pixels, which outlive the release of the texture. */
bool FOdysseyAnimationCookedFramesLegacyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookedFramesTests;
    UOdysseyAnimation* NewAnimation = NewObject<UOdysseyAnimation>(GetTransientPackage());
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    TArray<FColor> Colors;
    Colors.Reserve(Width * Height);
    for (int32 Index = 0; Index < Width * Height; Index++)
    {
        const FColor Color = FillColor(FirstSeed, Index % Width, Index / Width);
        Colors.Add(Color);
    }

    const uint8* ColorBytes = reinterpret_cast<const uint8*>(Colors.GetData());
    UTexture2D* Texture = NewObject<UTexture2D>(Animation.Get(), NAME_None, RF_Public | RF_Standalone);
    Texture->Source.Init(Width, Height, 1, 1, TSF_BGRA8, ColorBytes);
    // As a loaded legacy texture, it builds its platform data and holds a resource.
    Texture->PostEditChange();

    FOdysseyAnimationFrame LegacyFrame;
    LegacyFrame.Texture = Texture;
    LegacyFrame.Exposure = 3;
    LegacyFrame.RenderingComposition = {FGuid::NewGuid()};

    const TOptional<FOdysseyAnimationImage> Image = FOdysseyAnimationImage::CreateFromLegacyFrame(Animation.Get(), LegacyFrame);
    if (!TestTrue(TEXT("A BGRA8 legacy frame converts"), Image.IsSet()))
    {
        return false;
    }

    const FIntPoint ImageSize = Image->GetSize();
    const EOdysseyAnimationImageState ImageState = Image->GetState();
    TestTrue(TEXT("Legacy size"), ImageSize == FIntPoint(Width, Height));
    TestTrue(TEXT("A legacy image is stale"), ImageState == EOdysseyAnimationImageState::Stale);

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

#endif
