// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#if WITH_DEV_AUTOMATION_TESTS && !WITH_EDITOR
#include "CoreMinimal.h"
#include "Misc/NotNull.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationRun.h"
#include "OdysseyAnimationRunTable.h"

namespace Odyssey::AnimationTests
{
/** Gives a runtime animation runs of two then three frames, starting at frame 0 and showing two images it has no texture for. */
inline void SetTwoRuns(const TNotNull<UOdysseyAnimation*> Animation)
{
    // A runtime animation has no other way to get runs than a cooked asset.
    TArray<FOdysseyAnimationRun> Runs;
    Runs.Emplace(0, 2);
    Runs.Emplace(1, 3);
    FOdysseyAnimationRunTable RunTable(0, MoveTemp(Runs));
    Animation->SetRunTableForTests(MoveTemp(RunTable));
}
}
#endif

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "CoreMinimal.h"
#include "Interfaces/ITargetPlatform.h"
#include "Interfaces/ITargetPlatformManagerModule.h"
#include "Memory/SharedBuffer.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "UObject/Package.h"

#include "OdysseyAnimationCompression.h"
#include "OdysseyAnimationCookFormat.h"
#include "OdysseyAnimationCookFormatResolver.h"
#include "OdysseyAnimationImage.h"

namespace Odyssey::AnimationTests
{
/** The flags of the tests of this module that run in the editor. */
inline constexpr EAutomationTestFlags EditorFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** The platform every editor that runs these tests can cook for. */
inline constexpr FStringView WindowsPlatformName = TEXTVIEW("Windows");

/** Returns the Windows target platform, or null, with a test error, when the editor does not have it. */
inline const ITargetPlatform* FindWindowsPlatform(FAutomationTestBase& Test)
{
    ITargetPlatformManagerModule& PlatformManager = GetTargetPlatformManagerRef();
    const ITargetPlatform* const Platform = PlatformManager.FindTargetPlatform(WindowsPlatformName);
    Test.TestNotNull(TEXT("Windows target platform"), Platform);
    return Platform;
}

/** Returns a target platform an editor may not have, or null, with a warning that the test is skipped, when it does not. */
inline const ITargetPlatform* FindOptionalPlatform(FAutomationTestBase& Test, const FStringView PlatformName)
{
    ITargetPlatformManagerModule& PlatformManager = GetTargetPlatformManagerRef();
    const ITargetPlatform* const Platform = PlatformManager.FindTargetPlatform(PlatformName);
    if (Platform == nullptr)
    {
        TStringBuilder<128> Message;
        Message << TEXT("SKIPPED: the target platform ") << PlatformName << TEXT(" is not installed.");
        const FString MessageString = Message.ToString();
        Test.AddWarning(MessageString);
    }
    return Platform;
}

/** Returns compression settings of the given kind, with the default quality. */
inline FOdysseyAnimationCompression MakeCompression(const TextureCompressionSettings CompressionSettings)
{
    FOdysseyAnimationCompression Compression;
    Compression.CompressionSettings = CompressionSettings;
    return Compression;
}

/** The entries of an animation, or of a project, that has none. */
inline const TMap<FName, FOdysseyAnimationCompression> NoCompressionEntry;

/**
 * Returns the format a platform gives an animation.
 *
 * @param Platform The platform the animation is cooked for
 * @param Compression The default settings of the animation
 * @param Alpha Whether the blocks keep alpha
 * @param PlatformCompression The entries of the animation
 * @param ProjectPlatformCompression The entries of the project
 * @return The format, or an unset optional when the resolver gives none
 */
inline TOptional<FOdysseyAnimationCookFormat> ResolveFormat(
    const TNotNull<const ITargetPlatform*> Platform,
    const FOdysseyAnimationCompression Compression,
    const EOdysseyAnimationCookAlpha Alpha,
    const TMap<FName, FOdysseyAnimationCompression>& PlatformCompression = NoCompressionEntry,
    const TMap<FName, FOdysseyAnimationCompression>& ProjectPlatformCompression = NoCompressionEntry)
{
    const FOdysseyAnimationCookFormatResolver Resolver(Compression, PlatformCompression, ProjectPlatformCompression);
    return Resolver.Resolve(TEXTVIEW("TestAnimation"), Platform, Alpha);
}

/**
 * Returns the format Windows gives an animation that has no entry.
 *
 * @param Test The running test
 * @param CompressionSettings The kind of compression of the default settings of the animation
 * @param Alpha Whether the blocks keep alpha
 * @return The format, or an unset optional, with a test error, when Windows is missing or gives no format
 */
inline TOptional<FOdysseyAnimationCookFormat> ResolveWindowsFormat(FAutomationTestBase& Test, const TextureCompressionSettings CompressionSettings, const EOdysseyAnimationCookAlpha Alpha)
{
    const ITargetPlatform* const Platform = FindWindowsPlatform(Test);
    if (Platform == nullptr)
    {
        return {};
    }

    const FOdysseyAnimationCompression Compression = MakeCompression(CompressionSettings);
    const TOptional<FOdysseyAnimationCookFormat> Format = ResolveFormat(Platform, Compression, Alpha);
    const bool bIsResolved = Format.IsSet();
    Test.TestTrue(TEXT("Format resolved"), bIsResolved);
    return Format;
}

/**
 * Returns an image of an animation holding a copy of the given pixels, owned by the transient package.
 *
 * @param Pixels Size.X * Size.Y BGRA8 sRGB encoded pixels, row by row
 * @param Size The size of the image, in pixels
 * @param State Whether the pixels show what the content of the animation renders
 */
inline FOdysseyAnimationImage MakeImage(const TConstArrayView<FColor> Pixels, const FIntPoint Size, const EOdysseyAnimationImageState State)
{
    UPackage* const Owner = GetTransientPackage();
    const FMemoryView PixelsView = MakeMemoryView(Pixels);
    const FSharedBuffer PixelsBuffer = FSharedBuffer::Clone(PixelsView);
    return FOdysseyAnimationImage::Create(Owner, Size, PixelsBuffer, State);
}

/** Returns the bytes Serialize() writes for an image. */
inline TArray<uint8> SaveImage(FOdysseyAnimationImage& Image)
{
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes, true);
    Image.Serialize(Writer, nullptr);
    return Bytes;
}

/**
 * Returns an up to date image that tells it has alpha though its pixels are opaque, as only a load gives.
 *
 * The image is loaded from the save of the given pixels, in which the byte that tells the alpha is replaced by the one of
 * the save of an image with alpha.
 *
 * @param Test The running test
 * @param OpaquePixels Size.X * Size.Y opaque BGRA8 sRGB encoded pixels, row by row; at least one
 * @param Size The size of the image, in pixels
 * @return The image, or an unset optional, with a test error, when no byte of a save tells the alpha
 */
inline TOptional<FOdysseyAnimationImage> MakeOpaqueImageSavedWithAlpha(FAutomationTestBase& Test, const TConstArrayView<FColor> OpaquePixels, const FIntPoint Size)
{
    FOdysseyAnimationImage OpaqueImage = MakeImage(OpaquePixels, Size, EOdysseyAnimationImageState::UpToDate);
    TArray<FColor> TransparentPixels(OpaquePixels);
    TransparentPixels.Last().A = 254;
    FOdysseyAnimationImage TransparentImage = MakeImage(TransparentPixels, Size, EOdysseyAnimationImageState::UpToDate);
    TArray<uint8> Bytes = SaveImage(OpaqueImage);
    const TArray<uint8> TransparentBytes = SaveImage(TransparentImage);

    // The alpha flag precedes the pixels in a save: it is the first byte where the saves of two images of the same size and state differ.
    const int32 NumComparedBytes = FMath::Min(Bytes.Num(), TransparentBytes.Num());
    int32 AlphaOffset = INDEX_NONE;
    for (int32 ByteIndex = 0; ByteIndex < NumComparedBytes; ByteIndex++)
    {
        if (Bytes[ByteIndex] != TransparentBytes[ByteIndex])
        {
            AlphaOffset = ByteIndex;
            break;
        }
    }

    if (AlphaOffset == INDEX_NONE)
    {
        Test.AddError(TEXT("The saves of an opaque image and of an image with alpha do not differ: no byte tells the alpha."));
        return {};
    }

    // The save of the opaque pixels, with the alpha of the other image.
    Bytes[AlphaOffset] = TransparentBytes[AlphaOffset];
    FOdysseyAnimationImage LoadedImage;
    FMemoryReader Reader(Bytes, true);
    LoadedImage.Serialize(Reader, nullptr);
    return LoadedImage;
}
}
#endif
