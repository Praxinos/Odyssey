// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorSegment.h"
#include "OdysseyVectorPath.h"
#include "OdysseyVectorIntersection.h"
#include "OdysseyVector.h"
#include "OdysseyVectorEngine.h"

FOdysseyVectorSegment::~FOdysseyVectorSegment()
{
}

FOdysseyVectorSegment::FOdysseyVectorSegment( FOdysseyVectorObject* iOwner
                                            , FOdysseyVectorVertex* iVertex0
                                            , FOdysseyVectorVertex* iVertex1
                                            , bool iNeedsWidth )
    : FOdysseyVectorLink( iVertex0, iVertex1 )
    , mOwner( iOwner )
    , mIsInvalidated( false )
    //, mIsPaintingReady( false )
    , mPaintingCode( 0 )
    , mLength( 0.0f )
    , mIntersectionSlotCount( 0 )
    , mTextureStartU ( 0.0f )
    , mTextureEndU ( 0.0f )
    , bNeedsWidth ( iNeedsWidth )
    , bAutoFractioned ( true )
    , mSectionBuffer ( nullptr ) // used for erasing sections
    , mSectionCount ( 0 ) // used for erasing sections
{
}

uint32
FOdysseyVectorSegment::GetFractionCount()
{
    return mFractionCache.Num();
}

TArray<FOdysseyVectorFraction>&
 FOdysseyVectorSegment::GetFractionCache()
{
    return mFractionCache;
}

FVector2D
FOdysseyVectorSegment::GetFractionCacheStartPointInParent()
{
    if( mFractionCache.Num() )
    {
        uint32 index = 0;

        return FVector2D( mFractionCache[index].pointCoordsInParent[0].X
                        , mFractionCache[index].pointCoordsInParent[0].Y );
    }

    return FVector2D( 0.0f, 0.0f );
}

FVector2D
FOdysseyVectorSegment::GetFractionCacheEndPointInParent()
{
    if( mFractionCache.Num() )
    {
        uint32 index = mFractionCache.Num() - 1;

        return FVector2D( mFractionCache[index].pointCoordsInParent[1].X
                        , mFractionCache[index].pointCoordsInParent[1].Y );
    }

    return FVector2D( 0.0f, 0.0f );
}

FOdysseyVectorIntersection*
FOdysseyVectorSegment::GetClosestIntersection( FOdysseyVectorVertex* iVertex )
{
    if( mIntersectionList.Num() )
    {
        return ( mPoint[0] == iVertex ) ? mIntersectionList[0]
                                        : mIntersectionList.Last();
    }

    return nullptr;
}

void
FOdysseyVectorSegment::DrawFractionCache( BLContext* iBLContext
                                        , FOdysseyVectorEngine* iVectorEngine )
{
    const BLMatrix2D worldMatrix = iBLContext->user_transform();
    TArray<BLPoint>& pointPool = iVectorEngine->GetBLPointPool( ( mFractionCache.Num() * 2 ) + 2 );
    uint32 j = 0;

    iBLContext->set_stroke_width( 1.0f );
    // for filled overlaps
    iBLContext->set_fill_rule( BL_FILL_RULE_NON_ZERO );

    for ( int32 i = 0; i < mFractionCache.Num(); i++, j++ )
    {
        FOdysseyVectorFraction& fraction = mFractionCache[i];

        pointPool[j].x = fraction.polygon.point[1].X;
        pointPool[j].y = fraction.polygon.point[1].Y;
    }

    pointPool[j].x = mFractionCache.Last().polygon.point[2].X;
    pointPool[j].y = mFractionCache.Last().polygon.point[2].Y;

    j++;

    // reverse order
    for ( int32 i = mFractionCache.Num() - 1; i >= 0; i--, j++ )
    {
        FOdysseyVectorFraction& fraction = mFractionCache[i];

        pointPool[j].x = fraction.polygon.point[4].X;
        pointPool[j].y = fraction.polygon.point[4].Y;
    }

    pointPool.Last().x = mFractionCache[0].polygon.point[5].X;
    pointPool.Last().y = mFractionCache[0].polygon.point[5].Y;

    iBLContext->fill_polygon( pointPool.GetData(), pointPool.Num() );

#ifdef UNUSED
    for ( int i = 0; i < mFractionCache.Num(); i++ )
    {
        BLPoint pt[6] = { { mFractionCache[i].polygon.point[0].X, mFractionCache[i].polygon.point[0].Y }
                        , { mFractionCache[i].polygon.point[1].X, mFractionCache[i].polygon.point[1].Y }
                        , { mFractionCache[i].polygon.point[2].X, mFractionCache[i].polygon.point[2].Y }
                        , { mFractionCache[i].polygon.point[3].X, mFractionCache[i].polygon.point[3].Y }
                        , { mFractionCache[i].polygon.point[4].X, mFractionCache[i].polygon.point[4].Y }
                        , { mFractionCache[i].polygon.point[5].X, mFractionCache[i].polygon.point[5].Y } };

        // the stroke thing is very slow and slows the all thing, we have to find something better
        //iBLContext.strokePolygon( mFractionCache[i].vertex, 4 );
/*
        BLPoint pt[4] = { { mFractionCache[i].polygon.point[0].X, mFractionCache[i].polygon.point[0].Y }
                        , { mFractionCache[i].polygon.point[1].X, mFractionCache[i].polygon.point[1].Y }
                        , { mFractionCache[i].polygon.point[2].X, mFractionCache[i].polygon.point[2].Y }
                        , { mFractionCache[i].polygon.point[3].X, mFractionCache[i].polygon.point[3].Y } };
*/
        iBLContext->strokePolygon( pt, 6 );
    }
#endif
#ifdef UNUSED
    // we draw lines between the polygons to correct the artefacts, otherwise there is a thin line between the polygons
    // line stroking is done in world coordinates because we need a 1-3 pixel width

    iBLContext->save();
    iBLContext->reset_transform();
    iBLContext->set_stroke_width( 3.0f ); // 1 pixel is not enough due to antialiasing. Lets go with 3

    for ( int i = 1; i < mFractionCache.Num(); i++ )
    {
        BLPath thinLine;

        thinLine.move_to( worldMatrix.map_point( mFractionCache[i].polygon.point[5].X, mFractionCache[i].polygon.point[5].Y ) );
        thinLine.line_to( worldMatrix.map_point( mFractionCache[i].polygon.point[0].X, mFractionCache[i].polygon.point[0].Y ) );
        thinLine.line_to( worldMatrix.map_point( mFractionCache[i].polygon.point[1].X, mFractionCache[i].polygon.point[1].Y ) );

        iBLContext->stroke_path( thinLine );
    }
    iBLContext->restore();
#endif
}

void
FOdysseyVectorSegment::SetTextureU( double iTextureStartU, double iTextureEndU )
{
    mTextureStartU = iTextureStartU;
    mTextureEndU = iTextureEndU;
}

double
FOdysseyVectorSegment::GetTextureStartU()
{
    return mTextureStartU;
}

double
FOdysseyVectorSegment::GetTextureEndU()
{
    return mTextureEndU;
}

FOdysseyVectorHandleSegment*
FOdysseyVectorSegment::GetHandle( int iCtrlPointNum )
{
    return nullptr;
}

FOdysseyVectorHandleSegment*
FOdysseyVectorSegment::GetHandle( FOdysseyVectorVertex* iVertex )
{
    return nullptr;
}

FOdysseyVectorVertex*
FOdysseyVectorSegment::GetOtherVertex( FOdysseyVectorVertex* iVertex )
{
    return ( iVertex == GetVertex(0) ) ? GetVertex(1) : GetVertex(0);
}

void
FOdysseyVectorSegment::SetID( uint32 iID )
{
    mID = iID;
}

uint32
FOdysseyVectorSegment::GetID()
{
    return mID;
}

void
FOdysseyVectorSegment::SetPaintingCode( uint32 iPaintingCode )
{
    mPaintingCode = iPaintingCode;
}

uint32
FOdysseyVectorSegment::GetPaintingCode()
{
    return mPaintingCode;
}

FVector2D
FOdysseyVectorSegment::GetPointAt( double t )
{
    FVector2D unimplemented = FVector2D::ZeroVector;

    return unimplemented;
}

FVector2D
FOdysseyVectorSegment::GetTangentAt( double t, bool iNormalize )
{
    FVector2D unimplemented = FVector2D::ZeroVector;

    return unimplemented;
}

FVector2D
FOdysseyVectorSegment::GetVectorAtStart( bool iNormalize )
{
    FVector2D vec = GetVertex(1)->GetPosition() - GetVertex(0)->GetPosition();

    if( iNormalize && vec.SquaredLength() )
    {
        vec.Normalize();
    }

    return vec;
}

void
FOdysseyVectorSegment::Link()
{
    GetVertex(0)->AddSegment(this);
    GetVertex(1)->AddSegment(this);
}

void
FOdysseyVectorSegment::Unlink()
{
    GetVertex(0)->RemoveSegment(this);
    GetVertex(1)->RemoveSegment(this);
}

FVector2D
FOdysseyVectorSegment::GetVectorAtEnd( bool iNormalize )
{
    return - GetVectorAtStart( iNormalize );
}

double
FOdysseyVectorSegment::ProjectConstrained( const FVector2D& iPoint
                                         , FVector2D& oProjectedPoint )
{
    FOdysseyVectorFraction* closestFraction = nullptr;
    FVector2D projectedPoint = FVector2D::ZeroVector;
    double minDistance = DBL_MAX;
    double projectedPointT = -DBL_MAX;

    // first step : find closest fraction
    for( FOdysseyVectorFraction& fraction : mFractionCache )
    {
        double distance;
        double t = FOdysseyVector::DistanceToSegmentConstrained( iPoint
                                                               , fraction.point[0]->GetPosition()
                                                               , fraction.point[1]->GetPosition()
                                                               , distance );

        if( distance < minDistance )
        {
            FVector2D fractionVector = ( fraction.point[1]->GetPosition()
                                       - fraction.point[0]->GetPosition() );

            minDistance = distance;

            oProjectedPoint = fraction.point[0]->GetPosition() + ( fractionVector * t );

            projectedPointT = fraction.fromT + ( ( fraction.toT - fraction.fromT ) * t );
        }
    }

    return projectedPointT;
}

void
FOdysseyVectorSegment::Split( const FVector2D& iPoint
                            , double iPoinT
                            , TArray<FOdysseyVectorVertex*>& oNewVertexArray
                            , TArray<FOdysseyVectorSegment*>& oNewSegmentArray )
{
    /** unimplemented */
}

FOdysseyVectorVertex*
FOdysseyVectorSegment::GetVertex( uint32 iVertexID )
{
    return static_cast<FOdysseyVectorVertex*>(GetPoint( iVertexID ));
}

void
FOdysseyVectorSegment::SetOwner( FOdysseyVectorObject* iOwner )
{
    mOwner = iOwner;
}

FOdysseyVectorPath*
FOdysseyVectorSegment::GetOwnerAsPath()
{
    return static_cast<FOdysseyVectorPath*>(mOwner);
}

FOdysseyVectorObject*
FOdysseyVectorSegment::GetOwner()
{
    return mOwner;
}

void
FOdysseyVectorSegment::CreateSections( FOdysseyVectorObject* iSectionOwner
                                     , TArray<FOdysseyVectorSection>& iSectionBuffer
                                     , bool iStitchShortSections
                                     , TArray<FOdysseyVectorSection*>* iShortSectionArray )
{
    TArray<FOdysseyVectorIntersection*>& intersectionList = mIntersectionList;
    FOdysseyVectorVertex* segmentVertex0 = GetVertex(0);
    FOdysseyVectorVertex* segmentVertex1 = GetVertex(1);
    FOdysseyVectorVertex* sectionVertex0 = segmentVertex0;
    double sectionVertex0T = 0.0f;
    FOdysseyVectorSection* sectionBufferStart = iSectionBuffer.GetData() + iSectionBuffer.Num();

    if( intersectionList.Num() )
    {
        for( FOdysseyVectorIntersection* intersection : intersectionList )
        {
            FOdysseyVectorVertex* sectionVertex1 = intersection->GetVertex();
            double sectionVertex1T = intersection->GetSegmentT();
            // constructor also links sections to the vertex

            iSectionBuffer.Emplace( iSectionOwner
                                  , this
                                  , sectionVertex0
                                  , sectionVertex1
                                  , sectionVertex0T
                                  , sectionVertex1T
                                  , iStitchShortSections
                                  , iShortSectionArray );

            sectionVertex0 = sectionVertex1;
            sectionVertex0T = sectionVertex1T;
        }
    }

    iSectionBuffer.Emplace( iSectionOwner
                          , this
                          , sectionVertex0
                          , segmentVertex1 // segment's second end point
                          , sectionVertex0T
                          , 1.0f
                          , iStitchShortSections
                          , iShortSectionArray );
}

void
FOdysseyVectorSegment::AddIntersection ( FOdysseyVectorIntersection* iIntersection )
{
    // keep the list sorted by T: insert before the first intersection further along the segment
    int32 index = mIntersectionList.IndexOfByPredicate( [ iIntersection ]( FOdysseyVectorIntersection* intersection )
                                                        {
                                                            return ( intersection->GetSegmentT() > iIntersection->GetSegmentT() );
                                                        } );

    if( index == INDEX_NONE )
    {
        index = mIntersectionList.Num();
    }

    mIntersectionList.Insert( iIntersection, index );
}

void
FOdysseyVectorSegment::RemoveIntersection ( FOdysseyVectorIntersection* iIntersection )
{
    mIntersectionList.Remove( iIntersection );
}

void
FOdysseyVectorSegment::AddIntersectionSlot()
{
    mIntersectionSlotCount++;
}

uint32
FOdysseyVectorSegment::GetIntersectionSlotCount()
{
    return mIntersectionSlotCount;
}

void
FOdysseyVectorSegment::ResetSectionBuffer()
{
    mSectionBuffer = nullptr;
    mSectionCount = 0;
}

uint32
FOdysseyVectorSegment::GetSectionCount()
{
    return mSectionCount;
}

FOdysseyVectorSection*
FOdysseyVectorSegment::GetSectionBuffer()
{
    return mSectionBuffer;
}


// MUST be called only on segments belonging to this path (because of the section)
void
FOdysseyVectorSegment::ClearIntersections( FOdysseyVectorSection* iSectionBuffer, uint32 iSectionCount )
{
    mIntersectionList.Empty();

    mIntersectionSlotCount = 0;

    mSectionBuffer = iSectionBuffer;
    mSectionCount = iSectionCount;
}

bool
FOdysseyVectorSegment::IsInvalidated()
{
    return mIsInvalidated;
}

void
FOdysseyVectorSegment::Invalidate()
{
    if( mOwner )
    {
        if( mOwner->HasBaseClass( FOdysseyVectorPath::StaticClass() ) )
        {
            FOdysseyVectorPath* path = GetOwnerAsPath();

            path->InvalidateSegment( this );
        }

        mIsInvalidated = true;

        //mIsPaintingReady = false;
    }
}

void
FOdysseyVectorSegment::Update( EOdysseyVectorUpdateFlags InUpdateFlags )
{
    mIsInvalidated = false;

    // a live segment gets its length from SetFractions
    if( bAutoFractioned )
    {
        mLength = FVector2D( mPoint[1]->GetPosition() - mPoint[0]->GetPosition() ).Length();
    }
}

void
FOdysseyVectorSegment::SetAutoFractioned( bool bInAutoFractioned )
{
    bAutoFractioned = bInAutoFractioned;

    Invalidate();
}

bool
FOdysseyVectorSegment::IsAutoFractioned()
{
    return bAutoFractioned;
}

void
FOdysseyVectorSegment::SetFractions( const TArray<FVector2D>& InFractionPoints
                                   , const TArray<double>& Radii )
{
    mFractionPointBuffer.Empty();
    mFractionCache.Empty();
    mLength = 0.0f;

    if( InFractionPoints.Num() >= 2 )
    {
        int32 LastIndex = InFractionPoints.Num() - 1;
        double StartU = 0.0f;
        TArray<FVector2D> Normals;

        // the end points are the vertices and don't belong to the buffer.
        // The buffer is filled before the fractions point into it: it is not reallocated afterwards
        mFractionPointBuffer.Reserve( LastIndex - 1 );

        for( int32 i = 1; i < LastIndex; i++ )
        {
            mFractionPointBuffer.Emplace( InFractionPoints[i].X, InFractionPoints[i].Y );
        }

        GetVertex(0)->SetPosition( InFractionPoints[0].X, InFractionPoints[0].Y );
        GetVertex(1)->SetPosition( InFractionPoints[LastIndex].X, InFractionPoints[LastIndex].Y );

        mFractionCache.Reserve( LastIndex );

        for( int32 i = 0; i < LastIndex; i++ )
        {
            FOdysseyVectorPoint* Point0 = ( i == 0 ) ? mPoint[0] : &mFractionPointBuffer[i - 1];
            FOdysseyVectorPoint* Point1 = ( i == LastIndex - 1 ) ? mPoint[1] : &mFractionPointBuffer[i];
            double Length = ( Point1->GetPosition() - Point0->GetPosition() ).Length();

            mFractionCache.Emplace( Point0, double( i ) / LastIndex, Point1, double( i + 1 ) / LastIndex, Length );

            mLength += Length;
        }

        // the perpendicular at each point is taken on the tracing direction through it
        // (previous point to next point), so that consecutive polygons share their edge
        Normals.Reserve( LastIndex + 1 );

        for( int32 i = 0; i <= LastIndex; i++ )
        {
            FVector2D Direction = ( InFractionPoints[FMath::Min( i + 1, LastIndex )] - InFractionPoints[FMath::Max( i - 1, 0 )] ).GetSafeNormal();

            Normals.Emplace( -Direction.Y, Direction.X );
        }

        // same hexagon and U/V layout as ThickenFraction: 0 and 3 on the trace, 1-2 on side 0, 4-5 on side 1
        for( int32 i = 0; i < LastIndex; i++ )
        {
            FOdysseyVectorFraction& Fraction = mFractionCache[i];
            double EndU = mLength ? ( StartU + ( Fraction.length / mLength ) ) : StartU;
            FVector2D Offset0 = Normals[i] * Radii[i];
            FVector2D Offset1 = Normals[i + 1] * Radii[i + 1];
            FVector2D Polygon[6] = { InFractionPoints[i]
                                   , InFractionPoints[i] + Offset0
                                   , InFractionPoints[i + 1] + Offset1
                                   , InFractionPoints[i + 1]
                                   , InFractionPoints[i + 1] - Offset1
                                   , InFractionPoints[i] - Offset0 };
            double U[6] = { StartU, StartU, EndU, EndU, EndU, StartU };
            double V[6] = { 0.5f, 0.0f, 0.0f, 0.5f, 1.0f, 1.0f };

            for( uint32 k = 0; k < 6; k++ )
            {
                Fraction.polygon.point[k].X = Polygon[k].X;
                Fraction.polygon.point[k].Y = Polygon[k].Y;
                Fraction.polygon.U[k] = U[k];
                Fraction.polygon.V[k] = V[k];
            }

            StartU = EndU;
        }
    }

    Invalidate();
}

TArray<FOdysseyVectorIntersection*>&
FOdysseyVectorSegment::GetIntersectionList()
{
    return mIntersectionList;
}

bool
FOdysseyVectorSegment::HasBaseClass( uint32 iBaseClassID )
{
    if( mStaticClass == iBaseClassID )
    {
        return true;
    }

    return false;
}

/*
void
FOdysseyVectorSegment::SetPaintingReady( bool iIsPaintingReady )
{
    mIsPaintingReady = iIsPaintingReady;
}

bool
FOdysseyVectorSegment::IsPaintingReady()
{
    return mIsPaintingReady;
}
*/

FVector2D
FOdysseyVectorSegment::GetOffsetPoint( uint32 iSide, double iT )
{
    return FVector2D( 0.0f, 0.0f );
}

FVector2D
FOdysseyVectorSegment::GetHandleVector( uint32 iHandleID, bool iNormalize )
{
    return FVector2D( 0.0f, 0.0f );
}

FVector2D
FOdysseyVectorSegment::GetHandleVector( FOdysseyVectorVertex* iVertex, bool iNormalize )
{
    return FVector2D( 0.0f, 0.0f );
}

FBox2D FOdysseyVectorSegment::GetBoundingBox( bool iWorld )
{
    if( iWorld == true )
    {
        BLMatrix2D& worldMatrix = GetOwner()->GetWorldMatrix();
        BLPoint p0 = worldMatrix.map_point( mBBox.Min.X          , mBBox.Min.Y           );
        BLPoint p1 = worldMatrix.map_point( mBBox.Max.X, mBBox.Min.Y           );
        BLPoint p2 = worldMatrix.map_point( mBBox.Max.X, mBBox.Max.Y );
        BLPoint p3 = worldMatrix.map_point( mBBox.Min.X          , mBBox.Max.Y );
        FBox2D bbox = FBox2D( FVector2D( ::ULIS::FMath::Min4( p0.x, p1.x, p2.x, p3.x )
                                       , ::ULIS::FMath::Min4( p0.y, p1.y, p2.y, p3.y ) )
                            , FVector2D( ::ULIS::FMath::Max4( p0.x, p1.x, p2.x, p3.x )
                                       , ::ULIS::FMath::Max4( p0.y, p1.y, p2.y, p3.y ) ) );

        return bbox;
    }

    return mBBox;
}

void
FOdysseyVectorSegment::Draw( BLContext* iBLContext, FOdysseyVectorEngine* iVectorEngine )
{

}

FVector2D
FOdysseyVectorSegment::GetVectorFromVertex( FOdysseyVectorVertex* iVertex, bool iNormalize )
{
    FVector2D vector = FVector2D( 0.0f, 0.0f );

    return vector;
}

double
FOdysseyVectorSegment::GetLength()
{
    //return FVector2D( mPoint[1]->GetPosition() - mPoint[0]->GetPosition() ).Length();
    return mLength;
}

void
FOdysseyVectorSegment::SetBBoxInParent( const FBox2D& iBBoxInParent )
{
    mBBoxInParent = iBBoxInParent;
}

FBox2D&
FOdysseyVectorSegment::GetBBoxInParent()
{
    return mBBoxInParent;
}

TArray<FOdysseyVectorPoint>&
FOdysseyVectorSegment::GetFractionPointBuffer()
{
    return mFractionPointBuffer;
}

void
FOdysseyVectorSegment::SetPressureProfile( const TArray<float>& iPressureProfile )
{
    mPressureProfile = iPressureProfile;

    // the profile changes the stroke's width: the fractions must be rebuilt
    Invalidate();
}

void
FOdysseyVectorSegment::ClearPressureProfile()
{
    mPressureProfile.Empty();

    // the stroke's width becomes linear between the vertices: the fractions must be rebuilt
    Invalidate();
}

const TArray<float>&
FOdysseyVectorSegment::GetPressureProfile()
{
    return mPressureProfile;
}

void
FOdysseyVectorSegment::ScalePressureProfile( double iRatio )
{
    for( float& Radius : mPressureProfile )
    {
        Radius *= iRatio;
    }

    Invalidate();
}

void
FOdysseyVectorSegment::ExtractPressureProfile( double iT0, double iT1, FOdysseyVectorSegment* oNewSegment )
{
    // inner radii covered by the cut ; 0 makes a linear segment
    int32 Count = FMath::RoundToInt( ( iT1 - iT0 ) * mPressureProfile.Num() );
    // Count inner radii make Count + 1 intervals
    double TStep = ( iT1 - iT0 ) / ( Count + 1 );
    TArray<float> NewPressureProfile;

    NewPressureProfile.SetNum( Count );

    for( int32 i = 0; i < Count; i++ )
    {
        NewPressureProfile[i] = (float) GetRadiusAt( iT0 + TStep * ( i + 1 ), true );
    }

    oNewSegment->SetPressureProfile( NewPressureProfile );
}

double
FOdysseyVectorSegment::GetRadiusAt( double iT, bool bReadPressureProfile )
{
    double Radius0 = GetVertex(0)->GetRadius();
    double Radius1 = GetVertex(1)->GetRadius();
    int32 Count = mPressureProfile.Num();

    // without a profile to read, the radius is linear between the vertices
    if( ( bReadPressureProfile == false ) || ( Count == 0 ) )
    {
        return Radius0 + ( Radius1 - Radius0 ) * iT;
    }
    else
    {
        // the sequence R0, profile, R1 has Count + 1 intervals
        double X = iT * ( Count + 1 );
        // T == 1 must read the last interval, not overflow
        int32 Index = FMath::Min( (int32) X, Count );
        double Frac = X - Index;
        // the ends of the sequence are the vertices' radii
        double RadiusFrom = ( Index == 0 ) ? Radius0 : mPressureProfile[Index - 1];
        double RadiusTo = ( Index == Count ) ? Radius1 : mPressureProfile[Index];

        return RadiusFrom + ( RadiusTo - RadiusFrom ) * Frac;
    }
}

/*
void
FOdysseyVectorSegment::BuildExplorationPairs( TArray<FExplorationPair>& iExplorationPairsArray )
{
    GetVertex(0)->BuildExplorationPairs( iExplorationPairsArray );
    GetVertex(1)->BuildExplorationPairs( iExplorationPairsArray );
}
*/
