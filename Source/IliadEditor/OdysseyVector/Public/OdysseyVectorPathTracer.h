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

//#include "OdysseyVectorPathBuilder.generated.h"

typedef struct _FTracerPoint
{
    FVector2D coords = FVector2D::ZeroVector;
    double radius;
    uint32 id;
    bool smooth;

    _FTracerPoint()
    {
        coords.X = coords.Y = radius = 0.0f;
        smooth = false;
    }

    _FTracerPoint( uint32 iID, double iX, double iY, double iRadius )
    {
        id = iID;
        coords.X = iX;
        coords.Y = iY;
        radius = iRadius;
        smooth = false;
    }
} FTracerPoint, FTracerRecord;

typedef struct _FTracerEdge
{
    FVector2D vector = FVector2D::ZeroVector;
    FVector2D p0 = FVector2D::ZeroVector;
    FVector2D p1 = FVector2D::ZeroVector;
    double radius0;
    double radius1;
    double length;
    uint32 id;

    _FTracerEdge()
    {
    }

    _FTracerEdge( uint32 iID, double iX0, double iY0, double iX1, double iY1, double iRadius0, double iRadius1 )
    {
        id = iID;

        p0.X = iX0;
        p0.Y = iY0;

        p1.X = iX1;
        p1.Y = iY1;

        radius0 = iRadius0;
        radius1 = iRadius1;

        vector = p1 - p0;

        length = vector.Length();

        if( length )
        {
            vector.Normalize();
        }
    }
} FTracerEdge;

typedef struct _FTracerBezier
{
    bool inited;
    double firstRecordRadius;
    double lastRecordRadius;
    uint32 firstRecordID;
    uint32 lastRecordID;
    uint32 firstEdgeID;
    uint32 lastEdgeID;
    FVector2D pt[4] = { FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector };

    _FTracerBezier()
    {
        inited = false;
    }
} FTracerBezier;

class ODYSSEYVECTOR_API FOdysseyVectorPathTracer
{
    public:
        ~FOdysseyVectorPathTracer();
        FOdysseyVectorPathTracer();

        FTracerBezier& GetBestBezier();
        FTracerBezier& GetRawBezier();
        void AttachPath( FOdysseyVectorPath* iCubicPath );
        FOdysseyVectorPath* GetPath();
        FOdysseyVectorSegment* Trace( FOdysseyVectorVertex* iStitchedVertex
                                    , double iWorldX
                                    , double iWorldY
                                    , double iRadius );
        bool MakeBezier( bool iForce );
        bool TestBezier( FVector2D iBezier[4] );
        void Init( FOdysseyVectorGroupPaint* iScene );
        std::vector<FTracerPoint>& GetPointBuffer();
        std::vector<FTracerRecord>& GetRecordBuffer();
        std::vector<FTracerEdge>& GetEdgeBuffer();
        FOdysseyVectorSegment* Flush( FOdysseyVectorVertex* iPreviousVertex
                                    , FOdysseyVectorVertex* iEndVertex );
        FOdysseyVectorSegment* CommitSegment( FOdysseyVectorVertex* iPreviousVertex
                                            , FOdysseyVectorVertex* iEndVertex );
        FOdysseyVectorVertex* CommitVertex( bool iIsHandleAligned );
        void Reset();
        void ClearPointsTo( uint32 iPointID );
        void ClearTo( uint32 iRecordID, uint32 iEdgeID );
        void AdjustBezier( FVector2D iBezier[4], double iEdgeChainLength );
        void AdjustBezierHandle( FVector2D iBezier[4]
                               , FVector2D& expectedPoint
                               , FVector2D& sampledPoint
                               , uint32 iAt );
        FVector2D GetSamplePointAtParameter( double iEdgeChainLength, double iAt );
        double GetEdgeChainLength();
        void SetDotLimit( double iDotLimit );
        void SetTracingWidth( double iTracingWidth );
        FBox2D GetRedrawRect();
        bool SetupAlignment( FOdysseyVectorSegment* Segment0
                           , FOdysseyVectorVertex* Vertex
                           , FOdysseyVectorSegment* Segment1 );

    private:
        double mDotLimit;
        uint32 mPointID;
        double mSampleDistance;
        double mTracingWidth;
        std::vector<FTracerPoint> mPointBuffer;
        std::vector<FTracerRecord> mRecordBuffer;
        std::vector<FTracerEdge> mEdgeBuffer;
        FVector2D mSmoothVector = FVector2D::ZeroVector;
        FTracerBezier mCandidateBezier;
        FTracerBezier mBestBezier;
        FTracerBezier mRawBezier;
        FOdysseyVectorPath* mCubicPath;
        uint32 mWidth, mHeight;
};
