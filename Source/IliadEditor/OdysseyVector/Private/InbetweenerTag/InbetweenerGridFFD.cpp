// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "InbetweenerTag/InbetweenerGridFFD.h"
#include "InbetweenerTag/InbetweenerBreakdown.h"
#include "InbetweenerTag/InterpolatedPath.h"
#include "InbetweenerTag/InterpolatedSegment.h"
#include "InbetweenerTag/InterpolatedPoint.h"
#include "OdysseyVectorTagInbetweener.h"
#include "OdysseyVectorPoint.h"
#include "OdysseyVectorPath.h"
#include "OdysseyVector.h"

FInbetweenerGridFFD::FInbetweenerGridFFD( FInbetweenerBreakdown* iBreakdown )
    : FInbetweenerGrid( iBreakdown )
{
}

void
FInbetweenerGridFFD::MapInterpolatedPaths( std::vector<FInterpolatedPath>& iPathBuffer )
{
    BLMatrix2D& ownerInverseWorldMatrix = mBreakdown->GetInbetweenerTag()->GetOwner()->GetInverseWorldMatrix();
    BLMatrix2D conversionMatrix;
    uint32 pointID = 0;
    uint32 segmentID = 0;

    uint32 usedQuadCount = 0;
    uint32 usedPointCount = 0;

    // reset point status
    for( FInbetweenerPoint& point : mPointBuffer )
    {
        point.SetNeeded( false );
    }

    // relink unlinked quads before discarding unused ones at the end of the function
    for( FInbetweenerQuad& quad : mQuadBuffer )
    {
        if( quad.IsLinked() == false )
        {
            quad.Link();
        }
    }

    for( FInterpolatedPath& interpolatedPath : iPathBuffer )
    {
        std::vector<FInterpolatedPoint>& interpolatedPointBuffer = interpolatedPath.GetInterpolatedPointBuffer();

        FOdysseyVector::MatrixMultiply( ownerInverseWorldMatrix
                                      , interpolatedPath.GetOriginalPath()->GetWorldMatrix()
                                      , conversionMatrix );

        for( FInterpolatedPoint& interpolatedPoint : interpolatedPointBuffer )
        {
            FOdysseyVectorPoint* originalPoint = interpolatedPoint.GetOriginalPoint();
            BLPoint pt = conversionMatrix.map_point( originalPoint->GetX()
                                                  , originalPoint->GetY() );

            int quadIndex = GetQuadIndex( FVector2D( pt.x, pt.y ) );

            if( quadIndex >= 0 )
            {
                FInbetweenerQuad* matchedQuad = &mQuadBuffer[quadIndex];
                FBox2D quadBBox = matchedQuad->GetBBox( eInbetweenerPointPositionType::SourcePosition );
                double quadX = pt.x - quadBBox.Min.X;
                double quadY = pt.y - quadBBox.Min.Y;
                //double u = std::clamp<double>( spaceX / iSpaceBBox.w, 0.0f, 1.0f );
                //double v = std::clamp<double>( spaceY / iSpaceBBox.h, 0.0f, 1.0f );
                double u = std::clamp<double>( quadX / quadBBox.GetSize().X, 0.0f, 1.0f );
                double v = std::clamp<double>( quadY / quadBBox.GetSize().Y, 0.0f, 1.0f );

                // Note: we add +1 for the target position
                interpolatedPoint.SetUV( quadIndex, u, v );
            }
        }
    }

    for( FInbetweenerQuad& quad : mQuadBuffer )
    {
        if( quad.IsLinked() )
        {
            usedQuadCount++;
        }
    }

    for( FInbetweenerPoint& point : mPointBuffer )
    {
        if( point.GetQuadCount() )
        {
            point.SetID( usedPointCount++ );
        }
    }

    mBreakdown->GetInbetweenerTag()->SetUsedQuadCount( usedQuadCount );
    mBreakdown->GetInbetweenerTag()->SetUsedPointCount( usedPointCount );
}
