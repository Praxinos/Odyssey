// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/TextureRenderTarget2D.h"
#include "Math/Color.h"
#include "Math/Float16.h"
#include "Memory/SharedBuffer.h"
#include "Misc/AutomationTest.h"
#include "Misc/StringBuilder.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "Templates/Function.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyBlendMode.h"
#include "OdysseyColorConversion.h"
#include "OdysseyColorConversionPass.h"
#include "OdysseyRasterComposePass.h"
#include "OdysseyTextureUpload.h"
#include "OdysseyTileAtlasLayout.h"
#include "Tests/OdysseyImagingTestUtils.h"

/** Fixtures of the tests comparing the sRGB curves the plugin converts colors with. */
namespace Odyssey::ImagingTests::SRGBCurves
{
/** The number of values of a byte. */
constexpr int32 NumBytes = 256;
/** The side of the square texture holding one pixel per byte. */
constexpr int32 Side = 16;
/** The automation flags shared by the sRGB curve tests. */
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** Returns the bytes the red, green and blue channels of pixel Index stand for: three different ones, so that a channel taken for another is seen. */
FIntVector GetChannelBytes(int32 Index)
{
    return FIntVector(Index, NumBytes - 1 - Index, (Index + 85) % NumBytes);
}

/** Returns the byte an 8-bit storage rounds a value to. */
int32 RoundToByte(float Value)
{
    const float Clamped = FMath::Clamp(Value, 0.0f, 1.0f);
    return FMath::RoundToInt32(Clamped * 255.0f);
}

/** Returns the byte whose linear value in FLinearColor::sRGBToLinearTable is exactly the given one; INDEX_NONE when there is none. */
int32 FindByteOfLinearValue(float Linear)
{
    for (int32 Byte = 0; Byte < NumBytes; ++Byte)
    {
        if (FLinearColor::sRGBToLinearTable[Byte] == Linear)
        {
            return Byte;
        }
    }
    return INDEX_NONE;
}

/**
 * Returns the byte whose linear value in FLinearColor::sRGBToLinearTable the given one is next to: within a hundredth of
 * the distance to the linear value of the nearest other byte. INDEX_NONE when there is none.
 */
int32 FindByteNearLinearValue(float Linear)
{
    for (int32 Byte = 0; Byte < NumBytes; ++Byte)
    {
        const float Value = FLinearColor::sRGBToLinearTable[Byte];
        float Gap = TNumericLimits<float>::Max();
        if (Byte > 0)
        {
            Gap = Value - FLinearColor::sRGBToLinearTable[Byte - 1];
        }

        if (Byte < NumBytes - 1)
        {
            Gap = FMath::Min(Gap, FLinearColor::sRGBToLinearTable[Byte + 1] - Value);
        }

        if (FMath::Abs(Linear - Value) <= Gap * 0.01f)
        {
            return Byte;
        }
    }
    return INDEX_NONE;
}

/** Returns the linear value the engine decodes each byte to, FLinearColor::sRGBToLinearTable. */
TArray<float> MakeDecodedBytes()
{
    return TArray<float>(FLinearColor::sRGBToLinearTable, NumBytes);
}

/**
 * Returns the linear value of each byte as an 8-bit sRGB content holds it, in 16-bit float tiles: the value of
 * FLinearColor::sRGBToLinearTable rounded to a 16-bit float.
 */
TArray<float> MakeDecodedBytesInTiles()
{
    TArray<float> Values;
    Values.Reserve(NumBytes);
    for (int32 Byte = 0; Byte < NumBytes; ++Byte)
    {
        const FFloat16 Stored(FLinearColor::sRGBToLinearTable[Byte]);
        Values.Add(Stored.GetFloat());
    }
    return Values;
}

/** Returns each byte as an encoded value in [0, 1]. */
TArray<float> MakeEncodedBytes()
{
    TArray<float> Values;
    Values.Reserve(NumBytes);
    for (int32 Byte = 0; Byte < NumBytes; ++Byte)
    {
        Values.Add(static_cast<float>(Byte) / 255.0f);
    }
    return Values;
}

/** Returns the NumBytes pixels whose channels hold the value of the bytes of GetChannelBytes(), with the given alpha. */
TArray<FLinearColor> MakePixels(TConstArrayView<float> ValueOfByte, float Alpha)
{
    TArray<FLinearColor> Pixels;
    Pixels.Reserve(NumBytes);
    for (int32 Index = 0; Index < NumBytes; ++Index)
    {
        const FIntVector Bytes = GetChannelBytes(Index);
        Pixels.Emplace(ValueOfByte[Bytes.X], ValueOfByte[Bytes.Y], ValueOfByte[Bytes.Z], Alpha);
    }
    return Pixels;
}

/** Returns the pixels of a Side x Side RGBA32F texture, as its memory. */
FSharedBuffer MakeTextureMemory(TConstArrayView<FLinearColor> Pixels)
{
    return FSharedBuffer::Clone(Pixels.GetData(), Pixels.Num() * sizeof(FLinearColor));
}

/** Converts the color channels of pixels with ApplyColorConversion(). */
TArray<FLinearColor> ConvertOnCPU(TConstArrayView<FLinearColor> Pixels, EOdysseyColorConversion Conversion)
{
    TArray<FLinearColor> Converted;
    Converted.Reserve(Pixels.Num());
    for (const FLinearColor& Pixel : Pixels)
    {
        const float Red = ApplyColorConversion(Pixel.R, Conversion);
        const float Green = ApplyColorConversion(Pixel.G, Conversion);
        const float Blue = ApplyColorConversion(Pixel.B, Conversion);
        Converted.Emplace(Red, Green, Blue, Pixel.A);
    }
    return Converted;
}

/** Converts NumBytes pixels with OpenColorIO, in full float precision. Empty when the render cannot be read. */
TArray<FLinearColor> ConvertWithOpenColorIO(TConstArrayView<FLinearColor> Pixels, EOdysseyColorConversion Conversion)
{
    const FOdysseyColorConversionPass Pass = FOdysseyColorConversions::Prepare(Conversion);
    const FSharedBuffer Memory = MakeTextureMemory(Pixels);
    const FIntPoint Extent(Side, Side);
    const TStrongObjectPtr<UTextureRenderTarget2D> Readback = CreateFloatTarget(Extent);
    UTextureRenderTarget2D* const ReadbackTarget = Readback.Get();
    ENQUEUE_RENDER_COMMAND(OdysseySRGBCurvesConversion)(
        [Pass, Memory, Extent, ReadbackTarget](FRHICommandListImmediate& RHICmdList) -> void
        {
            FRDGBuilder GraphBuilder(RHICmdList);
            const FRDGTextureRef Input = Odyssey::TextureUpload::AddUploadedTexture(GraphBuilder, Extent, PF_A32B32G32R32F, Memory, TEXT("Test.Values"));
            FTextureRenderTargetResource* const ReadbackResource = ReadbackTarget->GetRenderTargetResource();
            const FRDGTextureRef Output = ReadbackResource->GetRenderTargetTexture(GraphBuilder);
            const FIntRect Area(FIntPoint::ZeroValue, Extent);
            Odyssey::Rendering::AddColorConversionPass(GraphBuilder, GMaxRHIShaderPlatform, Pass, Input, Area, Output, Area);
            GraphBuilder.Execute();
        });
    return ReadLinearPixels(ReadbackTarget);
}

/**
 * Stores NumBytes transparent linear pixels through the 8-bit sRGB encoding of Odyssey::Rendering::AddRasterComposePass(); each channel of the result is
 * the linear value of the byte the channel is stored as. Empty, with the reason logged, when the atlas of one tile is not
 * Side x Side or the render cannot be read.
 *
 * The base holds the pixels under an opaque stroke blended with the Back color mode, which keeps
 * the color of the base: only the alpha changes, so the pass stores the pixel on the byte grid, its color encoded, rounded
 * and decoded.
 */
TArray<FLinearColor> StoreWithRasterCompose(TConstArrayView<FLinearColor> Pixels)
{
    const FOdysseyTileAtlasLayout Layout(Side, 1);
    const FIntPoint Extent = Layout.GetExtent();
    if (Extent != FIntPoint(Side, Side))
    {
        UE_LOGF(LogTemp, Error, "Cannot compose: the atlas of one tile of side %d is %dx%d.", Side, Extent.X, Extent.Y);
        return {};
    }

    const FSharedBuffer BaseMemory = MakeTextureMemory(Pixels);
    TArray<FLinearColor> StrokePixels;
    StrokePixels.Init(FLinearColor::Black, Pixels.Num());
    const FSharedBuffer StrokeMemory = MakeTextureMemory(StrokePixels);
    const TArray<FIntPoint> Origins = { FIntPoint::ZeroValue };

    const TStrongObjectPtr<UTextureRenderTarget2D> Readback = CreateFloatTarget(Extent);
    UTextureRenderTarget2D* const ReadbackTarget = Readback.Get();
    // Layout and Origins are captured by reference: ReadLinearPixels() flushes the command before they go out of scope.
    ENQUEUE_RENDER_COMMAND(OdysseySRGBCurvesCompose)(
        [&Layout, &Origins, BaseMemory, StrokeMemory, Extent, ReadbackTarget](FRHICommandListImmediate& RHICmdList) -> void
        {
            FRDGBuilder GraphBuilder(RHICmdList);
            const FRDGTextureDesc OutputDesc = FRDGTextureDesc::Create2D(Extent, PF_A32B32G32R32F, FClearValueBinding::Transparent,
                TexCreate_UAV | TexCreate_ShaderResource);
            const FRDGTextureRef Output = GraphBuilder.CreateTexture(OutputDesc, TEXT("Test.Output"));

            FOdysseyRasterComposeInputs Inputs;
            Inputs.Base = Odyssey::TextureUpload::AddUploadedTexture(GraphBuilder, Extent, PF_A32B32G32R32F, BaseMemory, TEXT("Test.Base"));
            Inputs.Stroke = Odyssey::TextureUpload::AddUploadedTexture(GraphBuilder, Extent, PF_A32B32G32R32F, StrokeMemory, TEXT("Test.Stroke"));
            Inputs.Output = Output;
            Inputs.Layout = &Layout;
            Inputs.TileOrigins = Origins;
            Inputs.Blend.Color = EOdysseyColorBlendMode::Back;
            Inputs.Encoding = EOdysseyRasterComposeEncoding::SRGB8;
            Odyssey::Rendering::AddRasterComposePass(GraphBuilder, Inputs);

            FTextureRenderTargetResource* const ReadbackResource = ReadbackTarget->GetRenderTargetResource();
            const FRDGTextureRef ReadbackTexture = ReadbackResource->GetRenderTargetTexture(GraphBuilder);
            AddCopyTexturePass(GraphBuilder, Output, ReadbackTexture);
            GraphBuilder.Execute();
        });
    return ReadLinearPixels(ReadbackTarget);
}

/** Returns true when every pixel is opaque. */
bool AreAllOpaque(TConstArrayView<FLinearColor> Pixels)
{
    for (const FLinearColor& Pixel : Pixels)
    {
        if (Pixel.A != 1.0f)
        {
            return false;
        }
    }
    return true;
}

/**
 * Checks that the byte found for each color channel of each pixel is the one of GetChannelBytes(), and reports the pixels
 * where it is not in one failure.
 * @param FindByte Returns the byte of a channel value.
 */
void CheckBytes(FAutomationTestBase& Test, const FString& What, TConstArrayView<FLinearColor> Pixels, TFunctionRef<int32(float)> FindByte)
{
    const FString CountMessage = FString::Printf(TEXT("%s: pixel count"), *What);
    if (!Test.TestEqual(CountMessage, Pixels.Num(), NumBytes))
    {
        return;
    }

    TStringBuilder<1024> Differences;
    int32 NumDifferences = 0;
    for (int32 Index = 0; Index < NumBytes; ++Index)
    {
        const FLinearColor Pixel = Pixels[Index];
        const FIntVector Expected = GetChannelBytes(Index);
        const int32 Red = FindByte(Pixel.R);
        const int32 Green = FindByte(Pixel.G);
        const int32 Blue = FindByte(Pixel.B);
        const FIntVector Found(Red, Green, Blue);
        if (Found != Expected)
        {
            ++NumDifferences;
            Differences.Appendf(TEXT(" (%d, %d, %d)->(%d, %d, %d)"), Expected.X, Expected.Y, Expected.Z, Red, Green, Blue);
        }
    }
    const FString Message = FString::Printf(TEXT("%s: bytes not recovered:%s"), *What, *Differences);
    Test.TestEqual(Message, NumDifferences, 0);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseySRGBCurvesEncodeTest, "Odyssey.Imaging.SRGBCurves.EncodersRecoverEveryByte", Odyssey::ImagingTests::SRGBCurves::TestFlags)

/**
 * The three sRGB encoders of the plugin agree on bytes: given the linear value the engine decodes a byte to, exact or as
 * 16-bit float tiles hold it, the C++ function, the raster compose shader and the OpenColorIO pass each store that byte
 * back, for the 256 bytes.
 */
bool FOdysseySRGBCurvesEncodeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingTests::SRGBCurves;

    const bool bIsAvailable = FOdysseyColorConversions::IsAvailable();
    if (!TestTrue(TEXT("OpenColorIO converts between linear and sRGB encoded colors"), bIsAvailable))
    {
        return false;
    }

    const TArray<float> ExactValues = MakeDecodedBytes();
    const TArray<float> TileValues = MakeDecodedBytesInTiles();
    const TPair<const TCHAR*, TConstArrayView<float>> Inputs[] = {
        { TEXT("exact"), ExactValues },
        { TEXT("16-bit float"), TileValues },
    };
    for (const TPair<const TCHAR*, TConstArrayView<float>>& Input : Inputs)
    {
        // Transparent, as StoreWithRasterCompose() needs; the other encoders leave the alpha as it is.
        const TArray<FLinearColor> Decoded = MakePixels(Input.Value, 0.0f);

        const TArray<FLinearColor> EncodedOnCPU = ConvertOnCPU(Decoded, EOdysseyColorConversion::Encode);
        const FString CPUName = FString::Printf(TEXT("ApplyColorConversion, %s values"), Input.Key);
        CheckBytes(*this, CPUName, EncodedOnCPU, &RoundToByte);

        const TArray<FLinearColor> Composed = StoreWithRasterCompose(Decoded);
        const FString ComposeName = FString::Printf(TEXT("AddRasterComposePass, %s values"), Input.Key);
        // A pixel the pass left as it was would hold its input, transparent, without having been encoded.
        const bool bAllOpaque = AreAllOpaque(Composed);
        TestTrue(ComposeName + TEXT(": every pixel went through the byte grid"), bAllOpaque);
        CheckBytes(*this, ComposeName, Composed, &FindByteOfLinearValue);

        const TArray<FLinearColor> EncodedByOpenColorIO = ConvertWithOpenColorIO(Decoded, EOdysseyColorConversion::Encode);
        const FString OpenColorIOName = FString::Printf(TEXT("OpenColorIO, %s values"), Input.Key);
        CheckBytes(*this, OpenColorIOName, EncodedByOpenColorIO, &RoundToByte);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseySRGBCurvesDecodeTest, "Odyssey.Imaging.SRGBCurves.DecodersFollowTheEngineTable", Odyssey::ImagingTests::SRGBCurves::TestFlags)

/**
 * The sRGB decoders of the plugin agree with the table of the engine, FLinearColor::sRGBToLinearTable, which the raster
 * compose shader decodes with: the C++ function and the OpenColorIO pass decode each of the 256 bytes to the linear value
 * of the table, within the tolerance of FindByteNearLinearValue().
 */
bool FOdysseySRGBCurvesDecodeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingTests::SRGBCurves;

    const bool bIsAvailable = FOdysseyColorConversions::IsAvailable();
    if (!TestTrue(TEXT("OpenColorIO converts between linear and sRGB encoded colors"), bIsAvailable))
    {
        return false;
    }

    const TArray<float> EncodedValues = MakeEncodedBytes();
    const TArray<FLinearColor> Encoded = MakePixels(EncodedValues, 1.0f);

    const TArray<FLinearColor> DecodedOnCPU = ConvertOnCPU(Encoded, EOdysseyColorConversion::Decode);
    CheckBytes(*this, TEXT("ApplyColorConversion"), DecodedOnCPU, &FindByteNearLinearValue);

    const TArray<FLinearColor> DecodedByOpenColorIO = ConvertWithOpenColorIO(Encoded, EOdysseyColorConversion::Decode);
    CheckBytes(*this, TEXT("OpenColorIO"), DecodedByOpenColorIO, &FindByteNearLinearValue);
    return true;
}

#endif
