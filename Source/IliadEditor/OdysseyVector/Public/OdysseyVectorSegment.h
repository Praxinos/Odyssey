// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include <blend2d.h>
#include <Core/Core.h>
#include <Image/Block.h>

#include "OdysseyVectorPoint.h"
#include "OdysseyVectorPolygon.h"
#include "OdysseyVectorSection.h"
#include "OdysseyVectorIntersection.h"
#include "OdysseyVectorLink.h"
#include "OdysseyVectorObjectEnums.h"

class FOdysseyVectorObject;
class FOdysseyVectorPath;

typedef struct _FSegmentSubLine
{
    FOdysseyVectorPoint* point[2];
    double t[2];
    double length;

   ~_FSegmentSubLine(){};
    _FSegmentSubLine( FOdysseyVectorPoint* iPoint0
                    , double iT0
                    , FOdysseyVectorPoint* iPoint1
                    , double iT1 )
    : point { iPoint0, iPoint1 }
    , t { iT0, iT1 }
    {
        length = ( iPoint1->GetPosition() - iPoint0->GetPosition() ).Length();
    }
} FSegmentSubLine;

typedef struct _FOdysseyVectorFraction {
    // TODO : use FOdysseyVectorPolygon4 reduce memory footprint and then convert to
    // FOdysseyVectorPolygon6 using data stored in lineVertex(2] when drawn ?
    FOdysseyVectorPolygon6 polygon; // hexagons to prevent thin gap with joints
    FOdysseyVectorPoint* point[2];
    FVector2D pointCoordsInParent[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
    // TODO : compute on the fly to reduce memory footprint ?
    double xMinInParent, xMaxInParent, yMinInParent, yMaxInParent;
    float fromT; // We don't need double, at most there are 128 fractions. so 1.0/128 precision
    float toT; // We don't need double, at most there are 128 fractions. so 1.0/128 precision
    double length;

    _FOdysseyVectorFraction( FOdysseyVectorPoint* iPoint0
                           , double iFromT
                           , FOdysseyVectorPoint* iPoint1
                           , double iToT
                           , double iLength )
    : point { iPoint0, iPoint1 }
    , fromT( iFromT )
    , toT( iToT )
    , length ( iLength )
    {
    }
} FOdysseyVectorFraction;

class ODYSSEYVECTOR_API FOdysseyVectorSegment : public FOdysseyVectorLink
{
    private:
        static const uint32 mStaticClass = 0x45c58ef1; // value is crc32 FOdysseyVectorSegment

    public:
        static uint32 StaticClass() { return mStaticClass; };
        virtual uint32 GetClass() { return mStaticClass; };
        virtual bool HasBaseClass( uint32 iBaseClassID );

       /**
         * @brief function to allocate a new segment.
         * @param iPath the path this segment belongs to
         * @param iVertex0
         * @param iVertex1
         * @return a pointer to the newly created segment
         */
        FOdysseyVectorSegment( FOdysseyVectorObject* iOwner
                             , FOdysseyVectorVertex* iVertex0
                             , FOdysseyVectorVertex* iVertex1
                             , bool iNeedsWidth );

        virtual ~FOdysseyVectorSegment();

        void SetID( uint32 iID );

        uint32 GetID();

        void SetPaintingCode( uint32 iPaintingCode );

        uint32 GetPaintingCode();

        void Link();
        void Unlink();

       /**
         * @brief Draw the segment
         * @param iRoi the region-of-interest
         */
        virtual void Draw( BLContext* iBLContext, FOdysseyVectorEngine* iVectorEngine );

        virtual void DrawStructure( BLContext* iBLContext, FOdysseyVectorObject* iParentObject, bool iWorld ){};

        uint32 GetIntersectionCount();

        void GetIntersectionVertices( TArray<FOdysseyVectorVertex*>& oVertexArray );
        void GetAllVertices( TArray<FOdysseyVectorVertex*>& oVertexArray );
        virtual FVector2D GetHandleVector( uint32 iHandleID, bool iNormalize );
        virtual FVector2D GetHandleVector( FOdysseyVectorVertex* iVertex, bool iNormalize );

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
                                  , double &oSmallestDistance ){ return false; };

        TArray<FOdysseyVectorIntersection*>& GetIntersectionList();

       /**
         * @brief Get a pointer to the path this segment belongs to
         * @return a pointer to the path this segment belongs to
         */
        FOdysseyVectorPath* GetOwnerAsPath();
        FOdysseyVectorObject* GetOwner();

       /**
         * @brief Set the path this segment belongs to. This is called by the path itself when the segment is added.
         * @param a pointer to the path this segment belongs to
         */
        void SetOwner( FOdysseyVectorObject* iOwner );

       /**
         * @brief Update cached data for this segment.
         */
        virtual void Update( EOdysseyVectorUpdateFlags InUpdateFlags );

       /**
         * @brief Mark this segment for later update. This invalidates the path as well.
         */
        void Invalidate();

        bool IsInvalidated();

        // live segment (path drawing): while it is not auto-fractioned, its fractions come from SetFractions
        void SetAutoFractioned( bool bInAutoFractioned );
        bool IsAutoFractioned();
        void SetFractions( const TArray<FVector2D>& InFractionPoints
                         , const TArray<double>& Radii );

        virtual FVector2D GetVectorAtEnd( bool iNormalize );
        virtual FVector2D GetVectorAtStart( bool iNormalize );

       /**
         * @brief Get the vertex that belongs to this segment. Same as static_cast<FOdysseyVectorVertex*>(GetPoint(iNum))
         * @param iVertexID MUST be 0 or 1.
         * @return a pointer to the requested vertex.
         */
        FOdysseyVectorVertex* GetVertex( uint32 iVertexID );

       /**
         * @brief Remove all intersection vertices and all sections (sub-segments).
         */
        void ClearIntersections( FOdysseyVectorSection* iSectionBuffer, uint32 iSectionCount );


        void AddIntersection ( FOdysseyVectorIntersection* iIntersection );

       /**
         * @brief Get the number of polygons in cache.
         * @return the number of polygons in cache.
         */
        uint32 GetFractionCount();

       /**
         * @brief Get the polygons in cache.
         * @return a reference to the array of polygons.
         */
        TArray<FOdysseyVectorFraction>& GetFractionCache();

       /**
         * @brief Get the segment's bounding box.
         * @return a reference to the segment's bounding box.
         */
        virtual FBox2D GetBoundingBox( bool iWorld );

       /**
         * @brief Get coordinates on the segment at parameter t.
         * @param t between 0.0 and 1.0.
         * @return coordinates at t.
         */
        virtual FVector2D GetPointAt( double t );

       /**
         * @brief Get a vector tangent to the segment at parameter t.
         * @param t between 0.0 and 1.0.
         * @return vector at t.
         */
        virtual FVector2D GetTangentAt( double t, bool iNormalize );

        FOdysseyVectorVertex* GetOtherVertex( FOdysseyVectorVertex* iVertex );

        virtual FVector2D GetVectorFromVertex( FOdysseyVectorVertex* iVertex, bool iNormalize );
        void BuildExplorationPairs( TArray<FExplorationPair>& iExplorationPairsArray );
        virtual FOdysseyVectorHandleSegment* GetHandle( FOdysseyVectorVertex* iVertex );
        virtual FOdysseyVectorHandleSegment* GetHandle( int iCtrlPointNum );

        //void SetPaintingReady( bool iIsPaintingReady );
        //bool IsPaintingReady();

        virtual bool Pick( const BLImageData& iMaskData ) { return false; };
        virtual bool Pick( double iX, double iY, double iRadius ) { return false; };
        FVector2D GetFractionCacheStartPointInParent();
        FVector2D GetFractionCacheEndPointInParent();
        virtual double GetLength();

        virtual FOdysseyVectorSegment* Sample( double iFromT
                                             , double iToT
                                             , TArray<FOdysseyVectorVertex*>& oNewVertexArray ){ return nullptr; };

       /**
         * @brief Extract the part of this segment between two parameters
         * @param NewSegmentOwner the owner for the new segment
         * @param NewSegmentVertex0 the vertex 0 to attach to the new segment, its coords and radius are set
         * @param T0 parametric value for the endpoint 0
         * @param NewSegmentVertex1 the vertex 1 to attach to the new segment, its coords and radius are set
         * @param T1 parametric value for the endpoint 1
         * @return the newly created segment
         */
        virtual FOdysseyVectorSegment* Extract( FOdysseyVectorObject* NewSegmentOwner
                                              , FOdysseyVectorVertex* NewSegmentVertex0
                                              , double T0
                                              , FOdysseyVectorVertex* NewSegmentVertex1
                                              , double T1 ) { return nullptr; };

        FBox2D& GetBBoxInParent();
        void SetBBoxInParent( const FBox2D& iBBoxInParent );
        virtual FVector2D GetOffsetPoint( uint32 iSide, double iT );
        FOdysseyVectorIntersection* GetClosestIntersection( FOdysseyVectorVertex* iVertex );

        void AddIntersectionSlot();
        void RemoveIntersection ( FOdysseyVectorIntersection* iIntersection );
        uint32 GetIntersectionSlotCount();
        double ProjectConstrained( const FVector2D& iPoint
                                , FVector2D& oProjectedPoint );
        virtual void Split( const FVector2D& iPoint
                          , double iPoinT
                          , TArray<FOdysseyVectorVertex*>& oNewVertexArray
                          , TArray<FOdysseyVectorSegment*>& oNewSegmentArray );
        TArray<FOdysseyVectorPoint>& GetFractionPointBuffer();
        void   SetTextureU( double iTextureStartU, double iTextureEndU );
        double GetTextureStartU();
        double GetTextureEndU();

        FOdysseyVectorSection* GetSectionBuffer();
        uint32 GetSectionCount();
        void ResetSectionBuffer();
        void CreateSections( FOdysseyVectorObject* iSectionOwner
                           , TArray<FOdysseyVectorSection>& iSectionBuffer
                           , bool iStitchShortSections
                           , TArray<FOdysseyVectorSection*>* iShortSectionArray );
        void SetPressureProfile( const TArray<float>& iPressureProfile );
        void ClearPressureProfile();
        const TArray<float>& GetPressureProfile();
        /**
         * @brief Scale the pressure profile's radii, which are absolute: they follow the vertices' ones
         * @param iRatio the scale ratio
         */
        void ScalePressureProfile( double iRatio );
        /**
         * @brief Give a segment the part of the pressure profile between two parameters
         * @param iT0 the parameter where the new segment starts
         * @param iT1 the parameter where the new segment ends
         * @param oNewSegment the extracted segment
         */
        void ExtractPressureProfile( double iT0, double iT1, FOdysseyVectorSegment* oNewSegment );
        /**
         * @brief Get the radius at parameter T
         * @param iT must be on interval 0.0 - 1.0
         * @param bReadPressureProfile read the pressure profile, or interpolate linearly between the vertices
         * @return the radius at T
         */
        double GetRadiusAt( double iT, bool bReadPressureProfile );

    protected:
        void DrawFractionCache( BLContext* iBLContext
                              , FOdysseyVectorEngine* iVectorEngine );

    protected:
        // here we use C-style allocation to avoir unnecessary constructor calls
        // that a std::vector would perform. Moreover, we don't need to iterate
        // among the items, thus we don't need to know the size of it afterwards.
        TArray<FOdysseyVectorPoint> mFractionPointBuffer;
        TArray<FOdysseyVectorFraction> mFractionCache;
        TArray<FOdysseyVectorIntersection*> mIntersectionList;
        FOdysseyVectorObject* mOwner;
        FBox2D mBBox = FBox2D( ForceInit );
        FBox2D mBBoxInParent = FBox2D( ForceInit );
        bool mIsInvalidated;
        //bool mIsPaintingReady;
        uint32 mID;
        uint32 mPaintingCode; // used by group paint as a boolean without needing to reinitialize its value
        double mLength;
        uint32 mIntersectionSlotCount;
        double mTextureStartU;
        double mTextureEndU;
        bool bNeedsWidth;
        bool bAutoFractioned;
        FOdysseyVectorSection* mSectionBuffer;
        uint32 mSectionCount;
        TArray<float> mPressureProfile;
};
