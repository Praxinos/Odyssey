// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationRunTable.h"

#include "Algo/BinarySearch.h"

FOdysseyAnimationRunTable::FOdysseyAnimationRunTable(const int32 InFirstFrame, TArray<FOdysseyAnimationRun> InRuns)
    : FirstFrame(InFirstFrame)
    , Runs(MoveTemp(InRuns))
{
    RebuildRunEnds();
}

FInt32Range
FOdysseyAnimationRunTable::GetFrameRange() const
{
    int32 NumFrames = 0;
    if (!RunEnds.IsEmpty())
    {
        NumFrames = RunEnds.Last();
    }
    return FInt32Range::Inclusive(FirstFrame, FirstFrame + NumFrames - 1);
}

int32
FOdysseyAnimationRunTable::FindRun(const int32 Frame) const
{
    const int32 FrameOffset = Frame - FirstFrame;
    if (FrameOffset < 0)
    {
        return INDEX_NONE;
    }

    // The first run ending after the frame holds it.
    const int32 RunIndex = Algo::UpperBound(RunEnds, FrameOffset);
    if (!RunEnds.IsValidIndex(RunIndex))
    {
        return INDEX_NONE;
    }
    return RunIndex;
}

TArray<int32>
FOdysseyAnimationRunTable::FindUpcomingImages(const int32 Frame, const EOdysseyAnimationReadDirection Direction, const FInt32Range ReadRange, const int32 MaxNumImages) const
{
    TArray<int32> ImageIndices;
    int32 RunIndex = FindRun(Frame);
    if (RunIndex == INDEX_NONE || MaxNumImages <= 0)
    {
        return ImageIndices;
    }

    const FInt32Range FrameRange = GetFrameRange();
    const int32 FirstFrameOfTable = FrameRange.GetLowerBoundValue();
    const int32 LastFrameOfTable = FrameRange.GetUpperBoundValue();
    const int32 FirstFrameOfRange = ReadRange.GetLowerBoundValue();
    const int32 LastFrameOfRange = ReadRange.GetUpperBoundValue();
    const int32 FirstReadFrame = FMath::Max(FirstFrameOfRange, FirstFrameOfTable);
    const int32 LastReadFrame = FMath::Min(LastFrameOfRange, LastFrameOfTable);
    int32 FirstRunIndex = FindRun(FirstReadFrame);
    int32 LastRunIndex = FindRun(LastReadFrame);
    if (FirstRunIndex == INDEX_NONE || LastRunIndex == INDEX_NONE || FirstRunIndex > LastRunIndex)
    {
        // The reader plays no frame of the table: it stays on the run of its frame.
        FirstRunIndex = RunIndex;
        LastRunIndex = RunIndex;
    }

    ImageIndices.Reserve(MaxNumImages);
    // As many visits as the table has runs at most: a range with fewer images than asked ends the search.
    const int32 NumRuns = Runs.Num();
    for (int32 NumVisitedRuns = 0; NumVisitedRuns < NumRuns; NumVisitedRuns++)
    {
        const int32 ImageIndex = Runs[RunIndex].ImageIndex;
        if (ImageIndex != INDEX_NONE)
        {
            ImageIndices.AddUnique(ImageIndex);
        }

        if (ImageIndices.Num() == MaxNumImages)
        {
            break;
        }

        RunIndex = FindNextRun(RunIndex, Direction, FirstRunIndex, LastRunIndex);
    }
    return ImageIndices;
}

TConstArrayView<FOdysseyAnimationRun>
FOdysseyAnimationRunTable::GetRuns() const
{
    return Runs;
}

void
FOdysseyAnimationRunTable::PostSerialize(const FArchive& Ar)
{
    if (Ar.IsLoading())
    {
        RebuildRunEnds();
    }
}

int32
FOdysseyAnimationRunTable::FindNextRun(const int32 RunIndex, const EOdysseyAnimationReadDirection Direction, const int32 FirstRunIndex, const int32 LastRunIndex) const
{
    // A run outside the range, shown by a reader that left its range, leads back into it.
    if (Direction == EOdysseyAnimationReadDirection::Forward)
    {
        if (RunIndex < FirstRunIndex || RunIndex >= LastRunIndex)
        {
            return FirstRunIndex;
        }
        return RunIndex + 1;
    }

    if (RunIndex > LastRunIndex || RunIndex <= FirstRunIndex)
    {
        return LastRunIndex;
    }
    return RunIndex - 1;
}

void
FOdysseyAnimationRunTable::RebuildRunEnds()
{
    RunEnds.Reset(Runs.Num());
    int32 NumFrames = 0;
    for (const FOdysseyAnimationRun& Run : Runs)
    {
        NumFrames += FMath::Max(0, Run.Exposure);
        RunEnds.Add(NumFrames);
    }
}
