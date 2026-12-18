// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "OdysseyCompositingColors.h"

namespace Odyssey::CompositingColorsTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyCompositingColorsTableTest, "Odyssey.Rendering.CompositingColors.Table", Odyssey::CompositingColorsTests::TestFlags)
/** The color policy of each asset and compositing mode is the row of the table of ColorManagement.md. */
bool FOdysseyCompositingColorsTableTest::RunTest(const FString& Parameters)
{
    using Odyssey::Rendering::MakeCompositingColors;
    using enum EOdysseyColorConversion;
    const EOdysseyColorEncoding Linear = EOdysseyColorEncoding::Linear;
    const EOdysseyColorEncoding SRGB = EOdysseyColorEncoding::SRGB;

    // Expected values in the order: content to compositing, compositing to source, compositing to displayed, source to displayed, blending format.
    const FOdysseyCompositingColors AnimationEncoded = MakeCompositingColors(SRGB, EOdysseyCompositingMode::Encoded, Linear, TSF_BGRA8);
    const FOdysseyCompositingColors AnimationEncodedExpected{ Encode, Decode, None, Encode, RTF_RGBA8 };
    TestTrue(TEXT("Animation blending encoded colors"), AnimationEncoded == AnimationEncodedExpected);

    const FOdysseyCompositingColors AnimationLinear = MakeCompositingColors(SRGB, EOdysseyCompositingMode::Linear, Linear, TSF_BGRA8);
    const FOdysseyCompositingColors AnimationLinearExpected{ None, None, Encode, Encode, RTF_RGBA16f };
    TestTrue(TEXT("Animation blending linear colors"), AnimationLinear == AnimationLinearExpected);

    const FOdysseyCompositingColors SRGBTextureEncoded = MakeCompositingColors(SRGB, EOdysseyCompositingMode::Encoded, SRGB, TSF_BGRA8);
    const FOdysseyCompositingColors SRGBTextureEncodedExpected{ Encode, None, None, None, RTF_RGBA8 };
    TestTrue(TEXT("sRGB texture blending encoded colors"), SRGBTextureEncoded == SRGBTextureEncodedExpected);

    const FOdysseyCompositingColors SRGBTextureLinear = MakeCompositingColors(SRGB, EOdysseyCompositingMode::Linear, SRGB, TSF_BGRA8);
    const FOdysseyCompositingColors SRGBTextureLinearExpected{ None, Encode, Encode, None, RTF_RGBA16f };
    TestTrue(TEXT("sRGB texture blending linear colors"), SRGBTextureLinear == SRGBTextureLinearExpected);

    const FOdysseyCompositingColors LinearTextureEncoded = MakeCompositingColors(Linear, EOdysseyCompositingMode::Encoded, Linear, TSF_BGRA8);
    const FOdysseyCompositingColors LinearTextureEncodedExpected{ None, None, None, None, RTF_RGBA8 };
    TestTrue(TEXT("Linear texture blending encoded colors"), LinearTextureEncoded == LinearTextureEncodedExpected);

    const FOdysseyCompositingColors LinearTextureLinear = MakeCompositingColors(Linear, EOdysseyCompositingMode::Linear, Linear, TSF_BGRA8);
    const FOdysseyCompositingColors LinearTextureLinearExpected{ None, None, None, None, RTF_RGBA8 };
    TestTrue(TEXT("Linear texture blending linear colors"), LinearTextureLinear == LinearTextureLinearExpected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyCompositingColorsFormatTest, "Odyssey.Rendering.CompositingColors.HighPrecisionFormat", Odyssey::CompositingColorsTests::TestFlags)
/** 16-bit and float pixels are blended in 32-bit floats, whatever the colors. */
bool FOdysseyCompositingColorsFormatTest::RunTest(const FString& Parameters)
{
    using Odyssey::Rendering::MakeCompositingColors;
    const EOdysseyColorEncoding Linear = EOdysseyColorEncoding::Linear;
    for (const ETextureSourceFormat SourceFormat : { TSF_R16F, TSF_G16, TSF_RGBA16, TSF_RGBA16F, TSF_R32F, TSF_RGBA32F })
    {
        const FOdysseyCompositingColors Colors = MakeCompositingColors(Linear, EOdysseyCompositingMode::Encoded, Linear, SourceFormat);
        const FString What = FString::Printf(TEXT("Blending format of the source format %d"), static_cast<int32>(SourceFormat));
        TestEqual(What, Colors.Format, RTF_RGBA32f);
    }

    const FOdysseyCompositingColors GrayColors = MakeCompositingColors(EOdysseyColorEncoding::SRGB, EOdysseyCompositingMode::Encoded, EOdysseyColorEncoding::SRGB, TSF_G8);
    TestEqual(TEXT("8-bit gray pixels blended encoded stay 8-bit"), GrayColors.Format, RTF_RGBA8);
    return true;
}

#endif
