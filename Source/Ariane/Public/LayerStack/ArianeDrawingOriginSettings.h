// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019


#pragma once

// Unreal headers
#include "CoreMinimal.h"
// Ariane Headers
#include "ArianeLayerVectorEnums.h"

#include "ArianeDrawingOriginSettings.generated.h"

// Drawing settings of one drawing origin: its orientation, and one distance per orientation (only the current one is displayed)
USTRUCT()
struct ARIANE_API FArianeDrawingOriginSettings
{
    GENERATED_BODY()

    float& GetDistanceToPlane()
    {
        // Same order as EArianeDrawingOrientation
        float* Distances[] = { &DistanceToPlaneXY, &DistanceToPlaneYZ, &DistanceToPlaneZX, &DistanceToPlaneView };
        return *Distances[(uint8)DrawingOrientation];
    }

    UPROPERTY( EditAnywhere, Category = "Default"
             , meta = ( ToolTip = "Drawing Orientation" ) )
    EArianeDrawingOrientation DrawingOrientation = EArianeDrawingOrientation::View;

    UPROPERTY( EditAnywhere, Category = "Default"
             , meta = ( ToolTip = "Drawing Coordinate System" ) )
    EArianeDrawingCoordinateSystem DrawingCoordinateSystem = EArianeDrawingCoordinateSystem::Layer;

    UPROPERTY( EditAnywhere, Category = "Default"
             , meta = ( DisplayName = "Drawing Distance To Plane", ToolTip = "Drawing distance to plane"
                      , EditCondition = "DrawingOrientation == EArianeDrawingOrientation::XY"
                      , EditConditionHides ) )
    float DistanceToPlaneXY = 0.0f;

    UPROPERTY( EditAnywhere, Category = "Default"
             , meta = ( DisplayName = "Drawing Distance To Plane", ToolTip = "Drawing distance to plane"
                      , EditCondition = "DrawingOrientation == EArianeDrawingOrientation::YZ"
                      , EditConditionHides ) )
    float DistanceToPlaneYZ = 0.0f;

    UPROPERTY( EditAnywhere, Category = "Default"
             , meta = ( DisplayName = "Drawing Distance To Plane", ToolTip = "Drawing distance to plane"
                      , EditCondition = "DrawingOrientation == EArianeDrawingOrientation::ZX"
                      , EditConditionHides ) )
    float DistanceToPlaneZX = 0.0f;

    UPROPERTY( EditAnywhere, Category = "Default"
             , meta = ( DisplayName = "Drawing Distance To Plane", ToolTip = "Drawing distance to plane"
                      , EditCondition = "DrawingOrientation == EArianeDrawingOrientation::View"
                      , EditConditionHides ) )
    float DistanceToPlaneView = 0.0f;
};
