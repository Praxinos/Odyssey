// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Tools/VectorBaseTool/OdysseyPainterEditorVectorEraser.h"

#include "OdysseyVector.h"
#include "OdysseyVectorChain.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorPath.h"
#include "OdysseyVectorPrimitive.h"
#include "OdysseyVectorSection.h"
#include "OdysseyVectorSegment.h"
#include "OdysseyVectorSegmentCubic.h"
#include "OdysseyVectorVertex.h"
#include "OdysseyVectorVertexIntersection.h"

FOdysseyPainterEditorVectorEraser::FOdysseyPainterEditorVectorEraser( const BLImage& InMask, bool bInSplit, EOdysseyPainterEditorVectorEraserPrimitiveBehaviour InPrimitiveBehaviour )
    : Mask( InMask )
    , bSplit( bInSplit )
    , PrimitiveBehaviour( InPrimitiveBehaviour )
{
}

bool
FOdysseyPainterEditorVectorEraser::ErasePath( FOdysseyVectorPath* InPath
                                            , TArray<FOdysseyVectorObject*>& oAddedPathArray
                                            , TArray<FOdysseyVectorVertex*>& oAddedVertexArray
                                            , TArray<FOdysseyVectorSegment*>& oAddedSegmentArray
                                            , TArray<FOdysseyVectorVertex*>& oRemovedVertexArray
                                            , TArray<FOdysseyVectorSegment*>& oRemovedSegmentArray
                                            , bool iWholeSection )
{
    TArray<FChainProcessor> ChainProcessors;
    bool bPathHit = false;
    bool bRemovePath = false;
    BLImageData imageData;

    Mask.get_data( &imageData );

    ChainProcessors.Reserve( InPath->GetChainArray().Num() );

    for( FOdysseyVectorChain& chain : InPath->GetChainArray() )
    {
        FChainProcessor& ChainProcessor = ChainProcessors.Emplace_GetRef();

        ChainProcessor.WayPoints.Reserve( 10 );
        ChainProcessor.WayFragments.Reserve( 10 );

        // this will return an array of "way points". they are the original
        // points + the points at a contrast zone (erasure boundary).
        // it will fill a "way segment" array, which are the segments that
        // should be created between those way points.
        // no vertex or segment is allocated in chain.HitMask(). the allocation differs
        // depending on the spliting mode, so it is the responsibility of EraseNoSplit() and
        // EraseNoSplit() to allocate new vertices / segments or paths
        bool hit = iWholeSection ? EraseChainSections( InPath
                                                     , chain
                                                     , ChainProcessor.WayPoints
                                                     , ChainProcessor.WayFragments )
                                 : EraseChainSegments( InPath
                                                     , chain
                                                     , &imageData
                                                     , ChainProcessor.WayPoints
                                                     , ChainProcessor.WayFragments );

        bPathHit = hit ? true : bPathHit;
    }

    if( bPathHit )
    {
        if( InPath->GetClass() == FOdysseyVectorPath::StaticClass() )
        {
            bRemovePath = ParseChainProcessors( InPath
                                              , ChainProcessors
                                              , oAddedPathArray
                                              , oAddedVertexArray
                                              , oAddedSegmentArray
                                              , oRemovedVertexArray
                                              , oRemovedSegmentArray );
        }

        // Erase the whole primitive
        if( InPath->HasBaseClass( FOdysseyVectorPrimitive::StaticClass() ) )
        {
            switch( PrimitiveBehaviour )
            {
                case EOdysseyPainterEditorVectorEraserPrimitiveBehaviour::Delete :
                    bRemovePath = true;
                break;

                case EOdysseyPainterEditorVectorEraserPrimitiveBehaviour::ConvertToPath :
                {
                    bool bSaveSplit = bSplit;

                    // forcing bSplit to true to force the creation of a Path from
                    // the primitive
                    bSplit = true;
                    bRemovePath = ParseChainProcessors( InPath
                                                      , ChainProcessors
                                                      , oAddedPathArray
                                                      , oAddedVertexArray
                                                      , oAddedSegmentArray
                                                      , oRemovedVertexArray
                                                      , oRemovedSegmentArray );
                    bSplit = bSaveSplit;
                }
                break;

                // do nothing, same for the default behaviour, left for clarity
                case EOdysseyPainterEditorVectorEraserPrimitiveBehaviour::Keep :
                default :
                break;
            };
        }
    }

    return bRemovePath;
}

bool
FOdysseyPainterEditorVectorEraser::ParseChainProcessors( FOdysseyVectorPath* InPath
                                                       , TArray<FChainProcessor>& InChainProcessors
                                                       , TArray<FOdysseyVectorObject*>& oAddedPathArray
                                                       , TArray<FOdysseyVectorVertex*>& oAddedVertexArray
                                                       , TArray<FOdysseyVectorSegment*>& oAddedSegmentArray
                                                       , TArray<FOdysseyVectorVertex*>& oRemovedVertexArray
                                                       , TArray<FOdysseyVectorSegment*>& oRemovedSegmentArray )
{
    uint32 removedSegmentCountBeforeAlter = oRemovedSegmentArray.Num();
    uint32 removedVertexCountBeforeAlter = oRemovedVertexArray.Num();
    uint32 addedSegmentCountBeforeAlter = oAddedSegmentArray.Num();
    uint32 addedVertexCountBeforeAlter = oAddedVertexArray.Num();

    // every chain is parsed: in split mode the untouched chains also go to new paths
    for( FChainProcessor& ChainProcessor : InChainProcessors )
    {
        // proceed now we know we have hit anything
        // determine which vertices / segments will be deleted and which will be kept
        // it differs in SPLIT and NOSPLIT modes.
        ParseChainWayPoints( InPath
                           , ChainProcessor.WayPoints
                           , ChainProcessor.WayFragments
                           , oAddedPathArray
                           , oAddedVertexArray
                           , oAddedSegmentArray
                           , oRemovedVertexArray
                           , oRemovedSegmentArray );
    }

    for( int i = removedSegmentCountBeforeAlter; i < oRemovedSegmentArray.Num(); i++ )
    {
        oRemovedSegmentArray[i]->GetOwnerAsPath()->RemoveSegment( oRemovedSegmentArray[i] );
    }

    for( int i = removedVertexCountBeforeAlter; i < oRemovedVertexArray.Num(); i++ )
    {
        oRemovedVertexArray[i]->GetOwnerAsPath()->RemoveVertex( oRemovedVertexArray[i] );
    }

    for( int i = addedVertexCountBeforeAlter; i < oAddedVertexArray.Num(); i++ )
    {
        oAddedVertexArray[i]->GetOwnerAsPath()->AddVertex( oAddedVertexArray[i] );
    }

    for( int i = addedSegmentCountBeforeAlter; i < oAddedSegmentArray.Num(); i++ )
    {
        oAddedSegmentArray[i]->GetOwnerAsPath()->AddSegment( oAddedSegmentArray[i] );
    }

    //UE_LOG(LogTemp, Warning, TEXT("Removed Segments: %d"), oRemovedSegmentArray.Num() );
    //UE_LOG(LogTemp, Warning, TEXT("Removed Vertices: %d"), oRemovedVertexArray.Num() );
    //UE_LOG(LogTemp, Warning, TEXT("Added Segments: %d"), oAddedVertexArray.Num() );
    //UE_LOG(LogTemp, Warning, TEXT("Added Vertices: %d"), oAddedSegmentArray.Num() );

    InPath->Invalidate( FOdysseyVectorPathInvalidationFlags().SetVertexAltered()
                                                             .SetSegmentAltered()
                                                             .SetVertexAddedOrRemoved()
                                                             .SetSegmentAddedOrRemoved()
                                                             .SetAltered()
                                                             .SetColor() );

    // in split mode the kept parts are in new paths, the original path is removed
    return bSplit || ( ( InPath->GetVertexList().Num() == 0 ) && ( InPath->GetSegmentList().Num() == 0 ) );
}

void
FOdysseyPainterEditorVectorEraser::EraseSections( FOdysseyVectorGroupPaint* InPaintGroup
                                                , TArray<FOdysseyVectorObject*>& oAddedPathArray
                                                , TArray<FOdysseyVectorVertex*>& oAddedVertexArray
                                                , TArray<FOdysseyVectorSegment*>& oAddedSegmentArray
                                                , TArray<FOdysseyVectorObject*>& oRemovedPathArray
                                                , TArray<FOdysseyVectorVertex*>& oRemovedVertexArray
                                                , TArray<FOdysseyVectorSegment*>& oRemovedSegmentArray )
{
    BLImageData imageData;

    Mask.get_data( &imageData );

    InPaintGroup->MarkErasedSections( Mask );

    // do not use mPathList because it may contains the canvas path
    for( FOdysseyVectorObject* child : InPaintGroup->GetPathList() )
    {
        if( child->GetClass() == FOdysseyVectorPath::StaticClass() )
        {
            FOdysseyVectorPath* path = static_cast<FOdysseyVectorPath*>( child );

            // do not erase the canvas path
            if( path != InPaintGroup->GetCanvasPath() )
            {
                if( path->HasErasedSection() )
                {
                    if( ErasePath( path
                                 , oAddedPathArray
                                 , oAddedVertexArray
                                 , oAddedSegmentArray
                                 , oRemovedVertexArray
                                 , oRemovedSegmentArray
                                 , true ) )
                    {
                        oRemovedPathArray.Add( path );
                    }
                }
            }
        }
    }

    InPaintGroup->UnmarkErasedSections();

    // also check paths that were not intersected. If they hit, delete the whole thing.
    // do not use mPathList because it may contains the canvas path
    for( FOdysseyVectorObject* child : InPaintGroup->GetChildrenList() )
    {
        if( child->GetClass() == FOdysseyVectorPath::StaticClass() )
        {
            FOdysseyVectorPath* path = static_cast<FOdysseyVectorPath*>( child );

            if( path->GetPaintingCode() != InPaintGroup->GetPaintingCode() )
            {
                for( FOdysseyVectorChain& chain : path->GetChainArray() )
                {
                     // used just for being able to call the EraseChainSegments()
                    TArray<FWayFragment> wayFragmentArray;
                     // used just for being able to call the EraseChainSegments()
                    TArray<FWayPoint> wayPointArray;

                    wayPointArray.Reserve( 10 );
                    wayFragmentArray.Reserve( 10 );

                    if( EraseChainSegments( path
                                          , chain
                                          , &imageData
                                          , wayPointArray
                                          , wayFragmentArray ) )
                    {
                        for( FOdysseyVectorVertex* vertex : chain.GetVertexArray() )
                        {
                            path->RemoveVertex( vertex );

                           oRemovedVertexArray.Add( vertex );
                        }

                        for( FOdysseyVectorSegment* segment : chain.GetSegmentArray() )
                        {
                            path->RemoveSegment( segment );

                            oRemovedSegmentArray.Add( segment );
                        }
                    }
                }

                if( path->GetSegmentList().Num() == 0 )
                {
                    oRemovedPathArray.Add( path );
                }
            }
        }
    }
}

FOdysseyPainterEditorVectorEraser::FWayFragment::FWayFragment( FOdysseyVectorSegment* InSegment
                                                             , FWayPoint* InWayPoint0
                                                             , FWayPoint* InWayPoint1
                                                             , bool bInErased )
{
    Segment = InSegment;

    WayPoint0 = InWayPoint0;
    WayPoint1 = InWayPoint1;

    WayPoint0->Fragments.Add( this );
    WayPoint1->Fragments.Add( this );

    bErased = bInErased;

    if( WayPoint0->Flags & FWayPoint::Original )
    {
        T0 = WayPoint0->OriginalVertex->GetIndex( Segment );
    }
    else
    {
        T0 = WayPoint0->T;
    }

    if( WayPoint1->Flags & FWayPoint::Original )
    {
        T1 = WayPoint1->OriginalVertex->GetIndex( Segment );
    }
    else
    {
        T1 = WayPoint1->T;
    }
}

FOdysseyPainterEditorVectorEraser::FWayFragment*
FOdysseyPainterEditorVectorEraser::FWayPoint::GetOtherFragment( FWayFragment* WayFragment )
{
    for( FWayFragment* CandidateFragment : Fragments )
    {
        if( CandidateFragment != WayFragment )
        {
            return CandidateFragment;
        }
    }

    return nullptr;
}

FOdysseyPainterEditorVectorEraser::FWayPoint*
FOdysseyPainterEditorVectorEraser::FWayFragment::GetOtherWayPoint( FWayPoint* WayPoint )
{
    if( WayPoint0 == WayPoint )
    {
        return WayPoint1;
    }

    if( WayPoint1 == WayPoint )
    {
        return WayPoint0;
    }

    return nullptr;
}

// static
uint32
FOdysseyPainterEditorVectorEraser::GetErasureFlags( FOdysseyVectorVertex* iVertex
                                                  , eVertexSectionTypeQuery iQuery
                                                  , FOdysseyVectorObject* iOwner
                                                  , FOdysseyVectorSegment* iSegment )
{
    uint32 erasedSectionCount;
    uint32 sectionCount;

    erasedSectionCount = iVertex->GetErasedSectionCount( iQuery, iOwner, iSegment );
    sectionCount = iVertex->GetSectionCount( iQuery, iOwner, iSegment );

    if( erasedSectionCount == 0 )
    {
        return FWayPoint::OutsideErasureArea;
    }

    if( erasedSectionCount && ( erasedSectionCount != sectionCount ) )
    {
        return FWayPoint::BordersErasureArea;
    }

    if( erasedSectionCount && ( erasedSectionCount == sectionCount ) )
    {
        return FWayPoint::InsideErasureArea;
    }

    return 0;
}

bool
FOdysseyPainterEditorVectorEraser::EraseChainSections( FOdysseyVectorPath* InPath
                                                     , FOdysseyVectorChain& InChain
                                                     , TArray<FWayPoint>& oWayPointBuffer
                                                     , TArray<FWayFragment>& oWayFragmentBuffer )
{
    TArray<FOdysseyVectorSection*> pickedSectionArray;
    FOdysseyVectorVertex* firstVertex = InChain.GetVertexArray()[0];
    FOdysseyVectorSegment* firstSegment = InChain.GetSegmentArray()[0];
    FOdysseyVectorVertex* currentVertex = firstVertex;
    FOdysseyVectorVertex* chainedVertex = firstVertex;
    uint32 waypointReserveCount = 1;
    bool hasHit = false;

    for( FOdysseyVectorSegment* segment : InChain.GetSegmentArray() )
    {
        waypointReserveCount += segment->GetSectionCount();
    }

    oWayPointBuffer.Empty();
    // reserve 1 point per vertex + 2 point per segment
    oWayPointBuffer.Reserve( waypointReserveCount );

    oWayFragmentBuffer.Empty();
    // reserve 3 segment per segment
    oWayFragmentBuffer.Reserve( InChain.GetSegmentArray().Num() * 3 );

    for( FOdysseyVectorVertex* vertex : InChain.GetVertexArray() )
    {
        uint32 erasureFlag = GetErasureFlags( vertex
                                            , eVertexSectionTypeQuery::SameOwner
                                            , InPath
                                            , nullptr );
        uint32 vertexID = oWayPointBuffer.Num();

        if( ( erasureFlag & FWayPoint::OutsideErasureArea ) == 0 )
        {
            hasHit = true;
        }

        // T is not read for original waypoints, the fragment uses GetIndex
        oWayPointBuffer.Emplace( vertex, 0.0, erasureFlag | FWayPoint::Original );

        vertex->SetID( vertexID );
    }

    // record subsequent vertices
    for( FOdysseyVectorSegment* segment : InChain.GetSegmentArray() )
    {
        FOdysseyVectorVertex* segmentVertex0 = segment->GetVertex(0);
        FOdysseyVectorSection* sectionBuffer = segment->GetSectionBuffer();
        uint32 sectionCount = segment->GetSectionCount();
        uint32 startIndex = ( segmentVertex0 == currentVertex ) ? 0 : ( sectionCount - 1 );
        int32 stepIndex = ( segmentVertex0 == currentVertex ) ?  1 : - 1;
        uint32 nextVertexIndex = ( segmentVertex0 == currentVertex ) ? 1 : 0;

        for( uint32 i = 0, n = startIndex; i < sectionCount; i++, n += stepIndex )
        {
            FOdysseyVectorSection* section = &sectionBuffer[n];
            FOdysseyVectorVertex* nextVertex = section->GetOtherVertex( currentVertex );
            FWayPoint* chainedWayPoint = &oWayPointBuffer.Last();

            if( nextVertex->GetClass() == FOdysseyVectorVertex::StaticClass() )
            {
                oWayFragmentBuffer.Emplace( segment
                                          , &oWayPointBuffer[chainedVertex->GetID()]
                                          , &oWayPointBuffer[nextVertex->GetID()]
                                          , section->IsErased() );

                chainedVertex = nextVertex;
            }

            if( nextVertex->GetClass() == FOdysseyVectorVertexIntersection::StaticClass() )
            {
                FOdysseyVectorVertexIntersection* intersectionVertex = static_cast<FOdysseyVectorVertexIntersection*>(nextVertex);

                uint32 erasureFlag = GetErasureFlags( nextVertex
                                                    , eVertexSectionTypeQuery::SameSegment
                                                    , nullptr
                                                    , segment );

                if( ( erasureFlag & FWayPoint::OutsideErasureArea ) == 0 )
                {
                    hasHit = true;
                }

                if( erasureFlag & FWayPoint::BordersErasureArea )
                {
                    double t = section->GetSegmentT( nextVertexIndex );
                    uint32 vertexID = oWayPointBuffer.Num();

                    // the vertex is created and placed at t by Extract
                    oWayPointBuffer.Emplace( t, erasureFlag );

                    intersectionVertex->SetID( vertexID );

                    oWayFragmentBuffer.Emplace( segment
                                              , &oWayPointBuffer[chainedVertex->GetID()]
                                              , &oWayPointBuffer[nextVertex->GetID()]
                                              , section->IsErased() );

                    chainedVertex = nextVertex;
                }
            }

            currentVertex = nextVertex;
        }
    }

    return hasHit;
}

//static
FOdysseyPainterEditorVectorEraser::FStartingPoint
FOdysseyPainterEditorVectorEraser::GetStartingPoint( FWayPoint* WayPoint, FWayFragment* Fragment )
{
    FWayPoint* CurrWayPoint = WayPoint;
    FWayFragment* CurrFragment = Fragment;

    // extend prev
    while( CurrFragment )
    {
        FWayFragment* PrevFragment = CurrWayPoint->GetOtherFragment( CurrFragment );

        if( ( PrevFragment == nullptr )
         || ( PrevFragment == Fragment ) // loop prevention
         || ( ( PrevFragment->bErased == true ) &&  ( CurrFragment->bErased == false ) ) )
        {
            return FStartingPoint( CurrWayPoint, CurrFragment );
        }

        CurrWayPoint = PrevFragment->GetOtherWayPoint( CurrWayPoint );
        CurrFragment = PrevFragment;
    }

    return FStartingPoint( CurrWayPoint, CurrFragment ); // this case should never be met anyways. theorically
}

// static
FOdysseyPainterEditorVectorEraser::ESegmentAdditionFlags
FOdysseyPainterEditorVectorEraser::SegmentAdditionPolicy( FWayPoint* WayPoint, FWayFragment* Fragment, bool bSplit )
{
    ESegmentAdditionFlags retFlags = ESegmentAdditionFlags::None;
    FWayFragment* PrevFragment = WayPoint->GetOtherFragment( Fragment );

    if( bSplit )
    {
        if( Fragment->bErased == false )
        {
            if( ( PrevFragment == nullptr ) || PrevFragment->bErased )
            {
                retFlags |= ESegmentAdditionFlags::CreateNewPath;
            }

            retFlags |= ESegmentAdditionFlags::CreateDerivedSegment;
        }
    }
    else
    {
        if( Fragment->bErased == true )
        {
            retFlags |= ESegmentAdditionFlags::RemoveOriginalSegment;
        }
        else
        {
            if( ( ( Fragment->WayPoint0->Flags & FWayPoint::Original ) ==  0 )
             || ( ( Fragment->WayPoint1->Flags & FWayPoint::Original ) ==  0 ) )
            {
                retFlags |= ESegmentAdditionFlags::CreateDerivedSegment;
            }
        }
    }

    return retFlags;
}

// static
FOdysseyPainterEditorVectorEraser::EVertexAdditionFlags
FOdysseyPainterEditorVectorEraser::VertexAdditionPolicy( FWayPoint* WayPoint, bool bSplit )
{
    EVertexAdditionFlags retFlags = EVertexAdditionFlags::None;

    if( bSplit )
    {
        if( WayPoint->Flags & FWayPoint::Original )
        {
            // BordersErasureArea only in Section mode: a vertex between an erased section and a kept one
            if( WayPoint->Flags & ( FWayPoint::OutsideErasureArea | FWayPoint::BordersErasureArea ) )
            {
                retFlags |= ( EVertexAdditionFlags::CreateDerivedVertex );
            }
        }
    }
    else
    {
        if( WayPoint->Flags & FWayPoint::InsideErasureArea )
        {
            if( WayPoint->Flags & FWayPoint::Original )
            {
                retFlags |= EVertexAdditionFlags::RemoveOriginalVertex;
            }
        }

        // BordersErasureArea only in Section mode: a vertex between an erased section and a kept one
        if( WayPoint->Flags & ( FWayPoint::OutsideErasureArea | FWayPoint::BordersErasureArea ) )
        {
            if( WayPoint->Flags & FWayPoint::Original )
            {
                retFlags |= EVertexAdditionFlags::KeepOriginalVertex;
            }
        }
    }

    if( WayPoint->Flags & FWayPoint::BordersErasureArea )
    {
        if( ( WayPoint->Flags & FWayPoint::Original ) == 0 )
        {
            retFlags |= EVertexAdditionFlags::CreateBoundaryVertex;
        }
    }

    return retFlags;
}

// static
FOdysseyVectorVertex*
FOdysseyPainterEditorVectorEraser::AssignVertex( FOdysseyVectorPath* InOwnerPath
                                               , FWayPoint& WayPoint
                                               , TArray<FOdysseyVectorVertex*>& oAddedVertexArray
                                               , TArray<FOdysseyVectorVertex*>& oRemovedVertexArray
                                               , bool bSplit )
{
    if( WayPoint.AssignedVertex == nullptr )
    {
        EVertexAdditionFlags VertexAdditionFlags = VertexAdditionPolicy( &WayPoint, bSplit );

        if( ( VertexAdditionFlags & EVertexAdditionFlags::RemoveOriginalVertex ) == EVertexAdditionFlags::RemoveOriginalVertex )
        {
            // mark original vertex for deletion. No duplicates (duplicates happen in case of loops)
            if( oRemovedVertexArray.Contains( WayPoint.OriginalVertex ) == false )
            {
                oRemovedVertexArray.Add( WayPoint.OriginalVertex );
            }
        }

        // boundary vertices are guaranteed unique per nature, no need to check uniqueness
        if( ( VertexAdditionFlags & EVertexAdditionFlags::CreateBoundaryVertex ) == EVertexAdditionFlags::CreateBoundaryVertex )
        {
            // coords and radius are set by Extract
            WayPoint.AssignedVertex = new FOdysseyVectorVertex( 0.0, 0.0, 0.0 );
            // the vertex is added to its owner after the parsing
            WayPoint.AssignedVertex->SetOwner( InOwnerPath );

            oAddedVertexArray.Add( WayPoint.AssignedVertex );
        }

        if( ( VertexAdditionFlags & EVertexAdditionFlags::CreateDerivedVertex ) == EVertexAdditionFlags::CreateDerivedVertex )
        {
            // waypoint.AssignedVertex will already be existing in case of a loop
            if( WayPoint.AssignedVertex == nullptr )
            {
                WayPoint.AssignedVertex = new FOdysseyVectorVertex( 0.0, 0.0, 0.0 );
                WayPoint.AssignedVertex->SetOwner( InOwnerPath );

                oAddedVertexArray.Add( WayPoint.AssignedVertex );

                // Import alignment settings
                if( WayPoint.OriginalVertex->IsHandleAligned() )
                {
                    WayPoint.AssignedVertex->EnableHandleAlignment( FOdysseyVectorVertex::EHandleAlignmentPolicy::None );
                }
                else
                {
                    WayPoint.AssignedVertex->DisableHandleAlignment();
                }
            }
        }

        if( ( VertexAdditionFlags & EVertexAdditionFlags::KeepOriginalVertex ) == EVertexAdditionFlags::KeepOriginalVertex )
        {
            WayPoint.AssignedVertex = WayPoint.OriginalVertex;
        }
    }

    return WayPoint.AssignedVertex;
}

void
FOdysseyPainterEditorVectorEraser::ParseChainWayPoints( FOdysseyVectorPath* InPath
                                                      , TArray<FWayPoint>& iWayPointBuffer
                                                      , TArray<FWayFragment>& iWayFragmentBuffer
                                                      , TArray<FOdysseyVectorObject*>& oAddedPathArray
                                                      , TArray<FOdysseyVectorVertex*>& oAddedVertexArray
                                                      , TArray<FOdysseyVectorSegment*>& oAddedSegmentArray
                                                      , TArray<FOdysseyVectorVertex*>& oRemovedVertexArray
                                                      , TArray<FOdysseyVectorSegment*>& oRemovedSegmentArray )
{
    uint32 addedSegmentCountBeforeAlter = oAddedSegmentArray.Num();
    FOdysseyVectorPath* currentPath = InPath;

    if( iWayPointBuffer.Num() )
    {
        FWayPoint* FirstWayPoint = &iWayPointBuffer[0];
        FWayFragment* FirstFragment = &iWayFragmentBuffer[0];
        FStartingPoint StartingPoint = GetStartingPoint( FirstWayPoint, FirstFragment );
        FWayFragment* CurrFragment = StartingPoint.WayFragment;
        FWayPoint* CurrWayPoint = StartingPoint.WayPoint;

        while( CurrFragment )
        {
            FWayPoint* wayPoint0 = CurrFragment->WayPoint0;
            FWayPoint* wayPoint1 = CurrFragment->WayPoint1;
            ESegmentAdditionFlags segmentAdditionFlags = SegmentAdditionPolicy( CurrWayPoint, CurrFragment, bSplit );
            FWayPoint* NextWayPoint = CurrFragment->GetOtherWayPoint( CurrWayPoint );
            FWayFragment* NextFragment = NextWayPoint->GetOtherFragment( CurrFragment );

            // in split mode a kept starting fragment always starts a new path, even on a closed chain without erased fragment
            if( bSplit && ( CurrFragment == StartingPoint.WayFragment ) && ( CurrFragment->bErased == false ) )
            {
                segmentAdditionFlags |= ESegmentAdditionFlags::CreateNewPath;
            }

            if( VertexAdditionPolicy( wayPoint0, bSplit ) == EVertexAdditionFlags::RemoveOriginalVertex )
            {
                // mark original vertex for deletion. No duplicates
                if( oRemovedVertexArray.Contains( wayPoint0->OriginalVertex ) == false )
                {
                    oRemovedVertexArray.Add( wayPoint0->OriginalVertex );
                }
            }

            if( VertexAdditionPolicy( wayPoint1, bSplit ) == EVertexAdditionFlags::RemoveOriginalVertex )
            {
                // mark original vertex for deletion. No duplicates
                if( oRemovedVertexArray.Contains( wayPoint1->OriginalVertex ) == false )
                {
                    oRemovedVertexArray.Add( wayPoint1->OriginalVertex );
                }
            }

            if( ( segmentAdditionFlags & ESegmentAdditionFlags::RemoveOriginalSegment ) == ESegmentAdditionFlags::RemoveOriginalSegment )
            {
                // mark original segment for deletion. No duplicates
                if( oRemovedSegmentArray.Contains( CurrFragment->Segment ) == false )
                {
                    oRemovedSegmentArray.Add( CurrFragment->Segment );
                }
            }

            if( ( segmentAdditionFlags & ESegmentAdditionFlags::CreateNewPath ) == ESegmentAdditionFlags::CreateNewPath )
            {
                currentPath = new FOdysseyVectorPath( InPath->GetName() );
                // for postprocessing. the path is not added to the parent yet
                currentPath->SetParent( InPath->GetParent() );
                InPath->ExportParam( currentPath, true );
                InPath->CopyTransformation( *currentPath );

                oAddedPathArray.Add( currentPath );
            }

            if( ( segmentAdditionFlags & ESegmentAdditionFlags::CreateDerivedSegment ) == ESegmentAdditionFlags::CreateDerivedSegment )
            {
                FOdysseyVectorVertex* DestVertex0 = AssignVertex( currentPath
                                                                , *wayPoint0
                                                                , oAddedVertexArray
                                                                , oRemovedVertexArray
                                                                , bSplit );
                FOdysseyVectorVertex* DestVertex1 = AssignVertex( currentPath
                                                                , *wayPoint1
                                                                , oAddedVertexArray
                                                                , oRemovedVertexArray
                                                                , bSplit );

                FOdysseyVectorSegment* NewSegment = ( CurrFragment->T0 < CurrFragment->T1 ) ? CurrFragment->Segment->Extract( currentPath
                                                                                                                            , DestVertex0
                                                                                                                            , CurrFragment->T0
                                                                                                                            , DestVertex1
                                                                                                                            , CurrFragment->T1 )
                                                                                            : CurrFragment->Segment->Extract( currentPath
                                                                                                                            , DestVertex1
                                                                                                                            , CurrFragment->T1
                                                                                                                            , DestVertex0
                                                                                                                            , CurrFragment->T0 );

                // mark new segment for addition
                oAddedSegmentArray.Add( NewSegment );
            }

            CurrWayPoint = NextWayPoint;
            CurrFragment = ( NextFragment == StartingPoint.WayFragment ) ? nullptr : NextFragment;
        }
    }
}

// returns current alpha value
uint8
FOdysseyPainterEditorVectorEraser::GetAlpha( int32 iX, int32 iY, BLImageData* iImageData )
{
    if( ( iX >= 0 ) && ( iX < iImageData->size.w )
     && ( iY >= 0 ) && ( iY < iImageData->size.h ) )
    {
        uint8 *pixel = static_cast<uint8*>( iImageData->pixel_data );
        uint32 offset = ( iY * iImageData->stride ) + iX;

        return pixel[offset];
    }

    return 0;
}

// returns true if there were any intersection with the erasure zone
bool
FOdysseyPainterEditorVectorEraser::CheckContrast( uint8 iAlphaValue0, uint8 iAlphaValue1 )
{
    if( ( ( iAlphaValue0 == 0 ) && iAlphaValue1 )
     || ( iAlphaValue0 && ( iAlphaValue1 == 0 ) ) )
    {
        return true;
    }

    return false;
}

// returns the waypoint to chain a next waypoint with
void
FOdysseyPainterEditorVectorEraser::TraceLine( FOdysseyVectorSegment* InSegment
                                            , int32 iX0
                                            , int32 iY0
                                            , double iT0
                                            , int32 iX1
                                            , int32 iY1
                                            , double iT1
                                            , BLImageData* iImageData
                                            , TArray<FWayPoint>& oWayPointBuffer
                                            , TArray<FMetaFragment>& oMetaFragmentBuffer )
{
    int32  dx  = ( iX1 - iX0 );
    uint32 ddx = abs ( dx );
    int32  dy  = ( iY1 - iY0 );
    uint32 ddy = abs ( dy );
    double dt  = ( iT1 - iT0 );
    int32  dd  = ( ddx > ddy ) ? ddx : ddy;
    int32  px  = ( dx > 0 ) ? 1 : -1;
    int32  py  = ( dy > 0 ) ? 1 : -1;
    double pt  = ( dd ) ? dt / dd : 0.0f;
    int32  x   = iX0;
    int32  y   = iY0;
    double t   = iT0;
    uint32 cumul = 0;
    uint8 lastAlphaValue = GetAlpha( iX0, iY0, iImageData );
    double lastT = iT0;

    if ( ddx > ddy )
    {
        for ( uint32 i = 0; i <= ddx; i++ )
        {
            uint8 alphaValue = GetAlpha( x, y, iImageData );

            if( CheckContrast( alphaValue, lastAlphaValue ) )
            {
                // coords will always be right outside the erasure area
                double BestT = alphaValue ? lastT : t;
                uint32 WaypointID = oWayPointBuffer.Num();

                oWayPointBuffer.Emplace( BestT, FWayPoint::BordersErasureArea );

                oMetaFragmentBuffer.Emplace( InSegment
                                           , WaypointID - 1
                                           , WaypointID
                                           , lastAlphaValue ? true : false );
            }

            lastAlphaValue = alphaValue;
            lastT = t;

            cumul += ddy;
            x     += px;
            t     += pt;

            if ( cumul >= ddx )
            {
                cumul -= ddx;
                y     += py;
            }
        }
    }
    else
    {
        for ( uint32 i = 0; i <= ddy; i++ )
        {
            uint8 alphaValue = GetAlpha( x, y, iImageData );

            if( CheckContrast( alphaValue, lastAlphaValue ) )
            {
                // coords will always be right outside the erasure area
                double BestT = alphaValue ? lastT : t;
                uint32 WaypointID = oWayPointBuffer.Num();

                oWayPointBuffer.Emplace( BestT, FWayPoint::BordersErasureArea );

                oMetaFragmentBuffer.Emplace( InSegment
                                           , WaypointID - 1
                                           , WaypointID
                                           , lastAlphaValue ? true : false );
            }

            lastAlphaValue = alphaValue;
            lastT = t;

            cumul += ddx;
            y     += py;
            t     += pt;

            if ( cumul >= ddy )
            {
                cumul -= ddy;
                x     += px;
            }
        }
    }
}

void
FOdysseyPainterEditorVectorEraser::VertexToWaypoint( FOdysseyVectorPath* InPath
                                                   , BLImageData* iImageData
                                                   , FOdysseyVectorVertex* iVertex
                                                   , double iT
                                                   , TArray<FWayPoint>& oWayPointBuffer )
{
    BLMatrix2D& worldMatrix = InPath->GetWorldMatrix();
    FVector2D& coords = iVertex->GetPosition();
    BLPoint point = worldMatrix.map_point( coords.X, coords.Y );
    uint8 alpha = GetAlpha( point.x, point.y, iImageData );

    if( alpha == 0 ) // vertex in dark zone, keep it
    {
        oWayPointBuffer.Emplace( iVertex
                               , iT
                               , FWayPoint::OutsideErasureArea
                               | FWayPoint::Original );
    }
    else
    {
        oWayPointBuffer.Emplace( iVertex
                               , iT
                               , FWayPoint::InsideErasureArea
                               | FWayPoint::Original );
    }
}

bool
FOdysseyPainterEditorVectorEraser::EraseChainSegments( FOdysseyVectorPath* InPath
                                                     , FOdysseyVectorChain& InChain
                                                     , BLImageData* iImageData
                                                     , TArray<FWayPoint>& oWayPointBuffer
                                                     , TArray<FWayFragment>& oWayFragmentBuffer )
{
    BLMatrix2D& worldMatrix = InPath->GetWorldMatrix();
    FOdysseyVectorVertex* firstVertex = InChain.GetVertexArray()[0];
    TArray<FMetaFragment> metaFragmentBuffer;
    bool hasHit = false;

    if( InChain.GetSegmentArray().Num() )
    {
        FOdysseyVectorSegment* firstSegment = InChain.GetSegmentArray()[0];

        oWayPointBuffer.Empty();
        // reserve 4 point per segment to limit reallocations (just for performance)
        oWayPointBuffer.Reserve( InChain.GetSegmentArray().Num() * 4 );

        // reserve 3 meta segment per segment, just for performance
        metaFragmentBuffer.Reserve( InChain.GetSegmentArray().Num() * 3 );

        // create the waypoint of the first vertex of the chain
        VertexToWaypoint( InPath, iImageData, firstVertex, firstVertex->GetIndex( firstSegment ), oWayPointBuffer );

        // then create waypoints at each contrast change and at each following vertex
        InChain.IterateSegments( [ this
                                 , iImageData
                                 , firstVertex
                                 , InPath
                                 , &oWayPointBuffer
                                 , &metaFragmentBuffer
                                 , &worldMatrix ]( FOdysseyVectorVertex* vertex, FOdysseyVectorSegment* segment ) -> bool
        {
            // for better precision when the line has only few fractions. This is slow
            // and will be changed.
            segment->Update( FOdysseyVectorObject::EUpdateFlags::NeedPolyline );

            TArray<FOdysseyVectorFraction>& fractionCache = segment->GetFractionCache();
            FOdysseyVectorVertex* otherVertex = segment->GetOtherVertex( vertex );
            bool revert = ( vertex == segment->GetVertex(0) ) ? false : true;

            // create waypoints when the alpha value of the mask changes
            if( revert == false )
            {
            for( FOdysseyVectorFraction& fraction : fractionCache )
            {
                FVector2D& p0Coords = fraction.point[0]->GetPosition();
                FVector2D& p1Coords = fraction.point[1]->GetPosition();

                BLPoint p0 = worldMatrix.map_point( p0Coords.X, p0Coords.Y );
                BLPoint p1 = worldMatrix.map_point( p1Coords.X, p1Coords.Y );

                TraceLine( segment
                         , p0.x
                         , p0.y
                         , fraction.fromT
                         , p1.x
                         , p1.y
                         , fraction.toT
                         , iImageData
                         , oWayPointBuffer
                         , metaFragmentBuffer );
            }
            }
            else
            {
            // reverse order
            for( int32 i = fractionCache.Num() - 1; i >= 0; i-- )
            {
                FOdysseyVectorFraction& fraction = fractionCache[i];
                FVector2D& p0Coords = fraction.point[0]->GetPosition();
                FVector2D& p1Coords = fraction.point[1]->GetPosition();

                BLPoint p0 = worldMatrix.map_point( p0Coords.X, p0Coords.Y );
                BLPoint p1 = worldMatrix.map_point( p1Coords.X, p1Coords.Y );

                TraceLine( segment
                         , p1.x
                         , p1.y
                         , fraction.toT
                         , p0.x
                         , p0.y
                         , fraction.fromT
                         , iImageData
                         , oWayPointBuffer
                         , metaFragmentBuffer );
            }
            }

            uint32 LastFragmentWayPoint0Index;
            uint32 LastFragmentWayPoint1Index;

            if( firstVertex != otherVertex )
            {
                // create the last for the final vertex of the segment
                VertexToWaypoint( InPath, iImageData, otherVertex, otherVertex->GetIndex( segment ), oWayPointBuffer );

                LastFragmentWayPoint0Index = oWayPointBuffer.Num() - 2;
                LastFragmentWayPoint1Index = oWayPointBuffer.Num() - 1;
            }
            else // loop detected
            {
                LastFragmentWayPoint0Index = oWayPointBuffer.Num() - 1;
                LastFragmentWayPoint1Index = 0;
            }

            // last fragment
            metaFragmentBuffer.Emplace( segment
                                      , LastFragmentWayPoint0Index
                                      , LastFragmentWayPoint1Index
                                      , ( oWayPointBuffer[LastFragmentWayPoint1Index].Flags & FWayPoint::InsideErasureArea ) ? true : false );

            return false; // keep iterating;
        } );
    }

    oWayFragmentBuffer.Empty();
    oWayFragmentBuffer.Reserve( metaFragmentBuffer.Num() );

    // create fragments afterwards so that the waypoint pointers won't change due to array growing with push_backs
    for( FMetaFragment& metaFragment : metaFragmentBuffer )
    {
        FWayPoint* wayPoint0 = &oWayPointBuffer[metaFragment.WayPoint0Index];
        FWayPoint* wayPoint1 = &oWayPointBuffer[metaFragment.WayPoint1Index];

        oWayFragmentBuffer.Emplace( metaFragment.Segment
                                  , wayPoint0
                                  , wayPoint1
                                  , metaFragment.bErased );

        if( ( wayPoint0->Flags & FWayPoint::OutsideErasureArea ) == 0 )
        {
            hasHit = true;
        }

        if( ( wayPoint1->Flags & FWayPoint::OutsideErasureArea ) == 0 )
        {
            hasHit = true;
        }
    }

    return hasHit;
}
