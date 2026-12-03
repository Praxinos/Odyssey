// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyAnimationFrameBaker.h"

#if WITH_EDITOR
#include "Algo/Compare.h"
#include "Engine/TextureRenderTarget2D.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimationLog.h"
#include "OdysseyAnimationRenderContext.h"
#include "OdysseyRenderingType.h"
#include "OdysseyTextureRenderingAbility.h"

namespace UE::OdysseyAnimation::Private
{
/** What every run of one bake is rendered with. */
struct FBakeContext
{
    /** The source whose frames are baked. */
    const IOdysseyTextureRenderingAbility& Source;

    /** The target every image is rendered into. */
    TNotNull<UTextureRenderTarget2D*> RenderTarget;

    /** The object that serializes the baked frames. */
    TNotNull<UObject*> Owner;

    /** The size of every image, in pixels. */
    FIntPoint Size;

    /** The frames of an earlier bake whose images can be reused. */
    TConstArrayView<FOdysseyAnimationBakedFrame> PreviousFrames;
};

/** Consecutive frames sharing one rendering composition, and where their image comes from. */
struct FBakeRun
{
    /** The rendering composition of the frames. */
    TArray<FOdysseyRenderingCompositionEntry> Composition;

    /** The first animation frame of the run, rendered when no previous image is reused. */
    int32 FirstFrame = 0;

    /** The number of frames; 0 before the first frame. */
    int32 Exposure = 0;

    /** The frame of the previous bake showing the same image; null when the image is rendered. */
    const FOdysseyAnimationBakedFrame* ReusableFrame = nullptr;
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

/** Finds the previous frame showing the image of a composition: the one rendered from an equal composition, at the same size. */
[[nodiscard]] const FOdysseyAnimationBakedFrame*
FindReusableFrame(const FBakeContext& Context, const TConstArrayView<FOdysseyRenderingCompositionEntry> Composition)
{
    for (const FOdysseyAnimationBakedFrame& Frame : Context.PreviousFrames)
    {
        const FIntPoint FrameSize = Frame.GetSize();
        const TConstArrayView<FOdysseyRenderingCompositionEntry> FrameComposition = Frame.GetRenderingComposition();
        if (FrameSize == Context.Size && Algo::Compare(FrameComposition, Composition))
        {
            return &Frame;
        }
    }
    return nullptr;
}

/** Creates the baked frame of a run from the image it reuses, or else renders it; unset when its pixels could not be read back. */
[[nodiscard]] TOptional<FOdysseyAnimationBakedFrame>
CreateRunFrame(const FBakeContext& Context, const FBakeRun& Run)
{
    if (Run.ReusableFrame)
    {
        TOptional<FOdysseyAnimationBakedFrame> ReusedFrame = FOdysseyAnimationBakedFrame::CreateWithPixelsOf(Context.Owner, *Run.ReusableFrame, Run.Exposure, Run.Composition);
        if (ReusedFrame.IsSet())
        {
            return ReusedFrame;
        }
    }

    FSharedBuffer Pixels = RenderFramePixels(Context.Source, Context.RenderTarget, Run.FirstFrame);
    if (Pixels.IsNull())
    {
        return {};
    }
    return FOdysseyAnimationBakedFrame::Create(Context.Owner, Run.Exposure, Run.Composition, Context.Size, MoveTemp(Pixels));
}

/** Adds the baked frame of a run, unless its pixels could not be read back. */
void
AddRunFrame(TArray<FOdysseyAnimationBakedFrame>& OutBakedFrames, const FBakeContext& Context, const FBakeRun& Run)
{
    TOptional<FOdysseyAnimationBakedFrame> BakedFrame = CreateRunFrame(Context, Run);
    if (BakedFrame.IsSet())
    {
        OutBakedFrames.Add(MoveTemp(*BakedFrame));
    }
}

}

TArray<FOdysseyAnimationBakedFrame>
FOdysseyAnimationFrameBaker::Bake(const IOdysseyTextureRenderingAbility& Source, const TNotNull<UObject*> Owner, const TConstArrayView<FOdysseyAnimationBakedFrame> PreviousFrames)
{
    using namespace UE::OdysseyAnimation::Private;

    const FIntRect RenderRect = Source.GetDefaultRenderRect();
    const FIntPoint Size = RenderRect.Size();
    const TStrongObjectPtr<UTextureRenderTarget2D> RenderTarget = CreateBakeRenderTarget(Size);
    const FBakeContext Context{ Source, RenderTarget.Get(), Owner, Size, PreviousFrames };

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
            AddRunFrame(BakedFrames, Context, Run);
        }

        Run.ReusableFrame = FindReusableFrame(Context, Composition);
        Run.Composition = MoveTemp(Composition);
        Run.FirstFrame = Frame;
        Run.Exposure = 1;
    }

    if (Run.Exposure > 0)
    {
        AddRunFrame(BakedFrames, Context, Run);
    }

    return BakedFrames;
}
#endif
