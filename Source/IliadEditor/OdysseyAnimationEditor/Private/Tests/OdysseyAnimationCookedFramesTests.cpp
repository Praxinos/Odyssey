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
#include "OdysseyAnimationBakedFrame.h"
#include "OdysseyAnimationCookedFrames.h"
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

/** Returns the bytes of the pixels of a baked frame. */
TArray<uint8> PixelBytes(const FOdysseyAnimationBakedFrame& BakedFrame)
{
    const FSharedBuffer Pixels = BakedFrame.GetPixels();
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
    if (!TestEqual(TEXT("The first platform builds one frame per baked image"), FirstFrames.Num(), 2))
    {
        return false;
    }

    const TConstArrayView<FOdysseyAnimationBakedFrame> BakedFrames = Animation->GetBakedFrames();
    for (int32 Index = 0; Index < FirstFrames.Num(); Index++)
    {
        UTexture2D* Texture = FirstFrames[Index].Texture;
        if (TestNotNull(TEXT("Cooked frame texture"), Texture))
        {
            TestTrue(TEXT("Cooked frame texture is in the animation"), Texture->GetOuter() == Animation.Get());
            const TArray<uint8> TextureBytes = SourceBytes(Texture);
            const TArray<uint8> BakedBytes = PixelBytes(BakedFrames[Index]);
            TestTrue(TEXT("Cooked frame texture holds the baked pixels"), TextureBytes == BakedBytes);
        }
        TestEqual(TEXT("Cooked frame exposure"), FirstFrames[Index].Exposure, BakedFrames[Index].GetExposure());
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
    TestEqual(TEXT("The saved animation keeps its baked frames"), Loaded->GetBakedFrames().Num(), 2);
    const int32 NumSavedTextures = CountTextures(LoadedPackage);
    TestEqual(TEXT("No frame texture is saved"), NumSavedTextures, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookedFramesLegacyTest, "Odyssey.Animation.CookedFrames.Legacy", Odyssey::AnimationEditorTests::Flags)
/** A frame saved as a texture by older editors becomes a baked frame with its pixels, and its texture is released at once. */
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

    const TOptional<FOdysseyAnimationBakedFrame> BakedFrame = FOdysseyAnimationBakedFrame::CreateFromLegacyFrame(Animation.Get(), LegacyFrame);
    if (!TestTrue(TEXT("A BGRA8 legacy frame converts"), BakedFrame.IsSet()))
    {
        return false;
    }

    TestEqual(TEXT("Legacy exposure"), BakedFrame->GetExposure(), 3);
    const TConstArrayView<FOdysseyRenderingCompositionEntry> BakedComposition = BakedFrame->GetRenderingComposition();
    const TArray<FGuid> RenderingComposition = UE::OdysseyRendering::GetRenderingIds(BakedComposition);
    TestTrue(TEXT("Legacy rendering composition"), RenderingComposition == LegacyFrame.RenderingComposition);
    TestTrue(TEXT("Legacy size"), BakedFrame->GetSize() == FIntPoint(Width, Height));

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

    // The baked frame owns a copy of the pixels, not the freed source.
    const TArray<uint8> BakedBytes = PixelBytes(*BakedFrame);
    const TArray<uint8> ExpectedBytes(ColorBytes, Colors.Num() * sizeof(FColor));
    TestTrue(TEXT("Legacy pixels"), BakedBytes == ExpectedBytes);
    return true;
}

#endif
