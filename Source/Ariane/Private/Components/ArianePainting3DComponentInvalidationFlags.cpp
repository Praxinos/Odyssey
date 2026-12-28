// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

// Ariane headers
#include "ArianePainting3DComponentInvalidationFlags.h"

FArianePainting3DComponentInvalidationFlags::FArianePainting3DComponentInvalidationFlags()
    : Selection ( 0 )
    , Hierarchy ( 0 )
    , Drawing   ( 0 )
{
}

FArianePainting3DComponentInvalidationFlags&
FArianePainting3DComponentInvalidationFlags::OR( const FArianePainting3DComponentInvalidationFlags& RHS )
{
    Selection |= RHS.Selection;
    Hierarchy |= RHS.Hierarchy;
    Drawing   |= RHS.Drawing;

    return *this;
}

FArianePainting3DComponentInvalidationFlags&
FArianePainting3DComponentInvalidationFlags::SetAll()
{
    Selection = 1;
    Hierarchy = 1;
    Drawing   = 1;

    return *this;
}

FArianePainting3DComponentInvalidationFlags&
FArianePainting3DComponentInvalidationFlags::Clear()
{
    Selection = 0;
    Hierarchy = 0;
    Drawing   = 0;

    return *this;
}
