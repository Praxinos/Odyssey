// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Containers/List.h"
#include "Misc/ScopeLock.h"

class FOdysseyTileData;

/** Orders the tile buffers resident in RAM, from the least to the most recently used. Every operation requires an FScope. Safe to call from any thread. */
class FOdysseyTileResidency
{
public:
    /** The list of the tile data holding a buffer, the most recently used at its head. */
    using FList = TDoubleLinkedList<TSharedPtr<FOdysseyTileData>>;
    /** The place of a tile data in a list. */
    using FNode = FList::TDoubleLinkedListNode;

    /** Holds the residency lock for its lifetime. */
    class FScope
    {
    public:
        /** Takes the lock of InResidency, waiting for it. */
        explicit FScope(FOdysseyTileResidency& InResidency);

        /** Not copyable: the lock is held by exactly one scope. */
        FScope(const FScope&) = delete;
        FScope& operator=(const FScope&) = delete;

        /** Returns the residency whose lock is held. */
        FOdysseyTileResidency& GetResidency() const;

    private:
        /** The residency whose lock is held. */
        FOdysseyTileResidency& Residency;
        /** Keeps the Mutex of Residency locked until this scope is destroyed. */
        FScopeLock Lock;
    };

    /**
     * Returns the residency of the editor session.
     * TODO(tile-manager-split): give the residency to the tile manager instead of this accessor.
     */
    static FOdysseyTileResidency& Get();

public:
    /** Adds a tile data holding an uncompressed buffer as the most recently used one; returns its place. */
    FNode* LinkUncompressed(const FScope& InScope, TSharedRef<FOdysseyTileData> InTileData);

    /** Adds a tile data holding a compressed buffer, or about to, as the most recently used one; returns its place. */
    FNode* LinkCompressed(const FScope& InScope, TSharedRef<FOdysseyTileData> InTileData);

    /** Removes a tile data from the uncompressed list; InNode was returned by LinkUncompressed(). */
    void UnlinkUncompressed(const FScope& InScope, FNode* InNode);

    /** Removes a tile data from the compressed list; InNode was returned by LinkCompressed(). */
    void UnlinkCompressed(const FScope& InScope, FNode* InNode);

    /** Returns the least recently used tile data holding an uncompressed buffer; null when none. */
    FNode* GetLeastRecentUncompressed(const FScope& InScope) const;

    /** Returns the least recently used tile data holding a compressed buffer; null when none. */
    FNode* GetLeastRecentCompressed(const FScope& InScope) const;

private:
    /** The residency lock: guards Uncompressed, Compressed and the buffers of every tile data; taken through FScope. */
    FCriticalSection Mutex;
    /** The tile data holding an uncompressed buffer. */
    FList Uncompressed;
    /** The tile data holding a compressed buffer, or about to. */
    FList Compressed;
};
