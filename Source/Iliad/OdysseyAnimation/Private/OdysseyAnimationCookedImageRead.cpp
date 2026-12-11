// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationCookedImageRead.h"

FOdysseyAnimationCookedImageRead::~FOdysseyAnimationCookedImageRead()
{
    if (Request.IsPending())
    {
        // A cancelled request still writes to Block until it is over.
        Request.Cancel();
        Request.Wait();
    }
}

FOdysseyAnimationCookedImageRead::FOdysseyAnimationCookedImageRead(const FByteBulkData& Blocks, const int64 Offset, const int64 ByteSize, const EAsyncIOPriorityAndFlags Priority)
{
    // Blocks in memory are locked to be copied, and a bulk data has one lock.
    check(IsInGameThread());

    const int64 NumBlockBytes = Blocks.GetBulkDataSize();
    check(Offset >= 0);
    check(ByteSize > 0);
    check(Offset + ByteSize <= NumBlockBytes);

    const uint64 ReadSize = static_cast<uint64>(ByteSize);
    Block = FIoBuffer(ReadSize);

    // A request reads from the file of the package only: blocks built or already loaded in memory are copied.
    if (Blocks.IsBulkDataLoaded())
    {
        uint8* const BlockBytes = Block.GetData();
        const uint8* const Bytes = static_cast<const uint8*>(Blocks.LockReadOnly());
        FMemory::Memcpy(BlockBytes, Bytes + Offset, ReadSize);
        Blocks.Unlock();
        bIsCopied = true;
        return;
    }

    // One batch per read: each read is cancelled and waited for on its own.
    FBulkDataBatchRequest::FBatchBuilder Batch = FBulkDataBatchRequest::NewBatch(1);
    Batch.Read(Blocks, static_cast<uint64>(Offset), ReadSize, Priority, Block);
    Batch.Issue(Request);
}

bool
FOdysseyAnimationCookedImageRead::IsLoaded() const
{
    if (bIsCopied)
    {
        return true;
    }

    // A cancelled or failed request leaves the block unloaded.
    return Request.IsOk();
}

bool
FOdysseyAnimationCookedImageRead::IsPending() const
{
    return Request.IsPending();
}

void
FOdysseyAnimationCookedImageRead::Wait()
{
    if (Request.IsPending())
    {
        Request.Wait();
    }
}

void
FOdysseyAnimationCookedImageRead::Prioritize(const EAsyncIOPriorityAndFlags Priority)
{
    if (Request.IsPending())
    {
        Request.UpdatePriority(Priority);
    }
}

FMemoryView
FOdysseyAnimationCookedImageRead::GetBlock() const
{
    if (!IsLoaded())
    {
        return FMemoryView();
    }
    return Block.GetView();
}

FIoBuffer
FOdysseyAnimationCookedImageRead::ShareBlock() const
{
    if (!IsLoaded())
    {
        return FIoBuffer();
    }
    return Block;
}
