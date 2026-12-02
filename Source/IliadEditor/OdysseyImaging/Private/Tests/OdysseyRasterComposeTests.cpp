// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyRasterComposePass.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Count.h"
#include "Algo/Find.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/StringBuilder.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "ScreenPass.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyBlockTileUpload.h"
#include "OdysseyTiledImage.h"
#include "OdysseyTiledImageBlock.h"
#include "ULISLoaderModule.h"
#include "ULISUtils.h"

namespace Odyssey::RasterComposeTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

// Not a multiple of the tile size: the tiles of the right and bottom edges are partial.
constexpr int32 Width = 100;
constexpr int32 Height = 70;
constexpr int32 TileSize = 64;

/** An owner format of the paint engine. */
struct FFormatCase
{
    /** The format of the blocks of the owner. */
    ::ULIS::eFormat Format;
    /** True when the 8-bit blocks of the owner hold sRGB encoded colors. */
    bool bSRGB;
    /** Names the format in the failures. */
    const TCHAR* Name;
};

const FFormatCase FormatCases[] = {
    { ::ULIS::Format_BGRA8, true, TEXT("BGRA8 sRGB") },
    { ::ULIS::Format_BGRA8, false, TEXT("BGRA8 linear") },
    { ::ULIS::Format_RGBA16, false, TEXT("RGBA16") },
    { ::ULIS::Format_RGBAF, false, TEXT("RGBAF") },
};

/** One compose to compare with the CPU path. */
struct FComposeCase
{
    /** Blends the color of the stroke. */
    EOdysseyColorBlendMode Color;
    /** Blends the alpha of the stroke. */
    EOdysseyAlphaBlendMode Alpha;
    /** Restores the alpha of the base after the blend, as the edit session does when the alpha is locked. */
    bool bAlphaLock;
    /** Scales the alpha of the stroke by the selection mask. */
    bool bMask;
};

/** Whether a pattern leaves transparent pixels. */
enum class EPatternAlpha : uint8
{
    /** Every pixel has the alpha of the pattern. */
    Pattern,
    /** Stripes are fully transparent, as a stroke leaves most pixels untouched. */
    Sparse,
};

/** The space in which two channels are compared. */
enum class EStepSpace : uint8
{
    /** The values themselves. */
    Linear,
    /** Their sRGB encoded bytes. */
    SRGBEncoded,
};

/** A deterministic byte of a pattern. */
uint8 PatternByte(int32 PixelX, int32 PixelY, int32 Channel, int32 Seed)
{
    uint32 Hash = uint32(PixelX) * 73856093u ^ uint32(PixelY) * 19349663u ^ uint32(Channel + 1) * 83492791u ^ uint32(Seed) * 2654435761u;
    Hash ^= Hash >> 13;
    Hash *= 0x5bd1e995u;
    Hash ^= Hash >> 15;
    return static_cast<uint8>(Hash & 0xFF);
}

/** Converts a block to another format, at the origin, and waits for completion. */
TSharedRef<::ULIS::FBlock> ConvertBlock(const ::ULIS::FBlock& Source, ::ULIS::eFormat Format)
{
    TSharedRef<::ULIS::FBlock> Destination = MakeShared<::ULIS::FBlock>(Source.Width(), Source.Height(), Format);
    ::ULIS::FContext& Context = IULISLoaderModule::StaticFindOrAddContext(Format);
    const ::ULIS::FRectI SourceRect = Source.Rect();
    Context.ConvertFormat(Source, *Destination, SourceRect, ::ULIS::FVec2I(0), ::ULIS::FSchedulePolicy::MultiScanlines);
    Context.Finish();
    return Destination;
}

/** Creates a block of the canvas size holding byte representable values. */
TSharedRef<::ULIS::FBlock> CreatePatternBlock(::ULIS::eFormat Format, int32 Seed, EPatternAlpha Alpha)
{
    ::ULIS::FBlock Bytes(Width, Height, ::ULIS::Format_RGBA8);
    for (int32 PixelY = 0; PixelY < Height; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Width; ++PixelX)
        {
            uint8* Pixel = Bytes.PixelBits(static_cast<uint16>(PixelX), static_cast<uint16>(PixelY));
            for (int32 Channel = 0; Channel < 4; ++Channel)
            {
                Pixel[Channel] = PatternByte(PixelX, PixelY, Channel, Seed);
            }

            if (Alpha == EPatternAlpha::Sparse && (PixelX / 7 + PixelY / 5 + Seed) % 3 == 0)
            {
                Pixel[3] = 0;
            }
        }
    }
    return ConvertBlock(Bytes, Format);
}

/** Creates a binary selection mask: stripes of 1 and 0. */
TSharedRef<::ULIS::FBlock> CreateMaskBlock()
{
    TSharedRef<::ULIS::FBlock> Mask = MakeShared<::ULIS::FBlock>(Width, Height, ::ULIS::Format_GF);
    for (int32 PixelY = 0; PixelY < Height; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Width; ++PixelX)
        {
            float* Value = reinterpret_cast<float*>(Mask->PixelBits(static_cast<uint16>(PixelX), static_cast<uint16>(PixelY)));
            *Value = static_cast<float>((PixelX / 9 + PixelY / 11) % 2 == 0);
        }
    }
    return Mask;
}

/** Creates an image holding a block, as an owner of this format stores its pixels. */
TStrongObjectPtr<UOdysseyTiledImage> CreateImage(const ::ULIS::FBlock& Block, FFormatCase Format)
{
    UPackage* const TransientPackage = GetTransientPackage();
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>(TransientPackage));
    const EOdysseyTiledImageFormat ImageFormat = Odyssey::TiledImage::TiledImageFormatForULISFormat(Format.Format, Format.bSRGB);
    Image->Initialize(TileSize, ImageFormat);
    EOdysseyBlockEncoding Encoding = EOdysseyBlockEncoding::Linear;
    if (Format.bSRGB)
    {
        Encoding = EOdysseyBlockEncoding::SRGB;
    }
    Odyssey::TiledImage::SetFromBlock(*Image, Block, Encoding);
    return Image;
}

/** Reads a render target as linear colors; empty when it cannot be read. */
TArray<FLinearColor> ReadTarget(UTextureRenderTarget2D& Target)
{
    TArray<FLinearColor> Pixels;
    FTextureRenderTargetResource* const Resource = Target.GameThread_GetRenderTargetResource();
    if (!Resource || !Resource->ReadLinearColorPixels(Pixels))
    {
        Pixels.Reset();
    }
    return Pixels;
}

/** Creates a linear RGBA32F render target. */
TStrongObjectPtr<UTextureRenderTarget2D> CreateFloatTarget(FIntPoint Size)
{
    UPackage* const TransientPackage = GetTransientPackage();
    TStrongObjectPtr<UTextureRenderTarget2D> Target(NewObject<UTextureRenderTarget2D>(TransientPackage));
    Target->InitCustomFormat(Size.X, Size.Y, PF_A32B32G32R32F, true);
    Target->UpdateResourceImmediate(true);
    return Target;
}

/** Reads the canvas of an image as linear colors; empty when it cannot be read. */
TArray<FLinearColor> ReadImage(const UOdysseyTiledImage& Image)
{
    TStrongObjectPtr<UTextureRenderTarget2D> Target = CreateFloatTarget(FIntPoint(Width, Height));
    Image.Render(Target.Get(), FIntRect(0, 0, Width, Height), FIntPoint::ZeroValue);
    FlushRenderingCommands();
    return ReadTarget(*Target);
}

/** Composes a stroke over the base the way the CPU paint engine does, and returns what the tiles then hold; empty on failure. */
TArray<FLinearColor> ComposeOnCPU(const UOdysseyTiledImage& Base, const ::ULIS::FBlock& Stroke, const ::ULIS::FBlock* Mask,
    FFormatCase Format, FComposeCase Case, float Opacity)
{
    const FIntRect Canvas(0, 0, Width, Height);
    const TSharedPtr<::ULIS::FBlock> Edited = Odyssey::TiledImage::CopyToBlock(Base, Canvas, Format.Format, Format.bSRGB);
    if (!Edited)
    {
        return {};
    }

    ::ULIS::FContext& Context = IULISLoaderModule::StaticFindOrAddContext(Format.Format);
    TSharedRef<::ULIS::FBlock> MaskedStroke = ConvertBlock(Stroke, Format.Format);
    if (Mask)
    {
        Context.FilterInto(
            [](const ::ULIS::FPixel& SourcePixel, ::ULIS::FPixel& DestinationPixel, uint64 NumPixels) -> void
            {
                for (uint64 Index = 0; Index < NumPixels; ++Index, SourcePixel.Next(), DestinationPixel.Next())
                {
                    DestinationPixel.SetAlphaF(DestinationPixel.AlphaF() * SourcePixel.GreyF());
                }
            },
            *Mask, *MaskedStroke, ::ULIS::FRectI::Auto, ::ULIS::FVec2I(0), ::ULIS::FSchedulePolicy::MultiScanlines, 0, nullptr, nullptr);
        Context.Finish();
    }

    ::ULIS::eBlendMode BlendMode;
    ::ULIS::eAlphaMode AlphaMode;
    ULISUtils::GetULISBlendingModeFromBlendMode(Case.Color, Case.Alpha, BlendMode, AlphaMode);
    const ::ULIS::FRectI EditedRect = Edited->Rect();
    Context.Blend(*MaskedStroke, *Edited, EditedRect, ::ULIS::FVec2I(0), BlendMode, AlphaMode, Opacity, ::ULIS::FSchedulePolicy::MultiScanlines);
    Context.Finish();

    UPackage* const TransientPackage = GetTransientPackage();
    TStrongObjectPtr<UOdysseyTiledImage> Composed(NewObject<UOdysseyTiledImage>(TransientPackage));
    const EOdysseyTiledImageFormat ImageFormat = Base.GetFormat();
    Composed->Initialize(TileSize, ImageFormat);
    Odyssey::TiledImage::CopyFromBlock(*Composed, *Edited, Canvas, FIntPoint::ZeroValue, Format.bSRGB);
    TArray<FLinearColor> Pixels = ReadImage(*Composed.Get());
    if (Case.bAlphaLock)
    {
        // The session restores the alpha of the original pixels at commit.
        const TArray<FLinearColor> Original = ReadImage(Base);
        if (Original.Num() != Pixels.Num())
        {
            return {};
        }

        for (int32 Index = 0; Index < Pixels.Num(); ++Index)
        {
            Pixels[Index].A = Original[Index].A;
        }
    }
    return Pixels;
}

/** Moves the slots of an atlas to their place in a canvas of the test size. */
TArray<FLinearColor> FillCanvasFromAtlas(TConstArrayView<FLinearColor> AtlasPixels, FOdysseyTileAtlasLayout Layout,
    TConstArrayView<FIntPoint> Origins)
{
    TArray<FLinearColor> Pixels;
    Pixels.SetNumZeroed(Width * Height);
    const int32 AtlasWidth = Layout.GetExtent().X;
    for (int32 Index = 0; Index < Origins.Num(); ++Index)
    {
        const FIntPoint Slot = Layout.GetSlotOrigin(Index);
        const int32 RowWidth = FMath::Min(TileSize, Width - Origins[Index].X);
        const int32 NumRows = FMath::Min(TileSize, Height - Origins[Index].Y);
        for (int32 Row = 0; Row < NumRows; ++Row)
        {
            const int32 Source = (Slot.Y + Row) * AtlasWidth + Slot.X;
            const int32 Destination = (Origins[Index].Y + Row) * Width + Origins[Index].X;
            FMemory::Memcpy(&Pixels[Destination], &AtlasPixels[Source], RowWidth * sizeof(FLinearColor));
        }
    }
    return Pixels;
}

/** Returns where the composed alpha of a case comes from. */
EOdysseyRasterComposeAlpha FindComposeAlpha(FComposeCase Case)
{
    if (Case.bAlphaLock)
    {
        return EOdysseyRasterComposeAlpha::KeepBase;
    }
    return EOdysseyRasterComposeAlpha::Blend;
}

/** Composes a stroke over the base with FOdysseyRasterComposePass, and returns the composed canvas; empty on failure. */
TArray<FLinearColor> ComposeOnGPU(const UOdysseyTiledImage& Base, const ::ULIS::FBlock& Stroke, const ::ULIS::FBlock* Mask,
    FFormatCase Format, FOdysseyBlendSettings Blend, EOdysseyRasterComposeAlpha Alpha)
{
    const int32 NumColumns = FMath::DivideAndRoundUp(Width, TileSize);
    const int32 NumRows = FMath::DivideAndRoundUp(Height, TileSize);
    TArray<FIntPoint> Tiles;
    TArray<FIntPoint> Origins;
    Tiles.Reserve(NumColumns * NumRows);
    Origins.Reserve(NumColumns * NumRows);
    for (int32 Row = 0; Row < NumRows; ++Row)
    {
        for (int32 Column = 0; Column < NumColumns; ++Column)
        {
            Tiles.Emplace(Column, Row);
            Origins.Add(FIntPoint(Column, Row) * TileSize);
        }
    }

    const FOdysseyTileAtlasLayout Layout(TileSize, Tiles.Num());
    const FOdysseyBlockTileUpload StrokeUpload = FOdysseyBlockTileUpload::Create(Stroke, Tiles, Layout);
    TOptional<FOdysseyBlockTileUpload> MaskUpload;
    if (Mask)
    {
        MaskUpload = FOdysseyBlockTileUpload::Create(*Mask, Tiles, Layout);
    }

    TArray<UOdysseyTiledImage::FRenderFunction> BaseFunctions;
    BaseFunctions.Reserve(Origins.Num());
    for (const FIntPoint& Origin : Origins)
    {
        UOdysseyTiledImage::FRenderFunction Function = Base.BuildRenderFunction(FIntRect(Origin, Origin + FIntPoint(TileSize, TileSize)));
        BaseFunctions.Add(MoveTemp(Function));
    }

    FOdysseyRasterComposeInputs Inputs;
    Inputs.Blend = Blend;
    Inputs.Encoding = Odyssey::TiledImage::ComposeEncodingForULISFormat(Format.Format, Format.bSRGB);
    Inputs.Alpha = Alpha;

    const FIntPoint Extent = Layout.GetExtent();
    TStrongObjectPtr<UTextureRenderTarget2D> Readback = CreateFloatTarget(Extent);
    const EPixelFormat TilePixelFormat = Base.GetPixelFormat();
    ENQUEUE_RENDER_COMMAND(OdysseyRasterComposeTest)(
        [&, ReadbackTarget = Readback.Get()](FRHICommandListImmediate& RHICmdList) -> void
        {
            FRDGBuilder GraphBuilder(RHICmdList);
            const FRDGTextureDesc BaseDesc = FRDGTextureDesc::Create2D(Extent, TilePixelFormat, FClearValueBinding::Transparent,
                TexCreate_RenderTargetable | TexCreate_ShaderResource);
            const FRDGTextureRef BaseAtlas = GraphBuilder.CreateTexture(BaseDesc, TEXT("Test.Base"));
            AddClearRenderTargetPass(GraphBuilder, BaseAtlas, FLinearColor::Transparent);
            for (int32 Index = 0; Index < BaseFunctions.Num(); ++Index)
            {
                if (BaseFunctions[Index])
                {
                    const FIntPoint Slot = Layout.GetSlotOrigin(Index);
                    BaseFunctions[Index](GraphBuilder, BaseAtlas, Slot);
                }
            }

            const FRDGTextureDesc OutputDesc = FRDGTextureDesc::Create2D(Extent, TilePixelFormat, FClearValueBinding::Transparent,
                TexCreate_UAV | TexCreate_ShaderResource);
            const FRDGTextureRef Output = GraphBuilder.CreateTexture(OutputDesc, TEXT("Test.Output"));
            Inputs.Base = BaseAtlas;
            Inputs.Stroke = StrokeUpload.AddAtlas(GraphBuilder);
            if (MaskUpload.IsSet())
            {
                Inputs.Mask = MaskUpload->AddAtlas(GraphBuilder);
            }
            Inputs.Output = Output;
            Inputs.Layout = &Layout;
            Inputs.TileOrigins = Origins;
            FOdysseyRasterComposePass::Add(GraphBuilder, Inputs);

            FTextureRenderTargetResource* const ReadbackResource = ReadbackTarget->GetRenderTargetResource();
            const FRDGTextureRef ReadbackTexture = ReadbackResource->GetRenderTargetTexture(GraphBuilder);
            AddDrawTexturePass(GraphBuilder, FScreenPassViewInfo(), Output, ReadbackTexture, FIntPoint::ZeroValue, FIntPoint::ZeroValue, Extent);
            GraphBuilder.Execute();
        });
    FlushRenderingCommands();
    const TArray<FLinearColor> AtlasPixels = ReadTarget(*Readback);
    if (AtlasPixels.Num() != Extent.X * Extent.Y)
    {
        return {};
    }
    return FillCanvasFromAtlas(AtlasPixels, Layout, Origins);
}

/**
 * Returns true when the GPU formula of the case differs from the one of ULIS: the GPU follows Photoshop through W3C
 * Compositing and Blending Level 1, and Krita for the modes Photoshop lacks, where ULIS does not; Dissolve draws noise,
 * which cannot match. FOdysseyBlendFormulaTest checks those formulas on known values.
 */
bool IsBlendedDifferently(FComposeCase Case)
{
    switch (Case.Color)
    {
        case EOdysseyColorBlendMode::ColorBurn:
        case EOdysseyColorBlendMode::ColorDodge:
        case EOdysseyColorBlendMode::SoftLight:
        case EOdysseyColorBlendMode::VividLight:
        case EOdysseyColorBlendMode::Reflect:
        case EOdysseyColorBlendMode::Glow:
        case EOdysseyColorBlendMode::AngleCorrected:
        case EOdysseyColorBlendMode::Dissolve:
        case EOdysseyColorBlendMode::BayerDither8x8:
            return true;
        default:
            break;
    }

    const bool bBlendsColor = Case.Color != EOdysseyColorBlendMode::Back && Case.Color != EOdysseyColorBlendMode::Top;
    if (bBlendsColor && (Case.bAlphaLock || Case.Alpha == EOdysseyAlphaBlendMode::Back))
    {
        return true;
    }

    switch (Case.Alpha)
    {
        case EOdysseyAlphaBlendMode::Dissolve:
        case EOdysseyAlphaBlendMode::BayerDither8x8:
        case EOdysseyAlphaBlendMode::DissolveOpaque:
        case EOdysseyAlphaBlendMode::BayerDither8x8Opaque:
            return true;
        default:
            return false;
    }
}

/** One compose of uniform pixels whose result is known. */
struct FFormulaCase
{
    /** The compose to run, with an opacity of 1. */
    FComposeCase Compose;
    /** The color of every pixel of the base, in straight alpha. */
    FLinearColor Backdrop;
    /** The color of every pixel of the stroke, in straight alpha. */
    FLinearColor Source;
    /** The composed color, from W3C Compositing and Blending Level 1. */
    FLinearColor Expected;
    /** Names the case in the failures. */
    const TCHAR* Name;
};

/** Creates a float block of the canvas size whose pixels all have one color. */
[[nodiscard]] TSharedRef<::ULIS::FBlock> CreateUniformBlock(FLinearColor Color)
{
    TSharedRef<::ULIS::FBlock> Block = MakeShared<::ULIS::FBlock>(Width, Height, ::ULIS::Format_RGBAF);
    for (int32 PixelY = 0; PixelY < Height; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Width; ++PixelX)
        {
            ::ULIS::FPixel Pixel = Block->Pixel(static_cast<uint16>(PixelX), static_cast<uint16>(PixelY));
            Pixel.SetRF(Color.R);
            Pixel.SetGF(Color.G);
            Pixel.SetBF(Color.B);
            Pixel.SetAlphaF(Color.A);
        }
    }
    return Block;
}

/** One dithered compose of uniform pixels: every pixel is either drawn or left as it was. */
struct FDitherCase
{
    /** The compose to run, with an opacity of 1. */
    FComposeCase Compose;
    /** The color of every pixel of the base, in straight alpha. */
    FLinearColor Backdrop;
    /** The color of every pixel of the stroke, in straight alpha; its alpha is the expected share of drawn pixels. */
    FLinearColor Source;
    /** The color of a drawn pixel. */
    FLinearColor Drawn;
    /** The color of a pixel that is not drawn. */
    FLinearColor NotDrawn;
    /** Names the case in the failures. */
    const TCHAR* Name;
};

// Float tiles may hold half floats.
constexpr float FormulaTolerance = 2e-3f;

/** Composes uniform pixels on the GPU, in float, with an opacity of 1; empty on failure. */
TArray<FLinearColor> ComposeUniformOnGPU(FComposeCase Compose, FLinearColor Backdrop, FLinearColor Source)
{
    const FFormatCase FloatFormat = FormatCases[3];
    const TSharedRef<::ULIS::FBlock> BaseBlock = CreateUniformBlock(Backdrop);
    const TSharedRef<::ULIS::FBlock> Stroke = CreateUniformBlock(Source);
    const TStrongObjectPtr<UOdysseyTiledImage> Base = CreateImage(*BaseBlock, FloatFormat);
    FOdysseyBlendSettings Blend;
    Blend.Color = Compose.Color;
    Blend.Alpha = Compose.Alpha;
    const EOdysseyRasterComposeAlpha Alpha = FindComposeAlpha(Compose);
    TArray<FLinearColor> Pixels = ComposeOnGPU(*Base, *Stroke, nullptr, FloatFormat, Blend, Alpha);
    if (Pixels.Num() != Width * Height)
    {
        Pixels.Reset();
    }
    return Pixels;
}

/** Composes one dithered case and reports the pixels that are neither drawn nor untouched, and a wrong share of drawn ones. */
void TestDitherCase(FAutomationTestBase& Test, const FDitherCase& Case)
{
    constexpr float ShareTolerance = 0.1f;
    const TArray<FLinearColor> Actual = ComposeUniformOnGPU(Case.Compose, Case.Backdrop, Case.Source);
    if (Actual.IsEmpty())
    {
        Test.AddError(FString::Printf(TEXT("%s: cannot read the composed pixels"), Case.Name));
        return;
    }

    const int32 NumDrawn = Algo::CountIf(Actual, [&Case](FLinearColor Pixel) -> bool
    {
        return Pixel.Equals(Case.Drawn, FormulaTolerance);
    });
    const int32 NumNotDrawn = Algo::CountIf(Actual, [&Case](FLinearColor Pixel) -> bool
    {
        return Pixel.Equals(Case.NotDrawn, FormulaTolerance);
    });

    if (NumDrawn + NumNotDrawn != Actual.Num())
    {
        Test.AddError(FString::Printf(TEXT("%s: %d pixels are neither %s nor %s"), Case.Name, Actual.Num() - NumDrawn - NumNotDrawn,
            *Case.Drawn.ToString(), *Case.NotDrawn.ToString()));
    }

    const float Share = float(NumDrawn) / float(Actual.Num());
    if (FMath::Abs(Share - Case.Source.A) > ShareTolerance)
    {
        Test.AddError(FString::Printf(TEXT("%s: %.3f of the pixels are drawn, expected %.3f"), Case.Name, Share, Case.Source.A));
    }
}

/** Composes one formula case on the GPU, in float, and reports the pixels far from the expected color. */
void TestFormulaCase(FAutomationTestBase& Test, const FFormulaCase& Case)
{
    const TArray<FLinearColor> Actual = ComposeUniformOnGPU(Case.Compose, Case.Backdrop, Case.Source);
    if (Actual.IsEmpty())
    {
        Test.AddError(FString::Printf(TEXT("%s: cannot read the composed pixels"), Case.Name));
        return;
    }

    const auto IsDifferent = [&Case](FLinearColor Pixel) -> bool
    {
        return !Pixel.Equals(Case.Expected, FormulaTolerance);
    };
    const int32 NumDifferent = Algo::CountIf(Actual, IsDifferent);
    if (NumDifferent > 0)
    {
        const FLinearColor* const FirstDifferent = Algo::FindByPredicate(Actual, IsDifferent);
        Test.AddError(FString::Printf(TEXT("%s: %d pixels differ, expected %s, first got %s"), Case.Name, NumDifferent,
            *Case.Expected.ToString(), *FirstDifferent->ToString()));
    }
}

/** Returns the largest accepted difference, in steps: the non-separable modes round differently on the 8-bit grid. */
double FindTolerance(EOdysseyColorBlendMode Color, EOdysseyRasterComposeEncoding Encoding)
{
    constexpr double Margin = 1e-3;
    if (Encoding == EOdysseyRasterComposeEncoding::None)
    {
        return 1.0 + Margin;
    }

    switch (Color)
    {
        case EOdysseyColorBlendMode::Hue:
        case EOdysseyColorBlendMode::Saturation:
        case EOdysseyColorBlendMode::Color:
        case EOdysseyColorBlendMode::Luminosity:
        case EOdysseyColorBlendMode::PartialDerivative:
        case EOdysseyColorBlendMode::WhiteOut:
            return 2.0 + Margin;
        default:
            return 1.0 + Margin;
    }
}

/** Returns the difference between two channels, in steps of 1/255 of the space the owner blends in. */
double StepDifference(float Expected, float Actual, EStepSpace Space)
{
    if (Space == EStepSpace::SRGBEncoded)
    {
        const FColor ExpectedByte = FLinearColor(Expected, 0.f, 0.f, 1.f).ToFColorSRGB();
        const FColor ActualByte = FLinearColor(Actual, 0.f, 0.f, 1.f).ToFColorSRGB();
        return FMath::Abs(int32(ExpectedByte.R) - int32(ActualByte.R));
    }
    return FMath::Abs(double(Expected) - double(Actual)) * 255.0;
}

/** Returns the largest difference between the channels of two pixels, in steps; colors are compared in ColorSpace. */
double PixelDifference(FLinearColor Expected, FLinearColor Actual, EStepSpace ColorSpace)
{
    const double Red = StepDifference(Expected.R, Actual.R, ColorSpace);
    const double Green = StepDifference(Expected.G, Actual.G, ColorSpace);
    const double Blue = StepDifference(Expected.B, Actual.B, ColorSpace);
    const double Alpha = StepDifference(Expected.A, Actual.A, EStepSpace::Linear);
    return FMath::Max(FMath::Max3(Red, Green, Blue), Alpha);
}

/** Returns the name of a case in the failures. */
FString FindCaseName(FFormatCase Format, FComposeCase Case, const TCHAR* BaseName)
{
    TStringBuilder<256> Name;
    Name << Format.Name << TEXT(" on ") << BaseName << TEXT(", ") << UEnum::GetValueAsString(Case.Color) << TEXT(" / ")
        << UEnum::GetValueAsString(Case.Alpha);
    if (Case.bAlphaLock)
    {
        Name << TEXT(", alpha lock");
    }

    if (Case.bMask)
    {
        Name << TEXT(", mask");
    }
    return FString(Name);
}

/** Compares the CPU and GPU composes of one case and reports the pixels that differ more than the tolerance. */
void TestCase(FAutomationTestBase& Test, const UOdysseyTiledImage& Base, const ::ULIS::FBlock& Stroke, const ::ULIS::FBlock* Mask,
    FFormatCase Format, FComposeCase Case, const TCHAR* BaseName)
{
    constexpr float Opacity = 0.8f;
    EStepSpace ColorSpace = EStepSpace::Linear;
    if (Odyssey::TiledImage::HoldsEncodedColors(Format.Format, Format.bSRGB))
    {
        ColorSpace = EStepSpace::SRGBEncoded;
    }
    const EOdysseyRasterComposeEncoding Encoding = Odyssey::TiledImage::ComposeEncodingForULISFormat(Format.Format, Format.bSRGB);
    const double Tolerance = FindTolerance(Case.Color, Encoding);
    const TArray<FLinearColor> Expected = ComposeOnCPU(Base, Stroke, Mask, Format, Case, Opacity);
    const FOdysseyBlendSettings Blend = MakeULISCompatibleBlendSettings(Case.Color, Case.Alpha, Opacity);
    const EOdysseyRasterComposeAlpha Alpha = FindComposeAlpha(Case);
    const TArray<FLinearColor> Actual = ComposeOnGPU(Base, Stroke, Mask, Format, Blend, Alpha);
    const FString Name = FindCaseName(Format, Case, BaseName);
    if (Expected.Num() != Width * Height || Actual.Num() != Width * Height)
    {
        Test.AddError(FString::Printf(TEXT("%s: cannot read the composed pixels"), *Name));
        return;
    }

    double MaxDifference = 0.0;
    int32 NumDifferent = 0;
    FString FirstDifference;
    for (int32 Index = 0; Index < Expected.Num(); ++Index)
    {
        const double Difference = PixelDifference(Expected[Index], Actual[Index], ColorSpace);
        if (Difference > Tolerance)
        {
            if (NumDifferent == 0)
            {
                FirstDifference = FString::Printf(TEXT("(%d, %d) expected %s, got %s"), Index % Width, Index / Width,
                    *Expected[Index].ToString(), *Actual[Index].ToString());
            }
            ++NumDifferent;
        }
        MaxDifference = FMath::Max(MaxDifference, Difference);
    }

    if (NumDifferent > 0)
    {
        Test.AddError(FString::Printf(TEXT("%s: %d pixels differ by more than %.0f steps (max %.2f steps), first %s"),
            *Name, NumDifferent, FMath::FloorToDouble(Tolerance), MaxDifference, *FirstDifference));
    }
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterComposeParityTest, "Odyssey.Imaging.RasterCompose.Parity", Odyssey::RasterComposeTests::TestFlags)
bool FOdysseyRasterComposeParityTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterComposeTests;

    TArray<FComposeCase> Cases;
    Cases.Reserve(int32(EOdysseyColorBlendMode::ColorBlendMode_Count) + int32(EOdysseyAlphaBlendMode::AlphaBlendMode_Count) + 3);
    for (const EOdysseyColorBlendMode Color : TEnumRange<EOdysseyColorBlendMode>())
    {
        Cases.Add({ Color, EOdysseyAlphaBlendMode::Normal, false, false });
    }

    for (const EOdysseyAlphaBlendMode Alpha : TEnumRange<EOdysseyAlphaBlendMode>())
    {
        if (Alpha != EOdysseyAlphaBlendMode::Normal)
        {
            Cases.Add({ EOdysseyColorBlendMode::Normal, Alpha, false, false });
        }
    }

    Cases.RemoveAll([](FComposeCase Case) -> bool
    {
        return IsBlendedDifferently(Case);
    });
    // The eraser and a selection.
    Cases.Add({ EOdysseyColorBlendMode::Back, EOdysseyAlphaBlendMode::Erase, false, false });
    Cases.Add({ EOdysseyColorBlendMode::Normal, EOdysseyAlphaBlendMode::Normal, false, true });
    Cases.Add({ EOdysseyColorBlendMode::Back, EOdysseyAlphaBlendMode::Erase, false, true });

    const TSharedRef<::ULIS::FBlock> Mask = CreateMaskBlock();
    for (const FFormatCase& Format : FormatCases)
    {
        const TSharedRef<::ULIS::FBlock> BaseBlock = CreatePatternBlock(Format.Format, 1, EPatternAlpha::Pattern);
        const TSharedRef<::ULIS::FBlock> Stroke = CreatePatternBlock(Format.Format, 2, EPatternAlpha::Sparse);
        const TStrongObjectPtr<UOdysseyTiledImage> Base = CreateImage(*BaseBlock, Format);
        for (const FComposeCase& Case : Cases)
        {
            const ::ULIS::FBlock* CaseMask = nullptr;
            if (Case.bMask)
            {
                CaseMask = &Mask.Get();
            }
            TestCase(*this, *Base.Get(), *Stroke, CaseMask, Format, Case, TEXT("a byte base"));
        }
    }

    // A merged 8-bit sRGB cell keeps floating values: both paths snap the untouched pixels of a composed tile to the 8-bit grid.
    const FFormatCase SRGB8 = FormatCases[0];
    const TSharedRef<::ULIS::FBlock> FloatingBlock = CreatePatternBlock(::ULIS::Format_RGBAF, 3, EPatternAlpha::Pattern);
    UPackage* const TransientPackage = GetTransientPackage();
    TStrongObjectPtr<UOdysseyTiledImage> FloatingBase(NewObject<UOdysseyTiledImage>(TransientPackage));
    const EOdysseyTiledImageFormat FloatingFormat = Odyssey::TiledImage::TiledImageFormatForULISFormat(SRGB8.Format, SRGB8.bSRGB);
    FloatingBase->Initialize(TileSize, FloatingFormat);
    Odyssey::TiledImage::SetFromBlock(*FloatingBase, *FloatingBlock, EOdysseyBlockEncoding::Linear);
    const TSharedRef<::ULIS::FBlock> SRGB8Stroke = CreatePatternBlock(SRGB8.Format, 2, EPatternAlpha::Sparse);
    const FComposeCase NormalCase = { EOdysseyColorBlendMode::Normal, EOdysseyAlphaBlendMode::Normal, false, false };
    TestCase(*this, *FloatingBase.Get(), *SRGB8Stroke, nullptr, SRGB8, NormalCase, TEXT("a floating base"));
    return true;
}

/** Checks the GPU blend formulas on uniform pixels against W3C Compositing and Blending Level 1, Krita and Photoshop values. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyBlendFormulaTest, "Odyssey.Imaging.RasterCompose.BlendFormulas", Odyssey::RasterComposeTests::TestFlags)
bool FOdysseyBlendFormulaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterComposeTests;

    constexpr EOdysseyAlphaBlendMode Normal = EOdysseyAlphaBlendMode::Normal;
    const FFormulaCase Cases[] = {
        // D(0.5) = sqrt(0.5): 0.5 + (2 * 1 - 1) * (0.7071 - 0.5).
        { { EOdysseyColorBlendMode::SoftLight, Normal, false, false }, FLinearColor(0.5f, 0.5f, 0.5f, 1.f),
            FLinearColor(1.f, 1.f, 1.f, 1.f), FLinearColor(0.70711f, 0.70711f, 0.70711f, 1.f), TEXT("Soft Light, light source") },
        // The dark branch: 0.5 - (1 - 2 * 0.25) * 0.5 * (1 - 0.5).
        { { EOdysseyColorBlendMode::SoftLight, Normal, false, false }, FLinearColor(0.5f, 0.5f, 0.5f, 1.f),
            FLinearColor(0.25f, 0.25f, 0.25f, 1.f), FLinearColor(0.375f, 0.375f, 0.375f, 1.f), TEXT("Soft Light, dark source") },
        { { EOdysseyColorBlendMode::ColorBurn, Normal, false, false }, FLinearColor(1.f, 1.f, 1.f, 1.f),
            FLinearColor(0.f, 0.f, 0.f, 1.f), FLinearColor(1.f, 1.f, 1.f, 1.f), TEXT("Color Burn, white backdrop") },
        { { EOdysseyColorBlendMode::ColorBurn, Normal, false, false }, FLinearColor(0.5f, 0.5f, 0.5f, 1.f),
            FLinearColor(0.f, 0.f, 0.f, 1.f), FLinearColor(0.f, 0.f, 0.f, 1.f), TEXT("Color Burn, black source") },
        { { EOdysseyColorBlendMode::ColorDodge, Normal, false, false }, FLinearColor(0.f, 0.f, 0.f, 1.f),
            FLinearColor(1.f, 1.f, 1.f, 1.f), FLinearColor(0.f, 0.f, 0.f, 1.f), TEXT("Color Dodge, black backdrop") },
        { { EOdysseyColorBlendMode::ColorDodge, Normal, false, false }, FLinearColor(0.5f, 0.5f, 0.5f, 1.f),
            FLinearColor(1.f, 1.f, 1.f, 1.f), FLinearColor(1.f, 1.f, 1.f, 1.f), TEXT("Color Dodge, white source") },
        // Photoshop applies no backdrop case to Vivid Light.
        { { EOdysseyColorBlendMode::VividLight, Normal, false, false }, FLinearColor(1.f, 1.f, 1.f, 1.f),
            FLinearColor(0.f, 0.f, 0.f, 1.f), FLinearColor(0.f, 0.f, 0.f, 1.f), TEXT("Vivid Light, white backdrop") },
        { { EOdysseyColorBlendMode::VividLight, Normal, false, false }, FLinearColor(0.f, 0.f, 0.f, 1.f),
            FLinearColor(1.f, 1.f, 1.f, 1.f), FLinearColor(1.f, 1.f, 1.f, 1.f), TEXT("Vivid Light, black backdrop") },
        // Krita: Reflect = Cb^2 / (1 - Cs) = 0.36 / 0.8, Glow = Cs^2 / (1 - Cb) = 0.04 / 0.4.
        { { EOdysseyColorBlendMode::Reflect, Normal, false, false }, FLinearColor(0.6f, 0.6f, 0.6f, 1.f),
            FLinearColor(0.2f, 0.2f, 0.2f, 1.f), FLinearColor(0.45f, 0.45f, 0.45f, 1.f), TEXT("Reflect") },
        { { EOdysseyColorBlendMode::Glow, Normal, false, false }, FLinearColor(0.6f, 0.6f, 0.6f, 1.f),
            FLinearColor(0.2f, 0.2f, 0.2f, 1.f), FLinearColor(0.1f, 0.1f, 0.1f, 1.f), TEXT("Glow") },
        // RNM over a flat backdrop keeps the source normal (0.6, 0, 0.8); UDN would give (0.514, 0, 0.857).
        { { EOdysseyColorBlendMode::AngleCorrected, Normal, false, false }, FLinearColor(0.5f, 0.5f, 1.f, 1.f),
            FLinearColor(0.8f, 0.5f, 0.9f, 1.f), FLinearColor(0.8f, 0.5f, 0.9f, 1.f), TEXT("Angle Corrected, flat backdrop") },
        // RNM of (0.6, 0, 0.8) over itself: t = (0.6, 0, 1.8), u = (-0.6, 0, 0.8), t * 1.08 / 1.8 - u = (0.96, 0, 0.28).
        { { EOdysseyColorBlendMode::AngleCorrected, Normal, false, false }, FLinearColor(0.8f, 0.5f, 0.9f, 1.f),
            FLinearColor(0.8f, 0.5f, 0.9f, 1.f), FLinearColor(0.98f, 0.5f, 0.64f, 1.f), TEXT("Angle Corrected, tilted backdrop") },
        // Source-atop: 0.5 * 0.8 + (1 - 0.5) * 0.2; source-over would give 0.6.
        { { EOdysseyColorBlendMode::Normal, Normal, true, false }, FLinearColor(0.2f, 0.2f, 0.2f, 0.5f),
            FLinearColor(0.8f, 0.8f, 0.8f, 0.5f), FLinearColor(0.5f, 0.5f, 0.5f, 0.5f), TEXT("Normal, alpha lock") },
        // The inherited alpha of a layer: 0.5 * (0.4 * 0.5) + (1 - 0.5) * 0.4.
        { { EOdysseyColorBlendMode::Multiply, EOdysseyAlphaBlendMode::Back, false, false }, FLinearColor(0.4f, 0.4f, 0.4f, 0.5f),
            FLinearColor(0.5f, 0.5f, 0.5f, 0.5f), FLinearColor(0.3f, 0.3f, 0.3f, 0.5f), TEXT("Multiply, Back alpha") },
        // Source-over: (1 - 2 / 3) * 0.2 + 2 / 3 * ((1 - 0.5) * 0.8 + 0.5 * 0.8).
        { { EOdysseyColorBlendMode::Normal, Normal, false, false }, FLinearColor(0.2f, 0.2f, 0.2f, 0.5f),
            FLinearColor(0.8f, 0.8f, 0.8f, 0.5f), FLinearColor(0.6f, 0.6f, 0.6f, 0.75f), TEXT("Normal, source-over") },
    };

    for (const FFormulaCase& Case : Cases)
    {
        TestFormulaCase(*this, Case);
    }

    const FLinearColor Backdrop(0.2f, 0.2f, 0.2f, 0.5f);
    const FLinearColor Source(0.8f, 0.8f, 0.8f, 0.5f);
    const FDitherCase DitherCases[] = {
        // Photoshop: a drawn pixel takes the source color, opaque; the others keep the backdrop.
        { { EOdysseyColorBlendMode::Dissolve, EOdysseyAlphaBlendMode::DissolveOpaque, false, false }, Backdrop, Source,
            FLinearColor(0.8f, 0.8f, 0.8f, 1.f), Backdrop, TEXT("Dissolve preset") },
        { { EOdysseyColorBlendMode::BayerDither8x8, EOdysseyAlphaBlendMode::BayerDither8x8Opaque, false, false }, Backdrop, Source,
            FLinearColor(0.8f, 0.8f, 0.8f, 1.f), Backdrop, TEXT("BayerDither8x8 preset") },
        // The color mode alone picks the color; the Normal alpha is source-over: 0.5 + 0.5 - 0.25.
        { { EOdysseyColorBlendMode::Dissolve, Normal, false, false }, Backdrop, Source,
            FLinearColor(0.8f, 0.8f, 0.8f, 0.75f), FLinearColor(0.2f, 0.2f, 0.2f, 0.75f), TEXT("Dissolve color, Normal alpha") },
        // The alpha mode alone picks the alpha; the Normal color is (1 - 0.8) * 0.2 + 0.8 * 0.8.
        { { EOdysseyColorBlendMode::Normal, EOdysseyAlphaBlendMode::BayerDither8x8, false, false }, FLinearColor(0.2f, 0.2f, 0.2f, 0.25f),
            Source, FLinearColor(0.68f, 0.68f, 0.68f, 0.5f), FLinearColor(0.68f, 0.68f, 0.68f, 0.25f), TEXT("Normal color, BayerDither8x8 alpha") },
    };

    for (const FDitherCase& Case : DitherCases)
    {
        TestDitherCase(*this, Case);
    }
    return true;
}

#endif
