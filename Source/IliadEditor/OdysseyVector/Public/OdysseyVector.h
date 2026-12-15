// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include <ULIS>
#include <blend2d.h>

namespace FOdysseyVector
{
    ODYSSEYVECTOR_API void PrintMatrix( char* name, BLMatrix2D& matrix );
    ODYSSEYVECTOR_API void MatrixMultiply( const BLMatrix2D& iA, const BLMatrix2D& iB, BLMatrix2D& oOut );
    ODYSSEYVECTOR_API void ExtractTransformations( const BLMatrix2D &iMatrix
                                                 , double* iTranslationX
                                                 , double* iTranslationY
                                                 , double* iRotation
                                                 , double* iScalingX
                                                 , double* iScalingY
                                                 , double* iSkewX
                                                 , double* iSkewY
                                                 , bool iDegree );

    ODYSSEYVECTOR_API bool IntersectSegment( const FVector2D& line0p0
                                                   , const FVector2D& line0p1
                                                   , const FVector2D& line1p0
                                                   , const FVector2D& line1p1
                                                   , double* line0t
                                                   , double* line1t );

    ODYSSEYVECTOR_API double Cross2D( const FVector2D& iA, const FVector2D &iB );

    ODYSSEYVECTOR_API double DistanceToSegment( const FVector2D& iPt
                                              , const FVector2D& iSegmentP0
                                              , const FVector2D& iSegmentP1
                                              , double& oDistance );

    ODYSSEYVECTOR_API void ChordLengthParameterize( const std::vector<FVector2D>& iPointBuffer
                                                  , const FVector2D* iFirstRecord
                                                  , const FVector2D* iLastRecord
                                                  , std::vector<double>& oUBuffer );

    ODYSSEYVECTOR_API void GenerateBezier( const std::vector<FVector2D>& iPointBuffer
                                         , const FVector2D* iFirstRecord
                                         , const FVector2D* iLastRecord
                                         , const std::vector<double>& uPrime
                                         , const FVector2D& iLeftTangent
                                         , const FVector2D& iRightTangent
                                         , FVector2D oBezierOut[4] );

    // This is a constrained version of a segment-to-point proximity test.
    // It means that if the projection of the point on the segment is beyond limits,
    // it will remain within limits (0.0f) or (1.0f). On the figure below, x would be at t=0.0
    //
    //                    ° (point)
    //     segment        |
    // 1______________0   x (proj. point will also be at t = 0.0,
    //                       even though it is outside the segment)
    //
    ODYSSEYVECTOR_API double DistanceToSegmentConstrained( const FVector2D& iPt
                                                         , const FVector2D& iSegmentP0
                                                         , const FVector2D& iSegmentP1
                                                         , double&         oDistance );
    ODYSSEYVECTOR_API double CubicBezierHitTest( const FVector2D& iPt
                                               , const FVector2D& iBezier0
                                               , const FVector2D& iBezier1
                                               , const FVector2D& iBezier2
                                               , const FVector2D& iBezier3
                                               , uint32 iDivisions
                                               , double iMinDistance );
    ODYSSEYVECTOR_API double QuadraticBezierHitTest( const FVector2D& iPt
                                                   , const FVector2D& iBezier0
                                                   , const FVector2D& iBezier1
                                                   , const FVector2D& iBezier2
                                                   , uint32 iDivisions
                                                   , double iMinDistance );

    ODYSSEYVECTOR_API void BezierExtract( const FVector2D& iP0
                                        , const FVector2D& iP1
                                        , const FVector2D& iP2
                                        , const FVector2D& iP3
                                        , double fromT
                                        , double toT
                                        , FVector2D& oP0
                                        , FVector2D& oP1
                                        , FVector2D& oP2
                                        , FVector2D& oP3 );

    ODYSSEYVECTOR_API bool PickBezier( const FVector2D iWorldBezier[4]
                                     , const FBox2D& iMaskRect
                                     , const uint8* iPixelData
                                     , uint32 iStride );

    ODYSSEYVECTOR_API double GetCubicBezierApproximateLength( const FVector2D iBezier[4]
                                                       , uint32 iDivisions );

    ODYSSEYVECTOR_API double GetCubicBezierApproximateLength( const FVector2D iBezier[4]
                                                            , uint32 iDivisions
                                                            , std::vector<double>* oDivisionLengthBuffer );
    ODYSSEYVECTOR_API double GetQuadraticBezierApproximateLength( const FVector2D iBezier[4]
                                                                , uint32 iDivisions );

    ODYSSEYVECTOR_API double GetQuadraticBezierApproximateLength( const FVector2D iBezier[4]
                                                                , uint32 iDivisions
                                                                , std::vector<double>* oDivisionLengthBuffer
                                                                , std::vector<FVector2D>* oDivisionPointBuffer );


    ODYSSEYVECTOR_API FVector2D MapPoint( const BLMatrix2D& iMatrix
                                        , const FVector2D& iPoint );
    ODYSSEYVECTOR_API FVector2D MapPoint( const BLMatrix2D& iMatrix
                                        , double iX
                                        , double iY );
    ODYSSEYVECTOR_API FVector2D MapVector( const BLMatrix2D& iMatrix
                                         , const FVector2D& iPoint );
    ODYSSEYVECTOR_API FBox2D MapRect( const BLMatrix2D& iMatrix
                                    , const FBox2D& iRect );
    bool ProjectPoint( const FVector2D& iPt
                     , const FVector2D& iSegmentP0
                     , const FVector2D& iSegmentP1
                     ,       FVector2D& oProjected );

    ODYSSEYVECTOR_API void FitCurve( const std::vector<FVector2D>& iPointBuffer
                                   , double iError
                                   , std::function<void ( const std::vector<FVector2D>&
                                                        , double
                                                        , double )> iFunction );

}

/*
#include "OdysseyVectorAnimationCell.h"
#include "OdysseyVectorPolygon.h"
#include "OdysseyVectorBrush.h"
#include "OdysseyVectorTag.h"
#include "OdysseyVectorTagInbetweener.h"
#include "OdysseyVectorSharedEnv.h"
#include "OdysseyVectorObject.h"
#include "OdysseyVectorPoint.h"
#include "OdysseyVectorHandleSegment.h"
#include "OdysseyVectorVertex.h"
#include "OdysseyVectorVertexIntersection.h"
#include "OdysseyVectorSection.h"
#include "OdysseyVectorLine.h"
#include "OdysseyVectorLink.h"
#include "OdysseyVectorBucket.h"
#include "OdysseyVectorSegment.h"
#include "OdysseyVectorSegmentCubic.h"
#include "OdysseyVectorRectangle.h"
#include "OdysseyVectorGroup.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorCycle.h"
#include "OdysseyVectorPath.h"
#include "OdysseyVectorPathTracer.h"
#include "OdysseyVectorEllipse.h"
#include "OdysseyVectorEngine.h"
*/
