// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include <ULIS>

template<int size>
struct FOdysseyVectorPolygon {
    // FVector2D's default constructor leaves the vector uninitialized, ULIS::FVec2D's set it to zero
    FOdysseyVectorPolygon()
    {
        for( int i = 0; i < size; i++ )
        {
            point[i] = FVector2D::ZeroVector;
        }
    }

    FVector2D point[size];
    double U[size];  // TODO : convert to float to reduce memory footprint
    double V[size];  // TODO : convert to float to reduce memory footprint
    uint32 pointCount = size;  // TODO : remove reduce memory footprint
};

typedef FOdysseyVectorPolygon<3> FOdysseyVectorPolygon3; // total is 100 bytes
typedef FOdysseyVectorPolygon<4> FOdysseyVectorPolygon4; // total is 132 bytes
typedef FOdysseyVectorPolygon<5> FOdysseyVectorPolygon5; // total is 164 bytes
typedef FOdysseyVectorPolygon<6> FOdysseyVectorPolygon6; // total is 196 bytes
