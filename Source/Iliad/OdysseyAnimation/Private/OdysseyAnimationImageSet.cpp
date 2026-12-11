// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationImageSet.h"

#if WITH_EDITORONLY_DATA
#include "OdysseyAnimationLog.h"
#include "OdysseyFrameRendererVersion.h"
#include "OdysseyRenderingAbility.h"
#include "OdysseyRenderingType.h"

TConstArrayView<FOdysseyAnimationImage>
FOdysseyAnimationImageSet::GetImages() const
{
    return Images;
}

int32
FOdysseyAnimationImageSet::AddImage(FOdysseyAnimationImage&& Image)
{
    const int32 ImageIndex = Images.IndexOfByPredicate([&Image](const FOdysseyAnimationImage& Other) -> bool
    {
        return Other.HasSamePixelsAs(Image);
    });
    if (ImageIndex != INDEX_NONE)
    {
        return ImageIndex;
    }
    return Images.Add(MoveTemp(Image));
}

void
FOdysseyAnimationImageSet::Empty()
{
    Images.Empty();
    RendererVersion.Invalidate();
}

#if WITH_EDITOR
FOdysseyAnimationRunChanges
FOdysseyAnimationImageSet::FindChangedRuns(const IOdysseyRenderingAbility& Source) const
{
    const FIntRect RenderRect = Source.GetDefaultRenderRect();
    const FInt32Range Range = Source.GetFrameRange();
    const int32 FirstFrame = Range.GetLowerBoundValue();
    const int32 LastFrame = Range.GetUpperBoundValue();

    FOdysseyAnimationRunChanges Changes;
    Changes.FirstFrame = FirstFrame;
    Changes.ImageSize = RenderRect.Size();
    for (int32 Frame = FirstFrame; Frame <= LastFrame; Frame++)
    {
        TArray<FOdysseyRenderingCompositionEntry> Composition = Source.GetRenderingComposition(EOdysseyRenderingType::Render, Frame);
        FOdysseyAnimationRunChanges::FRun* LastRun = nullptr;
        if (!Changes.Runs.IsEmpty())
        {
            LastRun = &Changes.Runs.Last();
        }

        if (LastRun && LastRun->Composition == Composition)
        {
            LastRun->Exposure++;
            continue;
        }

        FOdysseyAnimationRunChanges::FRun& Run = Changes.Runs.AddDefaulted_GetRef();
        Run.ReusedImageIndex = FindImageRenderedFrom(Composition, Changes.ImageSize);
        Run.Composition = MoveTemp(Composition);
        Run.FirstFrame = Frame;
        Run.Exposure = 1;
    }
    return Changes;
}

FOdysseyAnimationRunTable
FOdysseyAnimationImageSet::UpdateRuns(const TNotNull<UObject*> Owner, const FOdysseyAnimationRunChanges& Changes, const TConstArrayView<FSharedBuffer> RenderedPixels)
{
    check(RenderedPixels.Num() == Changes.Runs.Num());

    // The references are those of the runs of this update: a composition no run has anymore is forgotten.
    for (FOdysseyAnimationImage& Image : Images)
    {
        Image.DropReferences();
    }

    TArray<FOdysseyAnimationRun> Runs;
    Runs.Reserve(Changes.Runs.Num());
    for (int32 RunIndex = 0; RunIndex < Changes.Runs.Num(); RunIndex++)
    {
        const FOdysseyAnimationRunChanges::FRun& Run = Changes.Runs[RunIndex];
        const int32 ImageIndex = SetRunImage(Owner, Run, Changes.ImageSize, RenderedPixels[RunIndex]);
        Runs.Emplace(ImageIndex, Run.Exposure);
    }

    KeepImagesOf(Runs);

    // Every kept image was rendered by this update, or has the pixels this update rendered.
    RendererVersion = FOdysseyFrameRendererVersion::GetCurrent();
    return FOdysseyAnimationRunTable(Changes.FirstFrame, MoveTemp(Runs));
}
#endif

void
FOdysseyAnimationImageSet::Serialize(FArchive& Ar, UObject* Owner)
{
    Ar << RendererVersion;

    int32 NumImages = Images.Num();
    Ar << NumImages;
    if (Ar.IsLoading())
    {
        Images.Reset();
        if (NumImages < 0)
        {
            UE_LOGF(LogOdysseyAnimation, Error, "The images of an animation cannot be loaded: their count is %d.", NumImages);
            Ar.SetError();
            return;
        }

        Images.SetNum(NumImages);
    }

    for (FOdysseyAnimationImage& Image : Images)
    {
        Image.Serialize(Ar, Owner);
    }
}

#if WITH_EDITOR
int32
FOdysseyAnimationImageSet::FindImageRenderedFrom(const TConstArrayView<FOdysseyRenderingCompositionEntry> Composition, const FIntPoint Size) const
{
    return Images.IndexOfByPredicate([Composition, Size](const FOdysseyAnimationImage& Image) -> bool
    {
        const FIntPoint ImageSize = Image.GetSize();
        return ImageSize == Size && Image.IsRenderedFrom(Composition);
    });
}

int32
FOdysseyAnimationImageSet::SetRunImage(const TNotNull<UObject*> Owner, const FOdysseyAnimationRunChanges::FRun& Run, const FIntPoint Size, const FSharedBuffer& RenderedPixels)
{
    if (Run.ReusedImageIndex != INDEX_NONE)
    {
        check(Images.IsValidIndex(Run.ReusedImageIndex));
        Images[Run.ReusedImageIndex].AddReference(Run.Composition);
        return Run.ReusedImageIndex;
    }

    if (RenderedPixels.IsNull())
    {
        return INDEX_NONE;
    }

    FOdysseyAnimationImage RenderedImage = FOdysseyAnimationImage::Create(Owner, Size, RenderedPixels, EOdysseyAnimationImageState::Current);
    int32 ImageIndex = Images.IndexOfByPredicate([&RenderedImage](const FOdysseyAnimationImage& Image) -> bool
    {
        return Image.HasSamePixelsAs(RenderedImage);
    });
    if (ImageIndex == INDEX_NONE)
    {
        ImageIndex = Images.Add(MoveTemp(RenderedImage));
    }

    Images[ImageIndex].AddReference(Run.Composition);
    return ImageIndex;
}

void
FOdysseyAnimationImageSet::KeepImagesOf(const TArrayView<FOdysseyAnimationRun> InOutRuns)
{
    TArray<int32> KeptIndexes;
    KeptIndexes.Init(INDEX_NONE, Images.Num());
    TArray<FOdysseyAnimationImage> KeptImages;
    KeptImages.Reserve(Images.Num());
    for (FOdysseyAnimationRun& Run : InOutRuns)
    {
        if (Run.ImageIndex == INDEX_NONE)
        {
            continue;
        }

        int32& KeptIndex = KeptIndexes[Run.ImageIndex];
        if (KeptIndex == INDEX_NONE)
        {
            KeptIndex = KeptImages.Add(MoveTemp(Images[Run.ImageIndex]));
        }

        Run.ImageIndex = KeptIndex;
    }

    Images = MoveTemp(KeptImages);
}
#endif
#endif
