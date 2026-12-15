// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#include "OdysseyAnimationRun.h"

#include "OdysseyAnimationRunTable.generated.h"

/** Names the way a reader goes through the frames of an animation. */
enum class EOdysseyAnimationReadDirection : uint8
{
    /** Towards the last frame. */
    Forward,

    /** Towards the first frame. */
    Backward
};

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

    /**
     * @brief Finds the images a reader showing a frame shows next
     *
     * The reader goes from run to run in its direction and, past the last run of its range, starts again from the
     * other end of the range.
     *
     * @param Frame The frame the reader shows
     * @param Direction The way the reader goes through the frames
     * @param ReadRange The frames the reader plays, between two closed bounds; the frames outside GetFrameRange() are ignored
     * @param MaxNumImages The greatest number of images to return
     * @return The indices of the distinct images, the image of Frame first; empty when Frame is outside GetFrameRange().
     *         The runs that have no image give none
     */
    [[nodiscard]] TArray<int32> FindUpcomingImages(int32 Frame, EOdysseyAnimationReadDirection Direction, FInt32Range ReadRange, int32 MaxNumImages) const;

    /** Returns the runs, in frame order. */
    TConstArrayView<FOdysseyAnimationRun> GetRuns() const;

    /** Makes a loaded table ready for FindRun(). */
    void PostSerialize(const FArchive& Ar);

private:
    /** Computes RunEnds from Runs. */
    void RebuildRunEnds();

    /** Returns the run a reader shows after the run at RunIndex, in a range of runs it starts again from the other end of. */
    int32 FindNextRun(int32 RunIndex, EOdysseyAnimationReadDirection Direction, int32 FirstRunIndex, int32 LastRunIndex) const;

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
