// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorPath.h"
#include "OdysseyVectorSegmentCubic.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVector.h"

FOdysseyVectorPath::~FOdysseyVectorPath()
{
   // Free vertices and clear list in one go.
    mVertexList.RemoveAll( []( FOdysseyVectorVertex* iVertex )
                           {
                               delete iVertex;
                               return true;
                           });

   // Free segments and clear list in one go.
    mSegmentList.RemoveAll( []( FOdysseyVectorSegment* iSegment )
                           {
                               delete iSegment;
                               return true;
                           });
}

FOdysseyVectorPath::FOdysseyVectorPath( const FString& iName )
    : FOdysseyVectorObject( iName )
    , mPaintingCode( 0 )
    , mBrush( this )
{
    SetJointType( eVectorPathJointType::Radial, false );

    bFilled = false;
    SetMiterLimit( 4.0f, false );

    mChainArray.Reserve( 10 );

    //Invalidate();
/*
    mBrush = new BLImage();
    if( mBrush )
    {
        mBrush->readFromFile("C:\\Users\\Eric\\Desktop\\brush_test.png");
    }
*/
}

bool
FOdysseyVectorPath::HasBaseClass( uint32 iBaseClassID )
{
    if( mStaticClass == iBaseClassID )
    {
        return true;
    }

    return FOdysseyVectorObject::HasBaseClass( iBaseClassID );
}

void
FOdysseyVectorPath::ToVertexIndexAndSectionArray( TArray<uint32>& oVertexIndexArray
                                                , TArray<FOdysseyVectorSection*>& oSectionArray )
{
    if( mSegmentList.Num() )
    {
        FOdysseyVectorSegment *segment = GetFirstSegment();
        FOdysseyVectorVertex* firstVertex = segment->GetVertex(0);
        FOdysseyVectorVertex* vertex = firstVertex;

        do
        {
            FOdysseyVectorVertex* nextVertex = segment->GetOtherVertex( vertex );
            FOdysseyVectorSection* section = vertex->GetSection( segment );
            FOdysseyVectorSegment *nextSegment = nextVertex->GetOtherSegment( segment );

            oVertexIndexArray.Add( vertex->GetIndex( segment ) );
            oSectionArray.Add( section );

            vertex = nextVertex;
            segment = nextSegment;
        }
        while( segment && ( vertex != firstVertex ) );
    }
}

bool
FOdysseyVectorPath::HasIntersections()
{
    for( FOdysseyVectorSegment* segment : mSegmentList )
    {
        if( segment->GetIntersectionList().Num() )
        {
            return true;
        }
    }

    return false;
}

void
FOdysseyVectorPath::SelectVertex( FOdysseyVectorVertex* iVertex )
{
    iVertex->SetSelected( true );

    mSelectedVertexList.Add( iVertex );
}

void
FOdysseyVectorPath::SelectAllVertices()
{
    for( FOdysseyVectorVertex* vertex : mVertexList )
    {
        if( vertex->IsSelected() == false )
        {
            SelectVertex( vertex );
        }
    }
}

bool
FOdysseyVectorPath::IsLoop()
{
    return ( mSegmentList.Num() == mVertexList.Num() ) ? true : false;
}

bool
FOdysseyVectorPath::IsFilled()
{
    return bFilled;
}

FOdysseyVectorBrush&
FOdysseyVectorPath::GetBrush()
{
    return mBrush;
}

void
FOdysseyVectorPath::SetBrush( const FOdysseyVectorBrush& iBrush )
{
    mBrush = iBrush;

    Invalidate( FOdysseyVectorObjectInvalidationFlags().Set(FOdysseyVectorObjectInvalidationFlags::COLOR) );
}

void
FOdysseyVectorPath::SetFilled( bool iIsFilled )
{
    bFilled = iIsFilled;

    Invalidate( FOdysseyVectorObjectInvalidationFlags().Set(FOdysseyVectorObjectInvalidationFlags::COLOR) );
}

eVectorPathJointType
FOdysseyVectorPath::GetJointType()
{
    return mJointType;
}

void
FOdysseyVectorPath::SetJointType( eVectorPathJointType iJointType, bool iInvalidate )
{
    mJointType = iJointType;

    if( iInvalidate )
    {
        InvalidateAllVertices();
        Invalidate( FOdysseyVectorObjectInvalidationFlags().Set(FOdysseyVectorObjectInvalidationFlags::SHAPE) );
    }
}

double
FOdysseyVectorPath::GetMiterLimit()
{
    return mMiterLimit;
}

void
FOdysseyVectorPath::SetMiterLimit( double iMiterLimit, bool iInvalidate )
{
    mMiterLimit = iMiterLimit;

    if( iInvalidate )
    {
        InvalidateAllVertices();
        Invalidate( FOdysseyVectorObjectInvalidationFlags().Set(FOdysseyVectorObjectInvalidationFlags::SHAPE) );
    }
}

void
FOdysseyVectorPath::ExportParam( FOdysseyVectorObject* iDestinationObject, bool iInvalidate )
{
    FOdysseyVectorObject::ExportParam( iDestinationObject, false );

    if( iDestinationObject->GetClass() == FOdysseyVectorPath::StaticClass() )
    {
        FOdysseyVectorPath* destinationPath = static_cast<FOdysseyVectorPath*>(iDestinationObject);

        destinationPath->SetBrush( mBrush );
        destinationPath->SetFilled( bFilled );
        destinationPath->SetJointType( mJointType, false );
        destinationPath->SetMiterLimit( mMiterLimit, false );
    }

    if( iInvalidate )
    {
        iDestinationObject->Invalidate( FOdysseyVectorObjectInvalidationFlags().Set(FOdysseyVectorObjectInvalidationFlags::SHAPE)
                                                                               .Set(FOdysseyVectorObjectInvalidationFlags::COLOR)
                                                                               .Set(FOdysseyVectorObjectInvalidationFlags::TOPOLOGY) );
    }
}

TArray<FOdysseyVectorChain>&
FOdysseyVectorPath::GetChainArray()
{
    return mChainArray;
}

void
FOdysseyVectorPath::UnselectAllVertices()
{
     mSelectedVertexList.RemoveAll( []( FOdysseyVectorVertex* iVertex )
                                    {
                                        iVertex->SetSelected( false );

                                        return true;
                                    } );
}

TArray<FOdysseyVectorVertex*>&
FOdysseyVectorPath::GetSelectedVertexList()
{
    return mSelectedVertexList;
}

void
FOdysseyVectorPath::SetPaintingCode( uint32 iPaintingCode )
{
    mPaintingCode = iPaintingCode;
}

uint32
FOdysseyVectorPath::GetPaintingCode()
{
    return mPaintingCode;
}

void
FOdysseyVectorPath::UpdateBBox()
{
    double xmin = DBL_MAX, ymin = DBL_MAX, xmax = -DBL_MAX, ymax = -DBL_MAX;
    bool hasBBox = false;

    for( FOdysseyVectorChain& chain : mChainArray )
    {
        if( chain.mBBox.GetArea() )
        {
            double rx1 = chain.mBBox.Min.X
                 , ry1 = chain.mBBox.Min.Y
                 , rx2 = chain.mBBox.Max.X
                 , ry2 = chain.mBBox.Max.Y;

            hasBBox = true;

            if ( rx1 < xmin ) xmin = rx1;
            if ( ry1 < ymin ) ymin = ry1;
            if ( rx2 > xmax ) xmax = rx2;
            if ( ry2 > ymax ) ymax = ry2;
        }
    }

    for( FOdysseyVectorVertex* vertex : mVertexList )
    {
        if( vertex->GetSegmentCount() )
        {
            FBox2D jointBBox = vertex->GetJoint().GetBBox( false );

            if( jointBBox.GetArea() )
            {
                double rx1 = jointBBox.Min.X
                     , ry1 = jointBBox.Min.Y
                     , rx2 = jointBBox.Max.X
                     , ry2 = jointBBox.Max.Y;

                hasBBox = true;

                if ( rx1 < xmin ) xmin = rx1;
                if ( ry1 < ymin ) ymin = ry1;
                if ( rx2 > xmax ) xmax = rx2;
                if ( ry2 > ymax ) ymax = ry2;
            }
        }
    }

    mBBox = ( hasBBox ) ? FBox2D( FVector2D( xmin, ymin ), FVector2D( xmax, ymax ) )
                        : FBox2D( ForceInit );
}

bool
FOdysseyVectorPath::HasVertex( FOdysseyVectorVertex* iVertex )
{
    if( mVertexList.Contains( iVertex ) == false )
    {
        return false;
    }

    return true;
}

bool
FOdysseyVectorPath::HasSegment( FOdysseyVectorSegment* iSegment )
{
    if( mSegmentList.Contains( iSegment ) == false )
    {
        return false;
    }

    return true;
}

/*
BLPath&
FOdysseyVectorPath::GetBLPath()
{
    return mBLPath;
}
*/

void
FOdysseyVectorPath::UpdateShape( uint32 iUpdateFlags )
{
    mBLPath.clear();

    // update invalidated segments only
    /*std::for_each( std::execution::par_unseq
                 , mInvalidatedSegmentList.begin()
                 , mInvalidatedSegmentList.end()
                 , [ this ]( FOdysseyVectorSegment *segment )*/

    // invalidate the whole bounding box to force redraw textured segments that are interdependent
    if( ( mBrush.GetTexture() && ( mBrush.ExtensionMode != eBrushExtensionMode::Segment ) )
     || ( mInvalidationFlags.bits[FOdysseyVectorObjectInvalidationFlags::COLOR] ) )
    {
        FOdysseyVectorCell* cell = GetCell();

        if( cell )
        {
            cell->InvalidateRect( GetBBox( false, true ) );
        }
    }

    if( iUpdateFlags & UPDATE_FORCE )
    {
        for ( FOdysseyVectorSegment* segment : mSegmentList )
        {
            segment->Update( iUpdateFlags );
        }
    }
    else
    {
        for ( FOdysseyVectorSegment* segment : mInvalidatedSegmentList )
        {
            segment->Update( iUpdateFlags );
        }

        // update vertices joints AFTER all segments are up to date
        for ( FOdysseyVectorSegment* segment : mInvalidatedSegmentList )
        {
            FOdysseyVectorVertex* vertex0 = segment->GetVertex(0);
            FOdysseyVectorVertex* vertex1 = segment->GetVertex(1);

            if( vertex0->IsInvalidated() )
            {
                vertex0->Update( vertex0->GetOtherSegment( segment ), segment, iUpdateFlags );
            }

            if( vertex1->IsInvalidated() )
            {
                vertex1->Update( segment, vertex1->GetOtherSegment( segment ), iUpdateFlags );
            }
        }
    }

    // clear this anyway
    mInvalidatedSegmentList.Empty();

    /*);*/

    if( mInvalidationFlags.bits[FOdysseyVectorObjectInvalidationFlags::TOPOLOGY] )
    {
        FindChains();
    }

    // Updates vertex chains' length and bounding box
    for( FOdysseyVectorChain& chain : mChainArray )
    {
        UpdateChain( &chain );
    }

    // TODO::Optimize this can be merged with the for loop above
    //UpdateBBox();

    // cache BL Path (for drawing structure for example)
    for ( FOdysseyVectorSegment* segment : mSegmentList )
    {
        FVector2D& point0 = segment->GetVertex(0)->GetCoords();
        FVector2D& point1 = segment->GetVertex(1)->GetCoords();

        if( segment->GetClass() == FOdysseyVectorSegmentCubic::StaticClass() )
        {
            FOdysseyVectorSegmentCubic* cubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(segment);
            FVector2D& ctrlPoint0 = cubicSegment->GetHandle(0)->GetCoords();
            FVector2D& ctrlPoint1 = cubicSegment->GetHandle(1)->GetCoords();

            mBLPath.move_to( point0.X, point0.Y );
            mBLPath.cubic_to( ctrlPoint0.X
                           , ctrlPoint0.Y
                           , ctrlPoint1.X
                           , ctrlPoint1.Y
                           , point1.X
                           , point1.Y );
        }
    }
}

bool
FOdysseyVectorPath::GetBBoxFromSelectedVertices( FBox2D& oBBox
                                                , bool iWithHandles
                                                , bool iWorld )
{
    double xmin, ymin, xmax, ymax;

    if( FOdysseyVectorVertex::GetMinMaxFromList( mSelectedVertexList
                                               , iWithHandles
                                               , iWorld
                                               , xmin
                                               , ymin
                                               , xmax
                                               , ymax ) )
    {
        oBBox = FBox2D( FVector2D( xmin, ymin ), FVector2D( xmax, ymax ) );

        return true;
    }

    return false;
}


static void
GetSelectedCubicSegmentHandles( FOdysseyVectorSegmentCubic* iCubicSegment
                              , TArray<FOdysseyVectorPoint*>& oPointArray
                              , ePointSelectionFlags iPointSelectionFlags )
{
    FOdysseyVectorVertex* vertex0 = iCubicSegment->GetVertex(0);
    FOdysseyVectorVertex* vertex1 = iCubicSegment->GetVertex(1);
    bool isSelected0 = vertex0->IsSelected();
    bool isSelected1 = vertex1->IsSelected();

    if( isSelected0 || isSelected1 )
    {
        FOdysseyVectorHandleSegment* segmentHandle0 = iCubicSegment->GetHandle(0);
        FOdysseyVectorHandleSegment* segmentHandle1 = iCubicSegment->GetHandle(1);

        if( isSelected0 )
        {
            if( iPointSelectionFlags & ePointSelectionFlags::Strict )
            {
                if( isSelected1 )
                {
                    oPointArray.Add( segmentHandle0 );
                }
            }
            else
            {
                oPointArray.Add( segmentHandle0 );
            }
        }

        if( isSelected1 )
        {
            if( iPointSelectionFlags & ePointSelectionFlags::Strict )
            {
                if( isSelected0 )
                {
                    oPointArray.Add( segmentHandle1 );
                }
            }
            else
            {
                oPointArray.Add( segmentHandle1 );
            }
        }
    }
}

void
FOdysseyVectorPath::GetSelectedVertices( TArray<FOdysseyVectorVertex*>& oVertexArray )
{
    oVertexArray.Reserve( oVertexArray.Num() + mSelectedVertexList.Num() );

    for( FOdysseyVectorVertex* vertex : mSelectedVertexList )
    {
        oVertexArray.Add( vertex );
    }
}

void
FOdysseyVectorPath::InvalidateSegment( FOdysseyVectorSegment* iSegment )
{
    if( iSegment->IsInvalidated() == false )
    {
        mInvalidatedSegmentList.Add( iSegment );
    }

    Invalidate( FOdysseyVectorObjectInvalidationFlags().Set(FOdysseyVectorObjectInvalidationFlags::SHAPE) );
}

void
FOdysseyVectorPath::AddVertex( FOdysseyVectorVertex* iVertex )
{
    mVertexList.Add( iVertex );

    iVertex->SetOwner( this );

    Invalidate( FOdysseyVectorObjectInvalidationFlags().Set(FOdysseyVectorObjectInvalidationFlags::SHAPE)
                                                       .Set(FOdysseyVectorObjectInvalidationFlags::TOPOLOGY) );
}

void
FOdysseyVectorPath::UnselectVertex( FOdysseyVectorVertex* iVertex )
{
    mSelectedVertexList.Remove( iVertex );

    iVertex->SetSelected( false );
}

void
FOdysseyVectorPath::RemoveVertex( FOdysseyVectorVertex* iVertex )
{
    mVertexList.Remove( iVertex );

    if( iVertex->IsSelected() )
    {
        UnselectVertex( iVertex );
    }

    Invalidate( FOdysseyVectorObjectInvalidationFlags().Set(FOdysseyVectorObjectInvalidationFlags::SHAPE)
                                                       .Set(FOdysseyVectorObjectInvalidationFlags::TOPOLOGY) );
    //iVertex->SetPath( nullptr );
}

void
FOdysseyVectorPath::RemoveAllVertices()
{
    mVertexList.RemoveAll( [this]( FOdysseyVectorVertex* vertex )
                           {
                               if( vertex->IsSelected() )
                               {
                                   UnselectVertex( vertex );
                               }

                               //vertex->SetPath( nullptr );

                               return true;
                           } );

    Invalidate( FOdysseyVectorObjectInvalidationFlags().Set(FOdysseyVectorObjectInvalidationFlags::SHAPE)
                                                       .Set(FOdysseyVectorObjectInvalidationFlags::TOPOLOGY) );
}

void
FOdysseyVectorPath::AddSegment( FOdysseyVectorSegment* iSegment, bool bInvalidate )
{
    mSegmentList.Add( iSegment );

    iSegment->SetOwner( this );

    iSegment->GetVertex(0)->AddSegment( iSegment );
    iSegment->GetVertex(1)->AddSegment( iSegment );

    if( bInvalidate )
    {
        InvalidateSegment( iSegment );

        // Invalidate vertices as well (for handle alignement e.g
        iSegment->GetVertex(0)->Invalidate();
        iSegment->GetVertex(1)->Invalidate();

        Invalidate( FOdysseyVectorObjectInvalidationFlags().Set(FOdysseyVectorObjectInvalidationFlags::SHAPE)
                                                           .Set(FOdysseyVectorObjectInvalidationFlags::TOPOLOGY) );
    }
}

void
FOdysseyVectorPath::RemoveAllSegments()
{
    mSegmentList.RemoveAll( []( FOdysseyVectorSegment* segment )
                            {
                                segment->GetVertex(0)->RemoveSegment( segment );
                                segment->GetVertex(1)->RemoveSegment( segment );

                                // segment->SetPath( nullptr );

                                return true;
                            } );

    // DO NOT invalidate the segments here, only the path. Otherwise the segment
    // would be added to the list of segments to invalidate BUT the segment does
    // not belong to the path anymore, leading to issues if it has been freed.
    Invalidate( FOdysseyVectorObjectInvalidationFlags().Set(FOdysseyVectorObjectInvalidationFlags::SHAPE)
                                                       .Set(FOdysseyVectorObjectInvalidationFlags::TOPOLOGY) );
}

void
FOdysseyVectorPath::RemoveSegment( FOdysseyVectorSegment* iSegment )
{
    mSegmentList.Remove( iSegment );

    iSegment->GetVertex(0)->RemoveSegment( iSegment );
    iSegment->GetVertex(1)->RemoveSegment( iSegment );

    //iSegment->SetPath( nullptr );

    // DO NOT invalidate the segment here, only the path. Otherwise the segment
    // would be added to the list of segments to invalidate BUT the segment does
    // not belong to the path anymore, leading to issues if it has been freed.
    Invalidate( FOdysseyVectorObjectInvalidationFlags().Set(FOdysseyVectorObjectInvalidationFlags::SHAPE)
                                                       .Set(FOdysseyVectorObjectInvalidationFlags::TOPOLOGY) );
}

void
FOdysseyVectorPath::Invalidate( const FOdysseyVectorObjectInvalidationFlags& iInvalidationFlags )
{
    //if( iInvalidationFlags & INVALIDATE_MATRIX )
    //{
        // Mark all segment as NOT painting ready to force recalculation of cached subsegments
        // use by the parent paint group
        // commented-out: causes issues when the path dores not directly belong to a paintgroup (belongs to a subgroup e.g)
        //for( FOdysseyVectorSegment* segment : mSegmentList )
        //{
        //    segment->SetPaintingReady( false );
        //}
    //}

    FOdysseyVectorObject::Invalidate( iInvalidationFlags );
}

TArray<FOdysseyVectorSegment*>&
FOdysseyVectorPath::GetSegmentList()
{
    return mSegmentList;
}

TArray<FOdysseyVectorVertex*>&
FOdysseyVectorPath::GetVertexList()
{
    return mVertexList;
}

FOdysseyVectorSegment*
FOdysseyVectorPath::GetLastSegment()
{
    if( mSegmentList.Num() == 0 ) return nullptr;

    return mSegmentList.Last();
}

FOdysseyVectorSegment*
FOdysseyVectorPath::GetFirstSegment()
{
    if( mSegmentList.Num() == 0 ) return nullptr;

    return mSegmentList[0];
}

FOdysseyVectorVertex*
FOdysseyVectorPath::GetLastVertex()
{
    if( mVertexList.Num() == 0 ) return nullptr;

    return mVertexList.Last();
}

FOdysseyVectorVertex*
FOdysseyVectorPath::GetFirstVertex()
{
    if( mVertexList.Num() == 0 ) return nullptr;

    return mVertexList[0];
}

void
FOdysseyVectorPath::InvalidateAllVertices()
{
    for( FOdysseyVectorVertex* vertex : mVertexList )
    {
        vertex->Invalidate();
    }
}

void
FOdysseyVectorPath::InvalidateAllSegments()
{
    for( FOdysseyVectorSegment* segment : mSegmentList )
    {
        segment->Invalidate();
    }
}

// static
FVector2D
FOdysseyVectorPath::GetPerpendicularVector( FOdysseyVectorVertex* iVertex, bool iNormalize )
{
    TArray<FOdysseyVectorSegment*>& segmentList = iVertex->GetSegmentList();
    FVector2D parallel = { 0.0f, 0.0f };
    FVector2D perpendicular = { 0.0f, 0.0f };

    if ( segmentList.Num() )
    {
        uint32 count = 0;

        for( FOdysseyVectorSegment *segment : segmentList )
        {
            if( segment->HasBaseClass( FOdysseyVectorSegmentCubic::StaticClass() ) )
            {
                FOdysseyVectorSegmentCubic *cubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(segment);
                FOdysseyVectorVertex* vertex0 = cubicSegment->GetVertex(0);
                FOdysseyVectorVertex* vertex1 = cubicSegment->GetVertex(1);
                FVector2D& point0 = vertex0->GetCoords();
                FVector2D& point1 = vertex1->GetCoords();
                FVector2D& ctrlPoint0 = cubicSegment->GetHandle(0)->GetCoords();
                FVector2D& ctrlPoint1 = cubicSegment->GetHandle(1)->GetCoords();

                if( iVertex == vertex0 )
                {
                    // this is less computation-heavy
                    FVector2D vec = { ctrlPoint0 - point0 };
                    /*FVector2D vec =  { CubicBezierTangentAtParameter<FVector2D>( point0.GetCoords()
                                                                         , ctrlPoint0.GetCoords()
                                                                         , ctrlPoint1.GetCoords()
                                                                         , point1.GetCoords()
                                                                         , 0.0f ) };*/

                    if ( vec.SquaredLength() )
                    {
                        vec.Normalize();

                        parallel.X += vec.X;
                        parallel.Y += vec.Y;
                    }
                }

                if( iVertex == vertex1 )
                {
                    FVector2D vec = { point1 - ctrlPoint1 };
                    /*FVector2D vec =  { CubicBezierTangentAtParameter<FVector2D>( point0.GetCoords()
                                                                         , ctrlPoint0.GetCoords()
                                                                         , ctrlPoint1.GetCoords()
                                                                         , point1.GetCoords()
                                                                         , 1.0f ) };*/

                    if ( vec.SquaredLength() )
                    {
                        vec.Normalize();

                        parallel.X += vec.X;
                        parallel.Y += vec.Y;
                    }
                }
            }
        }

        if ( iNormalize == true )
        {
            if ( parallel.SquaredLength() )
            {
                parallel.Normalize();
            }

            perpendicular.X =   parallel.Y;
            perpendicular.Y = - parallel.X;
        }
    }

    return perpendicular;
}

///////////////////////////////////////////

// Pick from mask image
void
FOdysseyVectorPath::PickVertex( TArray<FOdysseyVectorVertex*>& oPickedVertexArray
                              , const BLPath& iSelectionPath )
{
    //BLImage* maskImage = GetCell()->GetBLMask();
    //BLImageData imageData;

    //maskImage->get_data( &imageData );

    for( FOdysseyVectorVertex* vertex : mVertexList )
    {
        FVector2D& localCoords = vertex->GetCoords();
        // convert vertex coordinates to world coordinates. Easier to detect collision inside the picking circle.
        BLPoint worldCoords = mWorldMatrix.map_point( localCoords.X, localCoords.Y );
        int32 x = (int32) worldCoords.x;
        int32 y = (int32) worldCoords.y;

        if( iSelectionPath.hit_test( worldCoords, BL_FILL_RULE_EVEN_ODD ) == BL_HIT_TEST_IN )
        {
            oPickedVertexArray.Add( vertex );
        }
/*
        if( ( x >= 0 ) && ( x < imageData.size.w )
         && ( y >= 0 ) && ( y < imageData.size.h ) )
        {
            uint8 *pixel = static_cast<uint8*>( imageData.pixelData );
            uint32 offset = ( y * imageData.size.w ) + x;
            uint8 pixelValue = pixel[offset];

            if( pixelValue == 255 )
            {
                oPickedVertexArray.Add( vertex );
            }
        }
*/
    }
}

bool
FOdysseyVectorPath::HasErasedSection()
{
    for( FOdysseyVectorSegment* segment : mSegmentList )
    {
        for( uint32 i = 0; i < segment->GetSectionCount(); i++ )
        {
            if( segment->GetSectionBuffer()[i].IsErased() )
            {
                 return true;
            }
        }
    }

    return false;
}

void
FOdysseyVectorPath::Subdivide( TArray<FOdysseyVectorVertex*>& oAddedVertexArray
                             , TArray<FOdysseyVectorSegment*>& oAddedSegmentArray
                             , TArray<FOdysseyVectorSegment*>& oRemovedSegmentArray )
{
    uint32 addedVertexArrayCount = oAddedVertexArray.Num();
    uint32 addedSegmentArrayCount = oAddedSegmentArray.Num();

    oRemovedSegmentArray.Reserve( oRemovedSegmentArray.Max() + mSegmentList.Num() );

    for( FOdysseyVectorSegment* segment : mSegmentList )
    {
        FVector2D point = segment->GetPointAt( 0.5f );

        segment->Split( point, 0.5f, oAddedVertexArray, oAddedSegmentArray );

        oRemovedSegmentArray.Add( segment );
    }

    RemoveAllSegments();

    for( int32 i = addedVertexArrayCount; i < oAddedVertexArray.Num(); i++ )
    {
        AddVertex( oAddedVertexArray[i] );
    }

    for( int32 i = addedSegmentArrayCount; i < oAddedSegmentArray.Num(); i++  )
    {
        AddSegment( oAddedSegmentArray[i] );
    }
}

bool
FOdysseyVectorPath::Erase( TArray<FOdysseyVectorObject*>& oAddedPathArray
                         , TArray<FOdysseyVectorVertex*>& oAddedVertexArray
                         , TArray<FOdysseyVectorSegment*>& oAddedSegmentArray
                         , TArray<FOdysseyVectorVertex*>& oRemovedVertexArray
                         , TArray<FOdysseyVectorSegment*>& oRemovedSegmentArray
                         , const BLImage& iBLMaskImage
                         , bool iWholeSection
                         , bool iSplit )
{
    uint32 removedSegmentCountBeforeAlter = oRemovedSegmentArray.Num();
    uint32 removedVertexCountBeforeAlter = oRemovedVertexArray.Num();
    uint32 addedSegmentCountBeforeAlter = oAddedSegmentArray.Num();
    uint32 addedVertexCountBeforeAlter = oAddedVertexArray.Num();
    BLImageData imageData;

    iBLMaskImage.get_data( &imageData );

    for( FOdysseyVectorChain& chain : mChainArray )
    {
        TArray<FWayFragment> wayFragmentBuffer;
        TArray<FWayPoint> wayPointBuffer;

        wayPointBuffer.Reserve( 10 );
        wayFragmentBuffer.Reserve( 10 );

        // this will return an array of "way points". they are the original
        // points + the points at a contrast zone (erasure boundary).
        // it will fill a "way segment" array, which are the segments that
        // should be created between those way points.
        // no vertex or segment is allocated in chain.HitMask(). the allocation differs
        // depending on the spliting mode, so it is the responsibility of EraseNoSplit() and
        // EraseNoSplit() to allocate new vertices / segments or paths
        bool hit = iWholeSection ? chain.EraseSections( wayPointBuffer
                                                      , wayFragmentBuffer )
                                 : chain.EraseSegments( &imageData
                                                      , wayPointBuffer
                                                      , wayFragmentBuffer );

        if( hit )
        {
            // proceed now we know we have hit anything
            // determine which vertices / segments will be deleted and which will be kept
            // it differs in SPLIT and NOSPLIT modes. SPLIT modes removes only those erased,
            // split removes all
            chain.ParseWayPoints( wayPointBuffer
                                , wayFragmentBuffer
                                , oAddedPathArray
                                , oAddedVertexArray
                                , oAddedSegmentArray
                                , oRemovedVertexArray
                                , oRemovedSegmentArray
                                , iSplit );
        }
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

    Invalidate( FOdysseyVectorObjectInvalidationFlags().Set(FOdysseyVectorObjectInvalidationFlags::SHAPE)
                                                       .Set(FOdysseyVectorObjectInvalidationFlags::COLOR)
                                                       .Set(FOdysseyVectorObjectInvalidationFlags::TOPOLOGY) );

    // return true if path is empty
    return ( mVertexList.Num() == 0 ) && ( mSegmentList.Num() == 0 );
}

void
FOdysseyVectorPath::SplitCut( const TArray<FVector2D>& iSelectionPointArray
                            , TArray<FOdysseyVectorObject*>& oAddedPathArray
                            , TArray<FOdysseyVectorVertex*>& oAddedVertexArray
                            , TArray<FOdysseyVectorSegment*>& oAddedSegmentArray
                            , TArray<FOdysseyVectorVertex*>& oRemovedVertexArray
                            , TArray<FOdysseyVectorSegment*>& oRemovedSegmentArray
                            , const BLImage& iBLMaskImage
                            , bool iSplit )
{
    TArray<FOdysseyVectorVertexIntersection::TRecord> TRecordBuffer;
    TArray<FOdysseyVectorSection> sectionBuffer;
    TArray<FOdysseyVectorVertexIntersection> intersectionVertexBuffer;
    uint32 sectionCount = 0;

    for( FOdysseyVectorSegment* segment : mSegmentList )
    {
        sectionCount++;

        for( int32 i = 0; i < iSelectionPointArray.Num(); i++ )
        {
            uint32 n = ( i + 1 ) % iSelectionPointArray.Num();
            FVector2D linePoint0 = FOdysseyVector::MapPoint( mInverseWorldMatrix, iSelectionPointArray[i] );
            FVector2D linePoint1 = FOdysseyVector::MapPoint( mInverseWorldMatrix, iSelectionPointArray[n] );

            for( FOdysseyVectorFraction& fraction : segment->GetFractionCache() )
            {
                double line0t, line1t;

                if( FOdysseyVector::IntersectSegment( linePoint0
                                                    , linePoint1
                                                    , fraction.point[0]->GetCoords()
                                                    , fraction.point[1]->GetCoords()
                                                    , &line0t
                                                    , &line1t ) )
                {
                    double t = fraction.fromT + ( ( fraction.toT - fraction.fromT ) * line1t );
                    FVector2D coords = segment->GetPointAt( t );

                    // We add 2 separate intersections. // first
                    TRecordBuffer.Emplace( coords.X, coords.Y, segment, t, nullptr );

                    // second
                    TRecordBuffer.Emplace( coords.X, coords.Y, segment, t, nullptr );

                    sectionCount += 2;
                }
            }
        }
    }

    intersectionVertexBuffer.Reserve( TRecordBuffer.Num() );

    for( FOdysseyVectorVertexIntersection::TRecord& record : TRecordBuffer )
    {
        intersectionVertexBuffer.Emplace( this
                                        , record.x
                                        , record.y
                                        , record.segment
                                        , record.segmentT
                                        , nullptr );
        // Note: intersectionVertex add an intersection to the segment at construction.
    }

    sectionBuffer.Reserve( sectionCount );

    for( FOdysseyVectorSegment* segment : mSegmentList )
    {
        TArray<FOdysseyVectorIntersection*>& intersectionList = segment->GetIntersectionList();
        FOdysseyVectorSection* sectionBufferStart = sectionBuffer.GetData() + sectionBuffer.Num();
        uint32 segmentSectionCount = intersectionList.Num() + 1;

        segment->CreateSections( this
                               , sectionBuffer
                               , false
                               , nullptr );


        for( uint32 i = 0; i < segmentSectionCount; i++ )
        {
            if( ( i % 2 ) == 1 )
            {
                sectionBufferStart[i].SetErased( true );
            }
        }

        segment->ClearIntersections( sectionBufferStart, segmentSectionCount );
    }

    Erase( oAddedPathArray
         , oAddedVertexArray
         , oAddedSegmentArray
         , oRemovedVertexArray
         , oRemovedSegmentArray
         , iBLMaskImage
         , true
         , true );

    // unlink sections
    for( FOdysseyVectorSection& section : sectionBuffer )
    {
        section.Unlink( false );
    }
}

void
FOdysseyVectorPath::Cut( const FVector2D& iLinePoint0
                       , const FVector2D& iLinePoint1
                       , TArray<FOdysseyVectorVertex*>& oNewVertexArray
                       , TArray<FOdysseyVectorSegment*>& oNewSegmentArray
                       , TArray<FOdysseyVectorSegment*>& oOldSegmentArray )
{
    // let's work on a copy as we are going to remove items in the original list
    TArray<FOdysseyVectorSegment*> tmpSegmentList = mSegmentList;
    uint32 vertexCount = oNewVertexArray.Num();
    uint32 segmentCount = oNewSegmentArray.Num();

    while( tmpSegmentList.Num () )
    {
        FOdysseyVectorSegmentCubic* cubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(tmpSegmentList.Last());

        if ( cubicSegment->Cut ( iLinePoint0, iLinePoint1, oNewVertexArray, oNewSegmentArray ) )
        {
            RemoveSegment ( cubicSegment );

            //cubicSegment->Invalidate();

            oOldSegmentArray.Add( cubicSegment );
        }

        tmpSegmentList.Pop ();
    }

    for( int i = vertexCount; i < oNewVertexArray.Num(); i++ )
    {
        oNewVertexArray[i]->EnableHandleAlignment( FOdysseyVectorVertex::EHandleAlignmentPolicy::None );

        AddVertex( oNewVertexArray[i] );
    }

    for( int i = segmentCount; i < oNewSegmentArray.Num(); i++ )
    {
        AddSegment( oNewSegmentArray[i] ); // invalidates the segment as well

        //oNewSegmentArray[i]->Invalidate();
    }
}

// only used internally by FOdysseyVectorPath::DeletePoint(). Declare in CPP file
static FOdysseyVectorVertex*
GetStitchingVertex( FOdysseyVectorVertex* iVertex
                  , FOdysseyVectorSegment* iSegment
                  , TArray<FOdysseyVectorVertex*>& iPickedVertexArray
                  , FVector2D& oHandle )
{
    FOdysseyVectorVertex *currentVertex = iVertex;
    FOdysseyVectorSegment *currentSegment = iSegment;

    do
    {
        // return the nextVertex if it is not marked for deletion. Then it will be stitched with its counterpart, if any.
        if( iPickedVertexArray.Contains( currentVertex ) == false )
        {
            oHandle = currentSegment->GetHandle( currentVertex )->GetCoords();

            return currentVertex;
        }

        // move to the next segment
        currentSegment = currentVertex->GetOtherSegment( currentSegment );
        currentVertex = currentSegment ? currentSegment->GetOtherVertex( currentVertex ) : nullptr;

    } while( ( currentVertex ) && ( currentVertex != iVertex ) );
                                  // loop detection

    return nullptr;
}

// only used internally by FOdysseyVectorPath::DeletePoint(). Declare in CPP file
typedef struct FStitchingPair
{
    FOdysseyVectorVertex* vertex[2];
    FVector2D handle[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };

    FStitchingPair( FOdysseyVectorVertex* iVertex0, FVector2D& iHandle0
                  , FOdysseyVectorVertex* iVertex1, FVector2D& iHandle1 )
    {
        // Note: ordering will ease comparisons between stitching pairs.
        vertex[0] = iVertex0 < iVertex1 ? iVertex0 : iVertex1;
        handle[0] = iVertex0 < iVertex1 ? iHandle0 : iHandle1;

        vertex[1] = iVertex0 < iVertex1 ? iVertex1 : iVertex0;
        handle[1] = iVertex0 < iVertex1 ? iHandle1 : iHandle0;
    }

    bool operator==(const FStitchingPair& rhs) const
    {
        return ( ( vertex[0] == rhs.vertex[0] ) && ( vertex[1] == rhs.vertex[1] ) );
    }
} FStitchingPair;

FOdysseyVectorSegment*
FOdysseyVectorPath::GetSegmentByID( uint32 iID )
{
    for( FOdysseyVectorSegment* segment : mSegmentList )
    {
        if( segment->GetID() == iID )
        {
            return segment;
        }
    }

    return nullptr;
}

FOdysseyVectorVertex*
FOdysseyVectorPath::GetVertexByID( uint32 iID )
{
    for( FOdysseyVectorVertex* vertex : mVertexList )
    {
        if( vertex->GetID() == iID )
        {
            return vertex;
        }
    }

    return nullptr;
}

//static
void
FOdysseyVectorPath::DeleteVertex( FOdysseyVectorPath* iPath
                                , TArray<FOdysseyVectorVertex*>& iPickedVertexArray
                                , TArray<FOdysseyVectorVertex*>& iRemovedVertexArray
                                , TArray<FOdysseyVectorSegment*>& iRemovedSegmentArray
                                , TArray<FOdysseyVectorPath*>& iRemovedPathArray
                                , TArray<FOdysseyVectorSegment*>& iAddedSegmentArray )
{
    TArray<FOdysseyVectorVertex*> extendedVertexArray;
    TArray<FStitchingPair> stitchingPairArray;

    stitchingPairArray.Reserve( 10 );
    extendedVertexArray.Reserve( 10 );

    extendedVertexArray = iPickedVertexArray;

    // first step
    // Build stitching pairs by finding a vertex that is not doomed for deletion on both sides.
    for( int i = 0; i < iPickedVertexArray.Num(); i++ )
    {
        FOdysseyVectorVertex* vertex = iPickedVertexArray[i];
        TArray<FOdysseyVectorSegment*>& segmentList = vertex->GetSegmentList();
        uint32 segmentCount = segmentList.Num();

        if( segmentCount )
        {
            FVector2D handle[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
            FOdysseyVectorSegment* segment0 = segmentList[0];
            FOdysseyVectorSegment* segment1 = ( segmentCount > 1  ) ? segmentList.Last() : nullptr;
            FOdysseyVectorVertex* stitchingVertex[2] = { segment0 ? GetStitchingVertex( segment0->GetOtherVertex(vertex)
                                                                                      , segment0
                                                                                      , iPickedVertexArray
                                                                                      , handle[0] ) : nullptr
                                                       , segment1 ? GetStitchingVertex( segment1->GetOtherVertex(vertex)
                                                                                      , segment1
                                                                                      , iPickedVertexArray
                                                                                      , handle[1] ) : nullptr };

            if( stitchingVertex[0] == stitchingVertex[1] ) // e.g loops
            {
                if( stitchingVertex[0] )
                {
                    // for vertices that were not picked but that cannot be stitched, delete them as well.
                    // they could aready be part of the picked vertices. We have to check if that's not already the case.
                    if( extendedVertexArray.Contains( stitchingVertex[0] ) == false )
                    {
                        extendedVertexArray.Add( stitchingVertex[0] );
                    }
                }
            }
            else // stitchingVertex[0] != stitchingVertex[1]
            {
                if ( stitchingVertex[0] && stitchingVertex[1] )
                {
                    FStitchingPair stitchingPair = FStitchingPair( stitchingVertex[0], handle[0]
                                                                 , stitchingVertex[1], handle[1] );

                    if( stitchingPairArray.Contains( stitchingPair ) == false )
                    {
                        stitchingPairArray.Add( stitchingPair );
                    }
                }
                else
                {
                    if( stitchingVertex[0] && ( stitchingVertex[0]->GetSegmentCount() == 1 ) )
                    {
                        // for vertices that were not picked but that cannot be stitched, delete them as well.
                        // they could aready be part of the picked vertices. We have to check if that's not already the case.
                        if( extendedVertexArray.Contains( stitchingVertex[0] ) == false )
                        {
                            extendedVertexArray.Add( stitchingVertex[0] );
                        }
                    }

                    if( stitchingVertex[1] && ( stitchingVertex[1]->GetSegmentCount() == 1 ) )
                    {
                        // for vertices that were not picked but that cannot be stitched, delete them as well.
                        // they could aready be part of the picked vertices. We have to check if that's not already the case.
                        if( extendedVertexArray.Contains( stitchingVertex[1] ) == false )
                        {
                            extendedVertexArray.Add( stitchingVertex[1] );
                        }
                    }
                }
            }
        }
    }

    // second step
    // the actual deletion
    for( int i = 0; i < extendedVertexArray.Num(); i++ )
    {
        FOdysseyVectorVertex* vertex = static_cast<FOdysseyVectorVertex*>( extendedVertexArray[i] );
        // Note: work on a copy of the list, because deletion will alter the segment list
        TArray<FOdysseyVectorSegment*> segmentList = vertex->GetSegmentList();

        for( FOdysseyVectorSegment* segment : segmentList )
        {
            iPath->RemoveSegment( segment );
            // for undoing
            iRemovedSegmentArray.Add( segment );
        }

        iPath->RemoveVertex( vertex );
        // for undoing
        iRemovedVertexArray.Add( vertex );
    }

    // third step
    // stitch
    for( int i = 0; i < stitchingPairArray.Num(); i++ )
    {
        FOdysseyVectorVertex* stitchingVertex0 = stitchingPairArray[i].vertex[0];
        FOdysseyVectorVertex* stitchingVertex1 = stitchingPairArray[i].vertex[1];
        FVector2D handle0 = stitchingPairArray[i].handle[0];
        FVector2D handle1 = stitchingPairArray[i].handle[1];
        FOdysseyVectorSegmentCubic* stitchedSegment = new FOdysseyVectorSegmentCubic( iPath
                                                                                    , stitchingVertex0
                                                                                    , handle0.X
                                                                                    , handle0.Y
                                                                                    , handle1.X
                                                                                    , handle1.Y
                                                                                    , stitchingVertex1
                                                                                    , true );


        iPath->AddSegment( stitchedSegment );
        // for undoing
        iAddedSegmentArray.Add( stitchedSegment );
    }

    iPath->InvalidateAllSegments();

    // remove path if empty
    if( iPath->GetSegmentList().Num() == 0 )
    {
        // for undoing
        iRemovedPathArray.Add( iPath );
    }
}

void
FOdysseyVectorPath::AlterRadius( double iRatioRadius )
{
    for( FOdysseyVectorVertex* vertex : mVertexList )
    {
        vertex->SetRadius( vertex->GetRadius() * iRatioRadius );
    }

    // the profile's radii are absolute: they follow the vertices' ones
    for( FOdysseyVectorSegment* segment : mSegmentList )
    {
        segment->ScalePressureProfile( iRatioRadius );
    }
}

void
FOdysseyVectorPath::DrawSegment( BLContext* iBLContext
                               , FOdysseyVectorEngine* iVectorEngine
                               , FOdysseyVectorSegment* iSegment
                               , double iStartU
                               , double iEndU
                               , double iCombinedOpacity
                               , uint64 iDrawingFlags )
{
    // don't draw if segment is ridiculously small, it possess artefacts
    // in the fractionCache because the polygon calculations where wrong
    if( iSegment->GetLength() > 0.000001f )
    {
        // if the segment is textured, use our own routines.
        if( mBrush.pixels )
        {
            TArray<FOdysseyVectorFraction>& fractionCache = iSegment->GetFractionCache();
            FColor foregroundColor = GetForegroundColor();
            double difU = iEndU - iStartU;

            // for testing
            //iBLContext->set_stroke_width( 1.0f );
            //iBLContext->set_stroke_style( BLRgba32( 0, 0, 0, 255 ) );

            for( int i = 0; i < fractionCache.Num(); i++ )
            {
            // for testing
    /*
                BLPoint pt[6] = { { fractionCache[i].polygon.point[0].X, fractionCache[i].polygon.point[0].Y }
                                , { fractionCache[i].polygon.point[1].X, fractionCache[i].polygon.point[1].Y }
                                , { fractionCache[i].polygon.point[2].X, fractionCache[i].polygon.point[2].Y }
                                , { fractionCache[i].polygon.point[3].X, fractionCache[i].polygon.point[3].Y }
                                , { fractionCache[i].polygon.point[4].X, fractionCache[i].polygon.point[4].Y }
                                , { fractionCache[i].polygon.point[5].X, fractionCache[i].polygon.point[5].Y } };
    */
                FOdysseyVectorFraction* fraction = &fractionCache[i];
                // deprecated
    /*
                double hexaU[6] = { iStartU + ( fraction->polygon.U[0] * difU )
                                  , iStartU + ( fraction->polygon.U[1] * difU )
                                  , iStartU + ( fraction->polygon.U[2] * difU )
                                  , iStartU + ( fraction->polygon.U[3] * difU )
                                  , iStartU + ( fraction->polygon.U[4] * difU )
                                  , iStartU + ( fraction->polygon.U[5] * difU ) };

                double quadU[6] = { iStartU + ( fraction->polygon.U[0] * difU )
                                  , iStartU + ( fraction->polygon.U[1] * difU )
                                  , iStartU + ( fraction->polygon.U[2] * difU )
                                  , iStartU + ( fraction->polygon.U[3] * difU )
                                  , iStartU + ( fraction->polygon.U[4] * difU )
                                  , iStartU + ( fraction->polygon.U[5] * difU ) };
    */
                // We have to divide the hexagon into 2 quads or else it can creates artefacts
                // due to UV Mapping when the hexagon is not "a square".
                FVector2D quad0P[4] = { fraction->polygon.point[0]
                                      , fraction->polygon.point[1]
                                      , fraction->polygon.point[2]
                                      , fraction->polygon.point[3] };
                double quad0U[4] = { iStartU + ( fraction->polygon.U[0] * difU )
                                   , iStartU + ( fraction->polygon.U[1] * difU )
                                   , iStartU + ( fraction->polygon.U[2] * difU )
                                   , iStartU + ( fraction->polygon.U[3] * difU ) };
                double quad0V[4] = { fraction->polygon.V[0]
                                   , fraction->polygon.V[1]
                                   , fraction->polygon.V[2]
                                   , fraction->polygon.V[3] };
                FVector2D quad1P[4] = { fraction->polygon.point[3]
                                      , fraction->polygon.point[4]
                                      , fraction->polygon.point[5]
                                      , fraction->polygon.point[0] };
                double quad1U[4] = { iStartU + ( fraction->polygon.U[3] * difU )
                                   , iStartU + ( fraction->polygon.U[4] * difU )
                                   , iStartU + ( fraction->polygon.U[5] * difU )
                                   , iStartU + ( fraction->polygon.U[0] * difU ) };
                double quad1V[4] = { fraction->polygon.V[3]
                                   , fraction->polygon.V[4]
                                   , fraction->polygon.V[5]
                                   , fraction->polygon.V[0] };

                uint64 polygonDrawingFlags = 0;

                polygonDrawingFlags |= mBrush.ColorFromBrush    ? 0 : FPolygonDrawingFlags::BRUSHALPHAONLY;
                polygonDrawingFlags |= mBrush.BilinearFiltering ? FPolygonDrawingFlags::BILINEARFILTERING : 0;

                // should be a static function
                iVectorEngine->FillQuad( iBLContext
                                       , quad0P
                                       , quad0U
                                       , quad0V
                                       , iCombinedOpacity
                                       , foregroundColor
                                       , (int8*) mBrush.pixels // will be nullptr if no texture is loaded
                                       , mBrush.width
                                       , mBrush.height
                                       , mBrush.bitsPerPixel
                                       , polygonDrawingFlags );

                iVectorEngine->FillQuad( iBLContext
                                       , quad1P
                                       , quad1U
                                       , quad1V
                                       , iCombinedOpacity
                                       , foregroundColor
                                       , (int8*) mBrush.pixels // will be nullptr if no texture is loaded
                                       , mBrush.width
                                       , mBrush.height
                                       , mBrush.bitsPerPixel
                                       , polygonDrawingFlags );
                // for testing
                // iBLContext->strokePolygon( pt, 6 );
            }
        }
        else // otherwise use Blend2D's
        {
            iSegment->Draw( iBLContext, iVectorEngine );
        }
    }
}

void
FOdysseyVectorPath::DrawShape( BLContext* iBLContext
                             , FOdysseyVectorEngine* iEngine
                             , const FBox2D& iInvalidationArea
                             , double iCombinedOpacity
                             , uint64 iDrawingFlags )
{
    FBox2D worldBBox = GetBBox( false, true );

    if( worldBBox.GetArea() > 1.0f ) // do not draw if < 1 pixel
    {
        // do not draw if outside screen
        if( ( ( worldBBox.Min.X ) < iInvalidationArea.Max.X )
         && ( ( worldBBox.Max.X ) > iInvalidationArea.Min.X )
         && ( ( worldBBox.Min.Y ) < iInvalidationArea.Max.Y )
         && ( ( worldBBox.Max.Y ) > iInvalidationArea.Min.Y ) )
        {
            // for testing purpose (vector brush)
            if( FOdysseyVectorBrush::GetDemoBrush() )
            {
                for( FOdysseyVectorChain& chain : mChainArray )
                {
                    FOdysseyVectorBrush::GetDemoBrush()->Draw( iBLContext
                                                             , iInvalidationArea
                                                             , iCombinedOpacity
                                                             , &chain
                                                             , iDrawingFlags );
                }
            }
            else
            {
                for( FOdysseyVectorChain& chain : mChainArray )
                {
                    DrawChain( iBLContext, iEngine, iCombinedOpacity, chain, iDrawingFlags );
                }
            }
        }
    }
}

void
FOdysseyVectorPath::DrawChain( BLContext* iBLContext
                             , FOdysseyVectorEngine* iVectorEngine
                             , double iCombinedOpacity
                             , FOdysseyVectorChain& iChain
                             , uint64 iDrawingFlags )
{
    FColor color = mForegroundBucket.GetColor();
    BLRgba32 strokeColor = ( iDrawingFlags & FOdysseyVectorEngine::DRAWING_IGNORECOLOR ) ? BLRgba32( 0, 0, 0, 255 )
                                                                                         : BLRgba32( color.R, color.G, color.B, 255 * iCombinedOpacity /*color.A * iCombinedOpacity*/ );

    BLImage* image = iBLContext->target_image();
    BLImageData& imageData = iVectorEngine->GetRenderData();
    FBox2D screen = FBox2D( FVector2D::ZeroVector, FVector2D( imageData.size.w, imageData.size.h ) );

    if( iDrawingFlags & FOdysseyVectorEngine::DRAWING_WIREFRAME )
    {
        FOdysseyVectorObject* topPaintGroup = GetAncestorByClass( FOdysseyVectorGroupPaint::StaticClass()
                                                                , false
                                                                , false );
        // normally, topPaintGroup cannot be null. just a precaution.
        FColor wireframeColor = topPaintGroup ? static_cast<FOdysseyVectorGroupPaint*>(topPaintGroup)->GetWireframeColor()
                                              : FColor( 255, 255, 255, 255 );

        DrawStructure( iBLContext
                     , BLRgba32( wireframeColor.R
                               , wireframeColor.G
                               , wireframeColor.B
                               , wireframeColor.A )
                     , 2.0f
                     , true );
    }
    else
    {
        UTexture2D* texture = mBrush.GetTexture();

        if( texture )
        {
            //double startU = mBrush.Revert ? 1.0f : 0.0f;
            double remainingSegmentLength = 0.0f;

            mBrush.Lock();

            iChain.IterateSegments( [ this
                                    , texture
                                    , iBLContext
                                    , iVectorEngine
                                    , &iCombinedOpacity
                                    , &iDrawingFlags
                                    //, &startU
                                    , &remainingSegmentLength
                                    , &screen
                                    , &iChain ]( FOdysseyVectorVertex* vertex, FOdysseyVectorSegment* segment ) -> bool
            {
                FOdysseyVectorVertex* otherVertex = segment->GetOtherVertex( vertex );
                FBox2D segmentBBox = segment->GetBoundingBox( true );
                FBox2D jointBBox = vertex->GetJoint().GetBBox( true );
                FOdysseyVectorJoint& joint = vertex->GetJoint();
                double segmentLength = segment->GetLength();
                double jointLength = joint.GetLength();
                double segmentAndJointLength = segmentLength + jointLength;
                //double endU = 0.0f;

                if( segmentLength )
                {
                    // WORKAROUND: in some cases U is < 0.0f, I dont know why yet.
                    //if ( segmentStartU < 0.0f ) segmentStartU = 0.0f;
                    //if ( segmentEndU   < 0.0f ) segmentEndU   = 0.0f;

                    // Textured joints are drawn only in texture mode (obviously) and if the texture
                    // goes all over the path.
                    if( ( vertex->IsHandleAligned() == false )
                    && ( mBrush.ExtensionMode != eBrushExtensionMode::Segment ) )
                    {
                        // WORKAROUND: in some cases U is < 0.0f, I dont know why yet.
                        //if ( jointStartU < 0.0f ) jointStartU = 0.0f;
                        //if ( jointEndU   < 0.0f ) jointEndU   = 0.0f;

                        // don't draw if joint is outside the screen
                        if( ( ( jointBBox.Min.X ) < screen.GetSize().X )
                         && ( ( jointBBox.Max.X ) > 0        )
                         && ( ( jointBBox.Min.Y ) < screen.GetSize().Y )
                         && ( ( jointBBox.Max.Y ) > 0        ) )
                        {
                            vertex->DrawJoint( iBLContext
                                             , iVectorEngine
                                             , iCombinedOpacity
                                             , iDrawingFlags );
                        }
                    }

                    // don't draw if segment is outside the screen
                    if( ( ( segmentBBox.Min.X ) < screen.GetSize().X )
                     && ( ( segmentBBox.Max.X ) > 0        )
                     && ( ( segmentBBox.Min.Y ) < screen.GetSize().Y )
                     && ( ( segmentBBox.Max.Y ) > 0        ) )
                    {
                        DrawSegment( iBLContext
                                   , iVectorEngine
                                   , segment
                                   , segment->GetTextureStartU()
                                   , segment->GetTextureEndU()
                                   , iCombinedOpacity
                                   , iDrawingFlags );
                    }
                }

                // only when mBrush.ExtendOverPath == true
                //startU = endU;

                return false; // keep iterating
            } );

            mBrush.Unlock();
        }
        else
        {
            // We fill with stroke color because our curve is made of filled shapes.
            //iBLContext->set_fill_rule( BL_FILL_RULE_NON_ZERO );
            iBLContext->set_fill_rule( BL_FILL_RULE_EVEN_ODD );
            iBLContext->set_fill_style( strokeColor );
            iBLContext->set_stroke_style( strokeColor );

            iChain.IterateSegments( [ this
                                    , iBLContext
                                    , iVectorEngine
                                    , &iCombinedOpacity
                                    , &iDrawingFlags
                                    , &screen ]( FOdysseyVectorVertex* vertex, FOdysseyVectorSegment* segment ) -> bool
            {
                FBox2D segmentBBox = segment->GetBoundingBox( true );
                FBox2D jointBBox = vertex->GetJoint().GetBBox( true );

                // don't draw if segment is outside the screen
                if( ( ( segmentBBox.Min.X ) < screen.GetSize().X )
                 && ( ( segmentBBox.Max.X ) > 0        )
                 && ( ( segmentBBox.Min.Y ) < screen.GetSize().Y )
                 && ( ( segmentBBox.Max.Y ) > 0        ) )
                {
                    DrawSegment( iBLContext
                               , iVectorEngine
                               , segment
                               , 0.0f
                               , 0.0f
                               , iCombinedOpacity
                               , iDrawingFlags );
                }

                // don't draw if joint is outside the screen
                if( ( ( jointBBox.Min.X ) < screen.GetSize().X )
                 && ( ( jointBBox.Max.X ) > 0        )
                 && ( ( jointBBox.Min.Y ) < screen.GetSize().Y )
                 && ( ( jointBBox.Max.Y ) > 0        ) )
                {
                    vertex->DrawJoint( iBLContext, iVectorEngine, iCombinedOpacity, iDrawingFlags );
                }

                return false; // keep iterating
            } );
        }
    }
}

void
FOdysseyVectorPath::DrawStructure( BLContext* iBLContext
                                 , const BLRgba32& iStrokeColor
                                 , double iStrokeWidth
                                 , bool iWorld )
{
    static BLRgba32 blackColor = BLRgba32( 0, 0, 0, 255 );

    iBLContext->save();

    if( iWorld )
    {
        iBLContext->reset_transform();
    }

    iBLContext->set_stroke_width( iStrokeWidth );
    iBLContext->set_stroke_style( iStrokeColor );

    for( FOdysseyVectorSegment* segment : mSegmentList )
    {
        //iBLContext->set_stroke_width( iStrokeWidth + 1.0f );
        //iBLContext->set_stroke_style( blackColor );
        //segment->DrawStructure( iBLContext, this, iWorld );
        //iBLContext->set_stroke_width( iStrokeWidth );
        //iBLContext->set_stroke_style( iStrokeColor );
        segment->DrawStructure( iBLContext, this, iWorld );
    }

    iBLContext->restore();
}

TArray<FOdysseyVectorSegment*>&
FOdysseyVectorPath::GetInvalidatedSegmentList()
{
    return mInvalidatedSegmentList;
}

FOdysseyVectorObject*
FOdysseyVectorPath::CopyShape( uint64 iCopyFlags )
{
    FOdysseyVectorPath* cubicPathCopy = new FOdysseyVectorPath( FString("Cubic Path") );
    TMap<FOdysseyVectorVertex*, FOdysseyVectorVertex*> lookupTable;

    cubicPathCopy->SetBrush( mBrush );
    cubicPathCopy->SetJointType( mJointType, false );
    cubicPathCopy->SetMiterLimit( mMiterLimit, false );
    cubicPathCopy->SetFilled( bFilled );

    for( FOdysseyVectorVertex* originalVertex : mVertexList )
    {
        FVector2D originalVertexCoords = originalVertex->GetCoords();
        double originalVertexRadius = originalVertex->GetRadius();
        FOdysseyVectorVertex* newVertex;

        newVertex = new FOdysseyVectorVertex( originalVertexCoords.X
                                            , originalVertexCoords.Y
                                            , originalVertexRadius );

        if( originalVertex->IsHandleAligned() )
        {
            newVertex->EnableHandleAlignment( FOdysseyVectorVertex::EHandleAlignmentPolicy::None );
        }
        else
        {
            newVertex->DisableHandleAlignment();
        }

        lookupTable.Add( originalVertex, newVertex );

        cubicPathCopy->AddVertex( newVertex );
    }

    for( FOdysseyVectorSegment* originalSegment : mSegmentList )
    {
        if( originalSegment->GetClass() == FOdysseyVectorSegmentCubic::StaticClass() )
        {
            if( iCopyFlags & COPY_RETOPOLOGY )
            {
                TArray<FOdysseyVectorFraction>& fractionCache = originalSegment->GetFractionCache();
                uint32 fractionCount = originalSegment->GetFractionCount();
                TArray<FVector2D> pointBuffer;
                FOdysseyVectorVertex* vertex0 = originalSegment->GetVertex(0);
                FOdysseyVectorVertex* vertex1 = nullptr;

                pointBuffer.Reserve( originalSegment->GetFractionPointBuffer().Num() + 2 );
                pointBuffer.Add( originalSegment->GetVertex(0)->GetCoords() );

                for( uint32 i = 0; i < fractionCount - 1; i++ )
                {
                    FOdysseyVectorFraction& fraction = fractionCache[i];
                    FVector2D fractionPointCoords = fraction.point[1]->GetCoords();

                    pointBuffer.Add( fractionPointCoords );
                }

                pointBuffer.Add( originalSegment->GetVertex(1)->GetCoords() );

                FOdysseyVector::FitCurve( pointBuffer
                                        , 4.0f
                                        , [ &lookupTable
                                          , cubicPathCopy
                                          , originalSegment
                                          , &vertex0
                                          , &vertex1 ]( const TArray<FVector2D>& bezierCurve
                                                      , double firstT
                                                      , double lastRecordT )
                {
                    if( lastRecordT == 1.0f )
                    {
                        vertex1 = originalSegment->GetVertex(1);
                    }
                    else
                    {
                        double radius = ( lookupTable[originalSegment->GetVertex(0)]->GetRadius() * ( 1.0f - lastRecordT ) )
                                      + ( lookupTable[originalSegment->GetVertex(1)]->GetRadius() * ( lastRecordT        ) );

                        vertex1 = new FOdysseyVectorVertex( bezierCurve[3].X
                                                          , bezierCurve[3].Y
                                                          , radius );

                        cubicPathCopy->AddVertex( vertex1 );
                    }

                    // vertices created by the fit are not in the table, keep them as is
                    FOdysseyVectorVertex* copiedVertex0 = lookupTable.FindRef( vertex0 );
                    if( copiedVertex0 )
                    {
                        vertex0 = copiedVertex0;
                    }

                    FOdysseyVectorVertex* copiedVertex1 = lookupTable.FindRef( vertex1 );
                    if( copiedVertex1 )
                    {
                        vertex1 = copiedVertex1;
                    }

                    FOdysseyVectorSegmentCubic* newCubicSegment = new FOdysseyVectorSegmentCubic( cubicPathCopy
                                                                                                , vertex0
                                                                                                , bezierCurve[1].X
                                                                                                , bezierCurve[1].Y
                                                                                                , bezierCurve[2].X
                                                                                                , bezierCurve[2].Y
                                                                                                , vertex1
                                                                                                , true );

                    cubicPathCopy->AddSegment( newCubicSegment );

                    vertex0 = vertex1;
                } );
            }
            else
            {
                FOdysseyVectorSegmentCubic* originalCubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(originalSegment);
                FOdysseyVectorVertex* vertex0 = static_cast<FOdysseyVectorVertex*>( originalCubicSegment->GetPoint(0) );
                FOdysseyVectorVertex* vertex1 = static_cast<FOdysseyVectorVertex*>( originalCubicSegment->GetPoint(1) );
                FOdysseyVectorHandleSegment* originalHandle0 = originalSegment->GetHandle(0);
                FOdysseyVectorHandleSegment* originalHandle1 = originalSegment->GetHandle(1);
                FVector2D originalHandle0Coords = originalHandle0->GetCoords();
                FVector2D originalHandle1Coords = originalHandle1->GetCoords();

                FOdysseyVectorSegmentCubic* newCubicSegment = new FOdysseyVectorSegmentCubic( cubicPathCopy
                                                                                            , lookupTable[vertex0]
                                                                                            , originalHandle0Coords.X
                                                                                            , originalHandle0Coords.Y
                                                                                            , originalHandle1Coords.X
                                                                                            , originalHandle1Coords.Y
                                                                                            , lookupTable[vertex1]
                                                                                            , true );

                newCubicSegment->SetPressureProfile( originalCubicSegment->GetPressureProfile() );

                cubicPathCopy->AddSegment( newCubicSegment );
            }
            //newSegment->BuildVariable();
        }
    }

    //cubicPathCopy->Update( 0 );

    return static_cast<FOdysseyVectorObject*>( cubicPathCopy );
}

void
FOdysseyVectorPath::Merge( FOdysseyVectorPath* iMergedPath
                         , TArray<FOdysseyVectorVertex*>& oAddedVertexArray
                         , TArray<FOdysseyVectorSegment*>& oAddedSegmentArray )
{
    TArray<FOdysseyVectorSegment*>& segmentList = iMergedPath->GetSegmentList();
    TArray<FOdysseyVectorVertex*>& vertexList = iMergedPath->GetVertexList();
    BLMatrix2D& mergedPathWorldMatrix = iMergedPath->GetWorldMatrix();
    BLMatrix2D conversionMatrix;

    oAddedVertexArray.Empty();
    oAddedVertexArray.Reserve( vertexList.Num() );

    oAddedSegmentArray.Empty();
    oAddedSegmentArray.Reserve( segmentList.Num() );

    if( vertexList.Num() )
    {
        uint32 i = 0;

        FOdysseyVector::MatrixMultiply( mInverseWorldMatrix, mergedPathWorldMatrix, conversionMatrix );

        for( FOdysseyVectorVertex* vertex : vertexList )
        {
            BLPoint pt = conversionMatrix.map_point( vertex->GetX(), vertex->GetY() );
            BLPoint rd = conversionMatrix.map_vector( 0.7071 * vertex->GetRadius(), 0.7071 * vertex->GetRadius() );
            FVector2D radius = FVector2D( rd.x, rd.y );
            FOdysseyVectorVertex* newVertex = new FOdysseyVectorVertex( pt.x, pt.y, radius.Length() );

            oAddedVertexArray.Add( newVertex );

            vertex->SetID( i++ );

            AddVertex( newVertex );
        }

        // the profile's radii are absolute: they follow the vertices' ones through the conversion
        BLPoint unitRadius = conversionMatrix.map_vector( 0.7071, 0.7071 );
        double radiusScale = FVector2D( unitRadius.x, unitRadius.y ).Length();

        for( FOdysseyVectorSegment* segment : segmentList )
        {
            if( segment->GetClass() == FOdysseyVectorSegmentCubic::StaticClass() )
            {
                FOdysseyVectorSegmentCubic* cubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(segment);
                FOdysseyVectorVertex* vertex0 = cubicSegment->GetVertex(0);
                FOdysseyVectorVertex* vertex1 = cubicSegment->GetVertex(1);
                FOdysseyVectorHandleSegment* handle0 = cubicSegment->GetHandle(0);
                FOdysseyVectorHandleSegment* handle1 = cubicSegment->GetHandle(1);
                BLPoint pt[2] = { conversionMatrix.map_point( handle0->GetX(), handle0->GetY() )
                                , conversionMatrix.map_point( handle1->GetX(), handle1->GetY() ) };
                FOdysseyVectorVertex* newVertex0 = oAddedVertexArray[vertex0->GetID()];
                FOdysseyVectorVertex* newVertex1 = oAddedVertexArray[vertex1->GetID()];
                FOdysseyVectorSegmentCubic* newCubicSegment = new FOdysseyVectorSegmentCubic( this
                                                                                            , newVertex0
                                                                                            , pt[0].x
                                                                                            , pt[0].y
                                                                                            , pt[1].x
                                                                                            , pt[1].y
                                                                                            , newVertex1
                                                                                            , true );

                newCubicSegment->SetPressureProfile( cubicSegment->GetPressureProfile() );
                newCubicSegment->ScalePressureProfile( radiusScale );

                oAddedSegmentArray.Add( newCubicSegment );

                AddSegment( newCubicSegment ); // this also invalidates the segment
            }
        }
    }

    Update( 0 );
}

void
FOdysseyVectorPath::ApplyMatrix( BLMatrix2D& iMatrix )
{
    for( FOdysseyVectorVertex* vertex : mVertexList )
    {
        FVector2D& point = vertex->GetCoords();
        BLPoint localPt = iMatrix.map_point( point.X, point.Y );
        BLPoint localVec = iMatrix.map_vector( 0.70710678118f * vertex->GetRadius()
                                            , 0.70710678118f * vertex->GetRadius() );
        FVector2D vec = { localVec.x, localVec.y };

        vertex->Set( localPt.x, localPt.y );
        vertex->SetRadius( vec.Length() );
    }

    // the profile's radii are absolute: they follow the vertices' ones through the matrix
    BLPoint unitRadius = iMatrix.map_vector( 0.70710678118f, 0.70710678118f );
    double radiusScale = FVector2D( unitRadius.x, unitRadius.y ).Length();

    for( FOdysseyVectorSegment* segment : mSegmentList )
    {
        if( segment->GetClass() == FOdysseyVectorSegmentCubic::StaticClass() )
        {
            FOdysseyVectorSegmentCubic* cubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(segment);
            FVector2D& ctrlPoint0 = cubicSegment->GetHandle(0)->GetCoords();
            FVector2D& ctrlPoint1 = cubicSegment->GetHandle(1)->GetCoords();
            BLPoint localPt0 = iMatrix.map_point( ctrlPoint0.X, ctrlPoint0.Y );
            BLPoint localPt1 = iMatrix.map_point( ctrlPoint1.X, ctrlPoint1.Y );
            bool isAligned0 = cubicSegment->GetVertex(0)->IsHandleAligned();
            bool isAligned1 = cubicSegment->GetVertex(1)->IsHandleAligned();

            cubicSegment->GetVertex(0)->DisableHandleAlignment();
            cubicSegment->GetVertex(1)->DisableHandleAlignment();

            cubicSegment->GetHandle(0)->Set( localPt0.x, localPt0.y );
            cubicSegment->GetHandle(1)->Set( localPt1.x, localPt1.y );

            if( isAligned0 )
            {
                cubicSegment->GetVertex(0)->EnableHandleAlignment( FOdysseyVectorVertex::EHandleAlignmentPolicy::None );
            }
            else
            {
                cubicSegment->GetVertex(0)->DisableHandleAlignment();
            }

            if( isAligned1 )
            {
                cubicSegment->GetVertex(1)->EnableHandleAlignment( FOdysseyVectorVertex::EHandleAlignmentPolicy::None );
            }
            else
            {
                cubicSegment->GetVertex(1)->DisableHandleAlignment();
            }

            cubicSegment->ScalePressureProfile( radiusScale );
        }

        InvalidateSegment( segment );
    }
}

void
FOdysseyVectorPath::ApplyTransformations()
{
    BLMatrix2D& parentInverseWorldMatrix = mParent->GetInverseWorldMatrix();
    BLMatrix2D conversionMatrix = mLocalMatrix;

    FOdysseyVector::MatrixMultiply( parentInverseWorldMatrix, mWorldMatrix, conversionMatrix );

    ApplyMatrix( conversionMatrix );

    // inherited
    FOdysseyVectorObject::ApplyTransformations();
}

/*
void
FOdysseyVectorPath::SwitchSpace( FOdysseyVectorObject& iNewSpace )
{
    BLMatrix2D& newSpaceInverseWorldMatrix = iNewSpace.GetInverseWorldMatrix();
    BLMatrix2D& newSpaceWorldMatrix = iNewSpace.GetWorldMatrix();

    for( FOdysseyVectorVertex* cubicVertex : mVertexList )
    {
        FVector2D& point = cubicVertex->GetCoords();
        BLPoint worldPt = mWorldMatrix.map_point( point.X, point.Y );
        BLPoint wordlVec = mWorldMatrix.map_vector( 0.70710678118f * cubicVertex->GetRadius()
                                                 , 0.70710678118f * cubicVertex->GetRadius() );
        BLPoint localPt = newSpaceInverseWorldMatrix.map_point( worldPt );
        BLPoint localVec = newSpaceInverseWorldMatrix.map_vector( wordlVec );
        FVector2D vec = { localVec.x, localVec.y };

        point.X = localPt.x;
        point.Y = localPt.y;

        cubicVertex->SetRadius( vec.Length() );
    }

    for( FOdysseyVectorSegment* segment : mSegmentList )
    {
        if( segment->GetClass() == FOdysseyVectorSegmentCubic::StaticClass() )
        {
            FOdysseyVectorSegmentCubic* cubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(segment);
            FVector2D& ctrlPoint0 = cubicSegment->GetHandle(0)->GetCoords();
            FVector2D& ctrlPoint1 = cubicSegment->GetHandle(1)->GetCoords();
            BLPoint pt;

            pt = newSpaceInverseWorldMatrix.map_point( mWorldMatrix.map_point( ctrlPoint0.X, ctrlPoint0.Y ) );

            ctrlPoint0.X = pt.x;
            ctrlPoint0.Y = pt.y;

            pt = newSpaceInverseWorldMatrix.map_point( mWorldMatrix.map_point( ctrlPoint1.X, ctrlPoint1.Y ) );

            ctrlPoint1.X = pt.x;
            ctrlPoint1.Y = pt.y;
        }

        InvalidateSegment( segment );
    }
}
*/

// static
void
FOdysseyVectorPath::SharpSegments( FOdysseyVectorVertex* iVertex, bool iPreserveHandleLength )
{
    for( FOdysseyVectorSegment*segment : iVertex->GetSegmentList() )
    {
        if( segment->HasBaseClass( FOdysseyVectorSegmentCubic::StaticClass() ) )
        {
            FOdysseyVectorSegmentCubic* cubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(segment);

            cubicSegment->GetHandle( iVertex )->Set( iVertex->GetX(), iVertex->GetY() );

            cubicSegment->Invalidate();
        }
    }
}

// static
void
FOdysseyVectorPath::SmoothSegments( FOdysseyVectorVertex* iVertex, bool iPreserveHandleLength )
{
    FVector2D perpendicularVector = iVertex->GetAverageStraightVectorOnSegment( true );

    // if the perpendicular vector is 0, use one of the segment's vector as a reference.
    if( perpendicularVector.SquaredLength() == 0.0f && iVertex->GetFirstSegment() )
    {
        perpendicularVector = iVertex->GetFirstSegment()->GetHandleVector( iVertex, true );
        perpendicularVector = FVector2D( perpendicularVector.Y, -perpendicularVector.X );
    }

    SmoothSegments( iVertex, perpendicularVector, iPreserveHandleLength );
}

// static
void
FOdysseyVectorPath::SmoothSegments( FOdysseyVectorVertex* iVertex, FVector2D iPerpendicularVector, bool iPreserveHandleLength )
{
    TArray<FOdysseyVectorSegment*>& segmentList = iVertex->GetSegmentList();

    if ( iVertex->GetSegmentCount() > 1 )
    {
        for( FOdysseyVectorSegment* segment : segmentList )
        {
            if( segment->HasBaseClass( FOdysseyVectorSegmentCubic::StaticClass() ) )
            {
                FOdysseyVectorSegmentCubic* cubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(segment);

                if ( iVertex == cubicSegment->GetPoint(0) )
                {
                    //FVector2D segmentVector = iVertex->GetVectorOnSegment( cubicSegment, true );
                    FVector2D segmentVector = cubicSegment->GetVector( iVertex, true );
                    //double dot = FVector2D::DotProduct( iPerpendicularVector, segmentVector );
                    FVector2D tangentVector = FVector2D( -iPerpendicularVector.Y, iPerpendicularVector.X );
                    double distance;

                    // if perpendicular vector equals 0 or is orthogonal to the segment vector
                    if ( FVector2D::DotProduct( tangentVector, segmentVector )  < 0.0f )
                    {
                        tangentVector = -tangentVector;
                    }

                    if( iPreserveHandleLength )
                    {
                        FVector2D& handlePos = cubicSegment->GetHandle(0)->GetCoords();
                        FVector2D handleVec = handlePos - iVertex->GetCoords();

                        distance = handleVec.Length();
                    }
                    else
                    {
                        distance = cubicSegment->GetStraightDistance() * 0.35f;
                    }

                    cubicSegment->GetHandle(0)->Set( iVertex->GetX() + ( tangentVector.X * distance ),
                                                     iVertex->GetY() + ( tangentVector.Y * distance ) );
                }

                if ( iVertex == cubicSegment->GetPoint(1) )
                {
                    //FVector2D segmentVector = iVertex->GetVectorOnSegment( cubicSegment, true );
                    FVector2D segmentVector = cubicSegment->GetVector( iVertex, true );
                    double dot = FVector2D::DotProduct( iPerpendicularVector, segmentVector );
                    FVector2D tangentVector = FVector2D( iPerpendicularVector.Y, -iPerpendicularVector.X );
                    double distance;

                    // if perpendicular vector equals 0 or is orthogonal to the segment vector
                    if ( FVector2D::DotProduct( tangentVector, segmentVector ) < 0.0f )
                    {
                        tangentVector = -tangentVector;
                    }

                    if( iPreserveHandleLength )
                    {
                        FVector2D& handlePos = cubicSegment->GetHandle(1)->GetCoords();
                        FVector2D handleVec = handlePos - iVertex->GetCoords();

                        distance = handleVec.Length();
                    }
                    else
                    {
                        distance = cubicSegment->GetStraightDistance() * 0.35f;
                    }

                    cubicSegment->GetHandle(1)->Set( iVertex->GetX() + ( tangentVector.X * distance ),
                                                     iVertex->GetY() + ( tangentVector.Y * distance ) );
                }

                cubicSegment->Invalidate();
            }
        }
    }
}


bool
FOdysseyVectorPath::PickShape( const FBox2D &iRoi
                             , const BLImage& iMaskImage )
{
    BLImageData imageData;

    iMaskImage.get_data( &imageData );

    for( FOdysseyVectorSegment* segment : GetSegmentList() )
    {
        TArray<FOdysseyVectorFraction>& fractionCache = segment->GetFractionCache();

        for( int32 i = 0; i < fractionCache.Num(); i++ )
        {
            FVector2D& p0Coords = fractionCache[i].point[0]->GetCoords();
            FVector2D& p1Coords = fractionCache[i].point[1]->GetCoords();
            FVector2D texP0Coords = FOdysseyVector::MapPoint( mWorldMatrix, FVector2D( p0Coords.X
                                                                                     , p0Coords.Y ) );
            FVector2D texP1Coords = FOdysseyVector::MapPoint( mWorldMatrix, FVector2D( p1Coords.X
                                                                                     , p1Coords.Y ) );

            bool pointHitMask = FOdysseyVectorEngine::TraceGenericLine( texP0Coords.X, texP0Coords.Y, 0.0f
                                                                      , texP1Coords.X, texP1Coords.Y, 0.0f
                                                                      , [&imageData]( int32 iX, int32 iY, double iT)
            {
                if( ( iX >= 0 && iX < imageData.size.w )
                 && ( iY >= 0 && iY < imageData.size.h ) )
                {
                    uint8 *pixel = static_cast<uint8*>(imageData.pixel_data);
                    uint32 offset = ( iY * imageData.size.w ) + iX;

                    return ( pixel[offset] ) ? true : false;
                }

                return false;
            } );

            if( pointHitMask )
            {
                return true;
            }
        }
    }

    return false;
}

void
FOdysseyVectorPath::PickSegments( double iWorldX
                                , double iWorldY
                                , double iWorldRadius
                                , TArray<FOdysseyVectorSegment*>& oPickedSegmentArray
                                , TArray<double>* oDistanceArray )
{
    BLPoint localVector = mInverseWorldMatrix.map_vector( 0.7071f, 0.7071f );
    FVector2D factor = { localVector.x * iWorldRadius, localVector.y * iWorldRadius };
    double localRadius = factor.Length();
    BLPoint localPoint = mInverseWorldMatrix.map_point( iWorldX, iWorldY );
    // get sure we hit the box be enlarging it with the picking circle radius value.
    // otherwise we might not be able to pick points located at the box's boundaries.
    FBox2D pathBBox = mBBox.ExpandBy( localRadius );

    if( pathBBox.IsInsideOrOn( FVector2D( localPoint.x, localPoint.y ) ) == true )
    {
        for( FOdysseyVectorSegment* segment : mSegmentList )
        {
            FBox2D segmentBBox = segment->GetBoundingBox( false ).ExpandBy( localRadius );

            if( segmentBBox.IsInsideOrOn( FVector2D( localPoint.x, localPoint.y ) ) == true )
            {
                double smallestDistance;

                if( segment->ProximityTest( localPoint.x, localPoint.y, localRadius, smallestDistance ) )
                {
                    oPickedSegmentArray.Add( segment );

                    if( oDistanceArray )
                    {
                        oDistanceArray->Add( smallestDistance );
                    }
                }
            }
        }
    }
}

// Mask based version
void
FOdysseyVectorPath::PickSegments( TArray<FOdysseyVectorSegment*>& oPickedSegmentArray
                                , const BLImage& iBLMaskImage )
{
    FBox2D maskRect = FBox2D( ForceInit );
    BLImageData maskData;
    bool picked = false;

    iBLMaskImage.get_data( &maskData );

    maskRect = FBox2D( FVector2D::ZeroVector, FVector2D( maskData.size.w, maskData.size.h ) );

    for( FOdysseyVectorSegment* segment : mSegmentList )
    {
        if( segment->Pick( maskData ) )
        {
            oPickedSegmentArray.Add( segment );
        }
    }
}

// Updates length and bounding box
void
FOdysseyVectorPath::UpdateChain( FOdysseyVectorChain* iChain )
{
    double xmin = DBL_MAX, ymin = DBL_MAX, xmax = -DBL_MAX, ymax = -DBL_MAX;
    bool hasBBox = false;

    iChain->mLength = 0.0f;

    iChain->IterateSegments( [ iChain
                             , &xmin
                             , &ymin
                             , &xmax
                             , &ymax
                             , &hasBBox ] ( FOdysseyVectorVertex* vertex, FOdysseyVectorSegment* segment ) -> bool
    {
        FOdysseyVectorSegment* prevSegment = vertex->GetOtherSegment( segment );
        FOdysseyVectorVertex* nextVertex = segment->GetOtherVertex( vertex );
        FBox2D segmentBBox = segment->GetBoundingBox( false );
        double rx1 = segmentBBox.Min.X
             , ry1 = segmentBBox.Min.Y
             , rx2 = segmentBBox.Max.X
             , ry2 = segmentBBox.Max.Y;

        hasBBox = true;

        segment->SetTextureU( 0.0f, 0.0f );
        vertex->GetJoint().SetTextureU( 0.0f, 0.0f );

        if ( rx1 < xmin ) xmin = rx1;
        if ( ry1 < ymin ) ymin = ry1;
        if ( rx2 > xmax ) xmax = rx2;
        if ( ry2 > ymax ) ymax = ry2;

        iChain->mLength += segment->GetLength() + vertex->GetJointLength();

        return false; // keep iterating
    } );

    // Update texture coords
    if( mBrush.GetTexture() )
    {
        double startU = mBrush.Revert ? 1.0f : 0.0f;
        double remainingSegmentLength = 0.0f;

        mBrush.Lock(); // needed to retrieve texture width and height

        iChain->IterateSegments( [ this
                                 , &startU
                                 , &remainingSegmentLength
                                 , &iChain ]( FOdysseyVectorVertex* vertex, FOdysseyVectorSegment* segment ) -> bool
        {
            FOdysseyVectorVertex* otherVertex = segment->GetOtherVertex( vertex );
            FBox2D segmentBBox = segment->GetBoundingBox( true );
            FBox2D jointBBox = vertex->GetJoint().GetBBox( true );
            FOdysseyVectorJoint& joint = vertex->GetJoint();
            double segmentLength = segment->GetLength();
            double jointLength = joint.GetLength();
            double segmentAndJointLength = segmentLength + jointLength;
            double endU = 0.0f;

            if( mBrush.ExtensionMode == eBrushExtensionMode::Path )
            {
                if( mBrush.Revert )
                {
                    endU = startU - ( iChain->mLength ? ( segmentAndJointLength / iChain->mLength ) : 0.0f );
                }
                else
                {
                    endU = startU + ( iChain->mLength ? ( segmentAndJointLength / iChain->mLength ) : 0.0f );
                }
            }

            if( mBrush.ExtensionMode == eBrushExtensionMode::Segment )
            {
                if( mBrush.Revert )
                {
                    startU = 1.0f;
                    endU   = 0.0f;
                }
                else
                {
                    startU = 0.0f;
                    endU   = 1.0f;
                }
            }

            if( mBrush.ExtensionMode == eBrushExtensionMode::Adapt )
            {
                double brushRatio = mBrush.height ? (double) mBrush.width  / mBrush.height : 0.0f;
                double averageSegmentRadius = ( vertex->GetRadius() + otherVertex->GetRadius() ) * 0.5f;
                double adaptedSegmentLength = ( averageSegmentRadius * 2.0f ) * brushRatio;

                if( mBrush.Revert )
                {
                    endU   = startU - ( adaptedSegmentLength ? ( segmentAndJointLength / adaptedSegmentLength ) : 0.0f );
                }
                else
                {
                    endU   = startU + ( adaptedSegmentLength ? ( segmentAndJointLength / adaptedSegmentLength ) : 0.0f );
                }
            }

            if( segmentLength )
            {
                double segmentStartU = ( vertex == segment->GetVertex(0) ) ? startU : endU;
                double segmentEndU   = ( vertex == segment->GetVertex(0) ) ? endU : startU;

                // WORKAROUND: in some cases U is < 0.0f, I dont know why yet.
                //if ( segmentStartU < 0.0f ) segmentStartU = 0.0f;
                //if ( segmentEndU   < 0.0f ) segmentEndU   = 0.0f;

                // Textured joints are drawn only in texture mode (obviously) and if the texture
                // goes all over the path.
                if( ( vertex->IsHandleAligned() == false )
                && ( mBrush.ExtensionMode != eBrushExtensionMode::Segment ) )
                {
                    double segmentJointRatio = jointLength / ( segmentAndJointLength );
                    double jointStartU = segmentStartU;
                    double jointEndU = segmentStartU + ( ( segmentEndU - segmentStartU ) * segmentJointRatio );

                    segmentStartU = jointEndU;

                    vertex->GetJoint().SetTextureU( jointStartU, jointEndU );
                }

                segment->SetTextureU( segmentStartU, segmentEndU );
            }

            // only when mBrush.ExtendOverPath == true
            startU = endU;

            return false; // keep iterating
        } );

        mBrush.Unlock();
    }

    iChain->mBBox = ( hasBBox ) ? FBox2D( FVector2D( xmin, ymin ), FVector2D( xmax, ymax ) )
                                : FBox2D( ForceInit );
}

void
FOdysseyVectorPath::FindChains()
{
    mChainArray.Empty();

    // reset status as FOdysseyVectorChain::Ctor is going to set it
    for( FOdysseyVectorVertex* vertex : mVertexList )
    {
        vertex->SetChained( false );
    }

    // first step. Brush vertices at segment end points
    for( FOdysseyVectorVertex* vertex : mVertexList )
    {
        if( vertex->IsChained() == false )
        {
            if( vertex->GetSegmentCount() == 1 )
            {
                mChainArray.Emplace( this, vertex );
            }
        }
    }

    // second step. Brush remaining vertices (belonging to loops for example)
    for( FOdysseyVectorVertex* vertex : mVertexList )
    {
        if( vertex->IsChained() == false )
        {
            if( vertex->GetSegmentCount() == 2 )
            {
                mChainArray.Emplace( this, vertex );
            }
        }
    }
}
