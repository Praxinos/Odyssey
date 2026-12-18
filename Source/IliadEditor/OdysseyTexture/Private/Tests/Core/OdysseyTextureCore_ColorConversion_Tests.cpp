// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/AutomationTest.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyColorConversion.h"
#include "OdysseyColorConversionPass.h"
#include "OdysseyTextureRenderingAbility.h"
#include "Tests/OdysseyTextureTestUtils.h"

namespace Odyssey::ColorConversionTests
{
namespace TextureTests = Odyssey::TextureTests;
/** The width and the height of the destination. */
constexpr int32 Size = 64;
/** The color the destination is cleared with before the converted render. */
const FLinearColor Background(0.0f, 0.0f, 1.0f, 1.0f);
/** The linear color the render function fills its area with. */
const FLinearColor Content(0.5f, 0.5f, 0.5f, 1.0f);
/**
 * The sRGB encoding of the 0.5 channels of Content, from the sRGB transfer function for a linear value above 0.0031308:
 * 1.055 * 0.5^(1 / 2.4) - 0.055 = 1.055 * 0.749153 - 0.055 = 0.735357.
 */
constexpr float EncodedContent = 0.7354f;
/** The tolerance on the converted color channels. */
constexpr float ConvertedTolerance = 0.01f;
/** The tolerance on the values the conversion leaves as they are: the alpha of the area and the pixels outside it. */
constexpr float UnchangedTolerance = 0.001f;

/**
 * Checks every pixel of a destination after a converted render into an area: the encoded content, opaque, in the part of
 * the area inside the destination, and the background everywhere else. Reports the first differing pixel.
 */
bool CheckDestination(FAutomationTestBase& Test, FIntRect Area, TConstArrayView<FLinearColor> Pixels)
{
    const FString AreaText = Area.ToString();
    for (int32 Row = 0; Row < Size; ++Row)
    {
        for (int32 Column = 0; Column < Size; ++Column)
        {
            const FLinearColor& Pixel = Pixels[Row * Size + Column];
            const FString PixelText = Pixel.ToString();
            // The rows and columns stay inside the destination: the part of the area outside it is never looked up.
            if (Area.Contains(FIntPoint(Column, Row)))
            {
                const bool bRedConverted = FMath::IsNearlyEqual(Pixel.R, EncodedContent, ConvertedTolerance);
                const bool bGreenConverted = FMath::IsNearlyEqual(Pixel.G, EncodedContent, ConvertedTolerance);
                const bool bBlueConverted = FMath::IsNearlyEqual(Pixel.B, EncodedContent, ConvertedTolerance);
                if (!(bRedConverted && bGreenConverted && bBlueConverted))
                {
                    Test.AddError(FString::Printf(TEXT("The color of the area %s is converted: pixel (%d, %d) expected %f in its color channels, got %s"),
                        *AreaText, Column, Row, EncodedContent, *PixelText));
                    return false;
                }

                if (!FMath::IsNearlyEqual(Pixel.A, 1.0f, UnchangedTolerance))
                {
                    Test.AddError(FString::Printf(TEXT("The area %s stays opaque: pixel (%d, %d) got %s"), *AreaText, Column, Row, *PixelText));
                    return false;
                }
            }
            else if (!Pixel.Equals(Background, UnchangedTolerance))
            {
                const FString BackgroundText = Background.ToString();
                Test.AddError(FString::Printf(TEXT("Pixels outside the area %s are unchanged: pixel (%d, %d) expected %s, got %s"), *AreaText, Column, Row,
                    *BackgroundText, *PixelText));
                return false;
            }
        }
    }
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyColorConversionDestinationAreaTest, "Odyssey.Rendering.ColorConversion.DestinationArea", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A converted render into an area of a larger destination converts that area only, at its place, and leaves the rest of
 * the destination unchanged, including an area partly outside the destination.
 */
bool FOdysseyColorConversionDestinationAreaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ColorConversionTests;
    if (!TestTrue(TEXT("OpenColorIO converts between linear and sRGB encoded colors"), FOdysseyColorConversions::IsAvailable()))
    {
        return false;
    }

    IOdysseyTextureRenderingAbility::FRenderFunction Fill = TextureTests::MakeSolidRenderFunction(Content);
    IOdysseyTextureRenderingAbility::FRenderFunction Converted = Odyssey::Rendering::BuildColorConvertRenderFunction(Fill, EOdysseyColorConversion::Encode);

    for (const FIntRect& Area : { FIntRect(16, 8, 40, 30), FIntRect(48, 50, 80, 70) })
    {
        TStrongObjectPtr<UTextureRenderTarget2D> Target = TextureTests::MakeFloatRenderTarget(FIntPoint(Size, Size));
        const FLinearColor ClearColor = Background;
        ENQUEUE_RENDER_COMMAND(OdysseyColorConversionTest)(
            [Target, Converted, Area, ClearColor](FRHICommandListImmediate& RHICmdList) -> void
            {
                FRDGBuilder Graph(RHICmdList);
                FTextureRenderTargetResource* const Resource = Target->GetRenderTargetResource();
                FRDGTextureRef Destination = Resource->GetRenderTargetTexture(Graph);
                AddClearRenderTargetPass(Graph, Destination, ClearColor);
                Converted(Graph, GMaxRHIShaderPlatform, Destination, FIntRect(FIntPoint::ZeroValue, Area.Size()), Area, FMatrix::Identity);
                Graph.Execute();
            });
        const TArray<FLinearColor> Pixels = TextureTests::ReadRenderTarget(Target.Get());
        if (!TestEqual(TEXT("Pixel count"), Pixels.Num(), Size * Size))
        {
            return false;
        }

        CheckDestination(*this, Area, Pixels);
    }
    return true;
}

#endif
