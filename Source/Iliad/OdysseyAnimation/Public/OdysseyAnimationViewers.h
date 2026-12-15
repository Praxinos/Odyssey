// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Containers/Array.h"
#include "Misc/NotNull.h"
#include "UObject/WeakObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"


class UObject;

/** Names whether something that shows the images of a reader of an animation is on screen. */
enum class EOdysseyAnimationViewerState : uint8
{
    /** The viewer was drawn on screen lately: the images it shows are seen. */
    OnScreen,

    /** The viewer is hidden, out of every view or occluded: the images it shows are not seen. */
    OffScreen
};

/** Records the objects that show the images of one reader of an animation, and whether each one is on screen. */
class ODYSSEYANIMATION_API FOdysseyAnimationViewers
{
public:
    /** Records the state of a viewer, in place of the state it reported before. */
    void SetState(TNotNull<const UObject*> Viewer, EOdysseyAnimationViewerState State);

    /** Forgets a viewer; does nothing for a viewer that is not recorded. */
    void Remove(TNotNull<const UObject*> Viewer);

    /**
     * Returns whether at least one viewer is recorded and none of them is on screen. A reader with no recorded viewer
     * is shown by objects it does not know: its images count as seen.
     */
    bool AreAllOffScreen() const;

private:
    /** A viewer and the last state it reported. */
    struct FEntry
    {
        /** The viewer; invalid once it is destroyed, and then counted no more. */
        TWeakObjectPtr<const UObject> Viewer;

        /** The last state the viewer reported. */
        EOdysseyAnimationViewerState State = EOdysseyAnimationViewerState::OnScreen;
    };

    /** The recorded viewers, each one once. */
    TArray<FEntry> Entries;
};
