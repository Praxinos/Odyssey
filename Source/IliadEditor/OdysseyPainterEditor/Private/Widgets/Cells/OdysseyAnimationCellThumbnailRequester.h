// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

/** A cell thumbnail that waits in a FOdysseyAnimationCellThumbnailQueue for its turn to render. */
class IOdysseyAnimationCellThumbnailRequester
{
public:
    virtual ~IOdysseyAnimationCellThumbnailRequester() = default;

    /** Returns whether the thumbnail is still drawn on screen. */
    virtual bool IsThumbnailShown() const = 0;

    /** Renders the thumbnail. The queue has forgotten the request when it calls this. */
    virtual void RenderRequestedThumbnail() = 0;

    /** Tells the requester that the queue forgot its request without rendering. The requester may request again. */
    virtual void CancelThumbnailRequest() = 0;
};
