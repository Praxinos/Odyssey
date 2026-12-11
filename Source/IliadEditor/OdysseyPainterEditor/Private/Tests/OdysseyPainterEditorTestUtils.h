// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Texture2D.h"
#include "TextureCompiler.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyTextureLayerImageRaster.h"
#include "OdysseyTextureLayerStack.h"
#include "OdysseyTextureLayerStackUserData.h"

/** Fixtures shared by the automation tests of the OdysseyPainterEditor module. */
namespace Odyssey::PainterEditorTests
{
/** How the 8-bit pixels of a test texture are stored. */
enum class EEncoding : uint8
{
    Linear,
    SRGB,
};

/** A new transient BGRA8 texture with a default layer stack updated manually, and the current raster layer of the stack. */
struct FTestTexture
{
    /** Keeps the texture alive for the test. */
    TStrongObjectPtr<UTexture2D> Texture;
    /** The layer stack data of the texture. */
    UOdysseyTextureLayerStackUserData* UserData = nullptr;
    /** The current layer of the layer stack. */
    UOdysseyTextureLayerImageRaster* Layer = nullptr;
};

/**
 * Creates a transient BGRA8 texture holding pixels, without mips, with a default layer stack updated manually.
 * @param Pixels The pixels of the texture, row by row: Size.X * Size.Y of them.
 * @param Compression The compression of the texture; the default of the texture when unset.
 */
[[nodiscard]] inline FTestTexture MakeTestTexture(FIntPoint Size, TConstArrayView<FColor> Pixels, EEncoding Encoding, TOptional<TextureCompressionSettings> Compression)
{
    check(Pixels.Num() == Size.X * Size.Y);
    FTestTexture Test;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const Texture = NewObject<UTexture2D>(TransientPackage, NAME_None, RF_Public | RF_Transactional);
    Test.Texture.Reset(Texture);
    const uint8* const PixelBytes = reinterpret_cast<const uint8*>(Pixels.GetData());
    Texture->Source.Init(Size.X, Size.Y, 1, 1, TSF_BGRA8, PixelBytes);
    Texture->SRGB = Encoding == EEncoding::SRGB;
    Texture->MipGenSettings = TMGS_NoMipmaps;
    if (Compression.IsSet())
    {
        Texture->CompressionSettings = Compression.GetValue();
    }
    Texture->UpdateResource();
    FTextureCompilingManager& TextureCompiler = FTextureCompilingManager::Get();
    TextureCompiler.FinishCompilation({ Texture });

    UOdysseyTextureLayerStackUserData* const UserData = NewObject<UOdysseyTextureLayerStackUserData>(Texture);
    Texture->AddAssetUserData(UserData);
    UserData->InitWithDefaultLayerStack();
    UserData->LayerStack->SetTextureUpdateMode(EOdysseyTextureLayerStackTextureUpdateMode::Manually);
    Test.UserData = UserData;
    UOdysseyLayer* const CurrentLayer = UserData->LayerStack->GetCurrentLayer();
    Test.Layer = CastChecked<UOdysseyTextureLayerImageRaster>(CurrentLayer);
    return Test;
}

/** Creates a transient BGRA8 texture filled with a color, as MakeTestTexture() does. */
[[nodiscard]] inline FTestTexture MakeFilledTestTexture(FIntPoint Size, FColor Color, EEncoding Encoding, TOptional<TextureCompressionSettings> Compression)
{
    TArray<FColor> Pixels;
    Pixels.Init(Color, Size.X * Size.Y);
    return MakeTestTexture(Size, Pixels, Encoding, Compression);
}
}

#endif
