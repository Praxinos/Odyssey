// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationImageStream.h"

#include "Containers/Array.h"
#include "Containers/ContainerAllocationPolicies.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "OdysseyAnimationCookedImageDesc.h"
#include "OdysseyAnimationCookedImages.h"
#include "OdysseyAnimationImageTexture.h"
#include "OdysseyAnimationLog.h"

FOdysseyAnimationImageStream::~FOdysseyAnimationImageStream()
{
    check(IsInGameThread());
}

FOdysseyAnimationImageStream::FOdysseyAnimationImageStream(const FOdysseyAnimationCookedImages& InCookedImages)
    : CookedImages(InCookedImages)
{
    check(IsInGameThread());

    for (FSlot& Slot : Slots)
    {
        Slot.Texture = MakeShareable(new FOdysseyAnimationImageTexture());
    }
}

int32
FOdysseyAnimationImageStream::GetCapacity() const
{
    return Capacity;
}

void
FOdysseyAnimationImageStream::Request(const TConstArrayView<int32> ImageIndices)
{
    check(IsInGameThread());
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyAnimationImageStream::Request);

    // The position of an image in this array is its rank.
    TArray<int32, TInlineAllocator<Capacity>> KeptIndices;
    for (const int32 ImageIndex : ImageIndices)
    {
        if (KeptIndices.Num() == Capacity)
        {
            break;
        }

        if (IsImageIndex(ImageIndex) && !FailedImages.Contains(ImageIndex))
        {
            KeptIndices.AddUnique(ImageIndex);
        }
    }

    // First, so that every image to read finds a free slot.
    for (FSlot& Slot : Slots)
    {
        const bool bIsHeld = Slot.ImageIndex != INDEX_NONE;
        if (bIsHeld && !KeptIndices.Contains(Slot.ImageIndex))
        {
            // A read that ended without its block failed, though no acquisition saw it.
            const bool bHasEndedRead = Slot.Read.IsValid() && !Slot.Read->IsPending();
            if (bHasEndedRead && !Slot.Read->IsLoaded())
            {
                RecordReadFailure(Slot.ImageIndex);
            }
            ReleaseSlot(Slot);
        }
    }

    const int32 NumKept = KeptIndices.Num();
    for (int32 Rank = 0; Rank < NumKept; Rank++)
    {
        const int32 ImageIndex = KeptIndices[Rank];
        FSlot* const HeldSlot = FindSlot(ImageIndex);
        if (HeldSlot != nullptr)
        {
            HeldSlot->Rank = Rank;
            continue;
        }

        FSlot& FreeSlot = FindSlotToReplace();
        StartRead(FreeSlot, ImageIndex, Rank);
    }
}

bool
FOdysseyAnimationImageStream::IsLoaded(const int32 ImageIndex) const
{
    check(IsInGameThread());

    if (!IsImageIndex(ImageIndex))
    {
        return false;
    }

    const FSlot* const Slot = FindSlot(ImageIndex);
    if (Slot == nullptr)
    {
        return false;
    }

    if (Slot->bIsUploaded)
    {
        return true;
    }
    return Slot->Read->IsLoaded();
}

TSharedPtr<const FOdysseyAnimationImageTexture>
FOdysseyAnimationImageStream::Acquire(const int32 ImageIndex, const EOdysseyAnimationLateImageBehaviour Behaviour)
{
    check(IsInGameThread());
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyAnimationImageStream::Acquire);

    if (!IsImageIndex(ImageIndex) || FailedImages.Contains(ImageIndex))
    {
        return nullptr;
    }

    FSlot* Slot = FindSlot(ImageIndex);
    if (Slot == nullptr)
    {
        Slot = &StartUnrequestedRead(ImageIndex);
    }

    if (Slot->bIsUploaded)
    {
        return Slot->Texture;
    }

    FOdysseyAnimationCookedImageRead& Read = *Slot->Read;
    if (Read.IsPending())
    {
        if (Behaviour == EOdysseyAnimationLateImageBehaviour::Nearest)
        {
            return nullptr;
        }

        // One event per image that is not read when its frame is shown.
        TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyAnimationImageStream::WaitForLateImage);
        Read.Prioritize(AIOP_CriticalPath);
        Read.Wait();
    }

    if (!Read.IsLoaded())
    {
        RecordReadFailure(ImageIndex);
        ReleaseSlot(*Slot);
        return nullptr;
    }

    const FOdysseyAnimationCookedImageDesc Desc = CookedImages.GetImageDesc(ImageIndex);
    FIoBuffer Block = Read.ShareBlock();
    Slot->Texture->Upload(Desc, MoveTemp(Block));
    // The upload keeps the bytes until the render thread has copied them.
    Slot->Read.Reset();
    Slot->bIsUploaded = true;
    return Slot->Texture;
}

bool
FOdysseyAnimationImageStream::IsImageIndex(const int32 ImageIndex) const
{
    const int32 NumImages = CookedImages.Num();
    return ImageIndex >= 0 && ImageIndex < NumImages;
}

FOdysseyAnimationImageStream::FSlot*
FOdysseyAnimationImageStream::FindSlot(const int32 ImageIndex)
{
    for (FSlot& Slot : Slots)
    {
        if (Slot.ImageIndex == ImageIndex)
        {
            return &Slot;
        }
    }
    return nullptr;
}

const FOdysseyAnimationImageStream::FSlot*
FOdysseyAnimationImageStream::FindSlot(const int32 ImageIndex) const
{
    for (const FSlot& Slot : Slots)
    {
        if (Slot.ImageIndex == ImageIndex)
        {
            return &Slot;
        }
    }
    return nullptr;
}

FOdysseyAnimationImageStream::FSlot&
FOdysseyAnimationImageStream::FindSlotToReplace()
{
    FSlot* LatestSlot = &Slots[0];
    for (FSlot& Slot : Slots)
    {
        if (Slot.ImageIndex == INDEX_NONE)
        {
            return Slot;
        }

        if (Slot.Rank > LatestSlot->Rank)
        {
            LatestSlot = &Slot;
        }
    }
    return *LatestSlot;
}

void
FOdysseyAnimationImageStream::ReleaseSlot(FSlot& Slot)
{
    Slot.Read.Reset();
    Slot.ImageIndex = INDEX_NONE;
    Slot.Rank = 0;
    Slot.bIsUploaded = false;
}

void
FOdysseyAnimationImageStream::StartRead(FSlot& Slot, const int32 ImageIndex, const int32 Rank)
{
    check(Slot.ImageIndex == INDEX_NONE);
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyAnimationImageStream::StartRead);

    FOdysseyAnimationCookedImageRead Read = CookedImages.CreateReadRequest(ImageIndex, AIOP_Low);
    Slot.Read = MakeUnique<FOdysseyAnimationCookedImageRead>(MoveTemp(Read));
    Slot.ImageIndex = ImageIndex;
    Slot.Rank = Rank;
}

FOdysseyAnimationImageStream::FSlot&
FOdysseyAnimationImageStream::StartUnrequestedRead(const int32 ImageIndex)
{
    FSlot& ReplacedSlot = FindSlotToReplace();
    ReleaseSlot(ReplacedSlot);

    // The image is shown now: every other image moves one rank later, so that the image shown before it is not the
    // next one replaced.
    for (FSlot& Slot : Slots)
    {
        if (Slot.ImageIndex != INDEX_NONE)
        {
            Slot.Rank++;
        }
    }

    StartRead(ReplacedSlot, ImageIndex, 0);
    return ReplacedSlot;
}

void
FOdysseyAnimationImageStream::RecordReadFailure(const int32 ImageIndex)
{
    // A reader asks for the image of its frame at each tick: reading it again would block each of them.
    FailedImages.Add(ImageIndex);
    UE_LOGF(LogOdysseyAnimation, Error, "The cooked image %d of an animation cannot be read.", ImageIndex);
}
