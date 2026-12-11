// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "OdysseyRenderingChangeFlags.h"
#include "OdysseyRenderingCompositionEntry.h"
#include "OdysseyRenderingType.h"
#include "UObject/Interface.h"

#include "OdysseyRenderingAbility.generated.h"

class ODYSSEYRENDERING_API FOdysseyRenderingChangedEvent
{
public:
    enum eEventType
    {
        kValueChange,
        kCompositionChange
    };

public:
    FOdysseyRenderingChangedEvent(eEventType iType, EOdysseyRenderingChangeFlags iFlags, const FGuid& iId, const TArray<FIntRect>& iRects);

public:
    eEventType GetType() const;
    /** Returns whether the change is in progress, e.g. a value being dragged. */
    bool IsInteractive() const;

    /**
     * Returns whether the change is a change of display state: the image of a plain EOdysseyRenderingType::Render render
     * is unchanged and the node kept its revision.
     */
    bool IsEditorOnly() const;
    const FGuid& GetId() const;
    const TArray<FIntRect>& GetRects() const;

private:
    eEventType mType;
    /** What kind of change it is, as given to IOdysseyRenderingAbility::RenderingChanged(). */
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
     * Announces a change of what this ability renders, after giving this ability a new revision unless the change is
     * editor-only. Every change of what this ability renders calls one of these, on this ability or on a node whose
     * GetRenderingComposition() always lists it.
     *
     * @param iFlags What kind of change it is. Listeners receive an editor-only change like any other, and read its kind
     *        from the event.
     */
    void RenderingChanged(EOdysseyRenderingChangeFlags iFlags = EOdysseyRenderingChangeFlags::None); //Changes the whole rect
    void RenderingChanged(const TArray<FIntRect>& iRects, EOdysseyRenderingChangeFlags iFlags = EOdysseyRenderingChangeFlags::None);
    void RenderingCompositionChanged(EOdysseyRenderingChangeFlags iFlags = EOdysseyRenderingChangeFlags::None);

    /**
     * @brief Returns the nodes an image of this ability is rendered from, this one first, with their revisions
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
    uint64 mRenderingRevision;
};
