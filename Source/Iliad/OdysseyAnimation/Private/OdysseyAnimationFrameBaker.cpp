// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyAnimationFrameBaker.h"

#if WITH_EDITOR
#include "Engine/TextureRenderTarget2D.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimationLog.h"
#include "OdysseyAnimationRenderContext.h"
#include "OdysseyRenderingType.h"
#include "OdysseyTextureRenderingAbility.h"

namespace UE::OdysseyAnimation::Private
{
/** Consecutive frames sharing one rendering composition, and the image they show. */
struct FBakeRun
{
    /** The rendering composition of the frames. */
    TArray<FOdysseyRenderingCompositionEntry> Composition;

    /** The BGRA8 sRGB encoded pixels of the image; null when they could not be read back. */
    FSharedBuffer Pixels;

    /** The number of frames; 0 before the first frame. */
    int32 Exposure = 0;
};

/** Creates the BGRA8 sRGB render target every image is rendered into. */
[[nodiscard]] TStrongObjectPtr<UTextureRenderTarget2D>
CreateBakeRenderTarget(const FIntPoint Size)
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
RenderFramePixels(const IOdysseyTextureRenderingAbility& Source, const TNotNull<UTextureRenderTarget2D*> RenderTarget, const int32 Frame)
{
    FOdysseyRenderContext RenderContext = FOdysseyAnimationRenderContext::MakeForFrame(FFrameNumber(Frame));
    Source.Render_GameThread(RenderTarget, EOdysseyRenderingType::Render, &RenderContext);

    FTextureRenderTargetResource* Resource = RenderTarget->GameThread_GetRenderTargetResource();
    if (!Resource)
    {
        UE_LOGF(LogOdysseyAnimation, Error, "Cannot bake frame %d: the render target has no resource.", Frame);
        return {};
    }

    TArray<FColor> Colors;
    const bool bRead = Resource->ReadPixels(Colors);
    if (!bRead)
    {
        UE_LOGF(LogOdysseyAnimation, Error, "Cannot bake frame %d: its pixels cannot be read back.", Frame);
        return {};
    }

    const FColor* ColorData = Colors.GetData();
    const int64 NumBytes = Colors.NumBytes();
    return FSharedBuffer::Clone(ColorData, NumBytes);
}

/** Adds the baked frame of a run, unless its pixels could not be read back. */
void
AddBakedFrame(TArray<FOdysseyAnimationBakedFrame>& BakedFrames, const TNotNull<UObject*> Owner, FBakeRun& Run, const FIntPoint Size)
{
    if (Run.Pixels.IsNull())
    {
        return;
    }

    FOdysseyAnimationBakedFrame BakedFrame = FOdysseyAnimationBakedFrame::Create(Owner, Run.Exposure, Run.Composition, Size, MoveTemp(Run.Pixels));
    BakedFrames.Add(MoveTemp(BakedFrame));
}
}

TArray<FOdysseyAnimationBakedFrame>
FOdysseyAnimationFrameBaker::Bake(const IOdysseyTextureRenderingAbility& Source, const TNotNull<UObject*> Owner)
{
    using namespace UE::OdysseyAnimation::Private;

    const FIntRect RenderRect = Source.GetDefaultRenderRect();
    const FIntPoint Size = RenderRect.Size();
    const TStrongObjectPtr<UTextureRenderTarget2D> RenderTarget = CreateBakeRenderTarget(Size);

    const FInt32Range Range = Source.GetFrameRange();
    TArray<FOdysseyAnimationBakedFrame> BakedFrames;
    BakedFrames.Reserve(FMath::Max(0, Range.GetUpperBoundValue() - Range.GetLowerBoundValue() + 1));

    FBakeRun Run;
    for (int32 Frame = Range.GetLowerBoundValue(); Frame <= Range.GetUpperBoundValue(); Frame++)
    {
        TArray<FOdysseyRenderingCompositionEntry> Composition = Source.GetRenderingComposition(EOdysseyRenderingType::Render, Frame);
        if (Run.Exposure > 0 && Composition == Run.Composition)
        {
            Run.Exposure++;
            continue;
        }

        if (Run.Exposure > 0)
        {
            AddBakedFrame(BakedFrames, Owner, Run, Size);
        }

        Run.Composition = MoveTemp(Composition);
        Run.Pixels = RenderFramePixels(Source, RenderTarget.Get(), Frame);
        Run.Exposure = 1;
    }

    if (Run.Exposure > 0)
    {
        AddBakedFrame(BakedFrames, Owner, Run, Size);
    }

    return BakedFrames;
}
#endif
