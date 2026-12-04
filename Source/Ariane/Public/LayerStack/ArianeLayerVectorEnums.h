// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019


#pragma once

// Unreal headers
#include "CoreMinimal.h"

#include "ArianeLayerVectorEnums.generated.h"

UENUM()
enum class EArianeDrawingOrigin : uint8
{
    Layer,
    View,
    Surface UMETA(Hidden), // not implemented for now
};

UENUM()
enum class EArianeDrawingOrientation : uint8
{
    XY,
    YZ,
    ZX,
    View,

    Count UMETA(Hidden), // Array size
};

UENUM()
enum class EArianeDrawingCoordinateSystem : uint8
{
    World,
    Layer,
    CommonAncestor,
    Local,
};
