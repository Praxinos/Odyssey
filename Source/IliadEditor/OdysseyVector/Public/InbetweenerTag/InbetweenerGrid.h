// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include <set>
#include <ULIS>
#include <blend2d.h>
#include <Core/Core.h>
#include <Image/Block.h>

// MACRO check exists in Unreal and conflicts with another one defined in Eigen. We temporarily undefine it.
#pragma push_macro("check")
#undef check

#include <Eigen/Geometry>
#include <Eigen/SparseCore>
#include <Eigen/SparseLU>

#pragma pop_macro("check")

#include "InbetweenerTrajectory.h"
#include "InbetweenerPoint.h"
#include "InbetweenerQuad.h"
#include "InbetweenerChart.h"
#include "OdysseyVectorObjectEnums.h"

class FOdysseyVectorTagInbetweener;
class FInterpolatedPoint;
class FInterpolatedPath;
class FInterpolatedObject;
struct FInbetweenerDrawing;
class FInbetweenerBreakdown;
struct FOdysseyVectorTagInbetweenerInvalidationFlags;

typedef Eigen::Triplet<double> TripletD;

class ODYSSEYVECTOR_API FInbetweenerGrid
{
    public:
        virtual ~FInbetweenerGrid();
        FInbetweenerGrid( FInbetweenerBreakdown* iBreakdown );

        /**
         * @brief Build the grid.
         */
        void Make( bool iInvalidate );

        /**
         * @brief Build the grid.
         * @param iSourcePositionBuffer source position of the points in the grid. Can be empty.
         * @param iTargetPositionBuffer target position of the points in the grid. Can be empty.
         */
        virtual void Make( const TArray<FVector2D>& iTargetPositionBuffer
                         , bool iInvalidate );

        /**
         * @brief Deform the paths passed as parameter.
         * @param iInbetweenIndex Inbetween index
         */
        void DeformObjects( FInbetweenerChart::Inbetween *iInbetween
                          , eInbetweenerPointPositionType iPositionType );

        void DeformPoints( FInterpolatedObject* iInterpolatedObject
                         , FInbetweenerChart::Inbetween *iInbetween
                         , eInbetweenerPointPositionType iPositionType );

        /**
         * @brief Get the quad the coords passed as parameter fit within.
         * @param iLocalCoords coords for testing hits.
         * @return the quad index that hits the coords passed as parameter. -1 if none.
         */
        int GetQuadIndex( const FVector2D& iLocalCoords );

        /**
         * @brief Map paths to the grid according to the needs of the grid
         */
        virtual void MapInterpolatedObjects();

        /**
         * @brief Get the quad buffer
         * @return a reference to the quad buffer
         */
        TArray<FInbetweenerQuad>& GetQuadBuffer();

        /**
         * @brief Get the point buffer
         * @return a reference to the point buffer
         */
        TArray<FInbetweenerPoint>& GetPointBuffer();

        /**
         * @brief Get the grid's geometry
         * @param oGeometry returned positions
         * @param iPositionType position type (source, target, interp, deform)
         */
        void GetGeometry( TArray<FVector2D>& oGeometry
                        , eInbetweenerPointPositionType iPositionType );

        /**
         * @brief Set the grid's geometry
         * @param oGeometry positions to set
         * @param iPositionType position type (source, target, interp, deform)
         */
        void SetGeometry( const TArray<FVector2D>& iGeometry
                        , eInbetweenerPointPositionType iPositionType
                        , bool iInvalidate );

        FInbetweenerBreakdown* GetBreakdown();
        const FBox2D& GetTargetBBox();
        const FBox2D& GetSourceBBox();

        void UpdateBBox( EOdysseyVectorUpdateFlags InUpdateFlags
                       , const FOdysseyVectorTagInbetweenerInvalidationFlags& iTagInvalidationFlags );
        void UpdateCenterOfMass( EOdysseyVectorUpdateFlags InUpdateFlags
                               , const FOdysseyVectorTagInbetweenerInvalidationFlags& iTagInvalidationFlags );
        void ResetDeformation( bool iInvalidate );

        bool ComputeARAPInterpolation( FInbetweenerChart::Inbetween* iInbetween
                                     , bool useRigidTransform );
        void PrecomputeARAPInterpolation();
        void Invalidate( uint32 iInvalidationFlags );

    protected:
        FVector2D GetCenterOfMass( eInbetweenerPointPositionType iPositionType );
        FBox2D GetBBox( eInbetweenerPointPositionType iPositionType );
        virtual FVector2D DeformPoint( FInterpolatedPoint* iInterpolatedPoint
                                     , eInbetweenerPointPositionType iPositionType );
        static void SquareBBox( FBox2D& iBBox );


    // ARAP interpolation (do not confuse with ARAP deformation)
    // applies to all types of grid.
    protected:
        void ComputePStar( FInbetweenerPoint* iTriangle[3]
                         , int triRow
                         , eInbetweenerPointPositionType iPositionType
                         , std::vector<TripletD>& PTriplets );
        void ComputeJAM( FInbetweenerPoint* iTriangle[3]
                       , bool iInverseOrientation
                       , Eigen::Matrix2d& iA );
        void ComputeQuadA( FInbetweenerQuad* iQuad
                         , Eigen::MatrixXd& iAt
                         , int &i
                         , float iT
                         , bool iInverseOrientation );
        double PolarDecomp( Eigen::Matrix2d &A, Eigen::Matrix2d &S );
        void GetValidRouteArray( TArray<FInbetweenerRoute*>& oValidRouteArray );

    public:
        static const uint32 INVALIDATE_SOURCECENTEROFMASS = ( 1LL <<  0 );
        static const uint32 INVALIDATE_TARGETCENTEROFMASS = ( 1LL <<  1 );
        static const uint32 INVALIDATE_SOURCEBBOX         = ( 1LL <<  2 );
        static const uint32 INVALIDATE_TARGETBBOX         = ( 1LL <<  3 );
        static const uint32 INVALIDATE_SOURCE             = ( INVALIDATE_SOURCECENTEROFMASS | INVALIDATE_SOURCEBBOX );
        static const uint32 INVALIDATE_TARGET             = ( INVALIDATE_TARGETCENTEROFMASS | INVALIDATE_TARGETBBOX );

    protected:
        FInbetweenerBreakdown* mBreakdown;
        TArray<FInbetweenerPoint> mPointBuffer;
        TArray<FInbetweenerQuad> mQuadBuffer;

    // ARAP interpolation (do not confuse with ARAP deformation)
    protected:
        uint32 mInvalidationFlags;
        // center of mass of the lattice in its reference and target positions
        FVector2D mSourceCenterOfMass = FVector2D::ZeroVector;
        FVector2D mTargetCenterOfMass = FVector2D::ZeroVector;
        // Matrices for ARAP interpolation
        Eigen::SparseMatrix<double, Eigen::ColMajor> mPt;
        Eigen::SparseLU<Eigen::SparseMatrix<double, Eigen::ColMajor>, Eigen::COLAMDOrdering<int>> mLU;
        Eigen::VectorXd mW;
        double mQuadArea;
        FBox2D mSourceBBox = FBox2D( ForceInit );
        FBox2D mTargetBBox = FBox2D( ForceInit );
        FBox2D mGridBBox = FBox2D( ForceInit );
        bool bARAPPrecomputeSucceded;
};
