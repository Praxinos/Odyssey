// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include <blend2d.h>

#include "OdysseyPainterEditorVectorEraser.generated.h"

class FOdysseyVectorChain;
class FOdysseyVectorGroupPaint;
class FOdysseyVectorObject;
class FOdysseyVectorPath;
class FOdysseyVectorSegment;
class FOdysseyVectorVertex;
class FOdysseyVectorVertexIntersection;
enum class eVertexSectionTypeQuery : uint8;

/** What the eraser does with a primitive it hits */
UENUM()
enum class EOdysseyPainterEditorVectorEraserPrimitiveBehaviour : uint8
{
    ConvertToPath = 0,
    Delete = 1,
    Keep = 2,
};

/** Erases vector paths with a mask, shared by the vector eraser tool and the vector cut tool */
class FOdysseyPainterEditorVectorEraser
{
    struct FWayFragment;

    // a waypoint is met at segment vertex or when a constrast is met
    struct FWayPoint
    {
        FOdysseyVectorVertex* OriginalVertex;
        FOdysseyVectorVertex* AssignedVertex;
        double T;
        uint32 Flags;
        TArray<FWayFragment*> Fragments;

        // FWayPoint flags
        static const uint32 Original           = ( 1 << 0 );
        static const uint32 OutsideErasureArea = ( 1 << 1 );
        static const uint32 BordersErasureArea = ( 1 << 2 );
        static const uint32 InsideErasureArea  = ( 1 << 3 );

        FWayPoint()
        {
            Flags = 0;
        }

        FWayPoint( FOdysseyVectorVertex* InOriginalVertex, double InT, uint32 InFlags )
        {
            OriginalVertex = InOriginalVertex;
            AssignedVertex = nullptr;
            T = InT;
            Flags = InFlags;

            Fragments.Reserve( 2 );
        }

        FWayPoint( double InT, uint32 InFlags )
        {
            OriginalVertex = nullptr;
            AssignedVertex = nullptr;
            T = InT;
            Flags = InFlags;

            Fragments.Reserve( 2 );
        }

        FWayFragment* GetOtherFragment( FWayFragment* WayFragment );
    };

    struct FMetaFragment
    {
        FOdysseyVectorSegment* Segment;
        uint32 WayPoint0Index;
        uint32 WayPoint1Index;
        bool bErased;

        FMetaFragment( FOdysseyVectorSegment* InSegment
                     , uint32 InWayPoint0Index
                     , uint32 InWayPoint1Index
                     , bool bInErased )
            : Segment( InSegment )
            , WayPoint0Index( InWayPoint0Index )
            , WayPoint1Index( InWayPoint1Index )
            , bErased( bInErased )
        {
        }
    };

    struct FWayFragment
    {
        FOdysseyVectorSegment* Segment;
        FWayPoint* WayPoint0;
        FWayPoint* WayPoint1;
        bool bErased;
        double T0;
        double T1;

        FWayFragment( FOdysseyVectorSegment* InSegment
                    , FWayPoint* InWayPoint0
                    , FWayPoint* InWayPoint1
                    , bool bInErased );

        FWayPoint* GetOtherWayPoint( FWayPoint* WayPoint );
    };

    struct FStartingPoint
    {
        FStartingPoint( FWayPoint* InWayPoint, FWayFragment* InWayFragment )
            : WayPoint( InWayPoint )
            , WayFragment( InWayFragment )
        {
        }

        FWayPoint* WayPoint;
        FWayFragment* WayFragment;
    };

    struct FChainProcessor
    {
        TArray<FWayPoint> WayPoints;
        TArray<FWayFragment> WayFragments;
    };

public:
    enum class ESegmentAdditionFlags : uint8
    {
        None                  =        0  ,
        KeepOriginalSegment   = ( 1 << 0 ),
        RemoveOriginalSegment = ( 1 << 1 ),
        CreateDerivedSegment  = ( 1 << 2 ),
        CreateNewPath         = ( 1 << 3 )
    };

    enum class EVertexAdditionFlags : uint8
    {
        None                 =        0  ,
        KeepOriginalVertex   = ( 1 << 0 ),
        RemoveOriginalVertex = ( 1 << 1 ),
        CreateDerivedVertex  = ( 1 << 2 ),
        CreateBoundaryVertex = ( 1 << 3 )
    };

public:
    FOdysseyPainterEditorVectorEraser( const BLImage& InMask, bool bInSplit, EOdysseyPainterEditorVectorEraserPrimitiveBehaviour InPrimitiveBehaviour );

    /**
     * @brief Erases a path with the mask.
     * @param InPath the path to erase.
     * @param oAddedPathArray array of pointers to added split paths.
     * @param oAddedVertexArray array of pointers to added vertices.
     * @param oAddedSegmentArray array of pointers to added segments.
     * @param oRemovedVertexArray array of pointers to removed vertices.
     * @param oRemovedSegmentArray array of pointers to removed segments.
     * @param iWholeSection erase the sections marked by FOdysseyVectorGroupPaint::MarkErasedSections instead of using the mask.
     * @return true if the path must be removed: always when hit in split mode, the kept parts are in new paths; when empty otherwise.
     */
    bool ErasePath( FOdysseyVectorPath* InPath
                  , TArray<FOdysseyVectorObject*>& oAddedPathArray
                  , TArray<FOdysseyVectorVertex*>& oAddedVertexArray
                  , TArray<FOdysseyVectorSegment*>& oAddedSegmentArray
                  , TArray<FOdysseyVectorVertex*>& oRemovedVertexArray
                  , TArray<FOdysseyVectorSegment*>& oRemovedSegmentArray
                  , bool iWholeSection );

    /** @brief Erases the sections of a paint group hit by the mask, extended to the next intersections */
    void EraseSections( FOdysseyVectorGroupPaint* InPaintGroup
                      , TArray<FOdysseyVectorObject*>& oAddedPathArray
                      , TArray<FOdysseyVectorVertex*>& oAddedVertexArray
                      , TArray<FOdysseyVectorSegment*>& oAddedSegmentArray
                      , TArray<FOdysseyVectorObject*>& oRemovedPathArray
                      , TArray<FOdysseyVectorVertex*>& oRemovedVertexArray
                      , TArray<FOdysseyVectorSegment*>& oRemovedSegmentArray );

private:
    bool EraseChainSections( FOdysseyVectorPath* InPath
                           , FOdysseyVectorChain& InChain
                           , TArray<FWayPoint>& oWayPointBuffer
                           , TArray<FWayFragment>& oWayFragmentBuffer );
    bool EraseChainSegments( FOdysseyVectorPath* InPath
                           , FOdysseyVectorChain& InChain
                           , BLImageData* iImageData
                           , TArray<FWayPoint>& oWayPointBuffer
                           , TArray<FWayFragment>& oWayFragmentBuffer );
    bool ParseChainProcessors( FOdysseyVectorPath* InPath
                             , TArray<FChainProcessor>& InChainProcessors
                             , TArray<FOdysseyVectorObject*>& oAddedPathArray
                             , TArray<FOdysseyVectorVertex*>& oAddedVertexArray
                             , TArray<FOdysseyVectorSegment*>& oAddedSegmentArray
                             , TArray<FOdysseyVectorVertex*>& oRemovedVertexArray
                             , TArray<FOdysseyVectorSegment*>& oRemovedSegmentArray );
    void ParseChainWayPoints( FOdysseyVectorPath* InPath
                            , TArray<FWayPoint>& iWayPointBuffer
                            , TArray<FWayFragment>& iWayFragmentBuffer
                            , TArray<FOdysseyVectorObject*>& oAddedPathArray
                            , TArray<FOdysseyVectorVertex*>& oAddedVertexArray
                            , TArray<FOdysseyVectorSegment*>& oAddedSegmentArray
                            , TArray<FOdysseyVectorVertex*>& oRemovedVertexArray
                            , TArray<FOdysseyVectorSegment*>& oRemovedSegmentArray );
    void VertexToWaypoint( FOdysseyVectorPath* InPath
                         , BLImageData* iImageData
                         , FOdysseyVectorVertex* iVertex
                         , double iT
                         , TArray<FWayPoint>& oWayPointBuffer );
    void TraceLine( FOdysseyVectorSegment* InSegment
                  , int32 iX0
                  , int32 iY0
                  , double iT0
                  , int32 iX1
                  , int32 iY1
                  , double iT1
                  , BLImageData* iImageData
                  , TArray<FWayPoint>& oWayPointBuffer
                  , TArray<FMetaFragment>& oMetaFragmentBuffer );
    uint8 GetAlpha( int32 iX, int32 iY, BLImageData* iImageData );
    bool CheckContrast( uint8 iAlphaValue0, uint8 iAlphaValue1 );
    static uint32 GetErasureFlags( FOdysseyVectorVertex* iVertex
                                 , eVertexSectionTypeQuery iQuery
                                 , FOdysseyVectorObject* iOwner
                                 , FOdysseyVectorSegment* iSegment );
    static FStartingPoint GetStartingPoint( FWayPoint* WayPoint, FWayFragment* Fragment );
    static ESegmentAdditionFlags SegmentAdditionPolicy( FWayPoint* WayPoint, FWayFragment* Fragment, bool bSplit );
    static EVertexAdditionFlags VertexAdditionPolicy( FWayPoint* WayPoint, bool bSplit );
    static FOdysseyVectorVertex* AssignVertex( FOdysseyVectorPath* InOwnerPath
                                             , FWayPoint& WayPoint
                                             , TArray<FOdysseyVectorVertex*>& oAddedVertexArray
                                             , TArray<FOdysseyVectorVertex*>& oRemovedVertexArray
                                             , bool bSplit );

private:
    // the mask belongs to the tool HUD, which outlives the eraser
    const BLImage& Mask;
    bool bSplit;
    EOdysseyPainterEditorVectorEraserPrimitiveBehaviour PrimitiveBehaviour;
};

// define bitwise op
ENUM_CLASS_FLAGS(FOdysseyPainterEditorVectorEraser::ESegmentAdditionFlags)
ENUM_CLASS_FLAGS(FOdysseyPainterEditorVectorEraser::EVertexAdditionFlags)
