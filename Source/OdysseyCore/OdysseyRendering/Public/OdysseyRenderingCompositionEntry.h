// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

/**
 * One node of a rendering composition: its rendering id and the revision of what it renders.
 *
 * Two equal compositions of a plain EOdysseyRenderingType::Render render give the same image; other render types also
 * show display state, whose changes are editor-only and keep the revision. A revision counts the changes of what its
 * node itself draws in a plain render, announced as EOdysseyRenderingChangeType::Pixels: it only grows, so a node
 * never takes a revision it had before, and the id tells nodes apart. A change of which nodes a frame shows keeps
 * the revisions: the nodes listed for the frame tell it, a node showing several nodes listing itself before and
 * after them. It lasts one session, like the id: it is never saved.
 * Revision 0 is never a live revision; it stands for a composition read from disk, whose image is unknown.
 */
struct ODYSSEYRENDERING_API FOdysseyRenderingCompositionEntry
{
    /** Builds the entry of a node at a revision. */
    explicit FOdysseyRenderingCompositionEntry(FGuid InId, uint64 InRevision);

    /** Returns whether both entries name the same node at the same revision. */
    bool operator==(const FOdysseyRenderingCompositionEntry& Other) const = default;

    /** Hashes the entry consistently with operator==, for compositions used as map keys. */
    friend uint32 GetTypeHash(const FOdysseyRenderingCompositionEntry& Entry)
    {
        const uint32 IdHash = GetTypeHash(Entry.Id);
        const uint32 RevisionHash = GetTypeHash(Entry.Revision);
        return HashCombineFast(IdHash, RevisionHash);
    }

    /** The rendering id of the node. */
    FGuid Id;

    /** The revision of what the node renders. */
    uint64 Revision = 0;
};

namespace UE::OdysseyRendering
{
/** Returns the ids of a composition, in order: compare them to learn whether the nodes changed, not their images. */
[[nodiscard]] ODYSSEYRENDERING_API TArray<FGuid> GetRenderingIds(TConstArrayView<FOdysseyRenderingCompositionEntry> Composition);

/** Returns whether a composition holds the node of a rendering id, at any revision. */
[[nodiscard]] ODYSSEYRENDERING_API bool ContainsRenderingId(TConstArrayView<FOdysseyRenderingCompositionEntry> Composition, FGuid Id);

/** Returns a composition of the given ids, in order, each at revision 0. */
[[nodiscard]] ODYSSEYRENDERING_API TArray<FOdysseyRenderingCompositionEntry> MakeUnrevisedComposition(TConstArrayView<FGuid> Ids);
}
