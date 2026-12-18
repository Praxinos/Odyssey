// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include <set>
#include <ULIS>
#include <blend2d.h>
#include <Core/Core.h>
#include <Image/Block.h>

#include "OdysseyVectorTag.h"

#include "InbetweenerTag/InbetweenerGrid.h"
#include "InbetweenerTag/InbetweenerGridFFD.h"
#include "InbetweenerTag/InbetweenerGridARAP.h"
#include "InbetweenerTag/InbetweenerChart.h"
#include "InbetweenerTag/InbetweenerDrawing.h"
#include "InbetweenerTag/InbetweenerPoint.h"
#include "InbetweenerTag/InbetweenerQuad.h"
#include "InbetweenerTag/InbetweenerRoute.h"
#include "InbetweenerTag/InbetweenerBreakdown.h"
#include "InbetweenerTag/InterpolatedPoint.h"
#include "InbetweenerTag/InterpolatedSegment.h"
#include "InbetweenerTag/InterpolatedPath.h"
#include "InbetweenerTag/InterpolatedGroupPaint.h"

#include "OdysseyVectorTagInbetweener.generated.h"

class FOdysseyVectorObject;
class FOdysseyVectorGroupPaint;
class FOdysseyVectorPoint;
class FOdysseyVectorSegment;
class FOdysseyVectorSegmentCubic;
class FOdysseyVectorPath;
class FOdysseyVectorLayer;
class IOdysseyVectorCell;
class FOdysseyVectorEngine;

UENUM()
enum class eInbetweenerGridType : uint8
{
    FFD = 0,
    ARAP = 1
};

UENUM()
enum class eInbetweenerInterpolationType : uint8
{
    Linear = 0,
    ARAP = 1
};

UENUM()
enum class eInbetweenerInterpolationDirection : int8
{
    Forward  = 1,
    Backward = -1
};

/** Invalidation flags of the inbetweener tag */
struct ODYSSEYVECTOR_API FOdysseyVectorTagInbetweenerInvalidationFlags : public FOdysseyVectorTagInvalidationFlags
{
    typedef FOdysseyVectorTagInvalidationFlags Super;

public:
    static const uint32 StaticClass() { return 0xbb1f782f; }; // value is crc32 FOdysseyVectorTagInbetweenerInvalidationFlags
    virtual uint32 GetClass() override { return StaticClass(); };
    virtual bool HasBaseClass( uint32 BaseClass ) const override;

public:
    virtual FOdysseyVectorTagInbetweenerInvalidationFlags& AND( const FOdysseyVectorTagInvalidationFlags& RHS ) override;
    virtual FOdysseyVectorTagInbetweenerInvalidationFlags& OR( const FOdysseyVectorTagInvalidationFlags& RHS ) override;
    virtual FOdysseyVectorTagInbetweenerInvalidationFlags& SetAll() override;
    virtual FOdysseyVectorTagInbetweenerInvalidationFlags& Clear() override;
    virtual bool HasAny() override;

public:
    FOdysseyVectorTagInbetweenerInvalidationFlags& SetMatrix()            { Matrix            = 1; return *this; };
    FOdysseyVectorTagInbetweenerInvalidationFlags& SetMap()               { Map               = 1; return *this; };
    FOdysseyVectorTagInbetweenerInvalidationFlags& SetBuffers()           { Buffers           = 1; return *this; };
    FOdysseyVectorTagInbetweenerInvalidationFlags& SetSpacing()           { Spacing           = 1; return *this; };
    FOdysseyVectorTagInbetweenerInvalidationFlags& SetGridType()          { GridType          = 1; return *this; };
    FOdysseyVectorTagInbetweenerInvalidationFlags& SetInterpolationType() { InterpolationType = 1; return *this; };
    FOdysseyVectorTagInbetweenerInvalidationFlags& SetCells()             { Cells             = 1; return *this; };
    FOdysseyVectorTagInbetweenerInvalidationFlags& SetRoutes()            { Routes            = 1; return *this; };
    FOdysseyVectorTagInbetweenerInvalidationFlags& SetBreakdownList()     { BreakdownList     = 1; return *this; };
    FOdysseyVectorTagInbetweenerInvalidationFlags& SetChartHUD()          { ChartHUD          = 1; return *this; };

public:
    uint32 Matrix            : 1 = 0;
    uint32 Map               : 1 = 0;
    uint32 Buffers           : 1 = 0;
    uint32 Spacing           : 1 = 0;
    uint32 GridType          : 1 = 0;
    uint32 InterpolationType : 1 = 0;
    uint32 Cells             : 1 = 0;
    uint32 Routes            : 1 = 0;
    uint32 BreakdownList     : 1 = 0;
    uint32 ChartHUD          : 1 = 0;
};

class ODYSSEYVECTOR_API FOdysseyVectorTagInbetweener : public FOdysseyVectorTag
{
    private:
        static const uint32 mStaticClass =  0x7cf60edf; // value is crc32 FOdysseyVectorTagInbetweener

    public:
        static uint32 StaticClass() { return mStaticClass; };
        virtual uint32 GetClass() { return mStaticClass; };

        virtual ~FOdysseyVectorTagInbetweener();
        FOdysseyVectorTagInbetweener( FOdysseyVectorObject* iOwnerObject
                                    , uint32 iNumCellX
                                    , uint32 iNumCellY
                                    , eInbetweenerGridType iGridType  );

        /**
         * @brief Draw the tag to the Blend2D context passed as parameter
         * @param iBLContext The Blend2D context to draw to
         * @param iInvalidationArea
         * @param iAncestorsOpacity The cumulated opacity from parent objects
         * @param iDrawingFlags drawing flags
         */
        virtual void Draw( BLContext* iBLContext
                         , FOdysseyVectorEngine* iEngine
                         , const FBox2D& iInvalidationArea
                         , double iAncestorsOpacity
                         , uint64 iDrawingFlags ) override;

        /**
         * @brief Draw the object to the Blend2D context passed as parameter
         *        Note: This is called when the tag is dran as a shared tag. The current scene
         *        may therefore NOT be the top level object
         * FOdysseyVectorCell* iCurrentCell current cell in which to draw the tag
         * @param iBLContext The Blend2D context to draw to
         * @param iInvalidationArea
         * @param iAncestorsOpacity The cumulated opacity from parent objects
         * @param iDrawingFlags drawing flags
         */
        virtual void Draw( FOdysseyVectorCell* iDisplayedCell
                         , BLContext* iBLContext
                         , FOdysseyVectorEngine* iEngine
                         , const FBox2D& iInvalidationArea
                         , double iAncestorsOpacity
                         , uint64 iDrawingFlags ) override;

        /**
         * @brief Add a trajectory
         * @param iLocalCoords X and Y coords at which to create the trajectory
         * @return the newly created trajectory or nullptr if coords are outside the grid.
         */
        //FInbetweenerTrajectory* AddTrajectory( const FVector2D& iLocalCoords );

        /**
         * @brief Add a trajectory
         * @param iTrajectory a pointer to the added trajectory.
         */
        //void AddTrajectory( FInbetweenerTrajectory* iTrajectory );

        /**
         * @brief Remove all trajectories
         */
        //void RemoveAllTrajectories();

        /**
         * @brief Remove a trajectory
         * @param iTrajectory a pointer to the trajectory that must be removed.
         */
        //void RemoveTrajectory( FInbetweenerTrajectory* iTrajectory );

        /**
         * @brief Reset the target grid
         */
        void ResetGrid();

        /**
         * @brief Get the number of inbetween
         * @return the number of inbetween
         */
        uint32 GetLength();

        /**
         * @brief Get the spacing chart
         * @return a reference to the spacing chart
         */
        //FInbetweenerChart& GetChart();

        /**
         * @brief Get the spacing chart
         * @param iInbetween
         * @param iNewSpacing
         * @param iRelative move all inbetweens relative to the one passed as parameter
         */
        void MoveInbetween( FInbetweenerChart::Inbetween* iInbetween
                          , float iNewSpacing
                          , bool iRelative );

        void RedrawCells();
        void RedrawCells( uint32 iInbetweenCount );
        //void ResetChart();
        //void ResizeChart();
        //void SetDrawingCount( uint32 iInbetweenCount );
        void SetGrid( eInbetweenerGridType iGridType
                    , uint32 iGridNumQuadX
                    , uint32 iGridNumQuadY
                    , bool iSquare );
        void SetGridNumQuad( uint32 iNumQuadX, uint32 iNumQuadY, bool iSquare );
        void SetGridNumQuad( uint32 iNumQuadX
                           , uint32 iNumQuadY
                           , bool iSquare
                           , const TArray<FVector2D>& iTargetPositionBuffer );

        eInbetweenerInterpolationType GetInterpolationType();
        void SetInterpolationType( eInbetweenerInterpolationType iInterpolationType );

        eInbetweenerGridType GetGridType();
        uint32 GetGridNumQuadX();
        uint32 GetGridNumQuadY();
        void AddRoute( FInbetweenerRoute* iRoute );
        FInbetweenerRoute* AddRoute( const FVector2D& iLocalCoords, bool iFit );
        TArray<FInbetweenerRoute*>& GetRouteList();
        void RemoveRoute( FInbetweenerRoute* iRoute );
        void RemoveAllRoutes();
        virtual FOdysseyVectorTagInbetweener* Copy( FOdysseyVectorObject* iDestOwnerObject ) override;
        virtual void Update( EOdysseyVectorUpdateFlags InUpdateFlags
                           , const FOdysseyVectorObjectInvalidationFlags& iOwnerInvalidationFlags ) override;
        virtual FOdysseyVectorTagInbetweenerInvalidationFlags& GetInvalidationFlags() override;
        void Commit( TArray<FOdysseyVectorTag*>& oRemovedTagList
                   , TArray<FOdysseyVectorObject*>& oAddedObjectList
                   , TArray<FOdysseyVectorGroupPaint*>& oCommittedSceneList );
        TArray<FInterpolatedPath>& GetInterpolatedPathBuffer();
        TArray<FInterpolatedGroupPaint>& GetInterpolatedGroupPaintBuffer();
        TArray<FInterpolatedObject*>& GetInterpolatedObjectArray();
        const FColor& GetInbetweenColor();
        void SetInbetweenColor( uint8 iR, uint8 iG, uint8 iB, uint8 iA );
        void SetInbetweenColor( const FColor& iColor );

        const FColor& GetTrajectoryColor();
        void SetTrajectoryColor( uint8 iR, uint8 iG, uint8 iB, uint8 iA );
        void SetTrajectoryColor( const FColor& iColor );

        void SetMapAsPolyline( bool iMapAsPolyline );
        bool GetMapAsPolyline();
        void SetWithThickness( bool iWithThickness );
        bool GetWithThickness();
        void DrawPathsInbetween( FOdysseyVectorCell* iDisplayedCell
                               , FInbetweenerChart::Inbetween* inbetween
                               , BLContext* iBLContext
                               , FOdysseyVectorEngine* iEngine );

        //void DeformObjectsAtTarget();
        void DeformObjectsAtSource();

        TArray<FInbetweenerBreakdown*>& GetBreakdownList();
        void GetBreakdownArray( TArray<FInbetweenerBreakdown*>& oBreakdownArray );
        FInbetweenerBreakdown* AddBreakdown( uint32 iDrawingIndex
                                           , bool iCopyGeometry
                                           , bool iFitNewTrajectories );
        FInbetweenerBreakdown* AddBreakdown( FInbetweenerBreakdown* iNewBreakdown
                                           , uint32 iDrawingIndex
                                           , bool iCopyGeometry
                                           , bool iFitNewTrajectories );

        void SetUsedQuadCount( uint32 );
        void SetUsedPointCount( uint32 );
        uint32 GetUsedQuadCount();
        uint32 GetUsedPointCount();
        void DrawPathAt( FOdysseyVectorCell* iDisplayedCell
                       , FInbetweenerChart::Inbetween* iInbetween
                       , FInterpolatedPath* iInterpolatedPath
                       //, FVector2D* iPointPositionBuffer
                       //, const BLMatrix2D& iWorldMatrix
                       , BLContext* iBLContext
                       , FOdysseyVectorEngine* iEngine );
        uint32 GetBreakdownCount();
        void RemoveBreakdown( FInbetweenerBreakdown* iBreakdown, bool iFreeMemNow );
        FInbetweenerBreakdown* GetBreakdown( uint32 iDrawingIndex, bool iStrict );
        int32 GetBreakdownItem( uint32 iDrawingIndex, bool iStrict  );
        void ResizeRoutes();
        void FitRoutes( uint32 iFitFrom );
        //void SetChart( const FInbetweenerChart& iChart );
        void ResetLayout( bool iFreeMemNow );
        FInbetweenerDrawing* GetDrawing( uint32 iIndex );
        virtual void UpdateMatrix() override;
        virtual void ObjectAdded() override;
        virtual void ObjectRemoved() override;
        virtual void Added() override;
        virtual void Removed() override;
        FOdysseyVectorCell* GetCell();
        void SetInterpolationDirection( eInbetweenerInterpolationDirection iDirection );
        eInbetweenerInterpolationDirection GetInterpolationDirection();
        int32 GetDrawingIndexFromCellIndex( uint32 iCellIndex );
        void InvertInterpolationDirection();
        TArray<FInbetweenerDrawing>& GetDrawingBuffer();
        void ResizeDrawings();
        FInbetweenerBreakdown* GetBreakdownByTargetIndex( uint32 iDrawingIndex );
        bool IsTopSelectedTag();
        bool IsSquare();
        FInbetweenerBreakdown* GetBreakdownByCellIndex( uint32 iCellIndex );
        const FColor& GetChartColor();
        void SetChartColor( const FColor& iChartColor );
        const FColor& GetGridColor();
        void SetGridColor( const FColor& iGridColor );
        int32 GetSourceCellIndex();
        int32 GetTargetCellIndex();
        TArray<uint32>& GetUsedQuadIndexBuffer();
        TArray<uint32>& GetUsedPointIndexBuffer();
        FOdysseyVectorGroupPaint* GetScene();
        double GetEaseOutSpacing( double iT, double iFraction );
        double GetEaseInSpacing( double iT, double iFraction );
        bool HasConstantWidth();
        void SetConstantWidth( bool iConstantWidth );
        static void EvalSize( FBox2D& iWorldBBox, uint32& iGridNumQuadX, uint32& iGridNumQuadY );
        FOdysseyVectorCell* GetSourceCell();
        FOdysseyVectorCell* GetTargetCell();
        void ResizeFullChartHUD();

    protected:
        /**
         * @brief Map paths to the grid
         */
        void Map();

        /**
         * @brief Compute interpolations for all the mapped paths
         */
        void InterpolateTransform();

        void InterpolateDeform();

        void DrawMotionGrid( uint32 iDrawingIndex
                           , BLContext* iBLContext
                           , const FBox2D& iInvalidationArea
                           , double iAncestorsOpacity
                           , uint64 iDrawingFlags );

        void UpdateBBox( FBox2D& iBBox
                       , eInbetweenerPointPositionType iPositionType );
        void InterpolateGeometry( uint32 iDrawingIndex );
        //void InterpolateTransform( uint32 iDrawingIndex );
        void Reset( bool iResetGridShape );
        void AllocBuffers();

        void MoveWaypointsWithInbetween( uint32 iDrawingIndex
                                       , double iInbetweenOldSpacing
                                       , double iInbetweenNewSpacing );
        void ChainBreakdowns();
        void DeformGridAtInbetween( FInbetweenerChart::Inbetween *iInbetween );
        void DeformObjectsAtInbetween( FInbetweenerChart::Inbetween *iInbetween );
        void DispatchDrawings();

    public:
        static const uint8 INBETWEEN_DEFAULT_RED_UINT8   = 0;
        static const uint8 INBETWEEN_DEFAULT_GREEN_UINT8 = 128;
        static const uint8 INBETWEEN_DEFAULT_BLUE_UINT8  = 255;
        static const uint8 INBETWEEN_DEFAULT_ALPHA_UINT8 = 255;
        static const uint8 CHART_DEFAULT_RED_UINT8   = 64;
        static const uint8 CHART_DEFAULT_GREEN_UINT8 = 64;
        static const uint8 CHART_DEFAULT_BLUE_UINT8  = 64;
        static const uint8 CHART_DEFAULT_ALPHA_UINT8 = 255;
        static const uint8 GRID_DEFAULT_RED_UINT8   = 0;
        static const uint8 GRID_DEFAULT_GREEN_UINT8 = 127;
        static const uint8 GRID_DEFAULT_BLUE_UINT8  = 0;
        static const uint8 GRID_DEFAULT_ALPHA_UINT8 = 127;
        static const uint8 TRAJECTORY_DEFAULT_RED_UINT8   = 0;
        static const uint8 TRAJECTORY_DEFAULT_GREEN_UINT8 = 128;
        static const uint8 TRAJECTORY_DEFAULT_BLUE_UINT8  = 0;
        static const uint8 TRAJECTORY_DEFAULT_ALPHA_UINT8 = 255;

/*
        static const uint64 INVALIDATE_MAP               = ( 1LL <<  0 );
        static const uint64 INVALIDATE_BUFFERS           = ( 1LL <<  2 );
        static const uint64 INVALIDATE_SPACING           = ( 1LL <<  3 );
        static const uint64 INVALIDATE_GRIDTYPE          = ( 1LL <<  4 );
        static const uint64 INVALIDATE_INTERPOLATIONTYPE = ( 1LL <<  5 );
        static const uint64 INVALIDATE_CELLS             = ( 1LL <<  6 );
        static const uint64 INVALIDATE_ROUTES            = ( 1LL <<  9 );
        static const uint64 INVALIDATE_BREAKDOWN_LIST    = ( 1LL << 11 );
        static const uint64 INVALIDATE_CHARTHUD          = ( 1LL << 12 );
        static const uint64 INVALIDATE_ALL               = ( INVALIDATE_MAP
                                                           | INVALIDATE_BUFFERS
                                                           | INVALIDATE_SPACING
                                                           | INVALIDATE_GRIDTYPE
                                                           | INVALIDATE_INTERPOLATIONTYPE
                                                           | INVALIDATE_CELLS
                                                           | INVALIDATE_ROUTES
                                                           | INVALIDATE_BREAKDOWN_LIST );
*/

    protected:
        FOdysseyVectorGroupPaint* mScene;
        FOdysseyVectorLayer* mSharedEnv;
        TArray<FInterpolatedPath> mInterpolatedPathBuffer;
        TArray<FInterpolatedGroupPaint> mInterpolatedGroupPaintBuffer;
        TArray<FInterpolatedObject*> mInterpolatedObjectArray;
        TArray<FInbetweenerRoute*> mRouteList;
        TArray<FInbetweenerBreakdown*> mBreakdownList;
        eInbetweenerGridType mGridType;
        uint32 mGridNumQuadX;
        uint32 mGridNumQuadY;
        eInbetweenerInterpolationType mInterpolationType;
        TArray<FInbetweenerDrawing> mDrawingBuffer;
        FOdysseyVectorTagInbetweenerInvalidationFlags InvalidationFlags;
        bool bMapAsPolyline;
        bool bWithThickness;
        bool bContiguous;
        uint32 mUsedQuadCount;
        uint32 mUsedPointCount;
        eInbetweenerInterpolationDirection mInterpolationDirection;
        bool bSquare;
        FColor mInbetweenColor;
        FColor mChartColor;
        FColor mGridColor;
        FColor mTrajectoryColor;
        // arrays for accessing only useful grid quads (for faster processing or ARAP interpolation)
        TArray<uint32> mUsedQuadIndexBuffer;
        // arrays for accessing only useful grid points (for faster processing or ARAP interpolation)
        TArray<uint32> mUsedPointIndexBuffer;
        bool bConstantWidth;
};
