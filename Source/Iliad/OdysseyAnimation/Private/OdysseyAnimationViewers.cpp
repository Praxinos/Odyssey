// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationViewers.h"

#include "UObject/Object.h"

void
FOdysseyAnimationViewers::SetState(const TNotNull<const UObject*> Viewer, const EOdysseyAnimationViewerState State)
{
    // Destroyed viewers leave the record where it grows, so that it stays bounded.
    Entries.RemoveAll([](const FEntry& Entry) -> bool
    {
        return !Entry.Viewer.IsValid();
    });

    const UObject* const ViewerObject = Viewer;
    for (FEntry& Entry : Entries)
    {
        if (Entry.Viewer == ViewerObject)
        {
            Entry.State = State;
            return;
        }
    }

    FEntry& NewEntry = Entries.AddDefaulted_GetRef();
    NewEntry.Viewer = ViewerObject;
    NewEntry.State = State;
}

void
FOdysseyAnimationViewers::Remove(const TNotNull<const UObject*> Viewer)
{
    const UObject* const ViewerObject = Viewer;
    Entries.RemoveAll([ViewerObject](const FEntry& Entry) -> bool
    {
        return Entry.Viewer == ViewerObject;
    });
}

bool
FOdysseyAnimationViewers::AreAllOffScreen() const
{
    bool bHasViewer = false;
    for (const FEntry& Entry : Entries)
    {
        if (!Entry.Viewer.IsValid())
        {
            continue;
        }

        if (Entry.State == EOdysseyAnimationViewerState::OnScreen)
        {
            return false;
        }
        bHasViewer = true;
    }
    return bHasViewer;
}
