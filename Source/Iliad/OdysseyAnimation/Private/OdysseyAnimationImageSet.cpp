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
void
FOdysseyAnimationImageSet::InitializeReferencesFromRuns(const IOdysseyRenderingAbility& Source, const FOdysseyAnimationRunTable& Runs)
{
    // Runs saved for other frames than those of the source were not saved with this content.
    const FInt32Range SourceRange = Source.GetFrameRange();
    const FInt32Range SavedRange = Runs.GetFrameRange();
    const int32 FirstFrame = SavedRange.GetLowerBoundValue();
    const int32 LastFrame = SavedRange.GetUpperBoundValue();
    const int32 SourceFirstFrame = SourceRange.GetLowerBoundValue();
    const int32 SourceLastFrame = SourceRange.GetUpperBoundValue();
    if (SourceFirstFrame != FirstFrame || SourceLastFrame != LastFrame)
    {
        return;
    }

    // One reference per run, not per image: runs of different contents share an image when they render the same pixels.
    int32 RunFirstFrame = FirstFrame;
    const TConstArrayView<FOdysseyAnimationRun> SavedRuns = Runs.GetRuns();
    for (const FOdysseyAnimationRun& Run : SavedRuns)
    {
        const int32 ReferencedFirstFrame = RunFirstFrame;
        RunFirstFrame += Run.Exposure;
        if (Run.Exposure <= 0 || !Images.IsValidIndex(Run.ImageIndex))
        {
            continue;
        }

        FOdysseyAnimationImage& Image = Images[Run.ImageIndex];
        if (Image.GetState() != EOdysseyAnimationImageState::UpToDate)
        {
            continue;
        }

        const TOptional<TArray<FOdysseyRenderingCompositionEntry>> Composition = FindSharedComposition(Source, ReferencedFirstFrame, Run.Exposure);
        if (Composition.IsSet())
        {
            Image.AddReference(*Composition);
        }
    }
}

FOdysseyAnimationRunChanges
FOdysseyAnimationImageSet::FindChangedRuns(const IOdysseyRenderingAbility& Source, const FOdysseyAnimationRunTable& PreviousRuns) const
{
    const FIntRect RenderRect = Source.GetDefaultRenderRect();
    const FInt32Range Range = Source.GetFrameRange();
    const int32 FirstFrame = Range.GetLowerBoundValue();
    const int32 LastFrame = Range.GetUpperBoundValue();
    const TConstArrayView<FOdysseyAnimationRun> PreviousRunsView = PreviousRuns.GetRuns();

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
        const int32 PreviousRunIndex = PreviousRuns.FindRun(Frame);
        if (PreviousRunIndex != INDEX_NONE)
        {
            Run.PreviousImageIndex = PreviousRunsView[PreviousRunIndex].ImageIndex;
        }

        Run.Status = FindRunStatus(Run.ReusedImageIndex, Run.PreviousImageIndex, Changes.ImageSize);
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
    DropReferences();

    TArray<FOdysseyAnimationRun> Runs;
    Runs.Reserve(Changes.Runs.Num());
    TArray<int32> UnrenderedImageIndexes;
    UnrenderedImageIndexes.Reserve(Images.Num());
    for (int32 RunIndex = 0; RunIndex < Changes.Runs.Num(); RunIndex++)
    {
        const FOdysseyAnimationRunChanges::FRun& Run = Changes.Runs[RunIndex];
        int32 ImageIndex = SetRunImage(Owner, Run, Changes.ImageSize, RenderedPixels[RunIndex]);
        if (ImageIndex == INDEX_NONE && Images.IsValidIndex(Run.PreviousImageIndex))
        {
            // Old pixels are kept rather than dropped: they are what the frames last showed.
            ImageIndex = Run.PreviousImageIndex;
            UnrenderedImageIndexes.AddUnique(ImageIndex);
        }

        Runs.Emplace(ImageIndex, Run.Exposure);
    }

    // After every run took its image: the state is the one of the image, whichever run reused it meanwhile.
    for (const int32 UnrenderedImageIndex : UnrenderedImageIndexes)
    {
        Images[UnrenderedImageIndex].MarkStale();
    }

    KeepImagesOf(Runs);

    // Every up to date image was rendered by this update, has the pixels this update rendered, or was reused by it.
    RendererVersion = FOdysseyFrameRendererVersion::GetCurrent();
    return FOdysseyAnimationRunTable(Changes.FirstFrame, MoveTemp(Runs));
}

void
FOdysseyAnimationImageSet::MarkImagesStale()
{
    for (FOdysseyAnimationImage& Image : Images)
    {
        Image.MarkStale();
    }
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

    // Another renderer may draw the same content differently.
    if (Ar.IsLoading() && RendererVersion != FOdysseyFrameRendererVersion::GetCurrent())
    {
        for (FOdysseyAnimationImage& Image : Images)
        {
            Image.MarkStale();
        }
    }
}

#if WITH_EDITOR
void
FOdysseyAnimationImageSet::DropReferences()
{
    for (FOdysseyAnimationImage& Image : Images)
    {
        Image.DropReferences();
    }
}

TOptional<TArray<FOdysseyRenderingCompositionEntry>>
FOdysseyAnimationImageSet::FindSharedComposition(const IOdysseyRenderingAbility& Source, const int32 FirstFrame, const int32 Exposure)
{
    TArray<FOdysseyRenderingCompositionEntry> Composition = Source.GetRenderingComposition(EOdysseyRenderingType::Render, FirstFrame);
    for (int32 Frame = FirstFrame + 1; Frame < FirstFrame + Exposure; Frame++)
    {
        const TArray<FOdysseyRenderingCompositionEntry> FrameComposition = Source.GetRenderingComposition(EOdysseyRenderingType::Render, Frame);
        if (FrameComposition != Composition)
        {
            return {};
        }
    }
    return Composition;
}

int32
FOdysseyAnimationImageSet::FindImageRenderedFrom(const TConstArrayView<FOdysseyRenderingCompositionEntry> Composition, const FIntPoint Size) const
{
    return Images.IndexOfByPredicate([Composition, Size](const FOdysseyAnimationImage& Image) -> bool
    {
        const FIntPoint ImageSize = Image.GetSize();
        return ImageSize == Size && Image.IsRenderedFrom(Composition);
    });
}

EOdysseyAnimationRunImageStatus
FOdysseyAnimationImageSet::FindRunStatus(const int32 ReusedImageIndex, const int32 PreviousImageIndex, const FIntPoint Size) const
{
    if (ReusedImageIndex != INDEX_NONE)
    {
        return EOdysseyAnimationRunImageStatus::Matched;
    }

    if (!Images.IsValidIndex(PreviousImageIndex))
    {
        return EOdysseyAnimationRunImageStatus::NoImage;
    }

    const FOdysseyAnimationImage& PreviousImage = Images[PreviousImageIndex];
    if (PreviousImage.GetState() != EOdysseyAnimationImageState::UpToDate)
    {
        return EOdysseyAnimationRunImageStatus::Stale;
    }

    const FIntPoint PreviousSize = PreviousImage.GetSize();
    if (PreviousSize != Size || PreviousImage.HasReference())
    {
        return EOdysseyAnimationRunImageStatus::ReferenceDiffers;
    }
    return EOdysseyAnimationRunImageStatus::NoReference;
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

    FOdysseyAnimationImage RenderedImage = FOdysseyAnimationImage::Create(Owner, Size, RenderedPixels, EOdysseyAnimationImageState::UpToDate);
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
