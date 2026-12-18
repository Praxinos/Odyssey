// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

// Declared outside FOdysseyVectorObject so that the geometry and the tags can use it without including OdysseyVectorObject.h
enum class EOdysseyVectorUpdateFlags : uint16
{
    None             =          0,
    PaintGroups      = ( 1 << 0 ),
    Interactive      = ( 1 << 1 ),
    NeedPolyline     = ( 1 << 2 ),
    NoInbetweening   = ( 1 << 3 ),
    Force            = ( 1 << 4 ), // request force updating everything, not only invalidated items
    NoInvalidateRect = ( 1 << 5 ),
};

ENUM_CLASS_FLAGS(EOdysseyVectorUpdateFlags)

enum class EOdysseyVectorCopyFlags : uint8
{
    None       =          0,
    AsPolyline = ( 1 << 0 ),
    IgnoreTags = ( 1 << 1 ),
};

ENUM_CLASS_FLAGS(EOdysseyVectorCopyFlags)
