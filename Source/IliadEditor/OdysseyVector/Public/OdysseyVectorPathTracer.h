// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include <blend2d.h>
#include <Core/Core.h>
#include <Image/Block.h>

#include "OdysseyVectorObject.h"
#include "OdysseyVectorSegment.h"
#include "OdysseyVectorPath.h"

class FOdysseyVectorSegmentCubic;

class ODYSSEYVECTOR_API FOdysseyVectorPathTracer
{
public:
    // positions are in world coordinates
    struct FTracerPoint
    {
        FVector2D Position;
        double Radius;

        FTracerPoint()
            : Position( FVector2D::ZeroVector )
            , Radius( 0.0 )
        {
        }

        FTracerPoint( const FVector2D& InPosition
                    , double InRadius )
            : Position( InPosition )
            , Radius( InRadius )
        {
        }
    };

    typedef struct FTracerPoint FTracerRecord;

    struct FTracerEdge
    {
        FTracerRecord P0;
        FTracerRecord P1;
        FVector2D Vector;
        double Length;

        FTracerEdge( const FTracerRecord& InP0
                   , const FTracerRecord& InP1 )
            : P0( InP0 )
            , P1( InP1 )
            , Vector( P1.Position - P0.Position )
            , Length( Vector.Length() )
        {
            Vector.Normalize();
        }
    };

    struct FTracerBezier
    {
        bool bInited;
        // the bezier was fitted on RecordBuffer[FirstRecordIndex .. LastRecordIndex]
        int32 FirstRecordIndex;
        int32 LastRecordIndex;
        FVector2D Points[4];

        FTracerBezier()
            : bInited( false )
            , FirstRecordIndex( 0 )
            , LastRecordIndex( 0 )
            , Points{ FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector }
        {
        }
    };

public:
    ~FOdysseyVectorPathTracer();
    FOdysseyVectorPathTracer();

public:
    FTracerBezier& GetBestBezier();
    void AttachPath( FOdysseyVectorPath* InCubicPath );
    FOdysseyVectorPath* GetPath();
    FOdysseyVectorSegmentCubic* Trace( FOdysseyVectorVertex* StartingVertex
                                     , FOdysseyVectorSegmentCubic* CurrentCubicSegment
                                     , const FVector2D& Position
                                     , double Radius );
    bool TestBezierSamples( FVector2D Bezier[4]
                          , uint32 Samples );
    bool TestBezier( FOdysseyVectorSegment* PreviousSegment
                   , FOdysseyVectorVertex* FirstVertex
                   , FVector2D OutBezier[4] );
    void Init( FOdysseyVectorGroupPaint* Scene );
    TArray<FTracerPoint>& GetPointBuffer();
    TArray<FTracerRecord>& GetRecordBuffer();
    TArray<FTracerEdge>& GetEdgeBuffer();
    FOdysseyVectorSegment* Flush( FOdysseyVectorVertex* EndVertex );
    FOdysseyVectorSegmentCubic* CreateCubicSegment( FOdysseyVectorVertex* StartingVertex
                                                  , FOdysseyVectorVertex* EndingVertex );
    void ExportBestBezier( FOdysseyVectorSegmentCubic* CubicSegment );
    void ExportPressureProfile( FOdysseyVectorSegment* Segment );
    void CommitBestBezier( FOdysseyVectorSegmentCubic* CubicSegment );
    FOdysseyVectorVertex* CommitVertex( const FTracerRecord& CommitRecord );
    void Reset();
    void AdjustBezier( FVector2D Bezier[4], double EdgeChainLength );
    FVector2D GetSamplePointAtParameter( double EdgeChainLength, double At );
    double GetEdgeChainLength();
    void SetDotLimit( double InDotLimit );
    void SetTracingWidth( double InTracingWidth );
    void SetRecordPressureProfile( bool bInRecordPressureProfile );

private:
    // the tracer works in world coordinates, the path in local coordinates
    FVector2D GetLocalPosition( const FVector2D& Position );
    double GetLocalRadius( double Radius );

private:
    double DotLimit;
    double SampleDistance;
    double TracingWidth;
    bool bRecordPressureProfile;
    TArray<FTracerPoint> PointBuffer;
    TArray<FTracerRecord> RecordBuffer;
    TArray<FTracerEdge> EdgeBuffer;
    FTracerBezier BestBezier;
    FOdysseyVectorPath* CubicPath;
};
