// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardBoardTypes.h"

FInteractiveStoryboardEndpoint::FInteractiveStoryboardEndpoint( const FGuid& InPanel, FName InValue )
    : Panel( InPanel )
    , Value( InValue )
{
}

bool
FInteractiveStoryboardEndpoint::IsBoard() const
{
    return !Panel.IsValid();
}

bool
FInteractiveStoryboardEndpoint::IsValid() const
{
    return !Value.IsNone();
}

bool
FInteractiveStoryboardEndpoint::operator==( const FInteractiveStoryboardEndpoint& Other ) const
{
    return Panel == Other.Panel && Value == Other.Value;
}

//---

FInteractiveStoryboardLink::FInteractiveStoryboardLink( const FInteractiveStoryboardEndpoint& InSource, const FInteractiveStoryboardEndpoint& InTarget )
    : Source( InSource )
    , Target( InTarget )
{
}
