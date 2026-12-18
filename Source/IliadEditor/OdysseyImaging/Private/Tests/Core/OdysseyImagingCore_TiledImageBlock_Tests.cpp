// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyTiledImageBlock.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/AutomationTest.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"

#include "Tests/OdysseyImagingTestUtils.h"
#include "ULISLoaderModule.h"

// Transitional with the FBlock adapters, which stay while CPU tools use blocks: when the adapters go, port FormatRoundTrip,
// EmptyAreaCopiesNothing, PartialCopyKeepsSurroundingPixels, SetFromBlockStoresBlockPixels, SetFromTransparentBlockCreatesNoTile
// and EightBitTilesRejectSRGBBlock to the render-target API rather than deleting them; TileFormatForBlockFormat goes with
// TiledImageFormatForULISFormat().
namespace Odyssey::ImagingCoreTiledImageBlockTests
{
using Odyssey::ImagingTests::CheckBlock;
using Odyssey::ImagingTests::MakeEmptyImage;
using Odyssey::ImagingTests::MakePatternBlock;
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** A block format and the tile format storing it, with the tolerance of a round trip, in source units. */
struct FFormatCase
{
    ::ULIS::eFormat BlockFormat;
    EOdysseyTiledImageFormat TileFormat;
    /** The engine pixel format of the tiles, which a render target compatible with them uses. */
    EPixelFormat PixelFormat;
    double Tolerance;
    const TCHAR* Name;
};

// The pixel formats come from what a tile format holds, four values in R, G, B, A memory order: 8-bit unsigned values for
// RGBA8 (PF_R8G8B8A8), half floats for RGBA16F (PF_FloatRGBA) and 32-bit floats for RGBA32F (PF_A32B32G32R32F, the only
// engine format of four 32-bit floats, stored as R, G, B, A despite its name).
const FFormatCase FormatCases[] = {
    { ::ULIS::Format_BGRA8, EOdysseyTiledImageFormat::RGBA8, PF_R8G8B8A8, 0.0, TEXT("BGRA8 in RGBA8") },
    { ::ULIS::Format_RGBA8, EOdysseyTiledImageFormat::RGBA8, PF_R8G8B8A8, 0.0, TEXT("RGBA8 in RGBA8") },
    { ::ULIS::Format_RGBA16, EOdysseyTiledImageFormat::RGBA32F, PF_A32B32G32R32F, 1.0, TEXT("RGBA16 in RGBA32F") },
    { ::ULIS::Format_RGBAF, EOdysseyTiledImageFormat::RGBA32F, PF_A32B32G32R32F, 0.0, TEXT("RGBAF in RGBA32F") },
    // Multiples of 1/256 are exact in half floats.
    { ::ULIS::Format_RGBAF, EOdysseyTiledImageFormat::RGBA16F, PF_FloatRGBA, 0.0, TEXT("RGBAF in RGBA16F") },
};

/** The side, in pixels, of the gradient blocks and of the render target they are uploaded into. */
constexpr int32 GradientSize = 80;

/** Counts the UTexture2D objects of the process: take a baseline, then compare with it after the code under test. */
int32 CountTextures()
{
    int32 Count = 0;
    for (TObjectIterator<UTexture2D> It; It; ++It)
    {
        ++Count;
    }
    return Count;
}

/** Returns a float block of GradientSize pixels a side whose pixel at (X, Y) is (X / GradientSize, Y / GradientSize, Blue, 1). */
[[nodiscard]] TSharedRef<::ULIS::FBlock> MakeGradientBlock(float Blue)
{
    TSharedRef<::ULIS::FBlock> Block = MakeShared<::ULIS::FBlock>(GradientSize, GradientSize, ::ULIS::Format_RGBAF);
    for (int32 PixelY = 0; PixelY < GradientSize; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < GradientSize; ++PixelX)
        {
            uint8* const PixelBits = Block->PixelBits(static_cast<uint16>(PixelX), static_cast<uint16>(PixelY));
            float* const Pixel = reinterpret_cast<float*>(PixelBits);
            Pixel[0] = PixelX / float(GradientSize);
            Pixel[1] = PixelY / float(GradientSize);
            Pixel[2] = Blue;
            Pixel[3] = 1.0f;
        }
    }
    return Block;
}

/**
 * Creates an RGBA32F render target of GradientSize pixels a side holding the pixels of MakeGradientBlock(Blue), as the
 * target of an edit session does: rendered from the tiles of an image, not written by CopyBlockToRenderTarget().
 *
 * @return The target, or null, with the reason logged, when the image or the target cannot be created.
 */
[[nodiscard]] TStrongObjectPtr<UTextureRenderTarget2D> MakeGradientTarget(float Blue)
{
    const TSharedRef<::ULIS::FBlock> Background = MakeGradientBlock(Blue);
    const TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEmptyImage(EOdysseyTiledImageFormat::RGBA32F);
    const FIntRect Bounds(0, 0, GradientSize, GradientSize);
    const bool bCopied = Odyssey::TiledImage::CopyFromBlock(*Image, *Background, Bounds, FIntPoint::ZeroValue);
    if (!bCopied)
    {
        UE_LOGF(LogTemp, Warning, "Cannot copy the gradient block into the image.");
        return TStrongObjectPtr<UTextureRenderTarget2D>();
    }

    const FIntPoint Size(GradientSize, GradientSize);
    UTextureRenderTarget2D* const NewTarget = Image->CreateRenderTarget(Size);
    TStrongObjectPtr<UTextureRenderTarget2D> Target(NewTarget);
    if (!NewTarget)
    {
        UE_LOGF(LogTemp, Warning, "Cannot create the gradient render target.");
        return Target;
    }

    Image->Render(NewTarget, Bounds, FIntPoint::ZeroValue);
    // The target is filled on the render thread.
    FlushRenderingCommands();
    return Target;
}
}

// Transitional with the FBlock adapters: see the top of this file.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageBlockTileFormatTest, "Odyssey.Imaging.TiledImage.Block.TileFormatForBlockFormat", Odyssey::ImagingCoreTiledImageBlockTests::TestFlags)
/**
 * TiledImageFormatForULISFormat() gives the tile format storing a block without precision loss: RGBA8 for 8-bit blocks,
 * RGBA16F for 8-bit blocks of sRGB encoded colors, RGBA32F for 16-bit and float blocks.
 */
bool FOdysseyTiledImageBlockTileFormatTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageBlockTests;
    using namespace Odyssey::TiledImage;
    TestEqual(TEXT("8-bit blocks use RGBA8 tiles"), TiledImageFormatForULISFormat(::ULIS::Format_BGRA8), EOdysseyTiledImageFormat::RGBA8);
    TestEqual(TEXT("Linear 8-bit blocks use RGBA8 tiles"), TiledImageFormatForULISFormat(::ULIS::Format_Linear_RGBA8), EOdysseyTiledImageFormat::RGBA8);
    TestEqual(TEXT("16-bit blocks use RGBA32F tiles"), TiledImageFormatForULISFormat(::ULIS::Format_RGBA16), EOdysseyTiledImageFormat::RGBA32F);
    TestEqual(TEXT("Float blocks use RGBA32F tiles"), TiledImageFormatForULISFormat(::ULIS::Format_RGBAF), EOdysseyTiledImageFormat::RGBA32F);
    TestEqual(TEXT("sRGB 8-bit blocks are stored in half floats"), TiledImageFormatForULISFormat(::ULIS::Format_BGRA8, true), EOdysseyTiledImageFormat::RGBA16F);
    return true;
}

// Transitional with the FBlock adapters: see the top of this file.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageBlockFormatsTest, "Odyssey.Imaging.TiledImage.Block.FormatRoundTrip", Odyssey::ImagingCoreTiledImageBlockTests::TestFlags)
/**
 * A part of a block copied into an image, at a position not aligned on tiles, is read back as it was in every block format,
 * and the pixels around it stay transparent.
 */
bool FOdysseyTiledImageBlockFormatsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageBlockTests;
    using namespace Odyssey::TiledImage;
    // Not aligned on tiles, partly at negative coordinates.
    const FIntRect SourceRect(5, 3, 95, 67);
    const FIntPoint Position(-37, 21);
    const FIntPoint Size = SourceRect.Size();
    for (const FFormatCase& Case : FormatCases)
    {
        TSharedPtr<::ULIS::FBlock> Source = MakePatternBlock(100, 70, Case.BlockFormat, 11);
        TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEmptyImage(Case.TileFormat);
        TestTrue(FString::Printf(TEXT("%s: copy"), Case.Name), CopyFromBlock(*Image, *Source, SourceRect, Position));

        // Read a margin around the copy, which must stay transparent.
        const FIntRect ReadRect(Position - FIntPoint(4, 4), Position + Size + FIntPoint(4, 4));
        TSharedPtr<::ULIS::FBlock> Read = CopyToBlock(*Image, ReadRect, Case.BlockFormat);
        CheckBlock(*this, Case.Name, Read.Get(), FIntPoint(4, 4), Source.Get(), SourceRect.Min, Size, Case.Tolerance);
        CheckBlock(*this, Case.Name, Read.Get(), FIntPoint::ZeroValue, nullptr, FIntPoint::ZeroValue, FIntPoint(ReadRect.Width(), 4), 0.0);
    }
    return true;
}

// Transitional with the FBlock adapters: see the top of this file.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageBlockEmptyAreaTest, "Odyssey.Imaging.TiledImage.Block.EmptyAreaCopiesNothing", Odyssey::ImagingCoreTiledImageBlockTests::TestFlags)
/** An area outside the block, or without pixels, is not copied into an image, and an area without pixels is not read from it. */
bool FOdysseyTiledImageBlockEmptyAreaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageBlockTests;
    using namespace Odyssey::TiledImage;
    const TSharedPtr<::ULIS::FBlock> Source = MakePatternBlock(16, 16, ::ULIS::Format_RGBA8, 0);
    const TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEmptyImage(EOdysseyTiledImageFormat::RGBA8);
    const FIntRect OutsideRect(20, 20, 30, 30);
    const bool bOutsideCopied = CopyFromBlock(*Image, *Source, OutsideRect, FIntPoint::ZeroValue);
    TestFalse(TEXT("A rectangle outside the block copies nothing"), bOutsideCopied);
    const FIntRect EmptyRect(4, 4, 4, 8);
    const bool bEmptyCopied = CopyFromBlock(*Image, *Source, EmptyRect, FIntPoint::ZeroValue);
    TestFalse(TEXT("An empty rectangle copies nothing"), bEmptyCopied);
    const FIntRect EmptyReadRect(0, 0, 0, 8);
    const TSharedPtr<::ULIS::FBlock> Read = CopyToBlock(*Image, EmptyReadRect, ::ULIS::Format_RGBA8);
    TestNull(TEXT("An empty rectangle reads nothing"), Read.Get());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageBlockPartialTest, "Odyssey.Imaging.TiledImage.Block.PartialCopyKeepsSurroundingPixels", Odyssey::ImagingCoreTiledImageBlockTests::TestFlags)
bool FOdysseyTiledImageBlockPartialTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageBlockTests;
    using namespace Odyssey::TiledImage;
    TSharedPtr<::ULIS::FBlock> Background = MakePatternBlock(96, 96, ::ULIS::Format_RGBA8, 3);
    TSharedPtr<::ULIS::FBlock> Patch = MakePatternBlock(20, 10, ::ULIS::Format_RGBA8, 101);
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEmptyImage(EOdysseyTiledImageFormat::RGBA8);
    CopyFromBlock(*Image, *Background, FIntRect(0, 0, 96, 96), FIntPoint::ZeroValue);
    // Crosses the boundary of four 32-pixel tiles.
    const FIntPoint PatchPosition(25, 27);
    CopyFromBlock(*Image, *Patch, FIntRect(0, 0, 20, 10), PatchPosition);

    TSharedPtr<::ULIS::FBlock> Read = CopyToBlock(*Image, FIntRect(0, 0, 96, 96), ::ULIS::Format_RGBA8);
    if (!TestNotNull(TEXT("Read image"), Read.Get()))
    {
        return false;
    }
    for (int32 Y = 0; Y < 96; ++Y)
    {
        for (int32 X = 0; X < 96; ++X)
        {
            const FIntPoint InPatch = FIntPoint(X, Y) - PatchPosition;
            const bool bInPatch = InPatch.X >= 0 && InPatch.Y >= 0 && InPatch.X < 20 && InPatch.Y < 10;
            const ::ULIS::FBlock& Expected = bInPatch ? *Patch : *Background;
            const FIntPoint ExpectedOrigin = bInPatch ? InPatch : FIntPoint(X, Y);
            if (!CheckBlock(*this, bInPatch ? TEXT("Patch") : TEXT("Background"), Read.Get(), FIntPoint(X, Y), &Expected, ExpectedOrigin, FIntPoint(1, 1), 0.0))
            {
                return false;
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageCompatibleTargetTest, "Odyssey.Imaging.TiledImage.Block.CompatibleRenderTarget", Odyssey::ImagingCoreTiledImageBlockTests::TestFlags)
/**
 * CreateRenderTarget() creates a target in the pixel format of the tiles: an image rendered into it, then copied from it
 * into another image, keeps its pixels.
 */
bool FOdysseyTiledImageCompatibleTargetTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageBlockTests;
    using namespace Odyssey::TiledImage;
    for (const FFormatCase& Case : FormatCases)
    {
        TSharedPtr<::ULIS::FBlock> Source = MakePatternBlock(70, 50, Case.BlockFormat, 57);
        TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEmptyImage(Case.TileFormat);
        CopyFromBlock(*Image, *Source, FIntRect(0, 0, 70, 50), FIntPoint(9, -14));

        // Render to a compatible target, then copy it into another image: the path of render-target based editing.
        TStrongObjectPtr<UTextureRenderTarget2D> Target(Image->CreateRenderTarget(FIntPoint(70, 50)));
        if (!TestNotNull(Case.Name, Target.Get()))
        {
            continue;
        }
        const EPixelFormat TargetFormat = Target->GetFormat();
        TestEqual(FString::Printf(TEXT("%s: target uses the tile pixel format"), Case.Name), TargetFormat, Case.PixelFormat);
        Image->Render(Target.Get(), FIntRect(9, -14, 79, 36), FIntPoint::ZeroValue);
        TStrongObjectPtr<UOdysseyTiledImage> Copy = MakeEmptyImage(Case.TileFormat);
        Copy->CopyFromTexture(Target.Get(), FIntRect(0, 0, 70, 50), FIntPoint(9, -14));
        FlushRenderingCommands();

        TSharedPtr<::ULIS::FBlock> Read = CopyToBlock(*Copy, FIntRect(9, -14, 79, 36), Case.BlockFormat);
        CheckBlock(*this, Case.Name, Read.Get(), FIntPoint::ZeroValue, Source.Get(), FIntPoint::ZeroValue, FIntPoint(70, 50), Case.Tolerance);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageRenderTargetEmptySizeTest, "Odyssey.Imaging.TiledImage.CreateRenderTargetRejectsEmptySize", Odyssey::ImagingCoreTiledImageBlockTests::TestFlags)
/** CreateRenderTarget() creates no render target for a size without pixels. */
bool FOdysseyTiledImageRenderTargetEmptySizeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageBlockTests;
    const TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEmptyImage(EOdysseyTiledImageFormat::RGBA8);
    const FIntPoint EmptySize(0, 16);
    const UTextureRenderTarget2D* const Target = Image->CreateRenderTarget(EmptySize);
    TestNull(TEXT("An empty size creates no target"), Target);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageBlockSRGBTest, "Odyssey.Imaging.TiledImage.Block.SRGBRoundTrip", Odyssey::ImagingCoreTiledImageBlockTests::TestFlags)
/** 8-bit sRGB encoded blocks are stored as linear colors, and every encoded value is read back exactly. */
bool FOdysseyTiledImageBlockSRGBTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageBlockTests;
    using namespace Odyssey::TiledImage;
    // Every 8-bit value appears in every color channel; BGRA8 is stored as B, G, R, A.
    constexpr int32 Size = 16;
    TSharedPtr<::ULIS::FBlock> Block = MakeShared<::ULIS::FBlock>(Size, Size, ::ULIS::Format_BGRA8);
    TArray<FColor> Colors;
    for (int32 Index = 0; Index < Size * Size; ++Index)
    {
        const FColor Color(uint8((Index * 7) % 256), uint8(255 - Index), uint8(Index), uint8(1 + Index % 255));
        uint8* Pixel = Block->PixelBits(static_cast<uint16>(Index % Size), static_cast<uint16>(Index / Size));
        Pixel[0] = Color.B;
        Pixel[1] = Color.G;
        Pixel[2] = Color.R;
        Pixel[3] = Color.A;
        Colors.Add(Color);
    }

    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEmptyImage(EOdysseyTiledImageFormat::RGBA16F);
    if (!TestTrue(TEXT("Copy sRGB block"), CopyFromBlock(*Image, *Block, FIntRect(0, 0, Size, Size), FIntPoint::ZeroValue, true)))
    {
        return false;
    }

    const FIntPoint CanvasSize(Size, Size);
    const TArray<FLinearColor> Pixels = Odyssey::ImagingTests::RenderLinearPixels(Image.Get(), CanvasSize);
    if (!TestFalse(TEXT("Read image"), Pixels.IsEmpty()))
    {
        return false;
    }

    if (!TestEqual(TEXT("Image pixel count"), Pixels.Num(), Size * Size))
    {
        return false;
    }
    for (int32 Index = 0; Index < Pixels.Num(); ++Index)
    {
        const FLinearColor Expected = FLinearColor::FromSRGBColor(Colors[Index]);
        // Half floats keep about three decimal digits.
        if (!Pixels[Index].Equals(Expected, 0.001f))
        {
            AddError(FString::Printf(TEXT("Pixel %d is not the decoded color: expected %s, got %s"), Index, *Expected.ToString(), *Pixels[Index].ToString()));
            break;
        }
    }

    TSharedPtr<::ULIS::FBlock> Read = CopyToBlock(*Image, FIntRect(0, 0, Size, Size), ::ULIS::Format_BGRA8, true);
    CheckBlock(*this, TEXT("Encoded colors are read back exactly"), Read.Get(), FIntPoint::ZeroValue, Block.Get(), FIntPoint::ZeroValue, FIntPoint(Size, Size), 0.0);
    return true;
}

// Transitional with the FBlock adapters: see the top of this file.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageSetFromBlockTest, "Odyssey.Imaging.TiledImage.Block.SetFromBlockStoresBlockPixels", Odyssey::ImagingCoreTiledImageBlockTests::TestFlags)
/**
 * SetFromBlock() writes the tiles on the CPU: the image is read back as the block, partial edge tiles and sRGB decoding
 * included, and holds no tile for a transparent band of the block.
 */
bool FOdysseyTiledImageSetFromBlockTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageBlockTests;
    using namespace Odyssey::TiledImage;
    /** A case of the test. */
    struct FEncodingCase
    {
        /** The format of the source block. */
        ::ULIS::eFormat BlockFormat;
        /** The tile format storing the block. */
        EOdysseyTiledImageFormat TileFormat;
        /** The encoding of the block colors. */
        EOdysseyBlockEncoding Encoding;
        /** The largest difference of a channel between the block and the image read back, in units of the block format. */
        double Tolerance;
        /** The label prefixed to the test messages. */
        const TCHAR* Name;
    };
    // The block is the expected image. Its values are read back exactly when the tiles hold them exactly: 8-bit values in
    // 8-bit tiles, sRGB encoded bytes decoded in half floats (the reason of RGBA16F, see EOdysseyTiledImageFormat), and the
    // multiples of 1/256 MakePatternBlock() writes in a float block, which fit the 11 significant bits of a half float.
    // A 16-bit integer goes through a division by 65535 into a 32-bit float and back, which can move it by one step.
    const FEncodingCase Cases[] = {
        { ::ULIS::Format_BGRA8, EOdysseyTiledImageFormat::RGBA8, EOdysseyBlockEncoding::Linear, 0.0, TEXT("BGRA8 in RGBA8") },
        { ::ULIS::Format_BGRA8, EOdysseyTiledImageFormat::RGBA16F, EOdysseyBlockEncoding::SRGB, 0.0, TEXT("sRGB BGRA8 in RGBA16F") },
        { ::ULIS::Format_RGBAF, EOdysseyTiledImageFormat::RGBA16F, EOdysseyBlockEncoding::Linear, 0.0, TEXT("RGBAF in RGBA16F") },
        { ::ULIS::Format_RGBA16, EOdysseyTiledImageFormat::RGBA32F, EOdysseyBlockEncoding::Linear, 1.0, TEXT("RGBA16 in RGBA32F") },
    };
    // Not a multiple of the 32-pixel tiles; the top band of tiles is made transparent.
    constexpr int32 Width = 100;
    constexpr int32 Height = 70;
    const FIntRect Bounds(0, 0, Width, Height);
    const FIntPoint BoundsSize = Bounds.Size();
    for (const FEncodingCase& Case : Cases)
    {
        TSharedPtr<::ULIS::FBlock> Block = MakePatternBlock(Width, Height, Case.BlockFormat, 29);
        ::ULIS::FContext& Context = IULISLoaderModule::StaticFindOrAddContext(Block->Format());
        Context.Clear(*Block, ::ULIS::FRectI(0, 0, Width, 32));
        Context.Finish();

        const bool bSRGB = Case.Encoding == EOdysseyBlockEncoding::SRGB;
        TStrongObjectPtr<UOdysseyTiledImage> Actual = MakeEmptyImage(Case.TileFormat);
        const bool bSet = SetFromBlock(*Actual, *Block, Case.Encoding);
        if (!TestTrue(FString::Printf(TEXT("%s: set"), Case.Name), bSet))
        {
            continue;
        }

        const FIntRect TileBounds = Actual->GetTileBounds();
        TestEqual(FString::Printf(TEXT("%s: no tile for the transparent area"), Case.Name), TileBounds, FIntRect(0, 32, 128, 96));
        const TSharedPtr<::ULIS::FBlock> ActualPixels = CopyToBlock(*Actual, Bounds, Case.BlockFormat, bSRGB);
        CheckBlock(*this, Case.Name, ActualPixels.Get(), FIntPoint::ZeroValue, Block.Get(), FIntPoint::ZeroValue, BoundsSize, Case.Tolerance);
    }
    return true;
}

// Transitional with the FBlock adapters: see the top of this file.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageSetFromTransparentBlockTest, "Odyssey.Imaging.TiledImage.Block.SetFromTransparentBlockCreatesNoTile", Odyssey::ImagingCoreTiledImageBlockTests::TestFlags)
/** SetFromBlock() creates no tile from a block whose pixels are all transparent. */
bool FOdysseyTiledImageSetFromTransparentBlockTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageBlockTests;
    using namespace Odyssey::TiledImage;
    const TSharedPtr<::ULIS::FBlock> Transparent = MakeShared<::ULIS::FBlock>(64, 64, ::ULIS::Format_RGBA8);
    ::ULIS::FContext& Context = IULISLoaderModule::StaticFindOrAddContext(::ULIS::Format_RGBA8);
    Context.Clear(*Transparent, ::ULIS::FRectI::Auto);
    Context.Finish();
    const TStrongObjectPtr<UOdysseyTiledImage> Empty = MakeEmptyImage(EOdysseyTiledImageFormat::RGBA8);
    const bool bSet = SetFromBlock(*Empty, *Transparent, EOdysseyBlockEncoding::Linear);
    if (!TestTrue(TEXT("Set the transparent block"), bSet))
    {
        return false;
    }

    const FIntRect EmptyBounds = Empty->GetTileBounds();
    TestEqual(TEXT("A transparent block creates no tile"), EmptyBounds.Area(), 0);
    return true;
}

// Transitional with the FBlock adapters: see the top of this file.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageBlockEightBitRejectsSRGBTest, "Odyssey.Imaging.TiledImage.Block.EightBitTilesRejectSRGBBlock", Odyssey::ImagingCoreTiledImageBlockTests::TestFlags)
/**
 * 8-bit tiles cannot hold the decoded colors of an sRGB block: CopyFromBlock() and SetFromBlock() refuse the block, each
 * with its message logged, and leave the image as it was.
 */
bool FOdysseyTiledImageBlockEightBitRejectsSRGBTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageBlockTests;
    using namespace Odyssey::TiledImage;
    const TStrongObjectPtr<UOdysseyTiledImage> Linear8 = MakeEmptyImage(EOdysseyTiledImageFormat::RGBA8);
    const TSharedPtr<::ULIS::FBlock> LinearBlock = MakePatternBlock(32, 32, ::ULIS::Format_BGRA8, 1);
    const bool bFilled = SetFromBlock(*Linear8, *LinearBlock, EOdysseyBlockEncoding::Linear);
    if (!TestTrue(TEXT("Fill the 8-bit tiles"), bFilled))
    {
        return false;
    }

    const TSharedPtr<::ULIS::FBlock> SRGBBlock = MakePatternBlock(32, 32, ::ULIS::Format_BGRA8, 2);
    const FIntRect BlockRect(0, 0, 32, 32);

    // The message of an assertion must not hold an expected log message: a failed assertion would count as its occurrence.
    AddExpectedMessagePlain(TEXT("its colors cannot be converted to the tile format"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
    const bool bCopied = CopyFromBlock(*Linear8, *SRGBBlock, BlockRect, FIntPoint::ZeroValue, true);
    TestFalse(TEXT("8-bit tiles reject the copy of an sRGB block"), bCopied);

    AddExpectedErrorPlain(TEXT("8-bit tiles cannot hold decoded colors"), EAutomationExpectedErrorFlags::Contains, 1);
    const bool bSet = SetFromBlock(*Linear8, *SRGBBlock, EOdysseyBlockEncoding::SRGB);
    TestFalse(TEXT("8-bit tiles reject an sRGB block"), bSet);

    const FIntRect KeptBounds = Linear8->GetTileBounds();
    TestEqual(TEXT("A rejected block leaves the image unchanged"), KeptBounds, FIntRect(0, 0, 32, 32));
    // The rejected block covers the same tile: only the pixels tell that the tile was kept.
    const TSharedPtr<::ULIS::FBlock> KeptPixels = CopyToBlock(*Linear8, BlockRect, ::ULIS::Format_BGRA8);
    const FIntPoint BlockSize = BlockRect.Size();
    CheckBlock(*this, TEXT("A rejected block leaves the pixels unchanged"), KeptPixels.Get(), FIntPoint::ZeroValue, LinearBlock.Get(), FIntPoint::ZeroValue, BlockSize, 0.0);
    return true;
}

// A texture created per copy keeps its RHI memory until the next garbage collection.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageBlockNoTextureTest, "Odyssey.Imaging.TiledImage.Block.CopyFromBlockCreatesNoTexture", Odyssey::ImagingCoreTiledImageBlockTests::TestFlags)
bool FOdysseyTiledImageBlockNoTextureTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageBlockTests;
    using namespace Odyssey::TiledImage;
    const TSharedPtr<::ULIS::FBlock> Source = MakePatternBlock(96, 70, ::ULIS::Format_RGBA8, 5);
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEmptyImage(EOdysseyTiledImageFormat::RGBA16F);
    const int32 TexturesBefore = CountTextures();
    const bool bBlockCopied = CopyFromBlock(*Image, *Source, FIntRect(0, 0, 96, 70), FIntPoint(7, 3), true);
    TestTrue(TEXT("The block is copied"), bBlockCopied);
    const TArray<FIntRect> Rects = { FIntRect(0, 0, 40, 20), FIntRect(50, 30, 96, 70) };
    const bool bRectsCopied = CopyFromBlock(*Image, *Source, Rects, true);
    TestTrue(TEXT("The rects are copied"), bRectsCopied);
    const int32 TexturesAfter = CountTextures();
    TestEqual(TEXT("Copying a block creates no texture"), TexturesAfter, TexturesBefore);
    return true;
}

// A texture created per upload keeps its RHI memory until the next garbage collection, and a tool uploads on every tick.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageBlockToRenderTargetNoTextureTest, "Odyssey.Imaging.TiledImage.Block.CopyBlockToRenderTargetCreatesNoTexture", Odyssey::ImagingCoreTiledImageBlockTests::TestFlags)
/** CopyBlockToRenderTarget() uploads parts of a block into a render target without creating a texture, however many times it is called. */
bool FOdysseyTiledImageBlockToRenderTargetNoTextureTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageBlockTests;
    const TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeGradientTarget(0.5f);
    if (!TestNotNull(TEXT("Create the render target"), Target.Get()))
    {
        return false;
    }

    const TSharedRef<::ULIS::FBlock> Block = MakeGradientBlock(0.25f);
    const TArray<FIntRect> Parts = { FIntRect(0, 0, 40, 40), FIntRect(50, 50, 80, 80) };
    const int32 TexturesBefore = CountTextures();
    constexpr int32 NumUpdates = 10;
    for (int32 Update = 0; Update < NumUpdates; ++Update)
    {
        const bool bUploaded = Odyssey::TiledImage::CopyBlockToRenderTarget(*Target, EOdysseyTiledImageFormat::RGBA32F, *Block, Parts);
        TestTrue(TEXT("The parts are uploaded"), bUploaded);
    }
    const int32 TexturesAfter = CountTextures();
    TestEqual(TEXT("Uploads create no texture"), TexturesAfter, TexturesBefore);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageBlockToRenderTargetPlacesPartsTest, "Odyssey.Imaging.TiledImage.Block.CopyBlockToRenderTargetPlacesParts", Odyssey::ImagingCoreTiledImageBlockTests::TestFlags)
/** CopyBlockToRenderTarget() writes each part of the block at its position in the render target and keeps the pixels outside the parts. */
bool FOdysseyTiledImageBlockToRenderTargetPlacesPartsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreTiledImageBlockTests;
    // The target and the block hold the same gradient and differ by their blue channel: 0.5 in the target, 0.25 in the block.
    const TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeGradientTarget(0.5f);
    if (!TestNotNull(TEXT("Create the render target"), Target.Get()))
    {
        return false;
    }

    const TSharedRef<::ULIS::FBlock> Block = MakeGradientBlock(0.25f);
    const FIntRect FirstPart(0, 0, 40, 40);
    const FIntRect SecondPart(50, 50, 80, 80);
    const TArray<FIntRect> Parts = { FirstPart, SecondPart };
    const bool bUploaded = Odyssey::TiledImage::CopyBlockToRenderTarget(*Target, EOdysseyTiledImageFormat::RGBA32F, *Block, Parts);
    if (!TestTrue(TEXT("The parts are uploaded"), bUploaded))
    {
        return false;
    }

    // From the formula of the gradient: the pixel at (X, Y) is (X / 80, Y / 80, Blue, 1), with the blue of the block
    // inside the two parts and the blue of the target everywhere else, between the parts included.
    TArray<FLinearColor> Expected;
    Expected.Reserve(GradientSize * GradientSize);
    for (int32 PixelY = 0; PixelY < GradientSize; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < GradientSize; ++PixelX)
        {
            const FIntPoint Position(PixelX, PixelY);
            const bool bInFirstPart = FirstPart.Contains(Position);
            const bool bInSecondPart = SecondPart.Contains(Position);
            float ExpectedBlue = 0.5f;
            if (bInFirstPart || bInSecondPart)
            {
                ExpectedBlue = 0.25f;
            }
            Expected.Emplace(PixelX / 80.0f, PixelY / 80.0f, ExpectedBlue, 1.0f);
        }
    }

    const TArray<FLinearColor> Pixels = Odyssey::ImagingTests::ReadLinearPixels(Target.Get());
    Odyssey::ImagingTests::ComparePixels(*this, TEXT("The target holds the parts at their positions"), Expected, Pixels, GradientSize);
    return true;
}

#endif
