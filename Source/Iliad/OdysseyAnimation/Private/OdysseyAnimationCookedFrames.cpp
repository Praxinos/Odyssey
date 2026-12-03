// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyAnimationCookedFrames.h"

#if WITH_EDITOR
#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "TextureCompiler.h"
#include "UObject/Package.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationBakedFrame.h"

namespace UE::OdysseyAnimation::Private
{
/**
 * Creates the texture of a cooked frame, with the settings UTextureRenderTarget::ConstructTexture gives a BGRA8 sRGB render target.
 * Returns null when the pixels of the baked frame cannot be loaded.
 */
[[nodiscard]] UTexture2D*
CreateCookedFrameTexture(const TNotNull<UObject*> Outer, const FOdysseyAnimationBakedFrame& BakedFrame, const int32 Index)
{
    const FSharedBuffer Pixels = BakedFrame.GetPixels();
    if (Pixels.IsNull())
    {
        return nullptr;
    }

    const FIntPoint Size = BakedFrame.GetSize();
    const FColor* Colors = static_cast<const FColor*>(Pixels.GetData());
    const FImageView Image(Colors, Size.X, Size.Y, EGammaSpace::sRGB);
    const FString TextureName = FString::Printf(TEXT("OdysseyAnimationCookedFrame%d"), Index);

    UTexture2D* Texture = NewObject<UTexture2D>(Outer, *TextureName, RF_Public);
    Texture->PreEditChange(nullptr);
    Texture->Source.Init(Image);
    Texture->CompressionSettings = TC_Default;
    Texture->SRGB = true;
    Texture->MipGenSettings = TMGS_NoMipmaps;
    Texture->DeferCompression = false;
    Texture->SetModernSettingsForNewOrChangedTexture();
    Texture->PostEditChange();
    Texture->SetDeterministicLightingGuid();
    return Texture;
}

/** Creates the cooked frames of baked frames. */
[[nodiscard]] TArray<FOdysseyAnimationFrame>
CreateCookedFrames(const TNotNull<UObject*> Outer, const TConstArrayView<FOdysseyAnimationBakedFrame> BakedFrames)
{
    TArray<FOdysseyAnimationFrame> Frames;
    Frames.Reserve(BakedFrames.Num());
    for (int32 Index = 0; Index < BakedFrames.Num(); Index++)
    {
        const FOdysseyAnimationBakedFrame& BakedFrame = BakedFrames[Index];
        const TConstArrayView<FOdysseyRenderingCompositionEntry> RenderingComposition = BakedFrame.GetRenderingComposition();

        FOdysseyAnimationFrame& Frame = Frames.AddDefaulted_GetRef();
        Frame.Texture = CreateCookedFrameTexture(Outer, BakedFrame, Index);
        Frame.Exposure = BakedFrame.GetExposure();
        Frame.RenderingComposition = UE::OdysseyRendering::GetRenderingIds(RenderingComposition);
    }
    return Frames;
}
}

void
FOdysseyAnimationCookedFrames::Acquire(const ITargetPlatform* Platform, const TNotNull<UObject*> Outer, const TConstArrayView<FOdysseyAnimationBakedFrame> BakedFrames, TArray<FOdysseyAnimationFrame>& InOutFrames)
{
    const bool bFirstPlatform = Platforms.IsEmpty();
    Platforms.Add(Platform);
    if (!bFirstPlatform)
    {
        return;
    }

    Discard(InOutFrames);
    InOutFrames = UE::OdysseyAnimation::Private::CreateCookedFrames(Outer, BakedFrames);
}

void
FOdysseyAnimationCookedFrames::Release(const ITargetPlatform* Platform, TArray<FOdysseyAnimationFrame>& InOutFrames)
{
    // The cooker releases every platform of a package, including those that never cached its cooked data.
    const int32 NumRemoved = Platforms.Remove(Platform);
    if (NumRemoved == 0)
    {
        return;
    }

    if (!Platforms.IsEmpty())
    {
        return;
    }

    Discard(InOutFrames);
}

void
FOdysseyAnimationCookedFrames::ReleaseAll(TArray<FOdysseyAnimationFrame>& InOutFrames)
{
    if (Platforms.IsEmpty())
    {
        return;
    }

    Platforms.Reset();
    Discard(InOutFrames);
}

void
FOdysseyAnimationCookedFrames::Neutralize(const TNotNull<UObject*> Texture)
{
    Texture->ClearFlags(RF_Public | RF_Standalone);
    Texture->SetFlags(RF_Transient);
}

void
FOdysseyAnimationCookedFrames::Discard(TArray<FOdysseyAnimationFrame>& InOutFrames)
{
    TArray<UTexture*> Textures;
    Textures.Reserve(InOutFrames.Num());
    for (const FOdysseyAnimationFrame& Frame : InOutFrames)
    {
        if (Frame.Texture)
        {
            Textures.Add(Frame.Texture);
        }
    }

    // A texture still building cannot leave its package: the build would complete on a renamed object.
    FTextureCompilingManager& CompilingManager = FTextureCompilingManager::Get();
    CompilingManager.FinishCompilation(Textures);

    UPackage* TransientPackage = GetTransientPackage();
    for (UTexture* Texture : Textures)
    {
        Neutralize(Texture);
        Texture->Rename(nullptr, TransientPackage, REN_DontCreateRedirectors | REN_NonTransactional | REN_DoNotDirty);
    }

    InOutFrames.Empty();
}
#endif
