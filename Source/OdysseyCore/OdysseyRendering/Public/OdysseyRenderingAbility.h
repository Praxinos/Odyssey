// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "OdysseyRenderingCompositionEntry.h"
#include "OdysseyRenderingType.h"
#include "UObject/Interface.h"

#include "OdysseyRenderingAbility.generated.h"

/** What a change of a rendering ability is about, for IOdysseyRenderingAbility::RenderingChanged() and its listeners. */
enum class EOdysseyRenderingChangeType : uint8
{
    /** What the ability itself draws changed: the ability takes a new revision, unless the change is editor-only. */
    Pixels,

    /**
     * The nodes the ability is rendered from changed, e.g. the cell a layer shows on a frame or the children of a
     * layer: the nodes each frame lists tell the change, so the ability keeps its revision.
     */
    Composition,
};

/** Qualifies a change of what a rendering ability renders, for IOdysseyRenderingAbility::RenderingChanged(). */
enum class EOdysseyRenderingChangeFlags : uint8
{
    /** A finished change of what every render shows. */
    None = 0,

    /** The change is in progress, e.g. a value being dragged. */
    Interactive = 1 << 0,

    /**
     * A change of display state, e.g. a display option or an out of pegs transform: the image of a plain
     * EOdysseyRenderingType::Render render is unchanged, so the ability keeps its revision.
     */
    EditorOnly = 1 << 1,
};
ENUM_CLASS_FLAGS(EOdysseyRenderingChangeFlags);

class ODYSSEYRENDERING_API FOdysseyRenderingChangedEvent
{
public:
    /** Builds the event of a change of a type and a kind, of the node of an id, over areas of its image. */
    FOdysseyRenderingChangedEvent(EOdysseyRenderingChangeType iType, EOdysseyRenderingChangeFlags iFlags, const FGuid& iId, const TArray<FIntRect>& iRects);

public:
    /** Returns what the change is about, as given to IOdysseyRenderingAbility::RenderingChanged(). */
    EOdysseyRenderingChangeType GetType() const;
    /** Returns what kind of change it is, as given to IOdysseyRenderingAbility::RenderingChanged(). */
    EOdysseyRenderingChangeFlags GetFlags() const;
    const FGuid& GetId() const;
    const TArray<FIntRect>& GetRects() const;

private:
    EOdysseyRenderingChangeType mType;
    EOdysseyRenderingChangeFlags mFlags;
    FGuid mId;
    TArray<FIntRect> mRects;
};

UINTERFACE(Blueprintable)
class ODYSSEYRENDERING_API UOdysseyRenderingAbility : public UInterface
{
    GENERATED_BODY()
};

class ODYSSEYRENDERING_API IOdysseyRenderingAbility
{
    GENERATED_BODY()

public:
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnChanged, const FOdysseyRenderingChangedEvent&);

    //Called before OnChanged() is called, so that some part of Odyssey can react prior to other parts (ex: animation Proxy invalidation)
    static FOnChanged& OnRenderingPreChangedDelegate();

    //Called when some data of this object, related with image rendering changed interactively
    static FOnChanged& OnRenderingChangedDelegate();

public:
    IOdysseyRenderingAbility();

public:
    /**
     * Announces a change of what this ability renders. A change of what this ability itself draws, over its whole
     * rect, gives it a new revision first, unless the change is editor-only. A change of the nodes it is rendered
     * from keeps its revision: the nodes each frame lists tell it. Every change of what this ability renders calls
     * one of these, on this ability or on a node whose GetRenderingComposition() always lists it.
     *
     * @param iType What the change is about.
     * @param iFlags What kind of change it is. Listeners receive a change that keeps the revision like any other, and
     *        read its type and kind from the event.
     */
    void RenderingChanged(EOdysseyRenderingChangeType iType, EOdysseyRenderingChangeFlags iFlags = EOdysseyRenderingChangeFlags::None);

    /** Announces a change of what this ability itself draws in the given areas, as an EOdysseyRenderingChangeType::Pixels change. */
    void RenderingChanged(const TArray<FIntRect>& iRects, EOdysseyRenderingChangeFlags iFlags = EOdysseyRenderingChangeFlags::None);

    /**
     * @brief Returns the nodes an image of this ability is rendered from, this one first, with their revisions
     *
     * A layer that composites children lists itself, the lists of the children it shows in order, then itself
     * again. For a plain EOdysseyRenderingType::Render render, two different trees of nodes so give two different
     * lists.
     *
     * See also UE::OdysseyRendering::GetRenderingIds.
     */
    virtual TArray<FOdysseyRenderingCompositionEntry> GetRenderingComposition(uint64 iRenderType, int iFrameIndex = 0) const;

    /**
     * @brief Returns the entry of this ability in its rendering compositions
     */
    FOdysseyRenderingCompositionEntry GetRenderingCompositionEntry() const;

    /**
     * @brief Returns the full rect that can be rendered
     */
    virtual FIntRect GetDefaultRenderRect() const;

    /**
     * @brief Returns the image rendering id of this rendering ability, without underlying ids
     *
     * @return const FGuid&
     */
    virtual FGuid GetRenderingId() const;

    virtual FInt32Range GetFrameRange() const = 0;

private:
    /** Gives this ability a revision it never had before, unless the change is editor-only. */
    void Revise(EOdysseyRenderingChangeFlags iFlags);

    /** Tells the listeners, the early ones first, that areas of the image of this ability changed. */
    void BroadcastValueChange(const TArray<FIntRect>& iRects, EOdysseyRenderingChangeFlags iFlags) const;

    /** Tells the listeners, the early ones first, that the nodes this ability is rendered from changed. */
    void BroadcastCompositionChange(EOdysseyRenderingChangeFlags iFlags) const;

    FGuid mRenderingId;

    /** The revision GetRenderingCompositionEntry() reports; starts at 1 and only grows, through Revise(). */
    uint64 RenderingRevision;
};
