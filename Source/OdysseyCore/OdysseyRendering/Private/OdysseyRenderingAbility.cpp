// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyRenderingAbility.h"

#define LOCTEXT_NAMESPACE "Imaging"

FOdysseyRenderingChangedEvent::FOdysseyRenderingChangedEvent(eEventType iType, bool iIsInteractive, const FGuid& iId, const TArray<FIntRect>& iRects)
    : mType(iType)
    , mIsInteractive(iIsInteractive)
    , mId(iId)
    , mRects(iRects)
{
}

FOdysseyRenderingChangedEvent::eEventType
FOdysseyRenderingChangedEvent::GetType() const
{
    return mType;
}

bool
FOdysseyRenderingChangedEvent::IsInteractive() const
{
    return mIsInteractive;
}

const FGuid&
FOdysseyRenderingChangedEvent::GetId() const
{
    return mId;
}

const TArray<FIntRect>&
FOdysseyRenderingChangedEvent::GetRects() const
{
    return mRects;
}

IOdysseyRenderingAbility::FOnChanged&
IOdysseyRenderingAbility::OnRenderingPreChangedDelegate()
{
    static FOnChanged onPreChanged;
    return onPreChanged;
}

IOdysseyRenderingAbility::FOnChanged&
IOdysseyRenderingAbility::OnRenderingChangedDelegate()
{
    static FOnChanged onChanged;
    return onChanged;
}

IOdysseyRenderingAbility::IOdysseyRenderingAbility()
    : mRenderingId(FGuid::NewGuid())
    , mRenderingRevision(1)
{

}

void
IOdysseyRenderingAbility::Revise(EOdysseyRenderingChangeFlags iFlags)
{
    if (EnumHasAnyFlags(iFlags, EOdysseyRenderingChangeFlags::EditorOnly))
    {
        return;
    }

    ++mRenderingRevision;
}

void
IOdysseyRenderingAbility::RenderingChanged(EOdysseyRenderingChangeFlags iFlags)
{
    const FIntRect defaultRect = GetDefaultRenderRect();
    RenderingChanged({ defaultRect }, iFlags);
}

void
IOdysseyRenderingAbility::RenderingChanged(const TArray<FIntRect>& iRects, EOdysseyRenderingChangeFlags iFlags)
{
    Revise(iFlags);
    BroadcastValueChange(iRects, iFlags);
}

void
IOdysseyRenderingAbility::RenderingCompositionChanged(EOdysseyRenderingChangeFlags iFlags)
{
    Revise(iFlags);
    BroadcastCompositionChange(iFlags);
}

void
IOdysseyRenderingAbility::BroadcastValueChange(const TArray<FIntRect>& iRects, EOdysseyRenderingChangeFlags iFlags) const
{
    const bool isInteractive = EnumHasAnyFlags(iFlags, EOdysseyRenderingChangeFlags::Interactive);
    FOdysseyRenderingChangedEvent eventChanged(FOdysseyRenderingChangedEvent::eEventType::kValueChange, isInteractive, GetRenderingId(), iRects);
    OnRenderingPreChangedDelegate().Broadcast(eventChanged);
    OnRenderingChangedDelegate().Broadcast(eventChanged);
}

void
IOdysseyRenderingAbility::BroadcastCompositionChange(EOdysseyRenderingChangeFlags iFlags) const
{
    const bool isInteractive = EnumHasAnyFlags(iFlags, EOdysseyRenderingChangeFlags::Interactive);
    FOdysseyRenderingChangedEvent eventChanged(FOdysseyRenderingChangedEvent::eEventType::kCompositionChange, isInteractive, GetRenderingId(), {});
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(IOdysseyRenderingAbility::RenderingCompositionChanged::PreChange);
        OnRenderingPreChangedDelegate().Broadcast(eventChanged);
    }

    {
        TRACE_CPUPROFILER_EVENT_SCOPE(IOdysseyRenderingAbility::RenderingCompositionChanged::Change);
        OnRenderingChangedDelegate().Broadcast(eventChanged);
    }
}

FIntRect
IOdysseyRenderingAbility::GetDefaultRenderRect() const
{
    check(false); //If you need it, override it in your class
    return FIntRect(0, 0, 0, 0);
}

FGuid
IOdysseyRenderingAbility::GetRenderingId() const
{
    return mRenderingId;
}

TArray<FOdysseyRenderingCompositionEntry>
IOdysseyRenderingAbility::GetRenderingComposition(uint64 iRenderType, int iFrame) const
{
    check(false); //If you need it, override it in your class
    return {};
}

FOdysseyRenderingCompositionEntry
IOdysseyRenderingAbility::GetRenderingCompositionEntry() const
{
    const FGuid RenderingId = GetRenderingId();
    return FOdysseyRenderingCompositionEntry(RenderingId, mRenderingRevision);
}

#undef LOCTEXT_NAMESPACE
