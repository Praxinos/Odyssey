// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include <blend2d.h>
#include <Core/Core.h>
#include <Image/Block.h>

#include "OdysseyVectorVertex.h"
#include "OdysseyVectorSegment.h"
#include "OdysseyVectorHandleSegment.h"
#include "OdysseyVectorIntersection.h"
#include "OdysseyVectorOffsetCurveCubic.h"

class FOdysseyVectorPathCubic;

class ODYSSEYVECTOR_API FOdysseyVectorSegmentCubic : public FOdysseyVectorSegment
{
    private:
        static const uint32 mStaticClass = 0xccff2d66 ; // value is crc32 FOdysseyVectorSegmentCubic

    public:
        static uint32 StaticClass() { return mStaticClass; };
        virtual uint32 GetClass() override { return mStaticClass; };
        virtual bool HasBaseClass( uint32 iBaseClassID ) override;

    public:
        virtual ~FOdysseyVectorSegmentCubic();

       /**
         * @brief function to allocate a new cubic segment.
         * @param iPath the path this segment belongs to
         * @param iVertex0
         * @param iVertex1
         * @return a pointer to the newly created segment
         */
        FOdysseyVectorSegmentCubic ( FOdysseyVectorObject* iOwner
                                   , FOdysseyVectorVertex* iVertex0
                                   , FOdysseyVectorVertex* iVertex1
                                   , bool iNeedWidth );

       /**
         * @brief function to allocate a new cubic segment
         * @param iOwner the path this segment belongs to
         * @param iVertex0
         * @param iCtrlPoint0x
         * @param iCtrlPoint0y
         * @param iCtrlPoint1x
         * @param iCtrlPoint1y
         * @param iVertex1
         * @return a pointer to the newly created segment
         */
        FOdysseyVectorSegmentCubic( FOdysseyVectorObject* iOwner
                                  , FOdysseyVectorVertex* iVertex0
                                  , double iCtrlPoint0x
                                  , double iCtrlPoint0y
                                  , double iCtrlPoint1x
                                  , double iCtrlPoint1y
                                  , FOdysseyVectorVertex* iVertex1
                                  , bool iNeedsWidth );

        void Smooth( double iLimitAngleInRadians );

       /**
         * @brief Init a cubic segment.
         * @param iVertex0
         * @param iVertex1
         */
        void Init( FOdysseyVectorVertex* iVertex0
                 , FOdysseyVectorVertex* iVertex1 );

       /**
         * @brief Init a cubic segment.
         * @param iVertex0
         * @param iCtrlPoint0x
         * @param iCtrlPoint0y
         * @param iCtrlPoint1x
         * @param iCtrlPoint1y
         * @param iVertex1
         */
        void Init( FOdysseyVectorVertex* iVertex0
                 , double iCtrlPoint0x
                 , double iCtrlPoint0y
                 , double iCtrlPoint1x
                 , double iCtrlPoint1y
                 , FOdysseyVectorVertex* iVertex1 );

       /**
         * @brief Draw the cubic segment
         * @param iRoi the region-of-interest
         */
        virtual void Draw( BLContext* iBLContext, FOdysseyVectorEngine* iVectorEngine ) override;

        virtual void DrawStructure( BLContext* iBLContext, FOdysseyVectorObject* iParentObject, bool iWorld ) override;

       /**
         * @brief Update cached data for this segment.
         */
        virtual void Update( EOdysseyVectorUpdateFlags InUpdateFlags ) override;

        virtual FVector2D GetHandleVector( uint32 iHandleID, bool iNormalize ) override;
        virtual FVector2D GetHandleVector( FOdysseyVectorVertex* iVertex, bool iNormalize ) override;

        void UpdateBoundingBox();

       /**
         * @brief Test if point at coordinates iX and iY hits the segment. Test is based on cached polygons.
         * @param iX
         * @param iY
         * @param iRadius ignored.
         */
        virtual bool Pick( double iX, double iY, double iRadius ) override;
        virtual bool Pick( const BLImageData& iMaskData ) override;

       /**
         * @brief Increase the polygon cache.
         * @param Increase cache by iSize.
         */
        void IncreasePolygonCache( uint32 iSize );

       /**
         * @brief Reset the polygon cache.
         */
        void ResetPolygonCache();

       /**
         * @brief Test whether or not this segment is close to the coordinates passed as parameter
         * @param iLocalX X-coordinate (in local system)
         * @param iLocalY Y-coordinate (in local system)
         * @param iDistanceTolerance the maximum distance to the segment
         * @param oSmallestDistance the smallest distance that was tested. Valid only if return value equals true.
         * @return true or false
         */
        virtual bool ProximityTest( double iLocalX
                                  , double iLocalY
                                  , double iDistanceTolerance
                                  , double& oSmallestDistance ) override;

       /**
         * @brief Intersect this cubic segment with another cubic segment. They MUST have the same coordinate system.
         * @param iTolerance a maximum distance to consider an almost-hit as a hit.
         * @param iIntersectionArray array that receives the created intersections.
         */
        //virtual uint32 Intersect( FOdysseyVectorSegment* iOther
                                //, double iTolerance
                               // , TArray<FOdysseyVectorIntersection*>& iIntersectionArray ) override;

       /**
         * @brief Builds the variable thickness segment (stores values into polygon cache).
         */
        void BuildVariable( uint32 iMinRecurse
                          , uint32 iMaxRecurse
                          , double& oXmin
                          , double& oYmin
                          , double& oXmax
                          , double& oYmax );

        FVector2D GetVectorAtEnd( bool iNormalize );
        FVector2D GetVectorAtStart( bool iNormalize );

       /**
         * @brief Get a handle (a control point).
         * @param iCtrlPointNum index of the handle (0 or 1).
         * @return a pointer to the requested handle.
         */
        virtual FOdysseyVectorHandleSegment* GetHandle( int iCtrlPointNum ) override;

       /**
         * @brief Get a handle (a control point).
         * @param iAssociatedVertex vertex associated to the handle.
         * @return a pointer to the requested handle.
         */
        virtual FOdysseyVectorHandleSegment* GetHandle( FOdysseyVectorVertex* iAssociatedVertex ) override;

       /**
         * @brief Get coordinates on the segment at parameter t.
         * @param t between 0.0 and 1.0.
         * @return coordinates at t.
         */
        virtual FVector2D GetPointAt( double t ) override;

       /**
         * @brief Get a vector tangent to the segment at parameter t.
         * @param t between 0.0 and 1.0.
         * @return vector at t.
         */
        virtual FVector2D GetTangentAt( double t, bool iNormalize ) override;

       /**
         * @brief Cut the segment with a straight line segment passed as parameter.
         * If the cut succeeds, it creates new vertices and new segments and stores them to
         * output arrays oNewVertexArray and oNewSegmentArray.
         * @param linePoint0
         * @param linePoint1
         * @param oNewVertexArray
         * @param oNewSegmentArray
         * @return true if there was a cut, false otherwise.
         */
        bool Cut( const FVector2D& linePoint0
                , const FVector2D& linePoint1
                , TArray<FOdysseyVectorVertex*>& oNewVertexArray
                , TArray<FOdysseyVectorSegment*>& oNewSegmentArray );

       /**
         * @brief Extract a cubic segment from this cubic segment. For T values 0.0 or 1.0, new vertices are not allocated
         * and current ones are reused. Other than that, it creates new vertices and stores them in oNewVertexArray.
         * Radii are interpolated.
         * @param iFromT
         * @param iToT
         * @return a pointer to the newly created segment.
         */
        virtual FOdysseyVectorSegment* Sample( double iFromT
                                             , double iToT
                                             , TArray<FOdysseyVectorVertex*>& oNewVertexArray ) override;

        virtual FOdysseyVectorSegmentCubic* Extract( FOdysseyVectorObject* NewSegmentOwner
                                                   , FOdysseyVectorVertex* NewSegmentVertex0
                                                   , double T0
                                                   , FOdysseyVectorVertex* NewSegmentVertex1
                                                   , double T1 ) override;


        virtual FVector2D GetVectorFromVertex( FOdysseyVectorVertex* iVertex, bool iNormalize ) override;
        FVector2D* GetBezier();


        FOdysseyVectorOffsetCurveCubic* GetOffsetCurve( uint32 iID );
        virtual FVector2D GetOffsetPoint( uint32 iSide, double iT ) override;
        uint32 CompareBezier( FOdysseyVectorSegmentCubic* iOtherCubicSegment );

        virtual void Split( const FVector2D& iPoint
                          , double iPoinT
                          , TArray<FOdysseyVectorVertex*>& oNewVertexArray
                          , TArray<FOdysseyVectorSegment*>& oNewSegmentArray ) override;

    private:
        // static
        static void GetOffsetPoints( FVector2D& iPoint0
                                   , FVector2D& iPoint1
                                   , FVector2D& iPoint2
                                   , FVector2D& iPoint3
                                   , double iRadius0
                                   , double iRadius3
                                   , double iSampleT
                                   , FVector2D* oPointOut0
                                   , FVector2D* oPointOut1 );

        void BuildVariableAdaptive( FOdysseyVectorPoint* iFromPoint
                                  , FOdysseyVectorPoint* iToPoint
                                  , double  iFromT
                                  , double  iToT
                                  , double  iRadiusFrom
                                  , double  iRadiusTo
                                  , FVector2D iBezier[4]
                                  , uint32 iRecurseDepth
                                  , uint32 iMinRecurse
                                  , uint32 iMaxRecurse
                                  , double iPressureTolerance
                                  , TArray<FOdysseyVectorPoint>& iSubPointBuffer
                                  , TArray<FSegmentSubLine>& iSubLineBuffer );
        /**
         * @brief Tell if the pressure profile strays from the line between two points of the curve
         * @param iFromT the parameter at the start of the interval
         * @param iToT the parameter at the end of the interval
         * @param iRadiusFrom the radius at the start of the interval
         * @param iRadiusTo the radius at the end of the interval
         * @param iTolerance the radius gap allowed
         * @return true if a radius of the profile inside the interval is further than iTolerance from the line
         */
        bool HasPressureVariation( double iFromT
                                 , double iToT
                                 , double iRadiusFrom
                                 , double iRadiusTo
                                 , double iTolerance );
        void PrepareOffsetBeziers( double iSegmentStartRadius
                                 , double iSegmentEndRadius
                                 , FOdysseyVectorBezierFragment& iFragment
                                 , FOdysseyVectorBezierFragment& oFragment0
                                 , FOdysseyVectorBezierFragment& oFragment1 );
        void BuildOffsetCurves();
        void BuildOffsetCurvesRecursive( FVector2D iBezier[4]
                                       , double iDotLimit
                                       , double iFromT
                                       , double iToT
                                       , uint32 iMinRecurse
                                       , uint32 iMaxRecurse
                                       , uint32 iCurrentRecurse
                                       , TArray<FOdysseyVectorBezierFragment>& oBezierFragmentArray );
        double ThickenFraction( FOdysseyVectorFraction* iFraction
                              , double iStartU
                              , double& oXmin
                              , double& oYmin
                              , double& oXmax
                              , double& oYmax );
        void SmoothOffsetCurves( TArray<FOdysseyVectorBezierFragment>& iGuideBezierFragmentArray );

    protected:
        FOdysseyVectorOffsetCurveCubic mOffsetCurve[2];
        FVector2D mBezier[4] = { FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector };
        FOdysseyVectorHandleSegment mCtrlPoint[2];
        BLPath mBLPath;
};
