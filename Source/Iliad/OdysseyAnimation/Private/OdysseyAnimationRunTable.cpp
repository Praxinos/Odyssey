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
