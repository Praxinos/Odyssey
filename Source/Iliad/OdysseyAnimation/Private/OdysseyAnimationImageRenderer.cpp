// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationImageRenderer.h"

#if WITH_EDITOR
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/NotNull.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimationLog.h"
#include "OdysseyAnimationRenderContext.h"
#include "OdysseyRenderingType.h"
#include "OdysseyTextureRenderingAbility.h"

namespace UE::OdysseyAnimation::Private
{
/** Creates the BGRA8 sRGB render target every image is rendered into. */
[[nodiscard]] TStrongObjectPtr<UTextureRenderTarget2D>
CreateImageRenderTarget(const FIntPoint Size)
{
    UTextureRenderTarget2D* NewRenderTarget = NewObject<UTextureRenderTarget2D>();
    TStrongObjectPtr<UTextureRenderTarget2D> RenderTarget(NewRenderTarget);
    RenderTarget->RenderTargetFormat = RTF_RGBA8_SRGB;
    RenderTarget->bForceLinearGamma = false;
    RenderTarget->InitAutoFormat(Size.X, Size.Y);
    RenderTarget->UpdateResourceImmediate();
    return RenderTarget;
}

/** Renders one frame of a source and reads back its BGRA8 sRGB encoded pixels; null, with an error logged, when they cannot be read. */
FSharedBuffer
RenderFramePixels(const TNotNull<const UObject*> Owner, const IOdysseyTextureRenderingAbility& Source, const TNotNull<UTextureRenderTarget2D*> RenderTarget, const int32 Frame)
{
    FOdysseyRenderContext RenderContext = FOdysseyAnimationRenderContext::MakeForFrame(FFrameNumber(Frame));
    Source.Render_GameThread(RenderTarget, EOdysseyRenderingType::Render, &RenderContext);

    FTextureRenderTargetResource* Resource = RenderTarget->GameThread_GetRenderTargetResource();
    if (!Resource)
    {
        UE_LOGF(LogOdysseyAnimation, Error, "%ls: cannot render the image of frame %d: the render target has no resource.", *Owner->GetPathName(), Frame);
        return {};
    }

    TArray<FColor> Colors;
    const bool bRead = Resource->ReadPixels(Colors);
    if (!bRead)
    {
        UE_LOGF(LogOdysseyAnimation, Error, "%ls: cannot render the image of frame %d: its pixels cannot be read back.", *Owner->GetPathName(), Frame);
        return {};
    }

    const FColor* ColorData = Colors.GetData();
    const int64 NumBytes = Colors.NumBytes();
    return FSharedBuffer::Clone(ColorData, NumBytes);
}
}

TArray<FSharedBuffer>
FOdysseyAnimationImageRenderer::Update(const TNotNull<const UObject*> Owner, const IOdysseyTextureRenderingAbility& Source, const FOdysseyAnimationRunChanges& Changes)
{
    using namespace UE::OdysseyAnimation::Private;

    TArray<FSharedBuffer> RenderedPixels;
    RenderedPixels.SetNum(Changes.Runs.Num());

    // Created for the first image to render: a save that changes no image creates none.
    TStrongObjectPtr<UTextureRenderTarget2D> RenderTarget;
    for (int32 RunIndex = 0; RunIndex < Changes.Runs.Num(); RunIndex++)
    {
        const FOdysseyAnimationRunChanges::FRun& Run = Changes.Runs[RunIndex];
        if (Run.ReusedImageIndex != INDEX_NONE)
        {
            continue;
        }

        if (!RenderTarget.IsValid())
        {
            RenderTarget = CreateImageRenderTarget(Changes.ImageSize);
        }

        UTextureRenderTarget2D* const Target = RenderTarget.Get();
        RenderedPixels[RunIndex] = RenderFramePixels(Owner, Source, Target, Run.FirstFrame);
    }
    return RenderedPixels;
}
#endif
