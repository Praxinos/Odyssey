// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "InbetweenerTag/InterpolatedPath.h"
#include "OdysseyVectorTagInbetweener.h"
#include "OdysseyVectorPath.h"
#include "OdysseyVector.h"
#include "OdysseyVectorVertex.h"
#include "OdysseyVectorSegmentCubic.h"
#include "OdysseyVectorHandleSegment.h"

FInterpolatedPath::~FInterpolatedPath()
{
}

void
FInterpolatedPath::Alloc( bool iPolyline )
{
    uint32 pointCount = GetOriginalPath()->GetVertexList().Num();

    if( iPolyline )
    {
        for( FOdysseyVectorSegment* segment : GetOriginalPath()->GetSegmentList() )
        {
            pointCount += segment->GetFractionPointBuffer().Num();
        }
    }
    else
    {
        for( FOdysseyVectorSegment* segment : GetOriginalPath()->GetSegmentList() )
        {
            if( segment->GetClass() == FOdysseyVectorSegmentCubic::StaticClass() )
            {
                pointCount += 2;
            }
        }
    }

    mInterpolatedPointBuffer.Reserve( pointCount );
}

FInterpolatedPath::FInterpolatedPath( FOdysseyVectorTagInbetweener* iInbetweenerTag
                                    , FOdysseyVectorPath* iPath
                                    , bool iPolyline )
    : FInterpolatedObject( iInbetweenerTag, iPath )
{
    uint32 pointID = 0;
    uint32 segmentID = 0;

    Alloc( iPolyline );

    for( FOdysseyVectorVertex* vertex : iPath->GetVertexList() )
    {
            // Note: we add +1 for the target position
        mInterpolatedPointBuffer.Emplace( vertex, vertex->GetRadius(), mInterpolatedPointBuffer.Num() );

        vertex->SetID( pointID++ );
    }

    for( FOdysseyVectorSegment* segment : iPath->GetSegmentList() )
    {
        FOdysseyVectorVertex* vertex0 = segment->GetVertex(0);
        FOdysseyVectorVertex* vertex1 = segment->GetVertex(1);
        double radius0 = vertex0->GetRadius();
        double radius1 = vertex1->GetRadius();
        double diffrad = radius1 - radius0;

        if( iPolyline )
        {
            // when the segment is considered as a polyline, we map the intermediate points
            // the bezier is made of internally. They are of type FOdysseyVectorPoint.
            // We also map the end vertices which also derive from type FOdysseyVectorPoint
            TArray<FInterpolatedPoint*> polylinePointArray;
            TArray<FOdysseyVectorFraction>& fractionCache = segment->GetFractionCache();
            uint32 fractionCount = segment->GetFractionCount();

            polylinePointArray.Reserve( 2 + fractionCount - 1 );
            polylinePointArray.Add( &mInterpolatedPointBuffer[vertex0->GetID()] );

            for( uint32 i = 1; i < fractionCount; i++ )
            {
                FOdysseyVectorFraction& fraction = fractionCache[i];
                FInterpolatedPoint& interpolatedPoint = mInterpolatedPointBuffer.Emplace_GetRef( fraction.point[0]
                                                                                               , radius0 + ( diffrad * fraction.fromT )
                                                                                             , mInterpolatedPointBuffer.Num() );

                polylinePointArray.Add( &interpolatedPoint );
            }

            polylinePointArray.Add( &mInterpolatedPointBuffer[vertex1->GetID()] );

            mInterpolatedSegmentBuffer.Emplace( segment, polylinePointArray );
        }
        else
        {
            // when the segment is NOT considered as a polyline, we map the end vertices
            // (which derive from type FOdysseyVectorPoint).
            if( segment->GetClass() == FOdysseyVectorSegmentCubic::StaticClass() )
            {
                FOdysseyVectorSegmentCubic* cubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(segment);
                FOdysseyVectorHandleSegment* handle0 = cubicSegment->GetHandle(0);
                FOdysseyVectorHandleSegment* handle1 = cubicSegment->GetHandle(1);
                TArray<FInterpolatedPoint*> cubicSegmentPointArray;

                // Note: we add +1 for the target position
                mInterpolatedPointBuffer.Emplace( handle0, 0.0f, mInterpolatedPointBuffer.Num() );
                handle0->SetID( pointID++ );
                // Note: we add +1 for the target position
                mInterpolatedPointBuffer.Emplace( handle1, 0.0f, mInterpolatedPointBuffer.Num() );
                handle1->SetID( pointID++ );

                cubicSegmentPointArray.SetNumZeroed( 4 );
                cubicSegmentPointArray[0] = &mInterpolatedPointBuffer[vertex0->GetID()];
                cubicSegmentPointArray[1] = &mInterpolatedPointBuffer[handle0->GetID()];
                cubicSegmentPointArray[2] = &mInterpolatedPointBuffer[handle1->GetID()];
                cubicSegmentPointArray[3] = &mInterpolatedPointBuffer[vertex1->GetID()];

                mInterpolatedSegmentBuffer.Emplace( cubicSegment, cubicSegmentPointArray );
            }

            segment->SetID( segmentID++ );
        }
    }
}

TArray<FInterpolatedSegment>&
FInterpolatedPath::GetInterpolatedSegmentBuffer()
{
    return mInterpolatedSegmentBuffer;
}

FOdysseyVectorPath*
FInterpolatedPath::GetOriginalPath()
{
    return static_cast<FOdysseyVectorPath*>(mOriginalObject);
}
