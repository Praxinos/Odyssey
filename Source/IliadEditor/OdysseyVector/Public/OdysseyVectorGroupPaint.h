// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include <ULIS>
#include <blend2d.h>
#include <Core/Core.h>
#include <Image/Block.h>

#include "OdysseyVectorObject.h"
#include "OdysseyVectorGroup.h"

class FOdysseyVectorSection;
class FOdysseyVectorIntersection;
class FOdysseyVectorBucket;
class FOdysseyVectorCycle;
class FOdysseyVectorPath;
class FOdysseyVectorSegment;
class FOdysseyVectorSegmentCubic;
class FOdysseyVectorSegmentCubicGap;
class FOdysseyVectorSegmentExtended;
class FOdysseyVectorVertex;
class FOdysseyVectorVertexIntersection;
struct FExplorationPair;

UENUM(BlueprintType)
enum class eGapDetectionScheme : uint8
{
    ClosestNeighbour = 0,
    SegmentExtension = 1
};

UENUM(BlueprintType)
enum class eSegmentExtensionScheme : uint8
{
    None   = 0 UMETA(Hidden),
    Single = 1,
    Triple = 3
};

class ODYSSEYVECTOR_API FOdysseyVectorGroupPaint : public FOdysseyVectorGroup
{
    private:
        static const uint32 mStaticClass =  0xa5a4b5bd; // value is crc32 FOdysseyVectorGroupPaint

    public:
        // small temporary structure will allow us to alloc the intersection vertices in one go.
        // for X-Junction
        struct XRecord
        {
            FOdysseyVectorSegment* segment0;
            FOdysseyVectorSegment* segment1;
            double segment0T;
            double segment1T;
            double x;
            double y;

            XRecord( double iX
                   , double iY
                   , FOdysseyVectorSegment* iSegment0
                   , double iSegment0T
                   , FOdysseyVectorSegment* iSegment1
                   , double iSegment1T );
        };

        // small temporary structure will allow us to alloc the intersection vertices in one go.
        // for T-Junction
        struct TRecord
        {
            FOdysseyVectorSegment* segment;
            double segmentT;
            double x;
            double y;
            FOdysseyVectorVertex* vertex;

            // for T-Junction Gaps
            TRecord( double iX
                   , double iY
                   , FOdysseyVectorSegment* iSegment
                   , double iSegmentT
                   , FOdysseyVectorVertex* iVertex );
        };

        static uint32 StaticClass() { return mStaticClass; };
        virtual uint32 GetClass() override { return mStaticClass; };
        virtual bool HasBaseClass( uint32 iBaseClassID ) override;

        /**
         * @brief destructor
         */
        virtual ~FOdysseyVectorGroupPaint();

        /**
         * @brief constructor
         */
        FOdysseyVectorGroupPaint( const FString& iName );

        /**
         * @brief Update the paint group once its children are up to date
         * @param InUpdateFlags
         */
        virtual void PostUpdate( EUpdateFlags InUpdateFlags ) override;

        /**
         * @brief Update the shape. The matrix transform is done before the call to this function.
         * @param iRoi region of interest.
         * @param iFlags drawing flags.
         */
        virtual void DrawShape( BLContext* iBLContext
                              , FOdysseyVectorEngine* iEngine
                              , const FBox2D& iInvalidationArea
                              , double iCombinedOpacity
                              , uint64 iFlags ) override;

        /**
         * @brief Pick the shape.
         * @param iRoi picking region.
         * @param iFlags picking flags.
             PICK_MATH_BASED : picking is according to the picking region.
             PICK_MASK_BASED : picking is according to the mask image.
         * @return true if the shape is picked, false otherwise.
         */
        //virtual bool PickShape( const FBox2D& iRoi, uint32 iSelectionFlags ) override;

        /**
         * @brief Copy the shape to a new object.
         * @return a pointer to  copy of the object
         */
        virtual FOdysseyVectorObject* CopyShape( ECopyFlags InCopyFlags ) override;

        /**
         * @brief Copy buckets from this PaintGroup to a destination PaintGroup.
         * @param iDestination the destination PaintGroup.
         * @param iSwitchSpace
         * @return a pointer to  copy of the object
         */
        void CopyBuckets( FOdysseyVectorGroupPaint* iDestination, bool iSwitchSpace );

        TArray<FOdysseyVectorPath*>& GetPathList();
        FOdysseyVectorPath* GetCanvasPath();
        uint32 GetPaintingCode();
        TArray<FOdysseyVectorBucket*>& GetBucketList();
        TArray<FOdysseyVectorCycle*>& GetCycleList();
        void AddBucket( FOdysseyVectorBucket* iBucket );
        void RemoveBucket( FOdysseyVectorBucket* iBucket );
        void RemoveAllBuckets();
        void Colorize();
        void MergeCycles();
        double GetGapTolerance();
        void SetGapTolerance( double iGapTolerance );
        bool IsWireframe();
        void SetWireframe( bool iIsWireframe );
        FColor& GetWireframeColor();
        void GetWireframeColor( uint8 &oR, uint8 &oG, uint8& oB, uint8& oA );
        void SetWireframeColor( uint8 iR, uint8 iG, uint8 iB, uint8 iA );

        void SelectBucket( FOdysseyVectorBucket* iSelectedBucket );
        void SelectAllBuckets();
        void UnselectBucket( FOdysseyVectorBucket* iSelectedBucket );
        void UnselectAllBuckets();
        TArray<FOdysseyVectorBucket*>& GetSelectedBucketList();

        bool GetBBoxFromSelectedVertices( FBox2D& oBBox, bool iWorld );
        void PickBucket( TArray<FOdysseyVectorBucket*>& oPickedBucketArray
                       , const BLPath& iSelectionPath );
        FOdysseyVectorCycle* PickCycle( double iWorldX, double iWorldY );
        FOdysseyVectorBucket* PickBucket( double iWorldX, double iWorldY );
        bool IsMonochrome();
        void SetMonochrome( bool iIsMonochrome );
        FColor& GetMonochromeColor();
        void GetMonochromeColor( uint8 &oR, uint8 &oG, uint8& oB, uint8& oA );
        void SetMonochromeColor( uint8 iR, uint8 iG, uint8 iB, uint8 iA );

        bool IsPainted();
        void SetPainted( bool iPainted );

        void IntersectSegment( FOdysseyVectorSegment* iSegment0
                             , FOdysseyVectorSegment* iSegment1
                             , const FVector2D& iSegment1MinInParentWithTolerance
                             , const FVector2D& iSegment1MaxInParentWithTolerance
                             , TArray<XRecord>& iIntersectionRecordArray );
        void IntersectVertex( FOdysseyVectorVertex* iVertex0
                            , const FVector2D& iPoint0InParent
                            , FOdysseyVectorVertex* iVertex1
                            , const FVector2D& iPoint1InParent );
        virtual void ApplyTransformations() override;
        virtual void ApplyMatrix( BLMatrix2D& iMatrix ) override;

        void GetChildrenPaths( TArray<FOdysseyVectorPath*>& oPathArray );
        void PickSectionLessPaths( TArray<FOdysseyVectorObject*>& oObjectArray
                                 , const BLImage& iBLMaskImage );
        void SetRealtime( bool iRealtime );
        void SetIntersectsCanvas( bool iIntersectCanvas );
        bool IntersectsCanvas();

        bool IsRealtime();
        void SetWireframeColor( const FColor& iWireframeColor );
        void SetMonochromeColor( const FColor& iMonochromeColor );
        /** @brief Relinks the sections and marks those hit by the mask, extended to the next intersections */
        void MarkErasedSections( const BLImage& InMaskImage );
        /** @brief Unlinks the sections again and unmarks them */
        void UnmarkErasedSections();

        void SetMultithreaded( bool iMultithreaded );
        bool IsMultithreaded();
        TArray<FOdysseyVectorVertexIntersection>& GetIntersectionVertexArray();

        virtual void UpdateMatrix() override; // updates the canvas path

        //void AlterContourWidth( double iValue, bool iAbsolute );
        bool PickSection( FOdysseyVectorSection* iSection
                        , const BLImageData& iMaskData );
        void PickErasedSections( TArray<FOdysseyVectorSection*>& oErasedSectionArray
                               , const BLImage& iBLMaskImage );
        virtual void UpdateBBox() override;
        eGapDetectionScheme GetGapDetectionScheme();
        void SetGapDetectionScheme( eGapDetectionScheme iGapDetectionScheme );
        eSegmentExtensionScheme GetSegmentExtensionScheme();
        void SetSegmentExtensionScheme( eSegmentExtensionScheme iSegmentExtensionScheme );
        void SetSegmentExtensionSimplified( bool iSegmentExtensionSimplified );
        bool IsSegmentExtensionSimplified();

    protected:
        // static
        void RecursiveUpdatePathList( FOdysseyVectorObject* iCandidateObject
                                    , TArray<FOdysseyVectorPath*>& iPathList );

        /**
         * @brief Intersect a cubic segment. It creates the intersection vertices and the section (sub-segments).
         * @param iSegment the segment.
         * @param iSegmenList the other segments to intersect iCubicSegment with.
         * @return the number of intersections
         */
        void IntersectSegmentWithList( FOdysseyVectorSegment* iSegment
                                     , const TArray<FOdysseyVectorSegment*>& iSegmenList );
        void IntersectSegmentWithBuffer( FOdysseyVectorSegment* iSegment
                                       , TArray<FOdysseyVectorSegmentCubic>& iSegmenBuffer );
        /**
         * @brief Build the graph that allows to detect the cycles. It basically checks intersections
         */
        void BuildGraph( );

        void FindCycles();

        void SanitizeGraph();
        void SimplifyGraph();
        bool PickPath( FOdysseyVectorPath* iPath, const BLImage& iHUDMaskImage );

        /**
         * @brief Recursive function that traverses the graph and find cycles.
         * @param iReturnSection
         * @param iVertex the vertex being explored, either intersection vertex or regular ones.
         * @param iSection the section that will take us to the next vertex.
         * @param oVertexArray an array that receives the explored vertices.
         * @param oSectionArray an array that receives the explored sections.
         * @param iOrientation orientation of the exploration. Means we explore CW or CCW.
         * @param iDepth current recursion depth.
         * @return iCubicSegment the segment.
         */
         // TODO: rename "Path" to something else, it is confusing with FOdysseyVectorPath
        uint32 FindPath( FOdysseyVectorSection* iReturnSection
                       , uint32 iSectionVertexIndex
                       , FOdysseyVectorSection* iSection
                       , TArray<uint32>& oVertexIndexArray
                       , TArray<FOdysseyVectorSection*>& oSectionArray
                       , double iOrientation
                       , uint32 iDepth );

        /**
         * @brief Sort found cycles to detect cycles that are within other cycles. This allows cycles with holes.
         * @return iCubicSegment the segment.
         */
        void OrderCycles();

        /**
         * @brief Delete all cycles, intersection vertices and sections. Create default
         * section for each segment. It also takes advantage of this process to retrieve the list of cubic segments.
         */
        void Clear();

        /**
         * @brief Find a cycle where the bucket passed as argument fits in and set it as the bucket for this cycle.
         * @param iBucket the bucket.
         */
        void ApplyBucket( FOdysseyVectorBucket* iBucket );

        uint32 Explore( FExplorationPair* iExplorationPair );

        void PropagateBuckets();

        void CreateVertexGapSegment( FOdysseyVectorVertex* iVertex );
        void CreateSegmentSections( FOdysseyVectorSegment* iSegment );
        void CreatePathSections( FOdysseyVectorPath* iPath
                               , BLMatrix2D* iConversionMatrix );

        FOdysseyVectorVertex* ReachVertexFromSection( FOdysseyVectorVertex* iVertex
                                                    , FOdysseyVectorSection* iFromSection
                                                    , FOdysseyVectorSegment* iOwnerSegment );
        bool PickSections( TArray<FOdysseyVectorSection*>& oPickedSectionArray );

        static void SetSegmentBBox( FOdysseyVectorSegment* iSegment
                                  , const BLMatrix2D& iConversionMatrix );
        static void MakeExtendedSegments( FOdysseyVectorVertex* iVertex
                                        , eSegmentExtensionScheme iScheme
                                        , const BLMatrix2D& iConversionMatrix
                                        , TArray<FOdysseyVectorVertex>& iExtendedVertexBuffer
                                        , TArray<FOdysseyVectorSegmentExtended>& iExtendedSegmentBuffer
                                        , double iGapTolerance );

        bool IntersectGapSection( FOdysseyVectorSection* iGapSection
                                , FOdysseyVectorSegmentCubic* iSegment );
        void CreateNearIntersection( FOdysseyVectorVertex *iVertex );

        void MakeCanvasPath();

        void UpdatePathList();

protected:
    static const uint32 NOCYCLE  = 0;
    static const uint32 BLOCKED  = 1;
    static const uint32 HASCYCLE = 2;
    // TODO: transform mPathList to mPathArray
    TArray<FOdysseyVectorPath*> mPathList;
    TArray<FOdysseyVectorBucket*> mSelectedBucketList;
    TArray<FOdysseyVectorBucket*> mBucketList;
    TArray<FOdysseyVectorCycle*> mCycleList;
    TArray<FOdysseyVectorVertexIntersection> mIntersectionVertexArray;
    uint32 mPaintingCode;
    std::mutex mMutex;
    // short section are section with length = 0. We have to get rid of them to sanitize the graph
    TArray<FOdysseyVectorSection*> mShortSectionArray;
    // temporarily store intersection info before creating them
    TArray<XRecord> mXIntersectionRecordArray;
    TArray<TRecord> mTIntersectionRecordArray;
    // allocated in one go after all intersection info have been gathered.
    TArray<FOdysseyVectorSection> mSectionBuffer;
    TArray<FOdysseyVectorSection> mGapSectionBuffer;
    TArray<FOdysseyVectorSegmentCubicGap> mGapSegmentBuffer;

    TArray<FOdysseyVectorVertex> mExtendedVertexBuffer;
    TArray<FOdysseyVectorSegmentExtended> mExtendedSegmentBuffer;
    eSegmentExtensionScheme mSegmentExtensionScheme;
    eGapDetectionScheme mGapDetectionScheme;
    bool bSegmentExtensionSimplified;

    uint32 mVertexID;
    bool bMultithreaded;
    bool bPainted;
    bool bMonochrome;
    FColor mMonochromeColor;
    bool bRealtime; // relatime updates
    double mGapTolerance;
    bool bWireframe;
    bool bIntersectsCanvas;
    FColor mWireframeColor;
    // the frame canvas path intersects with the canvas
    FOdysseyVectorPath* mCanvasPath; // owned
    FOdysseyVectorVertex* mCanvasVertex[4]; // owned by mCanvasPath
    FOdysseyVectorSegmentCubic* mCanvasSegment[4]; // owned by mCanvasPath
};
