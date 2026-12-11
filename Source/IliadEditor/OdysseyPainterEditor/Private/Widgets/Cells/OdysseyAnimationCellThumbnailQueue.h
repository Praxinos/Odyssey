// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

class IOdysseyAnimationCellThumbnailRequester;

/**
 * The cell thumbnails waiting to render, served a few at a time so that many thumbnails never stall one frame.
 */
class FOdysseyAnimationCellThumbnailQueue
{
public:
    /** Adds a requester at the end of the queue, unless it already waits. */
    void Request(const TSharedRef<IOdysseyAnimationCellThumbnailRequester>& Requester);

    /**
     * Renders the waiting thumbnails that are still shown, oldest request first, until the renders of this call have
     * taken the budget. One shown thumbnail renders whatever the budget. Thumbnails no longer shown are cancelled,
     * and the requests of destroyed requesters are dropped. A request made during the call waits for the next call,
     * behind the requests the budget left waiting.
     */
    void Serve(double BudgetSeconds);

    /** Returns whether no request waits. */
    bool IsEmpty() const;

private:
    /** The waiting requesters, oldest request first. */
    TArray<TWeakPtr<IOdysseyAnimationCellThumbnailRequester>> Requests;
};
