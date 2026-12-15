// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorSegmentCubic.h"
#include "OdysseyVectorPath.h"
#include "OdysseyVector.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorCell.h"

#include <algorithm> // for std::clamp

#define MINRECURSE 0
#define MAXRECURSE 7
#define MAXSUBLINE ( 1 << MAXRECURSE )

#ifndef M_PI
#define M_PI 3.141592f
#endif

static bool IntersectSegment( const FVector2D& iLine0p0
                            , const FVector2D& iLine0p1
                            , const FVector2D& iLine1p0
                            , const FVector2D& iLine1p1
                            , FVector2D& oIntersection );

FOdysseyVectorSegmentCubic::~FOdysseyVectorSegmentCubic()
{
}

FOdysseyVectorSegmentCubic::FOdysseyVectorSegmentCubic( FOdysseyVectorObject* iOwner
                                                      , FOdysseyVectorVertex* iPoint0
                                                      , double iCtrlPoint0x
                                                      , double iCtrlPoint0y
                                                      , double iCtrlPoint1x
                                                      , double iCtrlPoint1y
                                                      , FOdysseyVectorVertex* iPoint1
                                                      , bool iNeedWidth )
    : FOdysseyVectorSegment( iOwner, iPoint0, iPoint1, iNeedWidth )
    , mCtrlPoint { FOdysseyVectorHandleSegment( this, iPoint0, 0.0f, 0.0f )
                 , FOdysseyVectorHandleSegment( this, iPoint1, 0.0f, 0.0f ) }
{
    Init ( iPoint0, iCtrlPoint0x, iCtrlPoint0y, iCtrlPoint1x, iCtrlPoint1y, iPoint1 );
}

FOdysseyVectorSegmentCubic::FOdysseyVectorSegmentCubic( FOdysseyVectorObject* iOwner
                                                      , FOdysseyVectorVertex* iPoint0
                                                      , FOdysseyVectorVertex* iPoint1
                                                      , bool iNeedWidth )
    : FOdysseyVectorSegment( iOwner, iPoint0, iPoint1, iNeedWidth )
    , mCtrlPoint { FOdysseyVectorHandleSegment( this, iPoint0, 0.0f, 0.0f )
                 , FOdysseyVectorHandleSegment( this, iPoint1, 0.0f, 0.0f ) }
{
    Init( iPoint0, iPoint1 );
}

FVector2D
FOdysseyVectorSegmentCubic::GetHandleVector( FOdysseyVectorVertex* iVertex, bool iNormalize )
{
    return GetHandleVector( ( mPoint[0] == iVertex ) ? 0 : 1, iNormalize );
}

FVector2D
FOdysseyVectorSegmentCubic::GetHandleVector( uint32 iHandleID, bool iNormalize )
{
    FVector2D vec = GetHandle(iHandleID)->GetCoords() - GetVertex(iHandleID)->GetCoords();

    if( iNormalize )
    {
        if( vec.SquaredLength() )
        {
            vec.Normalize();
        }
    }

    return vec;
}

void
FOdysseyVectorSegmentCubic::Init( FOdysseyVectorVertex* iPoint0
                                , double iCtrlPoint0x
                                , double iCtrlPoint0y
                                , double iCtrlPoint1x
                                , double iCtrlPoint1y
                                , FOdysseyVectorVertex* iPoint1 )
{
    bool lockStatus[2] = { iPoint0->IsLocked(), iPoint1->IsLocked() };

    mPoint[0] = iPoint0;
    mPoint[1] = iPoint1;

    // bypass lock to be able to set up handle position at file load
    iPoint0->SetLocked( false );
    iPoint1->SetLocked( false );

    mCtrlPoint[0].Set( iCtrlPoint0x, iCtrlPoint0y );
    mCtrlPoint[1].Set( iCtrlPoint1x, iCtrlPoint1y );

    // restore lock status
    iPoint0->SetLocked( lockStatus[0] );
    iPoint1->SetLocked( lockStatus[1] );

    mBBox = FBox2D( FVector2D( ::ULIS::FMath::Min4( iPoint0->GetX(), iCtrlPoint0x, iCtrlPoint1x, iPoint1->GetX() )
                             , ::ULIS::FMath::Min4( iPoint0->GetY(), iCtrlPoint0y, iCtrlPoint1y, iPoint1->GetY() ) )
                  , FVector2D( ::ULIS::FMath::Max4( iPoint0->GetX(), iCtrlPoint0x, iCtrlPoint1x, iPoint1->GetX() )
                             , ::ULIS::FMath::Max4( iPoint0->GetY(), iCtrlPoint0y, iCtrlPoint1y, iPoint1->GetY() ) ) );

    Invalidate();
}

void
FOdysseyVectorSegmentCubic::Init( FOdysseyVectorVertex* iPoint0
                                , FOdysseyVectorVertex* iPoint1 )
{
    Init( iPoint0, iPoint0->GetX(), iPoint0->GetY(), iPoint1->GetX(), iPoint1->GetY(), iPoint1 );
}

void
FOdysseyVectorSegmentCubic::Smooth( double iLimitAngleInRadians )
{
    FOdysseyVectorVertex* vertex0 = static_cast<FOdysseyVectorVertex*>(GetVertex(0));
    FOdysseyVectorVertex* vertex1 = static_cast<FOdysseyVectorVertex*>(GetVertex(1));
    FOdysseyVectorHandleSegment* handle0 = static_cast<FOdysseyVectorHandleSegment*>(GetHandle(0));
    FOdysseyVectorHandleSegment* handle1 = static_cast<FOdysseyVectorHandleSegment*>(GetHandle(1));
    FOdysseyVectorSegmentCubic* neighbour0 = static_cast<FOdysseyVectorSegmentCubic*>(GetVertex(0)->GetOtherSegment( static_cast<FOdysseyVectorSegment*>(this) ));
    FOdysseyVectorSegmentCubic* neighbour1 = static_cast<FOdysseyVectorSegmentCubic*>(GetVertex(1)->GetOtherSegment( static_cast<FOdysseyVectorSegment*>(this) ));
    FVector2D v0v1 = vertex1->GetCoords() - vertex0->GetCoords();
    double length = this->GetStraightDistance();

    if( neighbour0 )
    {
        uint32_t neighbour0VertexIndex = ( neighbour0->GetVertex(0) == vertex0 ) ? 0 : 1;
        FVector2D& neighbour0Point = neighbour0->GetVertex(neighbour0VertexIndex)->GetCoords();
        FVector2D& neighbour0Handle = neighbour0->GetHandle(neighbour0VertexIndex)->GetCoords();
        FVector2D neighbour0Vec = neighbour0Handle - neighbour0Point;
        FVector2D handleVec = handle0->GetCoords() - vertex0->GetCoords();

        if( neighbour0Vec.SquaredLength() && handleVec.SquaredLength() )
        {
            double angle;

            neighbour0Vec.Normalize();
            handleVec.Normalize();

            angle = acos( ULIS::FMath::Clamp<double>( -FVector2D::DotProduct( neighbour0Vec, handleVec ), -1.0f, 1.0f ) );

            if( fabs(angle) < iLimitAngleInRadians )
            {
                double distance = handleVec.Length();

                handle0->Set( vertex0->GetX() - ( neighbour0Vec.X * distance )
                            , vertex0->GetY() - ( neighbour0Vec.Y * distance ) );
            }
        }
    }

    if( neighbour1 )
    {
        uint32_t neighbour1VertexIndex = ( neighbour1->GetVertex(0) == vertex0 ) ? 0 : 1;
        FVector2D& neighbour1Point = neighbour1->GetVertex(neighbour1VertexIndex)->GetCoords();
        FVector2D& neighbour1Handle = neighbour1->GetHandle(neighbour1VertexIndex)->GetCoords();
        FVector2D neighbour1Vec = neighbour1Handle - neighbour1Point;
        FVector2D handleVec = handle1->GetCoords() - vertex1->GetCoords();

        if( neighbour1Vec.SquaredLength() )
        {
            double angle;

            neighbour1Vec.Normalize();
            handleVec.Normalize();

            angle = acos( ULIS::FMath::Clamp<double>( -FVector2D::DotProduct( neighbour1Vec, handleVec ), -1.0f, 1.0f ) );

            if( fabs(angle) < iLimitAngleInRadians )
            {
                double distance = handleVec.Length();

                handle1->Set( vertex1->GetX() - ( neighbour1Vec.X * distance )
                            , vertex1->GetY() - ( neighbour1Vec.Y * distance ) );
            }
        }
    }
}

bool
FOdysseyVectorSegmentCubic::HasBaseClass( uint32 iBaseClassID )
{
    if( mStaticClass == iBaseClassID )
    {
        return true;
    }

    return FOdysseyVectorSegment::HasBaseClass( iBaseClassID );
}

FVector2D*
FOdysseyVectorSegmentCubic::GetBezier()
{
    return mBezier;
}

FVector2D
FOdysseyVectorSegmentCubic::GetPointAt( double t )
{
    FVector2D& point0 = GetVertex(0)->GetCoords();
    FVector2D& point1 = GetVertex(1)->GetCoords();
    FVector2D& ctrlPoint0 = GetHandle(0)->GetCoords();
    FVector2D& ctrlPoint1 = GetHandle(1)->GetCoords();
    FVector2D pointAt = ::ULIS::CubicBezierPointAtParameter<FVector2D>( point0
                                                                      , ctrlPoint0
                                                                      , ctrlPoint1
                                                                      , point1
                                                                      , t );

    return pointAt;
}

FVector2D
FOdysseyVectorSegmentCubic::GetVectorFromVertex( FOdysseyVectorVertex* iVertex, bool iNormalize )
{
    FVector2D tangent = ( iVertex == mPoint[0] ) ?  GetTangentAt( 0.0f, iNormalize )
                                                 : -GetTangentAt( 1.0f, iNormalize );


    return tangent;
}

FVector2D
FOdysseyVectorSegmentCubic::GetTangentAt( double t, bool iNormalize )
{
    FVector2D& point0 = GetVertex(0)->GetCoords();
    FVector2D& point1 = GetVertex(1)->GetCoords();
    FVector2D& ctrlPoint0 = GetHandle(0)->GetCoords();
    FVector2D& ctrlPoint1 = GetHandle(1)->GetCoords();
    FVector2D tangent = FVector2D::ZeroVector;

    // Special case when control point are located at endpoint (tangentequals 0 then).

    if( ( t > 0.0f ) && ( t < 1.0f ) )
    {
        tangent = ::ULIS::CubicBezierTangentAtParameter<FVector2D>( point0
                                                                  , ctrlPoint0
                                                                  , ctrlPoint1
                                                                  , point1
                                                                  , t );
    }

    if( t == 0.0f )
    {
        tangent = ctrlPoint0 - point0;

        if( tangent.Length() == 0.0f )
        {
            tangent = ctrlPoint1 - point0;
        }
    }

    if( t == 1.0f )
    {
        tangent =  point1 - ctrlPoint1;

        if( tangent.Length() == 0.0f )
        {
            tangent = point1 - ctrlPoint0;
        }
    }

    if( iNormalize )
    {
        if( tangent.SquaredLength() )
        {
            tangent.Normalize();
        }
    }

    return tangent;
}

void
FOdysseyVectorSegmentCubic::ResetPolygonCache( )
{
    mFractionCache.clear();
}

// mask-based version of the picking process
bool
FOdysseyVectorSegmentCubic::Pick( const BLImageData& iMaskData )
{
    BLMatrix2D& worldMatrix = GetOwner()->GetWorldMatrix();
    BLPoint pt[4] = { worldMatrix.map_point( mBezier[0].X, mBezier[0].Y )
                    , worldMatrix.map_point( mBezier[1].X, mBezier[1].Y )
                    , worldMatrix.map_point( mBezier[2].X, mBezier[2].Y )
                    , worldMatrix.map_point( mBezier[3].X, mBezier[3].Y ) };
    FVector2D worldBezier[4] = { FVector2D( pt[0].x, pt[0].y )
                               , FVector2D( pt[1].x, pt[1].y )
                               , FVector2D( pt[2].x, pt[2].y )
                               , FVector2D( pt[3].x, pt[3].y ) };

    FBox2D maskRect = FBox2D( FVector2D::ZeroVector, FVector2D( iMaskData.size.w, iMaskData.size.h ) );

    return FOdysseyVector::PickBezier( worldBezier
                                     , maskRect
                                     , static_cast<uint8*>(iMaskData.pixel_data)
                                     , iMaskData.stride );
}

bool
FOdysseyVectorSegmentCubic::Pick( double iLocalX
                                , double iLocalY
                                , double iRadius )
{
    for ( int i = 0; i < mFractionCache.size(); i++ )
    {
        double refQuantity = 0;
        bool collide = true;

        for ( int j = 0; j < 4; j++ )
        {
            int n = ( j + 1 ) % 4;
            FVector2D vivn = { mFractionCache[i].polygon.point[n].X - mFractionCache[i].polygon.point[j].X
                             , mFractionCache[i].polygon.point[n].Y - mFractionCache[i].polygon.point[j].Y };
            FVector2D vivt = { iLocalX - mFractionCache[i].polygon.point[j].X
                             , iLocalY - mFractionCache[i].polygon.point[j].Y };
            // https://stackoverflow.com/questions/15490795/determine-if-a-2d-point-is-within-a-quadrilateral
            // Compute the quantity
            double quantity = (vivt.X) * (vivn.Y) - (vivn.X) * (vivt.Y);

            if( j == 0 )
            {
                refQuantity = quantity;
            }

            if ( refQuantity * quantity < 0.0f )
            {
                collide = false;

                break;
            }
        }

        if ( collide == true ) return true;
    }

    return false;
}

FVector2D FOdysseyVectorSegmentCubic::GetVectorAtEnd( bool iNormalize )
{
    FVector2D& point0 = GetVertex(0)->GetCoords();
    FVector2D& point1 = GetVertex(1)->GetCoords();
    FVector2D& ctrlPoint0 = GetHandle(0)->GetCoords();
    FVector2D& ctrlPoint1 = GetHandle(1)->GetCoords();
    FVector2D vec = ::ULIS::CubicBezierTangentAtParameter<FVector2D>( point0
                                                                    , ctrlPoint0
                                                                    , ctrlPoint1
                                                                    , point1
                                                                    , 0.9999f );
/*
    FVector2D vec = { GetPoint(1)->GetX() - GetHandle(1).GetX(),
              GetPoint(1)->GetY() - GetHandle(1).GetY() };
*/
    if( iNormalize && vec.SquaredLength() )
    {
        vec.Normalize();
    }

    return vec;
}

bool
FOdysseyVectorSegmentCubic::ProximityTest( double iLocalX, double iLocalY, double iDistanceTolerance, double &oSmallestDistance )
{
    FVector2D& point0 = GetVertex(0)->GetCoords();
    FVector2D& point1 = GetVertex(1)->GetCoords();
    FVector2D pt = { iLocalX, iLocalY };
    double smallestDistance = DBL_MAX;
    double dist;
    double dx;
    double dy;

    for( uint32 i = 0; i < mFractionCache.size(); i++ )
    {
        FVector2D& p0Coords = mFractionCache[i].point[0]->GetCoords();
        FVector2D& p1Coords = mFractionCache[i].point[1]->GetCoords();
        double t = FOdysseyVector::DistanceToSegment( pt, p0Coords, p1Coords, dist );

        if( ( t >= 0.0f ) && ( t <= 1.0f ) )
        {
            if( dist < smallestDistance )
            {
                smallestDistance = dist;
            }
        }
    }

    // The test above works only if pt is projectable on the sub-segment.
    // We also should check the distance to the segment endpoints.
    // test first end-point of the segment
    dx = ( iLocalX - point0.X );
    dy = ( iLocalY - point0.Y );

    if( dx && dy )
    {
        dist = sqrt( ( dx * dx ) + ( dy * dy ) );

        if( dist < smallestDistance )
        {
            smallestDistance = dist;
        }
    }

    // test second end-point of the segment
    dx = ( iLocalX - point1.X );
    dy = ( iLocalY - point1.Y );

    if( dx && dy )
    {
        dist = sqrt( ( dx * dx ) + ( dy * dy ) );

        if( dist < smallestDistance )
        {
            smallestDistance = dist;
        }
    }

    if( smallestDistance < iDistanceTolerance )
    {
        return true;
    }

    return false;
}

FVector2D
FOdysseyVectorSegmentCubic::GetVectorAtStart( bool iNormalize )
{
    FVector2D& point0 = GetVertex(0)->GetCoords();
    FVector2D& point1 = GetVertex(1)->GetCoords();
    FVector2D& ctrlPoint0 = GetHandle(0)->GetCoords();
    FVector2D& ctrlPoint1 = GetHandle(1)->GetCoords();
    FVector2D vec = ::ULIS::CubicBezierTangentAtParameter<FVector2D>( point0
                                                                    , ctrlPoint0
                                                                    , ctrlPoint1
                                                                    , point1
                                                                    , 0.0001f );
/*
    FVector2D vec = { GetHandle(0).GetX() - GetPoint(0)->GetX(),
              GetHandle(0).GetY() - GetPoint(0)->GetY() };
*/
    if( iNormalize && vec.SquaredLength() )
    {
        vec.Normalize();
    }

    return vec;
}

FOdysseyVectorSegment*
FOdysseyVectorSegmentCubic::Sample( double iFromT
                                  , double iToT
                                  , std::vector<FOdysseyVectorVertex*>& oNewVertexArray )
{
    FVector2D& point0 = mPoint[0]->GetCoords();
    FVector2D& point1 = mPoint[1]->GetCoords();
    FVector2D& ctrlPoint0 = mCtrlPoint[0].GetCoords();
    FVector2D& ctrlPoint1 = mCtrlPoint[1].GetCoords();
    FVector2D pointAt0 = GetPointAt( iFromT );
    FVector2D pointAt1 = GetPointAt( iToT );
    double radius0 = GetVertex(0)->GetRadius();
    double radius1 = GetVertex(1)->GetRadius();
    double deltaRadius = ( radius1 - radius0 );
    double fromRadius = radius0 + ( deltaRadius * iFromT );
    double toRadius = radius0 + ( deltaRadius * iToT );
    FOdysseyVectorVertex* vertex0 = ( iFromT == 0.0f ) ? static_cast<FOdysseyVectorVertex*>(mPoint[0]) : new FOdysseyVectorVertex( pointAt0.X, pointAt0.Y, fromRadius );
    FOdysseyVectorVertex* vertex1 = ( iToT   == 1.0f ) ? static_cast<FOdysseyVectorVertex*>(mPoint[1]) : new FOdysseyVectorVertex( pointAt1.X, pointAt1.Y, toRadius   );
    FOdysseyVectorSegmentCubic* sampleSegment = new FOdysseyVectorSegmentCubic( mOwner, vertex0, vertex1, true );
    FVector2D& sampleCtrlPoint0 = sampleSegment->GetHandle(0)->GetCoords();
    FVector2D& sampleCtrlPoint1 = sampleSegment->GetHandle(1)->GetCoords();
    FVector2D& samplePoint0 = sampleSegment->GetVertex(0)->GetCoords();
    FVector2D& samplePoint1 = sampleSegment->GetVertex(1)->GetCoords();

    if( vertex0 != static_cast<FOdysseyVectorVertex*>( mPoint[0]) )
    {
        oNewVertexArray.push_back( vertex0 );
    }

    if( vertex1 != static_cast<FOdysseyVectorVertex*>( mPoint[1]) )
    {
        oNewVertexArray.push_back( vertex1 );
    }

    FOdysseyVector::BezierExtract( point0, ctrlPoint0, ctrlPoint1, point1
                                 , iFromT, iToT
                                 , samplePoint0, sampleCtrlPoint0, sampleCtrlPoint1, samplePoint1 );

    return sampleSegment;
}

FOdysseyVectorHandleSegment*
FOdysseyVectorSegmentCubic::GetHandle( int iCtrlPointNum )
{
    return &mCtrlPoint[iCtrlPointNum];
}

FOdysseyVectorHandleSegment*
FOdysseyVectorSegmentCubic::GetHandle( FOdysseyVectorVertex* iAssociatedVertex )
{
    return ( static_cast<FOdysseyVectorPoint*>(iAssociatedVertex) == mPoint[0] ) ? &mCtrlPoint[0] : &mCtrlPoint[1];
}

void
FOdysseyVectorSegmentCubic::Split( const FVector2D& iPoint
                                 , double iPoinT
                                 , std::vector<FOdysseyVectorVertex*>& oNewVertexArray
                                 , std::vector<FOdysseyVectorSegment*>& oNewSegmentArray )
{
    FOdysseyVectorVertex* newVertex = new FOdysseyVectorVertex( iPoint.X
                                                              , iPoint.Y
                                                              , ( GetVertex(0)->GetRadius()
                                                                + GetVertex(1)->GetRadius() ) * 0.5f );
    FVector2D tmpBezier0[4] = { mBezier[0], mBezier[1], mBezier[2], mBezier[3] };
    FVector2D tmpBezier1[4] = { mBezier[0], mBezier[1], mBezier[2], mBezier[3] };
    FOdysseyVectorSegmentCubic* newCubicSegment[2];

    newVertex->SetHandleAligned( true );

    ::ULIS::CubicBezierSplitAtParameter<FVector2D>( &tmpBezier0[0]
                                                  , &tmpBezier0[1]
                                                  , &tmpBezier0[2]
                                                  , &tmpBezier0[3]
                                                  , iPoinT );

    // here we take the vertex coords and not the one we could retrieve from the
    // subBezier because it might be inconsistent due to the value at T found from
    // performing linear intersection and not from a bezier-bezier intersection.
    // for this reason T might no be reliable to find the endpoints of our bezier.
    // we only use it for the handles.
    newCubicSegment[0] = new FOdysseyVectorSegmentCubic( mOwner
                                                       , GetVertex(0)
                                                       , mBezier[0].X + ( tmpBezier0[1].X - tmpBezier0[0].X )
                                                       , mBezier[0].Y + ( tmpBezier0[1].Y - tmpBezier0[0].Y )
                                                       , iPoint.X     + ( tmpBezier0[2].X - tmpBezier0[3].X )
                                                       , iPoint.Y     + ( tmpBezier0[2].Y - tmpBezier0[3].Y )
                                                       , newVertex
                                                       , true );

    ::ULIS::CubicBezierInverseSplitAtParameter<FVector2D>( &tmpBezier1[0]
                                                         , &tmpBezier1[1]
                                                         , &tmpBezier1[2]
                                                         , &tmpBezier1[3]
                                                         , iPoinT );

    // here we take the vertex coords and not the one we could retrieve from the
    // subBezier because it might be inconsistent due to the value at T found from
    // performing linear intersection and not from a bezier-bezier intersection.
    // for this reason T might no be reliable to find the endpoints of our bezier.
    // we only use it for the handles.
    newCubicSegment[1] = new FOdysseyVectorSegmentCubic( mOwner
                                                       , newVertex
                                                       , iPoint.X     + ( tmpBezier1[1].X - tmpBezier1[0].X )
                                                       , iPoint.Y     + ( tmpBezier1[1].Y - tmpBezier1[0].Y )
                                                       , mBezier[3].X + ( tmpBezier1[2].X - tmpBezier1[3].X )
                                                       , mBezier[3].Y + ( tmpBezier1[2].Y - tmpBezier1[3].Y )
                                                       , GetVertex(1)
                                                       , true );

    oNewVertexArray.push_back( newVertex );

    oNewSegmentArray.push_back( newCubicSegment[0] );
    oNewSegmentArray.push_back( newCubicSegment[1] );
}

bool
FOdysseyVectorSegmentCubic::Cut( const FVector2D& linePoint0
                               , const FVector2D& linePoint1
                               , std::vector<FOdysseyVectorVertex*>& oNewVertexArray
                               , std::vector<FOdysseyVectorSegment*>& oNewSegmentArray )
{
    FOdysseyVectorVertex* vertex0 = GetVertex(0);
    FOdysseyVectorVertex* vertex1 = GetVertex(1);
    FVector2D& point0 = GetVertex(0)->GetCoords();
    FVector2D& point1 = GetVertex(1)->GetCoords();
    FVector2D& ctrlPoint0 = GetHandle(0)->GetCoords();
    FVector2D& ctrlPoint1 = GetHandle(1)->GetCoords();
    // we'll have 3 intersections at most and 2 points at tips.
    FOdysseyVectorVertex* pointChain[5] = { vertex0, nullptr, nullptr, nullptr, nullptr };
    double tChain[5] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    uint32 pointCount = 1;
    FVector2D ctrlPoint0Vector = GetVectorAtStart( true );
    FVector2D ctrlPoint1Vector = GetVectorAtEnd( true );
    double difRadius = vertex1->GetRadius() - vertex0->GetRadius();

    for( int i = 0; i < mFractionCache.size(); i++ )
    {
        FOdysseyVectorFraction* fraction = &mFractionCache[i];
        FVector2D& p0Coords = fraction->point[0]->GetCoords();
        FVector2D& p1Coords = fraction->point[1]->GetCoords();
        double polySubT, interPolySubT;

        if ( FOdysseyVector::IntersectSegment( p0Coords
                                             , p1Coords
                                             , linePoint0
                                             , linePoint1
                                             , &polySubT
                                             , &interPolySubT ) )
        {
            double segmentT = fraction->fromT + ( polySubT * ( fraction->toT - fraction->fromT ) );
            // Commented out: unprecise due to the linear nature of a fraction
            // compared to its "parent" bezier curve.
            //FVector2D pointAt = ::ULIS::CubicBezierPointAtParameter<FVector2D>( point0
            //                                                                            , ctrlPoint0
            //                                                                            , ctrlPoint1
            //                                                                            , point1
            //                                                                            , segmentT );
            FVector2D pointAt = p0Coords + ( ( p1Coords - p0Coords ) * polySubT );
            FOdysseyVectorVertex* newCubicPoint = new FOdysseyVectorVertex( pointAt.X, pointAt.Y, 0.0f );

            newCubicPoint->SetRadius( vertex0->GetRadius() + ( difRadius * segmentT ) );

            tChain[pointCount] = segmentT;
            pointChain[pointCount] = newCubicPoint;

            pointCount++;
        }
    }

    if ( pointCount > 1 )
    {
        tChain[pointCount] = 1.0f;
        pointChain[pointCount] = static_cast<FOdysseyVectorVertex*>(mPoint[1]);

        for( uint32 i = 1; i < pointCount; i++ )
        {
            oNewVertexArray.push_back( pointChain[i] );
        }

        for( uint32 i = 0; i < pointCount; i++ )
        {
            uint32 n = i + 1;
            FOdysseyVectorSegmentCubic* newSegment = new FOdysseyVectorSegmentCubic( mOwner
                                                                                   , static_cast<FOdysseyVectorVertex*>(pointChain[i])
                                                                                   , static_cast<FOdysseyVectorVertex*>(pointChain[n])
                                                                                   , true );

            FVector2D& newSegmentCtrlPoint0 = newSegment->GetHandle(0)->GetCoords();
            FVector2D& newSegmentCtrlPoint1 = newSegment->GetHandle(1)->GetCoords();
            // we ignore the coords of the end points because the parametric value "t"
            // that we obtained when intersecting fractions is not accurate enough to be used
            // to position the points. Plus they were already positionned in the above step
            // when being created using "new FOdysseyVectorVertex"
            FVector2D ignoredSegmentPoint0 = FVector2D::ZeroVector;
            FVector2D ignoredSegmentPoint1 = FVector2D::ZeroVector;

            FOdysseyVector::BezierExtract( point0
                                         , ctrlPoint0
                                         , ctrlPoint1
                                         , point1
                                         , tChain[i]
                                         , tChain[n]
                                         , ignoredSegmentPoint0
                                         , newSegmentCtrlPoint0
                                         , newSegmentCtrlPoint1
                                         , ignoredSegmentPoint1 );

            oNewSegmentArray.push_back( newSegment );
        }

        return true;
    }

    return false;
}

void
FOdysseyVectorSegmentCubic::DrawStructure( BLContext* iBLContext
                                         , FOdysseyVectorObject* iParentObject
                                         , bool iWorld )
{
    BLMatrix2D& worldMatrix = iParentObject->GetWorldMatrix();
    BLPoint point0 = iWorld ? worldMatrix.map_point( mBezier[0].X, mBezier[0].Y ) : BLPoint( mBezier[0].X, mBezier[0].Y );
    BLPoint point1 = iWorld ? worldMatrix.map_point( mBezier[3].X, mBezier[3].Y ) : BLPoint( mBezier[3].X, mBezier[3].Y );
    BLPoint handlePoint0 = iWorld ? worldMatrix.map_point( mBezier[1].X, mBezier[1].Y ) : BLPoint( mBezier[1].X, mBezier[1].Y );
    BLPoint handlePoint1 = iWorld ? worldMatrix.map_point( mBezier[2].X, mBezier[2].Y ) : BLPoint( mBezier[2].X, mBezier[2].Y );
    BLPath path;

    path.move_to( point0 );
    path.cubic_to( handlePoint0
                 , handlePoint1
                 , point1 );

    iBLContext->stroke_path( path );
}

void
FOdysseyVectorSegmentCubic::Draw( BLContext* iBLContext, FOdysseyVectorEngine* iVectorEngine )
{
    std::vector<FOdysseyVectorBezierFragment>& offsetCurve0FragmentArray = mOffsetCurve[0].GetBezierFragmentArray();
    std::vector<FOdysseyVectorBezierFragment>& offsetCurve1FragmentArray = mOffsetCurve[1].GetBezierFragmentArray();
    // NOTE: Might not be super fast to call this for each segment
/*
    blctx->fill_path( mBLPath );
*/

    DrawFractionCache( iBLContext, iVectorEngine );
/*
    for( int i = 0; i < offsetCurve0FragmentArray.size(); i++ )
    {
        BLPath offsetPath;
        BLPath handlePath;

        offsetPath.move_to ( offsetCurve0FragmentArray[i].bezier[0].X, offsetCurve0FragmentArray[i].bezier[0].Y );
        offsetPath.cubicTo( offsetCurve0FragmentArray[i].bezier[1].X, offsetCurve0FragmentArray[i].bezier[1].Y
                          , offsetCurve0FragmentArray[i].bezier[2].X, offsetCurve0FragmentArray[i].bezier[2].Y
                          , offsetCurve0FragmentArray[i].bezier[3].X, offsetCurve0FragmentArray[i].bezier[3].Y );

        iBLContext->set_stroke_width( 0.5f );
        iBLContext->set_stroke_style( BLRgba32( 255, 255, 0, 255 ) );
        iBLContext->stroke_path( offsetPath );
        handlePath.move_to ( offsetCurve0FragmentArray[i].bezier[0].X, offsetCurve0FragmentArray[i].bezier[0].Y );
        handlePath.line_to ( offsetCurve0FragmentArray[i].bezier[1].X, offsetCurve0FragmentArray[i].bezier[1].Y );

        iBLContext->set_stroke_width( 0.5f );
        iBLContext->set_stroke_style( BLRgba32( 255, 0, 0, 255 ) );
        iBLContext->stroke_path( handlePath );

        handlePath.move_to ( offsetCurve0FragmentArray[i].bezier[3].X, offsetCurve0FragmentArray[i].bezier[3].Y );
        handlePath.line_to ( offsetCurve0FragmentArray[i].bezier[2].X, offsetCurve0FragmentArray[i].bezier[2].Y );

        iBLContext->set_stroke_width( 0.5f );
        iBLContext->set_stroke_style( BLRgba32( 255, 0, 0, 255 ) );
        iBLContext->stroke_path( handlePath );
    }

    for( int i = 0; i < offsetCurve1FragmentArray.size(); i++ )
    {
        BLPath offsetPath;
        BLPath handlePath;

        offsetPath.move_to ( offsetCurve1FragmentArray[i].bezier[0].X, offsetCurve1FragmentArray[i].bezier[0].Y );
        offsetPath.cubicTo( offsetCurve1FragmentArray[i].bezier[1].X, offsetCurve1FragmentArray[i].bezier[1].Y
                          , offsetCurve1FragmentArray[i].bezier[2].X, offsetCurve1FragmentArray[i].bezier[2].Y
                          , offsetCurve1FragmentArray[i].bezier[3].X, offsetCurve1FragmentArray[i].bezier[3].Y );

        iBLContext->set_stroke_width( 0.5f );
        iBLContext->set_stroke_style( BLRgba32( 255, 255, 0, 255 ) );
        iBLContext->stroke_path( offsetPath );

        handlePath.move_to ( offsetCurve1FragmentArray[i].bezier[0].X, offsetCurve1FragmentArray[i].bezier[0].Y );
        handlePath.line_to ( offsetCurve1FragmentArray[i].bezier[1].X, offsetCurve1FragmentArray[i].bezier[1].Y );

        iBLContext->set_stroke_width( 0.5f );
        iBLContext->set_stroke_style( BLRgba32( 255, 0, 255, 255 ) );
        iBLContext->stroke_path( handlePath );

        handlePath.move_to ( offsetCurve1FragmentArray[i].bezier[3].X, offsetCurve1FragmentArray[i].bezier[3].Y );
        handlePath.line_to ( offsetCurve1FragmentArray[i].bezier[2].X, offsetCurve1FragmentArray[i].bezier[2].Y );

        iBLContext->set_stroke_width( 0.5f );
        iBLContext->set_stroke_style( BLRgba32( 255, 0, 255, 255 ) );
        iBLContext->stroke_path( handlePath );
    }
*/
}

double
FOdysseyVectorSegmentCubic::ThickenFraction( FOdysseyVectorFraction* iFraction
                                           , double iStartU
                                           , double& oXmin
                                           , double& oYmin
                                           , double& oXmax
                                           , double& oYmax )
{
    FVector2D point[6] = { GetPointAt( iFraction->fromT )
                         , mOffsetCurve[0].GetPointAt( iFraction->fromT )
                         , mOffsetCurve[0].GetPointAt( iFraction->toT   )
                         , GetPointAt( iFraction->toT )
                         , mOffsetCurve[1].GetPointAt( iFraction->toT   )
                         , mOffsetCurve[1].GetPointAt( iFraction->fromT ) };
    double startU = iStartU;
    double endU = mLength ? ( startU + ( iFraction->length / mLength ) ) : startU;
    //double startU = iFraction->fromT;
    //double endU = iFraction->toT;
    // we only need 4 of the Min Max, the others 2 are computed in BuildVariable()
    static uint32 idxMinMax[4] = { 1, 2, 4, 5 };

    iFraction->polygon.point[0].X = point[0].X;
    iFraction->polygon.point[0].Y = point[0].Y;

    iFraction->polygon.point[1].X = point[1].X;
    iFraction->polygon.point[1].Y = point[1].Y;

    iFraction->polygon.point[2].X = point[2].X;
    iFraction->polygon.point[2].Y = point[2].Y;

    iFraction->polygon.point[3].X = point[3].X;
    iFraction->polygon.point[3].Y = point[3].Y;

    iFraction->polygon.point[4].X = point[4].X;
    iFraction->polygon.point[4].Y = point[4].Y;

    iFraction->polygon.point[5].X = point[5].X;
    iFraction->polygon.point[5].Y = point[5].Y;

    iFraction->polygon.U[0] = startU;
    iFraction->polygon.V[0] = 0.5f;

    iFraction->polygon.U[1] = startU;
    iFraction->polygon.V[1] = 0.0f;

    iFraction->polygon.U[2] = endU;
    iFraction->polygon.V[2] = 0.0f;

    iFraction->polygon.U[3] = endU;
    iFraction->polygon.V[3] = 0.5f;

    iFraction->polygon.U[4] = endU;
    iFraction->polygon.V[4] = 1.0f;

    iFraction->polygon.U[5] = startU;
    iFraction->polygon.V[5] = 1.0f;

    // --- bounding --- //
    for( uint32 i = 0; i < 4; i++ )
    {
        uint32 idx = idxMinMax[i];

        if( iFraction->polygon.point[idx].X < oXmin ) oXmin = iFraction->polygon.point[idx].X;
        if( iFraction->polygon.point[idx].Y < oYmin ) oYmin = iFraction->polygon.point[idx].Y;
        if( iFraction->polygon.point[idx].X > oXmax ) oXmax = iFraction->polygon.point[idx].X;
        if( iFraction->polygon.point[idx].Y > oYmax ) oYmax = iFraction->polygon.point[idx].Y;
    }
    //-------------------//

    return endU;
}

// De Casteljau algorithm. Stopping condition : dot product between p0p3-p0p1 is bigger than some limit value. Same for p3p0-p3p2.
void
FOdysseyVectorSegmentCubic::BuildVariableAdaptive( FOdysseyVectorPoint* iFromPoint
                                                 , FOdysseyVectorPoint* iToPoint
                                                 , double iFromT
                                                 , double iToT
                                                 , double iRadiusFrom
                                                 , double iRadiusTo
                                                 , FVector2D iBezier[4]
                                                 , uint32 iRecurseDepth
                                                 , uint32 iMinRecurse
                                                 , uint32 iMaxRecurse
                                                 , std::vector<FOdysseyVectorPoint>& iSubPointBuffer
                                                 , std::vector<FSegmentSubLine>& iSubLineBuffer )
{
    FVector2D midTangent = ::ULIS::CubicBezierTangentAtParameter<FVector2D>( iBezier[0]
                                                                           , iBezier[1]
                                                                           , iBezier[2]
                                                                           , iBezier[3]
                                                                           , 0.5f );
    FVector2D childBezier[2][4];
    FVector2D worldBezier[4] = { FOdysseyVector::MapPoint( mOwner->GetWorldMatrix(), iBezier[0] )
                               , FOdysseyVector::MapPoint( mOwner->GetWorldMatrix(), iBezier[1] )
                               , FOdysseyVector::MapPoint( mOwner->GetWorldMatrix(), iBezier[2] )
                               , FOdysseyVector::MapPoint( mOwner->GetWorldMatrix(), iBezier[3] ) };
    // we use world values because in case of non-uniform transformations, local values might give too shallow subdivision
    FVector2D straightVector = worldBezier[3] - worldBezier[0];
    FVector2D ctrlVector[2] = { worldBezier[1] - worldBezier[0]
                              , worldBezier[2] - worldBezier[3] };
    double dotLimit = 0.9996f; // cos 1.62 deg

    if( straightVector.SquaredLength() )
    {
        straightVector.Normalize();
    }

    if( ctrlVector[0].SquaredLength() )
    {
        ctrlVector[0].Normalize();
    }
    else
    {
        ctrlVector[0] = straightVector;
    }

    if( ctrlVector[1].SquaredLength() )
    {
        ctrlVector[1].Normalize();
    }
    else
    {
        ctrlVector[1] = -straightVector;
    }

    if( midTangent.SquaredLength() // check the bezier is not too small (i.e check it can still be subdivided without rounding errors)
    && ( ( iRecurseDepth < iMinRecurse  )// <-- Force at least N subdivisions
     || ( ( iRecurseDepth < iMaxRecurse ) // <--- do not subdivide forever though.
       && ( ( FVector2D::DotProduct( ctrlVector[0], straightVector ) < dotLimit )
         || ( FVector2D::DotProduct( ctrlVector[1], -straightVector ) < dotLimit ) ) ) ) )
    {
        //if( midTangent.SquaredLength() )
        {
            FOdysseyVectorPoint* splitPoint;
            double radiusAt = ( iRadiusFrom + iRadiusTo ) * 0.5f;
            double splitsAt = ( iToT + iFromT ) * 0.5f;

            memcpy( childBezier[0], iBezier, sizeof( childBezier[0] ) );
            memcpy( childBezier[1], iBezier, sizeof( childBezier[1] ) );

            // First sub-bezier from the divided parent bezier
            // Note: we always split at 0.5f. The splitsAt variable just helps setting the fromT and toT variables of the polygon cache.
            ::ULIS::CubicBezierSplitAtParameter       <FVector2D>( &childBezier[0][0]
                                                                 , &childBezier[0][1]
                                                                 , &childBezier[0][2]
                                                                 , &childBezier[0][3]
                                                                 , 0.5f );

            splitPoint = &iSubPointBuffer.emplace_back( childBezier[0][3].X
                                                      , childBezier[0][3].Y );

            BuildVariableAdaptive( iFromPoint
                                  , splitPoint
                                  , iFromT
                                  , splitsAt
                                  , iRadiusFrom
                                  , radiusAt
                                  , childBezier[0]
                                  , iRecurseDepth + 1
                                  , iMinRecurse
                                  , iMaxRecurse
                                  , iSubPointBuffer
                                  , iSubLineBuffer );

            // Second sub-bezier from the divided parent bezier
            // Note: we always split at 0.5f. The splitsAt variable just helps setting the fromT and toT variables of the polygon cache.
            ::ULIS::CubicBezierInverseSplitAtParameter<FVector2D>( &childBezier[1][0]
                                                                 , &childBezier[1][1]
                                                                 , &childBezier[1][2]
                                                                 , &childBezier[1][3]
                                                                 , 0.5f );
            BuildVariableAdaptive( splitPoint
                                  , iToPoint
                                  , splitsAt
                                  , iToT
                                  , radiusAt
                                  , iRadiusTo
                                  , childBezier[1]
                                  , iRecurseDepth + 1
                                  , iMinRecurse
                                  , iMaxRecurse
                                  , iSubPointBuffer
                                  , iSubLineBuffer );
        }
    }
    else
    {
        FSegmentSubLine& subLine = iSubLineBuffer.emplace_back( iFromPoint
                                                              , iFromT
                                                              , iToPoint
                                                              , iToT );

        mLength += subLine.length;
    }
}

// De Casteljau algorithm. Stopping condition : dot product between p0p3-p0p1 is bigger than some limit value. Same for p3p0-p3p2.
void
FOdysseyVectorSegmentCubic::BuildOffsetCurvesRecursive( FVector2D iBezier[4]
                                                      , double iFromT
                                                      , double iToT
                                                      , double iDotLimit
                                                      , uint32 iMinRecurse
                                                      , uint32 iMaxRecurse
                                                      , uint32 iCurrentRecurse
                                                      , std::vector<FOdysseyVectorBezierFragment>& oBezierFragmentArray )
{
    FVector2D midTangent = ::ULIS::CubicBezierTangentAtParameter<FVector2D>( iBezier[0]
                                                                           , iBezier[1]
                                                                           , iBezier[2]
                                                                           , iBezier[3]
                                                                           , 0.5f );
    FVector2D childBezier[2][4];
    FVector2D straightVector = iBezier[3] - iBezier[0];
    FVector2D ctrlVector[2] = { iBezier[1] - iBezier[0]
                              , iBezier[2] - iBezier[3] };

    if( straightVector.SquaredLength() )
    {
        straightVector.Normalize();
    }

    if( ctrlVector[0].SquaredLength() )
    {
        ctrlVector[0].Normalize();
    }

    if( ctrlVector[1].SquaredLength() )
    {
        ctrlVector[1].Normalize();
    }

    if( midTangent.SquaredLength() // check the bezier is not too small (i.e check it can still be subdivided without rounding errors)
    && ( ( iCurrentRecurse < iMinRecurse ) // <-- Force at least N subdivisions
     || ( ( iCurrentRecurse < iMaxRecurse ) // <--- do not subdivide forever though.
       && ( ( FVector2D::DotProduct( ctrlVector[0], straightVector ) < iDotLimit )
         || ( FVector2D::DotProduct( ctrlVector[1], -straightVector ) < iDotLimit ) ) ) ) )
    {
        //if( tangent.SquaredLength() )
        {
            double splitsAt = ( iToT + iFromT ) * 0.5f;

            memcpy( childBezier[0], iBezier, sizeof( childBezier[0] ) );
            memcpy( childBezier[1], iBezier, sizeof( childBezier[1] ) );

            // First sub-bezier from the divided parent bezier
            // Note: we always split at 0.5f. The splitsAt variable just helps setting the fromT and toT variables of the polygon cache.
            ::ULIS::CubicBezierSplitAtParameter       <FVector2D>( &childBezier[0][0]
                                                                 , &childBezier[0][1]
                                                                 , &childBezier[0][2]
                                                                 , &childBezier[0][3]
                                                                 , 0.5f );
            BuildOffsetCurvesRecursive( childBezier[0]
                                      , iFromT
                                      , splitsAt
                                      , iDotLimit
                                      , iMinRecurse
                                      , iMaxRecurse
                                      , iCurrentRecurse + 1
                                      , oBezierFragmentArray );

            // Second sub-bezier from the divided parent bezier
            // Note: we always split at 0.5f. The splitsAt variable just helps setting the fromT and toT variables of the polygon cache.
            ::ULIS::CubicBezierInverseSplitAtParameter<FVector2D>( &childBezier[1][0]
                                                                 , &childBezier[1][1]
                                                                 , &childBezier[1][2]
                                                                 , &childBezier[1][3]
                                                                 , 0.5f );
            BuildOffsetCurvesRecursive( childBezier[1]
                                      , splitsAt
                                      , iToT
                                      , iDotLimit
                                      , iMinRecurse
                                      , iMaxRecurse
                                      , iCurrentRecurse + 1
                                      , oBezierFragmentArray );
        }
    }
    else
    {
        FOdysseyVectorBezierFragment& fragment = oBezierFragmentArray.emplace_back( iBezier, iFromT, iToT );

        fragment.straightVector = FVector2D( iBezier[3] - iBezier[0] );
        fragment.straightLength = fragment.straightVector.Length();
    }
}

FOdysseyVectorOffsetCurveCubic*
FOdysseyVectorSegmentCubic::GetOffsetCurve( uint32 iID )
{
    return &mOffsetCurve[iID];
}

void
FOdysseyVectorSegmentCubic::PrepareOffsetBeziers( double iSegmentStartRadius
                                                , double iSegmentEndRadius
                                                , FOdysseyVectorBezierFragment& iGuideFragment
                                                , FOdysseyVectorBezierFragment& oFragment0
                                                , FOdysseyVectorBezierFragment& oFragment1 )
{
    FVector2D tangent[2] = { ::ULIS::CubicBezierTangentAtParameter<FVector2D>( iGuideFragment.bezier[0]
                                                                             , iGuideFragment.bezier[1]
                                                                             , iGuideFragment.bezier[2]
                                                                             , iGuideFragment.bezier[3]
                                                                             , 0.0f )
                           , ::ULIS::CubicBezierTangentAtParameter<FVector2D>( iGuideFragment.bezier[0]
                                                                             , iGuideFragment.bezier[1]
                                                                             , iGuideFragment.bezier[2]
                                                                             , iGuideFragment.bezier[3]
                                                                             , 1.0f ) };
    FVector2D tanvec[2] = { iGuideFragment.bezier[1] - iGuideFragment.bezier[0]
                          , iGuideFragment.bezier[2] - iGuideFragment.bezier[3] };
    //double ratio[2];
    FVector2D widthPointStart[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
    FVector2D widthPointEnd[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
    double fragmentStartRadius = ( iSegmentStartRadius * ( 1.0f - iGuideFragment.fromT ) )
                               + ( iSegmentEndRadius   * iGuideFragment.fromT );
    double fragmentEndRadius   = ( iSegmentStartRadius * ( 1.0f - iGuideFragment.toT ) )
                               + ( iSegmentEndRadius   * iGuideFragment.toT );
    //--
/*
    widthPointStart[0] = iFragment.bezier[0];
    widthPointStart[1] = iFragment.bezier[0];
    widthPointEnd[0]   = iFragment.bezier[3];
    widthPointEnd[1]   = iFragment.bezier[3];
*/
    if( tangent[0].SquaredLength() == 0.0f )
    {
        tangent[0] = iGuideFragment.bezier[2] - iGuideFragment.bezier[0];
    }

    if( tangent[0].SquaredLength() )
    {
        tangent[0].Normalize();
    }

    if( tangent[1].SquaredLength() == 0.0f )
    {
        tangent[1] = iGuideFragment.bezier[3] - iGuideFragment.bezier[1];
    }

    if( tangent[1].SquaredLength() )
    {
        tangent[1].Normalize();
    }

    FVector2D perpendicular[2] = { FVector2D( -tangent[0].Y, tangent[0].X )
                                 , FVector2D( -tangent[1].Y, tangent[1].X ) };


    widthPointStart[0] = iGuideFragment.bezier[0] + ( perpendicular[0] * fragmentStartRadius );
    widthPointStart[1] = iGuideFragment.bezier[0] - ( perpendicular[0] * fragmentStartRadius );

    widthPointEnd[0]   = iGuideFragment.bezier[3] + ( perpendicular[1] * fragmentEndRadius );
    widthPointEnd[1]   = iGuideFragment.bezier[3] - ( perpendicular[1] * fragmentEndRadius );

/* RIBBON
    widthPointStart[0] = iGuideFragment.bezier[0] + fragmentStartRadius;
    widthPointStart[1] = iGuideFragment.bezier[0] - fragmentStartRadius;

    widthPointEnd[0]   = iGuideFragment.bezier[3] + fragmentEndRadius;
    widthPointEnd[1]   = iGuideFragment.bezier[3] - fragmentEndRadius;
*/
    oFragment0.bezier[0] = widthPointStart[0];
    oFragment0.bezier[3] = widthPointEnd[0];
    oFragment0.straightVector = FVector2D( oFragment0.bezier[3] - oFragment0.bezier[0] );
    oFragment0.straightLength = oFragment0.straightVector.Length();
    oFragment0.fromT = iGuideFragment.fromT;
    oFragment0.toT = iGuideFragment.toT;

    oFragment0.bezier[1] = oFragment0.bezier[0] + ( tangent[0] * oFragment0.straightLength * 0.35f );
    oFragment0.bezier[2] = oFragment0.bezier[3] - ( tangent[1] * oFragment0.straightLength * 0.35f );

    if ( oFragment0.straightLength )
    {
        oFragment0.straightVector.Normalize();
    }

    oFragment1.bezier[0] = widthPointStart[1];
    oFragment1.bezier[3] = widthPointEnd[1];
    oFragment1.straightVector = FVector2D( oFragment1.bezier[3] - oFragment1.bezier[0] );
    oFragment1.straightLength = oFragment1.straightVector.Length();
    oFragment1.fromT = iGuideFragment.fromT;
    oFragment1.toT = iGuideFragment.toT;

    oFragment1.bezier[1] = oFragment1.bezier[0] + ( tangent[0] * oFragment1.straightLength * 0.35f );
    oFragment1.bezier[2] = oFragment1.bezier[3] - ( tangent[1] * oFragment1.straightLength * 0.35f );

    if ( oFragment1.straightLength )
    {
        oFragment1.straightVector.Normalize();
    }
}

void
FOdysseyVectorSegmentCubic::SmoothOffsetCurves( std::vector<FOdysseyVectorBezierFragment>& iGuideBezierFragmentArray )
{
    std::vector<FOdysseyVectorBezierFragment>& offsetCurve0BezierFragmentArray = mOffsetCurve[0].GetBezierFragmentArray();
    std::vector<FOdysseyVectorBezierFragment>& offsetCurve1BezierFragmentArray = mOffsetCurve[1].GetBezierFragmentArray();
    FOdysseyVectorSegment* prevSegment = GetVertex(0)->GetOtherSegment( this );
    FOdysseyVectorSegment* nextSegment = GetVertex(1)->GetOtherSegment( this );
    double prevSegmentLength = prevSegment ? prevSegment->GetLength() : 0.0f;
    double nextSegmentLength = nextSegment ? nextSegment->GetLength() : 0.0f;
    // Note, it does note matter that firstOffsetPoint[2] is uninitialized, it will be afterwards
    //FVector2D* prevOffsetPoint[2] = { &firstOffsetPoint[0], &firstOffsetPoint[1] };
    //FVector2D* nextOffsetPoint[2] = { nullptr             , nullptr             };
    double segmentStartRadius = GetVertex(0)->GetRadius();
    double segmentEndRadius = GetVertex(1)->GetRadius();
    int guideBezierFragmentCount = iGuideBezierFragmentArray.size();

    mOffsetCurve[0].Resize( guideBezierFragmentCount );
    mOffsetCurve[1].Resize( guideBezierFragmentCount );

    // technically, we could as well iterate using offsetCurve0BezierFragmentArray or offsetCurve1BezierFragmentArray
    // because they have the same number of fragments, but for consistency we iterate using iGuideBezierFragmentArray
    for( int i = 0; i < guideBezierFragmentCount; i++ )
    {
        FOdysseyVectorBezierFragment* guideFragment = &iGuideBezierFragmentArray[i];
        int p = i - 1;

        PrepareOffsetBeziers( segmentStartRadius
                            , segmentEndRadius
                            , *guideFragment
                            , offsetCurve0BezierFragmentArray[i]
                            , offsetCurve1BezierFragmentArray[i] );

        if( p >= 0 )
        {
            FOdysseyVectorBezierFragment* prevFragment[2] = { &offsetCurve0BezierFragmentArray[p]
                                                            , &offsetCurve1BezierFragmentArray[p] };
            FOdysseyVectorBezierFragment* currFragment[2] = { &offsetCurve0BezierFragmentArray[i]
                                                            , &offsetCurve1BezierFragmentArray[i] };
            FVector2D* prevVector[2] = { &offsetCurve0BezierFragmentArray[p].straightVector
                                       , &offsetCurve1BezierFragmentArray[p].straightVector };
            FVector2D* currVector[2] = { &offsetCurve0BezierFragmentArray[i].straightVector
                                       , &offsetCurve1BezierFragmentArray[i].straightVector };
            FVector2D tangent[2] = { *prevVector[0] + *currVector[0]
                                   , *prevVector[1] + *currVector[1] };
            //FVector2D tangent[2] = { currFragment[0]->bezier[3] - prevFragment[0]->bezier[0]
            //                            , currFragment[1]->bezier[3] - prevFragment[1]->bezier[0] };

            //double dot[2] = { FVector2D::DotProduct( prevFragment[0]->straightVector, currFragment[0]->straightVector )
            //                , FVector2D::DotProduct( prevFragment[1]->straightVector, currFragment[1]->straightVector ) };
            //double dotFactor[2] = { acos( dot[0] ) / M_PI * 0.55191502449f
            //                      , acos( dot[1] ) / M_PI * 0.55191502449f };

            if( tangent[0].SquaredLength() ) tangent[0].Normalize();
            if( tangent[1].SquaredLength() ) tangent[1].Normalize();

            //if( ( FVector2D::DotProduct( guideFragment->straightVector, *prevVector[0] ) > 0.0f )
            // && ( FVector2D::DotProduct( guideFragment->straightVector, *currVector[0] ) > 0.0f ) )
            {
                currFragment[0]->bezier[1] = currFragment[0]->bezier[0] + ( tangent[0] * currFragment[0]->straightLength * 0.33f );
                prevFragment[0]->bezier[2] = prevFragment[0]->bezier[3] - ( tangent[0] * prevFragment[0]->straightLength * 0.33f );
            }

            //if( ( FVector2D::DotProduct( guideFragment->straightVector, *prevVector[1] ) > 0.0f )
            // && ( FVector2D::DotProduct( guideFragment->straightVector, *currVector[1] ) > 0.0f ) )
            {
                currFragment[1]->bezier[1] = currFragment[1]->bezier[0] + ( tangent[1] * currFragment[1]->straightLength * 0.33f );
                prevFragment[1]->bezier[2] = prevFragment[1]->bezier[3] - ( tangent[1] * prevFragment[1]->straightLength * 0.33f );
            }
        }
    }
}

void
FOdysseyVectorSegmentCubic::BuildOffsetCurves()
{
    std::vector<FOdysseyVectorBezierFragment> guideBezierFragmentArray;

    guideBezierFragmentArray.reserve( 20 );

    // TODO: Should be renamed. This does not build the offset curve. It only builds a guide curve to the offset curves.
    BuildOffsetCurvesRecursive( mBezier
                              , 0.0f
                              , 1.0f
                              , 0.97814760073f // 12deg //0.9945f // 6deg - //
                              , 3 // min recurse
                              , 4 // max recurse
                              , 0 // current recurse
                              , guideBezierFragmentArray );

    if( guideBezierFragmentArray.size() )
    {
        SmoothOffsetCurves( guideBezierFragmentArray );
    }
}

void
FOdysseyVectorSegmentCubic::Update( uint32 iUpdateFlags )
{
    FOdysseyVectorCell* cell = mOwner->GetCell();
    FBox2D previousBBox = mBBox;
    double xmin, ymin, xmax, ymax;

    FOdysseyVectorSegment::Update( iUpdateFlags );

    mBezier[0] = mPoint[0]->GetCoords();
    mBezier[1] = mCtrlPoint[0].GetCoords();
    mBezier[2] = mCtrlPoint[1].GetCoords();
    mBezier[3] = mPoint[1]->GetCoords();

    xmin = ULIS::FMath::Min4<double>( mBezier[0].X
                                    , mBezier[1].X
                                    , mBezier[2].X
                                    , mBezier[3].X );

    ymin = ULIS::FMath::Min4<double>( mBezier[0].Y
                                    , mBezier[1].Y
                                    , mBezier[2].Y
                                    , mBezier[3].Y );

    xmax = ULIS::FMath::Max4<double>( mBezier[0].X
                                    , mBezier[1].X
                                    , mBezier[2].X
                                    , mBezier[3].X );

    ymax = ULIS::FMath::Max4<double>( mBezier[0].Y
                                    , mBezier[1].Y
                                    , mBezier[2].Y
                                    , mBezier[3].Y );

    if( mNeedsWidth )
    {
        BuildVariable( iUpdateFlags & FOdysseyVectorObject::UPDATE_NEEDPOLYLINE ? 5 : MINRECURSE
                     , MAXRECURSE
                     , xmin
                     , ymin
                     , xmax
                     , ymax );
    }

    mBBox = FBox2D( FVector2D( xmin, ymin ), FVector2D( xmax, ymax ) );

    if( ( iUpdateFlags & FOdysseyVectorObject::UPDATE_NOINVALIDATERECT ) == 0 )
    {
        // auto invalidation of the region that needs to be redrawn
        if( cell )
        {
            cell->InvalidateRect( FOdysseyVector::MapRect( mOwner->GetWorldMatrix(), ( previousBBox + mBBox ) ) );
        }
    }
}

static bool IntersectSegment( const FVector2D& iLine0p0
                            , const FVector2D& iLine0p1
                            , const FVector2D& iLine1p0
                            , const FVector2D& iLine1p1
                            , FVector2D& oIntersection )
{
    FVector2D L0Vec   = { iLine0p1.X - iLine0p0.X, iLine0p1.Y - iLine0p0.Y };
    FVector2D L1Vec   = { iLine1p0.X - iLine1p1.X, iLine1p0.Y - iLine1p1.Y }; // reverted order is normal
    FVector2D L0L1Vec = { iLine1p0.X - iLine0p0.X, iLine1p0.Y - iLine0p0.Y };

    double det = L0Vec.X * L1Vec.Y - L0Vec.Y * L1Vec.X;

    if( fabs(det) == 0.0f ) return false;

    double t = ( L0L1Vec.X * L1Vec.Y   - L0L1Vec.Y * L1Vec.X ) / det;

    oIntersection = iLine0p0 + ( t * L0Vec );

    return true;
}

void
FOdysseyVectorSegmentCubic::BuildVariable( uint32 iMinRecurse
                                         , uint32 iMaxRecurse
                                         , double& oXmin
                                         , double& oYmin
                                         , double& oXmax
                                         , double& oYmax )
{
    std::vector<FOdysseyVectorPoint> subPointBuffer;
    std::vector<FSegmentSubLine> subLineBuffer;
    //static std::mutex mutex;

    subLineBuffer.reserve( MAXSUBLINE );
     // Note: segment end points don't belong to the buffer
    subPointBuffer.reserve( MAXSUBLINE - 1 );

    //mLength = FOdysseyVector::GetBezierApproximateLength( mBezier, 8 );

    mLength = 0.0f; // note: BuildVariableAdaptive will update the length

    ResetPolygonCache();

    // init min / max values. Needed because in case the segment has length 0, otherwise the values will be undefined
    oXmin = oXmax = mPoint[0]->GetX();
    oYmin = oYmax = mPoint[0]->GetY();

    //if( mLength )
    {
        double segmentStartRadius = static_cast<FOdysseyVectorVertex*>(mPoint[0])->GetRadius();
        double segmentEndRadius = static_cast<FOdysseyVectorVertex*>(mPoint[1])->GetRadius();
        double startU = 0.0f;

        BuildOffsetCurves();
        // offset curves must be built before the polygon cache is built, as the builidng process
        // uses the offset curves to build the polygons.

        BuildVariableAdaptive ( mPoint[0]
                              , mPoint[1]
                              , 0.0f
                              , 1.0f
                              , segmentStartRadius
                              , segmentEndRadius
                              , mBezier
                              , 0
                              , iMinRecurse
                              , iMaxRecurse
                              , subPointBuffer
                              , subLineBuffer );


        if( subPointBuffer.size() )
        {
            mFractionPointBuffer = subPointBuffer;
        }

        mFractionCache.reserve( subLineBuffer.size() );

        for( FSegmentSubLine& subLine : subLineBuffer )
        {
            FOdysseyVectorPoint* point0 = subLine.point[0];
            FOdysseyVectorPoint* point1 = subLine.point[1];
            double x0 = point0->GetX();
            double y0 = point0->GetY();
            double x1 = point1->GetX();
            double y1 = point1->GetY();

            // ------ bounding -------//
            if( x0 < oXmin ) oXmin = x0;
            if( y0 < oYmin ) oYmin = y0;
            if( x0 > oXmax ) oXmax = x0;
            if( y0 > oYmax ) oYmax = y0;

            if( x1 < oXmin ) oXmin = x1;
            if( y1 < oYmin ) oYmin = y1;
            if( x1 > oXmax ) oXmax = x1;
            if( y1 > oYmax ) oYmax = y1;
            // ---------------------- //

            if( subLine.point[0]->GetClass() == FOdysseyVectorPoint::StaticClass() )
            {
                // pointer arithmetic gives us the index directly
                uint32 index = ( subLine.point[0] - &subPointBuffer[0] );

                point0 = &mFractionPointBuffer[index];
            }

            if( subLine.point[1]->GetClass() == FOdysseyVectorPoint::StaticClass() )
            {
                // pointer arithmetic gives us the index directly
                uint32 index = ( subLine.point[1] - &subPointBuffer[0] );

                point1 = &mFractionPointBuffer[index];
            }

            FOdysseyVectorFraction& fraction = mFractionCache.emplace_back( point0
                                                                          , subLine.t[0]
                                                                          , point1
                                                                          , subLine.t[1]
                                                                          , subLine.length );

            startU = ThickenFraction( &fraction, startU, oXmin, oYmin, oXmax, oYmax );
        }
    }
}

FVector2D
FOdysseyVectorSegmentCubic::GetOffsetPoint( uint32 iSide, double iT )
{
    return mOffsetCurve[iSide].GetPointAt( iT );
}

uint32
FOdysseyVectorSegmentCubic::CompareBezier( FOdysseyVectorSegmentCubic* iOtherCubicSegment )
{
    FVector2D* otherBezier = iOtherCubicSegment->GetBezier();

    if( ( otherBezier[0] == mBezier[0] )
      &&( otherBezier[1] == mBezier[1] )
      &&( otherBezier[2] == mBezier[2] )
      &&( otherBezier[3] == mBezier[3] ) )
    {
        return 0;
    }

    return 1;
}
