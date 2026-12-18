// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyColorConversionPass.h"
#include "OdysseyLayer.h"
#include "OdysseyTextureLayerImageRaster.h"
#include "OdysseyTextureLayerStack.h"
#include "OdysseyTextureLayerStackUserData.h"
#include "OdysseyTiledImage.h"
#include "OdysseyTiledImageBlock.h"
#include "Tests/OdysseyTextureTestUtils.h"

namespace Odyssey::TextureCoreColorTests
{
using Odyssey::TextureTests::AddBlendedLayerPair;
using Odyssey::TextureTests::AddHalfOpaqueTopLayer;
using Odyssey::TextureTests::AddLayerStack;
using Odyssey::TextureTests::CheckUniform;
using Odyssey::TextureTests::CompareBytes;
using Odyssey::TextureTests::ECompositingColors;
using Odyssey::TextureTests::FBlendedLayerPair;
using Odyssey::TextureTests::MakeTexture;
using Odyssey::TextureTests::PatternColor;
using Odyssey::TextureTests::ReadTextureBytes;
using Odyssey::TextureTests::SetSRGB;
using Odyssey::TextureTests::TopColor;
constexpr int32 Width = Odyssey::TextureTests::ColorPatternWidth;
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

FColor Lerp(const FColor& A, const FColor& B)
{
    return FColor(uint8((A.R + B.R + 1) / 2), uint8((A.G + B.G + 1) / 2), uint8((A.B + B.B + 1) / 2), 255);
}

FColor LerpLinear(const FColor& A, const FColor& B)
{
    const FLinearColor Mixed = (FLinearColor::FromSRGBColor(A) + FLinearColor::FromSRGBColor(B)) * 0.5f;
    return FLinearColor(Mixed.R, Mixed.G, Mixed.B, 1.0f).ToFColorSRGB();
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureColorSingleLayerBytesTest, "Odyssey.Texture.Color.SingleLayerWritesSameBytes", Odyssey::TextureCoreColorTests::Flags)

/**
 * The single layer of an sRGB texture holds decoded colors and writes the same bytes back,
 * whether the layers are blended with encoded or linear colors.
 */
bool FOdysseyTextureColorSingleLayerBytesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreColorTests;
    // The conversions are OpenColorIO transforms, compiled on first use.
    if (!TestTrue(TEXT("OpenColorIO converts between linear and sRGB encoded colors"), FOdysseyColorConversions::IsAvailable()))
    {
        return false;
    }
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(true));
    UTexture2D* const TextureObject = Texture.Get();
    UOdysseyTextureLayerStackUserData* const UserData = AddLayerStack(TextureObject);
    UOdysseyTextureLayerStack* const Stack = UserData->LayerStack;
    UOdysseyLayer* const CurrentLayer = Stack->GetCurrentLayer();
    const UOdysseyTextureLayerImageRaster* const Layer = CastChecked<UOdysseyTextureLayerImageRaster>(CurrentLayer);
    TestTrue(TEXT("The texture is sRGB"), Stack->IsSRGB());
    const UOdysseyTiledImage* const Image = Layer->GetTiledImage();
    const EOdysseyTiledImageFormat Format = Image->GetFormat();
    TestEqual(TEXT("The layer holds decoded colors"), Format, EOdysseyTiledImageFormat::RGBA16F);

    const TArray<FColor> EncodedBytes = ReadTextureBytes(TextureObject, Stack);
    CompareBytes(*this, TEXT("A single layer writes the same bytes"), PatternColor, EncodedBytes, 0);
    UserData->bLinearCompositing = true;
    Stack->ColorSettingsChanged();
    const TArray<FColor> LinearBytes = ReadTextureBytes(TextureObject, Stack);
    CompareBytes(*this, TEXT("A single layer writes the same bytes when blended linearly"), PatternColor, LinearBytes, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureColorDefaultBlendTest, "Odyssey.Texture.Color.BlendsEncodedColorsByDefault", Odyssey::TextureCoreColorTests::Flags)

/**
 * The layers of an sRGB texture are blended with encoded colors by default, as painting applications do:
 * the compositing option of the new layer stack is left as it is.
 */
bool FOdysseyTextureColorDefaultBlendTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreColorTests;
    // The conversions are OpenColorIO transforms, compiled on first use.
    if (!TestTrue(TEXT("OpenColorIO converts between linear and sRGB encoded colors"), FOdysseyColorConversions::IsAvailable()))
    {
        return false;
    }
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(true));
    UTexture2D* const TextureObject = Texture.Get();
    const UOdysseyTextureLayerStackUserData* const UserData = AddLayerStack(TextureObject);
    UOdysseyTextureLayerStack* const Stack = UserData->LayerStack;
    AddHalfOpaqueTopLayer(Stack);

    // TopColor at half opacity over the opaque pattern: the mean of the two bytes of each channel.
    const TArray<FColor> Bytes = ReadTextureBytes(TextureObject, Stack);
    CompareBytes(*this, TEXT("Encoded colors are blended as bytes"),
        [](int32 X, int32 Y) -> FColor
        {
            const FColor Bottom = PatternColor(X, Y);
            return Lerp(Bottom, TopColor);
        }, Bytes, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureColorLinearBlendTest, "Odyssey.Texture.Color.LinearCompositingBlendsLinearColors", Odyssey::TextureCoreColorTests::Flags)

/**
 * The layers of an sRGB texture are blended with linear colors when asked,
 * even when the option is set on a layer stack already rendered with encoded colors.
 */
bool FOdysseyTextureColorLinearBlendTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreColorTests;
    // The conversions are OpenColorIO transforms, compiled on first use.
    if (!TestTrue(TEXT("OpenColorIO converts between linear and sRGB encoded colors"), FOdysseyColorConversions::IsAvailable()))
    {
        return false;
    }
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(true));
    UTexture2D* const TextureObject = Texture.Get();
    UOdysseyTextureLayerStackUserData* const UserData = AddLayerStack(TextureObject);
    UOdysseyTextureLayerStack* const Stack = UserData->LayerStack;
    AddHalfOpaqueTopLayer(Stack);
    // A first render with encoded colors: Odyssey.Texture.Color.BlendsEncodedColorsByDefault checks its bytes.
    ReadTextureBytes(TextureObject, Stack);

    UserData->bLinearCompositing = true;
    Stack->ColorSettingsChanged();
    // TopColor at half opacity over the opaque pattern: the mean of the two decoded colors, encoded again.
    const TArray<FColor> Bytes = ReadTextureBytes(TextureObject, Stack);
    CompareBytes(*this, TEXT("Linear colors are blended as light"),
        [](int32 X, int32 Y) -> FColor
        {
            const FColor Bottom = PatternColor(X, Y);
            return LerpLinear(Bottom, TopColor);
        }, Bytes, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureColorEncodedBlendRestoredTest, "Odyssey.Texture.Color.EncodedCompositingRestoredAfterLinear", Odyssey::TextureCoreColorTests::Flags)

/**
 * The layers of an sRGB texture are blended with encoded colors again when the linear compositing is turned off,
 * on a layer stack already rendered with linear colors.
 */
bool FOdysseyTextureColorEncodedBlendRestoredTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreColorTests;
    // The conversions are OpenColorIO transforms, compiled on first use.
    const bool bConversionsAvailable = FOdysseyColorConversions::IsAvailable();
    if (!TestTrue(TEXT("OpenColorIO converts between linear and sRGB encoded colors"), bConversionsAvailable))
    {
        return false;
    }
    UTexture2D* const TextureObject = MakeTexture(true);
    TStrongObjectPtr<UTexture2D> Texture(TextureObject);
    UOdysseyTextureLayerStackUserData* const UserData = AddLayerStack(TextureObject);
    UOdysseyTextureLayerStack* const Stack = UserData->LayerStack;
    AddHalfOpaqueTopLayer(Stack);

    UserData->bLinearCompositing = true;
    Stack->ColorSettingsChanged();
    // The stack must really blend linear colors first, or turning the option off would change nothing:
    // the mean of the two decoded colors, encoded again.
    const auto LinearBlend = [](int32 X, int32 Y) -> FColor
    {
        const FColor Bottom = PatternColor(X, Y);
        return LerpLinear(Bottom, TopColor);
    };
    const TArray<FColor> LinearBytes = ReadTextureBytes(TextureObject, Stack);
    if (!CompareBytes(*this, TEXT("Linear colors are blended first"), LinearBlend, LinearBytes, 1))
    {
        return false;
    }

    UserData->bLinearCompositing = false;
    Stack->ColorSettingsChanged();
    // TopColor at half opacity over the opaque pattern: the mean of the two bytes of each channel.
    const auto EncodedBlend = [](int32 X, int32 Y) -> FColor
    {
        const FColor Bottom = PatternColor(X, Y);
        return Lerp(Bottom, TopColor);
    };
    const TArray<FColor> EncodedBytes = ReadTextureBytes(TextureObject, Stack);
    CompareBytes(*this, TEXT("Encoded colors are blended as bytes once linear compositing is turned off"), EncodedBlend, EncodedBytes, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureColorLinearTextureBytesTest, "Odyssey.Texture.Color.LinearTextureWritesSameBytes", Odyssey::TextureCoreColorTests::Flags)

/** The layer of a linear texture holds the bytes of the texture, which are linear colors, and writes the same bytes back. */
bool FOdysseyTextureColorLinearTextureBytesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreColorTests;
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(false));
    UTexture2D* const TextureObject = Texture.Get();
    const UOdysseyTextureLayerStackUserData* const UserData = AddLayerStack(TextureObject);
    UOdysseyTextureLayerStack* const Stack = UserData->LayerStack;
    UOdysseyLayer* const CurrentLayer = Stack->GetCurrentLayer();
    const UOdysseyTextureLayerImageRaster* const Layer = CastChecked<UOdysseyTextureLayerImageRaster>(CurrentLayer);
    const bool bSRGB = Stack->IsSRGB();
    TestFalse(TEXT("A linear texture is not sRGB"), bSRGB);
    const UOdysseyTiledImage* const Image = Layer->GetTiledImage();
    const EOdysseyTiledImageFormat Format = Image->GetFormat();
    TestEqual(TEXT("A linear layer holds its bytes"), Format, EOdysseyTiledImageFormat::RGBA8);
    const TArray<FColor> Bytes = ReadTextureBytes(TextureObject, Stack);
    CompareBytes(*this, TEXT("A linear texture writes the same bytes"), PatternColor, Bytes, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureColorMergeTest, "Odyssey.Texture.Color.MergeKeepsBlendedColors", Odyssey::TextureCoreColorTests::Flags)

/**
 * Merging layers replaces them with one layer holding the colors they were blended into, as the texture showed them,
 * whether the layers of the sRGB texture are blended with encoded or linear colors.
 */
bool FOdysseyTextureColorMergeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreColorTests;
    if (!TestTrue(TEXT("OpenColorIO converts between linear and sRGB encoded colors"), FOdysseyColorConversions::IsAvailable()))
    {
        return false;
    }

    for (const ECompositingColors Compositing : { ECompositingColors::Encoded, ECompositingColors::Linear })
    {
        TStrongObjectPtr<UTexture2D> Texture(MakeTexture(true));
        const FBlendedLayerPair Layers = AddBlendedLayerPair(Texture.Get(), Compositing);
        UOdysseyTextureLayerStack* const Stack = Layers.Stack;
        const TArray<FColor> Blended = ReadTextureBytes(Texture.Get(), Stack);
        const int32 LayerCount = Stack->GetLayers().Num();
        TFunction<FColor(int32, int32)> Expected = [&Blended](int32 X, int32 Y) -> FColor
        {
            return Blended[Y * Width + X];
        };

        UOdysseyLayer* const Merged = Stack->MergeLayers({ Layers.Bottom, Layers.Top });
        const TCHAR* Mode = TEXT("encoded compositing");
        if (Compositing == ECompositingColors::Linear)
        {
            Mode = TEXT("linear compositing");
        }

        if (!TestNotNull(FString::Printf(TEXT("Merge the layers with %s"), Mode), Merged))
        {
            return false;
        }
        TestEqual(TEXT("The merged layer replaces both layers"), Stack->GetLayers().Num(), LayerCount - 1);
        CompareBytes(*this, *FString::Printf(TEXT("The merged layer holds the blended colors with %s"), Mode), Expected, ReadTextureBytes(Texture.Get(), Stack), 1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureColorSRGBChangeKeepsBytesTest, "Odyssey.Texture.Color.SRGBChangeKeepsBytes", Odyssey::TextureCoreColorTests::Flags)

/** Changing the sRGB setting of a texture keeps the bytes of its layers by default: the policy of the new layer stack is left as it is. */
bool FOdysseyTextureColorSRGBChangeKeepsBytesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreColorTests;
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(true));
    UTexture2D* const TextureObject = Texture.Get();
    const UOdysseyTextureLayerStackUserData* const UserData = AddLayerStack(TextureObject);
    UOdysseyTextureLayerStack* const Stack = UserData->LayerStack;
    UOdysseyLayer* const CurrentLayer = Stack->GetCurrentLayer();
    const UOdysseyTextureLayerImageRaster* const Layer = CastChecked<UOdysseyTextureLayerImageRaster>(CurrentLayer);

    SetSRGB(TextureObject, false);
    const UOdysseyTiledImage* const LinearImage = Layer->GetTiledImage();
    const EOdysseyTiledImageFormat LinearFormat = LinearImage->GetFormat();
    TestEqual(TEXT("The layer holds the bytes as linear colors"), LinearFormat, EOdysseyTiledImageFormat::RGBA8);
    const TArray<FColor> LinearBytes = ReadTextureBytes(TextureObject, Stack);
    CompareBytes(*this, TEXT("Bytes kept when sRGB is turned off"), PatternColor, LinearBytes, 0);

    SetSRGB(TextureObject, true);
    const UOdysseyTiledImage* const EncodedImage = Layer->GetTiledImage();
    const EOdysseyTiledImageFormat EncodedFormat = EncodedImage->GetFormat();
    TestEqual(TEXT("The layer holds decoded colors again"), EncodedFormat, EOdysseyTiledImageFormat::RGBA16F);
    const TArray<FColor> EncodedBytes = ReadTextureBytes(TextureObject, Stack);
    CompareBytes(*this, TEXT("Bytes kept when sRGB is turned on"), PatternColor, EncodedBytes, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureColorSRGBChangeKeepsColorsTest, "Odyssey.Texture.Color.SRGBChangeKeepsColors", Odyssey::TextureCoreColorTests::Flags)

/** Changing the sRGB setting of a texture keeps the colors of its layers when the policy asks for it. */
bool FOdysseyTextureColorSRGBChangeKeepsColorsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreColorTests;
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(true));
    UTexture2D* const TextureObject = Texture.Get();
    UOdysseyTextureLayerStackUserData* const UserData = AddLayerStack(TextureObject);
    UOdysseyTextureLayerStack* const Stack = UserData->LayerStack;
    UserData->SRGBChangePolicy = EOdysseyTextureSRGBChangePolicy::KeepColors;

    SetSRGB(TextureObject, false);
    // Linear 8-bit bytes cannot hold every dark color: they are rounded.
    const TArray<FColor> Bytes = ReadTextureBytes(TextureObject, Stack);
    CompareBytes(*this, TEXT("Colors kept when sRGB is turned off"),
        [](int32 X, int32 Y) -> FColor
        {
            const FColor Encoded = PatternColor(X, Y);
            const FLinearColor Decoded = FLinearColor::FromSRGBColor(Encoded);
            return Decoded.ToFColor(false);
        }, Bytes, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureColorOffCanvasTest, "Odyssey.Texture.Color.SRGBChangeKeepsOffCanvas", Odyssey::TextureCoreColorTests::Flags)

/** Pixels outside the canvas, e.g. left by a shrunk canvas, are kept and converted with the others when the format of the layer changes. */
bool FOdysseyTextureColorOffCanvasTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreColorTests;
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(true));
    UOdysseyTextureLayerStackUserData* UserData = AddLayerStack(Texture.Get());
    UserData->SRGBChangePolicy = EOdysseyTextureSRGBChangePolicy::KeepColors;
    UOdysseyTextureLayerImageRaster* Layer = CastChecked<UOdysseyTextureLayerImageRaster>(UserData->LayerStack->GetCurrentLayer());
    UOdysseyTiledImage* Image = const_cast<UOdysseyTiledImage*>(Layer->GetTiledImage());
    if (!TestNotNull(TEXT("The layer holds a tiled image"), Image))
    {
        return false;
    }

    // Gray pixels far outside the canvas.
    const FIntPoint OffCanvas(130, 140);
    ULIS::FBlock Gray(16, 16, ULIS::Format_RGBAF);
    for (int32 Index = 0; Index < 16 * 16; ++Index)
    {
        float* Pixel = reinterpret_cast<float*>(Gray.Bits()) + Index * 4;
        Pixel[0] = Pixel[1] = Pixel[2] = 0.5f;
        Pixel[3] = 1.0f;
    }
    Odyssey::TiledImage::CopyFromBlock(*Image, Gray, FIntRect(0, 0, 16, 16), OffCanvas);

    SetSRGB(Texture.Get(), false);
    TestEqual(TEXT("The layer was converted"), Image->GetFormat(), EOdysseyTiledImageFormat::RGBA8);
    TestTrue(TEXT("Tiles outside the canvas are kept"), Image->GetTileBounds().Contains(OffCanvas));
    const FIntPoint BlockSize(16, 16);
    TSharedPtr<ULIS::FBlock> Read = Odyssey::TiledImage::CopyToBlock(*Image, FIntRect(OffCanvas, OffCanvas + BlockSize), ULIS::Format_RGBAF);
    if (TestTrue(TEXT("Read the pixels outside the canvas"), Read.IsValid()))
    {
        TArray<FLinearColor> Pixels;
        Pixels.Reserve(BlockSize.X * BlockSize.Y);
        int32 NotOpaqueCount = 0;
        for (int32 PixelY = 0; PixelY < BlockSize.Y; ++PixelY)
        {
            for (int32 PixelX = 0; PixelX < BlockSize.X; ++PixelX)
            {
                const uint8* const Bits = Read->PixelBits(static_cast<uint16>(PixelX), static_cast<uint16>(PixelY));
                const float* const Pixel = reinterpret_cast<const float*>(Bits);
                Pixels.Emplace(Pixel[0], Pixel[1], Pixel[2], Pixel[3]);
                if (Pixel[3] != 1.0f)
                {
                    ++NotOpaqueCount;
                }
            }
        }
        // The whole gray block is kept: its linear 0.5 is stored in a byte (128 / 255 = 0.502), within one byte step of 0.5.
        CheckUniform(*this, TEXT("Pixels outside the canvas keep their colors"), Pixels, FLinearColor(0.5f, 0.5f, 0.5f, 1.0f), 1.0f / 255.0f, BlockSize);
        // An opaque byte reads back as exactly 1.
        TestEqual(TEXT("Pixels outside the canvas that lost their alpha"), NotOpaqueCount, 0);
    }
    CompareBytes(*this, TEXT("Colors kept in the canvas"),
        [](int32 X, int32 Y) { return FLinearColor::FromSRGBColor(PatternColor(X, Y)).ToFColor(false); },
        ReadTextureBytes(Texture.Get(), UserData->LayerStack), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureColorRenderSideEffectTest, "Odyssey.Texture.Color.RenderDoesNotConvert", Odyssey::TextureCoreColorTests::Flags)

/**
 * Rendering a raster layer has no side effect: a change of the sRGB setting not yet applied leaves the tiled image as it is
 * until the layer applies it, at an explicit point such as ColorSettingsChanged().
 */
bool FOdysseyTextureColorRenderSideEffectTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreColorTests;
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(true));
    UOdysseyTextureLayerStackUserData* UserData = AddLayerStack(Texture.Get());
    UOdysseyTextureLayerImageRaster* Layer = CastChecked<UOdysseyTextureLayerImageRaster>(UserData->LayerStack->GetCurrentLayer());
    TestEqual(TEXT("An 8-bit sRGB layer holds decoded colors"), Layer->GetTiledImage()->GetFormat(), EOdysseyTiledImageFormat::RGBA16F);

    // Change the setting without notifying the layer stack.
    Texture->SRGB = false;
    IOdysseyTextureRenderingAbility::FRenderFunction RenderFunction;
    TestTrue(TEXT("The layer renders its tiles"), Layer->BuildRenderFunction(FOdysseyRenderContext(), RenderFunction));
    TestEqual(TEXT("Rendering does not convert the tiles"), Layer->GetTiledImage()->GetFormat(), EOdysseyTiledImageFormat::RGBA16F);

    Layer->ColorSettingsChanged();
    TestEqual(TEXT("Applying the setting converts the tiles"), Layer->GetTiledImage()->GetFormat(), EOdysseyTiledImageFormat::RGBA8);
    return true;
}

#endif
