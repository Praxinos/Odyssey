// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationCellThumbnailQueue.h"

#include "HAL/PlatformTime.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "OdysseyAnimationCellThumbnailRequester.h"

void
FOdysseyAnimationCellThumbnailQueue::Request(const TSharedRef<IOdysseyAnimationCellThumbnailRequester>& Requester)
{
    const TWeakPtr<IOdysseyAnimationCellThumbnailRequester> WeakRequester = Requester;
    Requests.AddUnique(WeakRequester);
}

void
FOdysseyAnimationCellThumbnailQueue::Serve(double BudgetSeconds)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyAnimationCellThumbnailQueue::Serve);

    // The requests leave the queue first: a request made by a served requester waits for the next call.
    const TArray<TWeakPtr<IOdysseyAnimationCellThumbnailRequester>> ServedRequests = MoveTemp(Requests);
    Requests.Reset();

    TArray<TWeakPtr<IOdysseyAnimationCellThumbnailRequester>> LeftRequests;
    const double StartSeconds = FPlatformTime::Seconds();
    bool bIsBudgetSpent = false;
    for (const TWeakPtr<IOdysseyAnimationCellThumbnailRequester>& WeakRequester : ServedRequests)
    {
        const TSharedPtr<IOdysseyAnimationCellThumbnailRequester> Requester = WeakRequester.Pin();
        if (!Requester)
        {
            continue;
        }

        if (!Requester->IsThumbnailShown())
        {
            Requester->CancelThumbnailRequest();
            continue;
        }

        if (bIsBudgetSpent)
        {
            LeftRequests.Add(WeakRequester);
            continue;
        }

        Requester->RenderRequestedThumbnail();
        const double ElapsedSeconds = FPlatformTime::Seconds() - StartSeconds;
        bIsBudgetSpent = ElapsedSeconds >= BudgetSeconds;
    }

    // The requests left by the budget stay ahead of the requests made during the renders.
    LeftRequests.Append(Requests);
    Requests = MoveTemp(LeftRequests);
}

bool
FOdysseyAnimationCellThumbnailQueue::IsEmpty() const
{
    return Requests.IsEmpty();
}
