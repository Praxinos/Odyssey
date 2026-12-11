// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#include "OdysseyAnimationRun.h"

#include "OdysseyAnimationRunTable.generated.h"

/** Maps each frame of an animation to the run of consecutive frames showing its image. */
USTRUCT()
struct ODYSSEYANIMATION_API FOdysseyAnimationRunTable
{
    GENERATED_BODY()

public:
    /** Creates a table of no frame. */
    FOdysseyAnimationRunTable() = default;

    /**
     * @brief Creates the table of an animation
     *
     * @param InFirstFrame The frame the first run starts at
     * @param InRuns The runs, in frame order
     */
    explicit FOdysseyAnimationRunTable(int32 InFirstFrame, TArray<FOdysseyAnimationRun> InRuns);

    /** Returns the frames of the runs, from the first frame to the last, both included; the last is before the first when there is no frame. */
    FInt32Range GetFrameRange() const;

    /** Returns the index of the run holding a frame, or INDEX_NONE when the frame is outside GetFrameRange(). */
    int32 FindRun(int32 Frame) const;

    /** Returns the runs, in frame order. */
    TConstArrayView<FOdysseyAnimationRun> GetRuns() const;

    /** Makes a loaded table ready for FindRun(). */
    void PostSerialize(const FArchive& Ar);

private:
    /** Computes RunEnds from Runs. */
    void RebuildRunEnds();

    /** The frame the first run starts at. */
    UPROPERTY()
    int32 FirstFrame = 0;

    /** Value of GetRuns(). */
    UPROPERTY()
    TArray<FOdysseyAnimationRun> Runs;

    /** For each run, the number of frames from FirstFrame to its last frame included; not saved. */
    TArray<int32> RunEnds;
};

/** Has the engine call FOdysseyAnimationRunTable::PostSerialize(). */
template<>
struct TStructOpsTypeTraits<FOdysseyAnimationRunTable> : public TStructOpsTypeTraitsBase2<FOdysseyAnimationRunTable>
{
    enum
    {
        WithPostSerialize = true,
    };
};
