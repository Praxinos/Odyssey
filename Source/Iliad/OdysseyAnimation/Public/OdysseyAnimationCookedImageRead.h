// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "IO/IoBuffer.h"
#include "Memory/MemoryView.h"
#include "Serialization/BulkData.h"

/**
 * Reads the block of one cooked image of an animation.
 *
 * The read runs in the background when the blocks are on disk, and is over at once when they are in memory.
 * A read is created and destroyed on the game thread.
 */
class ODYSSEYANIMATION_API FOdysseyAnimationCookedImageRead
{
public:
    /** Cancels the read when it is still running, and waits for it to stop. */
    ~FOdysseyAnimationCookedImageRead();

    /** Creates a read of nothing, which never loads a block. */
    FOdysseyAnimationCookedImageRead() = default;

    /**
     * @brief Starts reading a range of the blocks of an animation
     *
     * Must be called on the game thread.
     *
     * @param Blocks The blocks of every image; they outlive the read
     * @param Offset The first byte of the block, from the start of Blocks
     * @param ByteSize The size of the block, in bytes
     * @param Priority The priority of the read when it goes to the disk
     */
    explicit FOdysseyAnimationCookedImageRead(const FByteBulkData& Blocks, int64 Offset, int64 ByteSize, EAsyncIOPriorityAndFlags Priority);

    /** Takes over the read of Other, which is only fit to be destroyed afterwards. */
    FOdysseyAnimationCookedImageRead(FOdysseyAnimationCookedImageRead&& Other) = default;

    /** A read is the only owner of the buffer its request writes to. */
    FOdysseyAnimationCookedImageRead(const FOdysseyAnimationCookedImageRead&) = delete;

    /** Deleted for the reason given on the copy constructor. */
    FOdysseyAnimationCookedImageRead& operator=(const FOdysseyAnimationCookedImageRead&) = delete;

    /** A running read cannot be replaced: destroy it, then build the new one. */
    FOdysseyAnimationCookedImageRead& operator=(FOdysseyAnimationCookedImageRead&&) = delete;

    /** Returns whether the block was read: false while the read runs, and after it failed or was cancelled. */
    bool IsLoaded() const;

    /** Returns whether the read is still running. */
    bool IsPending() const;

    /** Blocks until the read is over. */
    void Wait();

    /** Changes the priority of a read that is still running; does nothing otherwise. */
    void Prioritize(EAsyncIOPriorityAndFlags Priority);

    /** Returns the block, or an empty view when IsLoaded() is false. */
    FMemoryView GetBlock() const;

    /** Returns the block as a buffer that keeps its bytes alive after the read, or an empty one when IsLoaded() is false. */
    FIoBuffer ShareBlock() const;

private:
    /** The bytes of the block; the request writes to them until it is over. */
    FIoBuffer Block;

    /** The request filling Block from the disk; none when the blocks were in memory. */
    FBulkDataBatchRequest Request;

    /** Whether Block was copied from blocks that were in memory. */
    bool bIsCopied = false;
};
