// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorVertex.h"
#include "OdysseyVectorSegment.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorPath.h"
#include "OdysseyVectorHandleSegment.h"
#include "OdysseyVectorIntersection.h"
#include "OdysseyVectorSegmentCubic.h"
#include "OdysseyVector.h"

FOdysseyVectorVertex::~FOdysseyVectorVertex()
{
}

FOdysseyVectorVertex::FOdysseyVectorVertex( double iX, double iY, double iRadius )
    : FOdysseyVectorPoint( iX, iY )
    , mJoint( this )
    , mOwner ( nullptr )
    , mFlags( 0 )
    , mRadius ( iRadius )
    , mNearestSegment( nullptr )
    , mNearestVertex( nullptr )
{
    mJoint.ResetBBox();
}

bool
FOdysseyVectorVertex::HasSegment( FOdysseyVectorSegment* iSegment )
{
    for( FOdysseyVectorSegment* segment : mSegmentList )
    {
        if( segment == iSegment )
        {
            return true;
        }
    }

    return false;
}

void
FOdysseyVectorVertex::SetID( uint32 iID )
{
    mID = iID;
}

uint32
FOdysseyVectorVertex::GetID()
{
    return mID;
}

FVector2D
FOdysseyVectorVertex::GetWorldCoords()
{
    BLPoint worldPoint = mOwner->GetWorldMatrix().map_point( mCoords.X, mCoords.Y );

    return FVector2D( worldPoint.x, worldPoint.y );
}

// static
bool
FOdysseyVectorVertex::GetMinMaxFromList( TArray<FOdysseyVectorVertex*>& iVertexList
                                       , bool iWithHandles
                                       , bool iWorld
                                       , double& oXMin
                                       , double& oYMin
                                       , double& oXMax
                                       , double& oYMax )
{
    if( iVertexList.Num() )
    {
        FOdysseyVectorVertex* firstVertex = iVertexList[0];
        FVector2D firstVertexCoords = iWorld ? FOdysseyVector::MapPoint( firstVertex->GetOwner()->GetWorldMatrix()
                                                                       , firstVertex->GetPosition() )
                                             : firstVertex->GetPosition();

        oXMin = oXMax = firstVertexCoords.X;
        oYMin = oYMax = firstVertexCoords.Y;

        for( FOdysseyVectorVertex* vertex : iVertexList )
        {
            FVector2D vertexCoords = iWorld ? FOdysseyVector::MapPoint( vertex->GetOwner()->GetWorldMatrix()
                                                                      , vertex->GetPosition() )
                                            : vertex->GetPosition();

            if( vertexCoords.X < oXMin ) oXMin = vertexCoords.X;
            if( vertexCoords.Y < oYMin ) oYMin = vertexCoords.Y;
            if( vertexCoords.X > oXMax ) oXMax = vertexCoords.X;
            if( vertexCoords.Y > oYMax ) oYMax = vertexCoords.Y;

            if( iWithHandles == true )
            {
                for( FOdysseyVectorSegment* segment : vertex->GetSegmentList() )
                {
                    FOdysseyVectorHandleSegment* handle = segment->GetHandle( vertex );
                    FVector2D handleCoords = iWorld ? FOdysseyVector::MapPoint( segment->GetOwner()->GetWorldMatrix()
                                                                              , handle->GetPosition() )
                                                    : handle->GetPosition();


                    if( handleCoords.X < oXMin ) oXMin = handleCoords.X;
                    if( handleCoords.Y < oYMin ) oYMin = handleCoords.Y;
                    if( handleCoords.X > oXMax ) oXMax = handleCoords.X;
                    if( handleCoords.Y > oYMax ) oYMax = handleCoords.Y;
                }
            }
        }

        return true;
    }

    return false;
}

FOdysseyVectorObject*
FOdysseyVectorVertex::GetOwner()
{
    return mOwner;
}

FOdysseyVectorPath*
FOdysseyVectorVertex::GetOwnerAsPath()
{
    return static_cast<FOdysseyVectorPath*>(mOwner);
}

FSectionLinkInfo*
FOdysseyVectorVertex::GetSectionLinkInfo( FOdysseyVectorSegment* iSegment )
{
    for( FSectionLinkInfo& sectionLinkInfo : mSectionLinkInfoList )
    {
        if( sectionLinkInfo.section->GetSegment() == iSegment )
        {
            return &sectionLinkInfo;
        }
    }

    return nullptr;
}

FSectionLinkInfo*
FOdysseyVectorVertex::GetSectionLinkInfo( FOdysseyVectorSection* iSection
                                        , uint32 iSectionVertexIndex )
{
   for( FSectionLinkInfo& sectionLinkInfo : mSectionLinkInfoList )
    {
        if( ( sectionLinkInfo.section            == iSection            )
         && ( sectionLinkInfo.sectionVertexIndex == iSectionVertexIndex ) )
        {
            return &sectionLinkInfo;
        }
    }

    return nullptr;
}

static FSectionLinkInfo*
FindNextSectionLinkInfo( FSectionLinkInfo* iLastSectionLinkInfo
                       , TArray<FSectionLinkInfo>& iCandidateSectionList
                       , double iOrientation )
{
    FSectionLinkInfo* rightRet = nullptr;
    FSectionLinkInfo* wrongRet = nullptr;

    if( iCandidateSectionList.Num() )
    {
        FVector2D lastSectionVector = iLastSectionLinkInfo->GetVector();
        double minDot =  DBL_MAX;
        double maxDot = -DBL_MAX;
        TArray<FSectionLinkInfo*> rightSideSection;
        TArray<FSectionLinkInfo*> wrongSideSection;
        uint32 sectionCount = iCandidateSectionList.Num();

        rightSideSection.Reserve( sectionCount );
        wrongSideSection.Reserve( sectionCount );

        for( FSectionLinkInfo& candidateSectionInfo : iCandidateSectionList )
        {
            if( &candidateSectionInfo != iLastSectionLinkInfo )
            {
                if( candidateSectionInfo.GetVector().SquaredLength() )
                {
                    double crossProduct = FOdysseyVector::Cross2D( -lastSectionVector
                                                                  , candidateSectionInfo.GetVector() );

                    if( ( crossProduct * iOrientation >= 0.0f ) )
                    {
                        rightSideSection.Emplace( &candidateSectionInfo );
                    }

                    if( ( crossProduct * iOrientation <= 0.0f ) )
                    {
                        wrongSideSection.Emplace( &candidateSectionInfo );
                    }
                }
            }
        }

        for( int i = 0; i < rightSideSection.Num(); i++ )
        {
            FOdysseyVectorSection* section = rightSideSection[i]->section;
            FVector2D& sectionVector = rightSideSection[i]->GetVector();
            double dot = FVector2D::DotProduct( lastSectionVector, sectionVector );

            if( dot > maxDot )
            {
                rightRet = rightSideSection[i];

                maxDot = dot;
            }
        }

        if( rightRet )
        {
            return rightRet;
        }

        for( int i = 0; i < wrongSideSection.Num(); i++ )
        {
            FOdysseyVectorSection* section = wrongSideSection[i]->section;
            FVector2D& sectionVector = wrongSideSection[i]->GetVector();
            double dot = FVector2D::DotProduct( lastSectionVector, sectionVector );

            if( dot < minDot )
            {
                wrongRet = wrongSideSection[i];

                minDot = dot;
            }
        }

        if( wrongRet )
        {
            return wrongRet;
        }
    }

    return nullptr;
}

uint32
FOdysseyVectorVertex::GetErasedSectionCount( eVertexSectionTypeQuery iQuery
                                           , FOdysseyVectorObject* iOwner
                                           , FOdysseyVectorSegment* iSegment )
{
    uint32 eraseSectionCount = 0;

    for( FSectionLinkInfo& sectionLinkInfo : mSectionLinkInfoList )
    {
        if( sectionLinkInfo.section->IsErased() )
        {
            switch( iQuery )
            {
                case eVertexSectionTypeQuery::Any :
                    eraseSectionCount++;
                break;

                case eVertexSectionTypeQuery::SameSegment :
                    if( sectionLinkInfo.section->GetSegment() == iSegment )
                    {
                        eraseSectionCount++;
                    }
                break;

                case eVertexSectionTypeQuery::SameOwner :
                    if( sectionLinkInfo.section->GetSegment()->GetOwner() == iOwner )
                    {
                        eraseSectionCount++;
                    }
                break;

                default :
                break;
            }
        }
    }

    return eraseSectionCount;
}

FSectionLinkInfo*
FOdysseyVectorVertex::GetOtherSectionLinkInfo( FSectionLinkInfo* iLastSectionLinkInfo )
{
    for( FSectionLinkInfo& candidateSectionInfo : mSectionLinkInfoList )
    {
        if( &candidateSectionInfo != iLastSectionLinkInfo )
        {
            return &candidateSectionInfo;
        }
    }

    return nullptr;
}

void
FOdysseyVectorVertex::Print()
{
    FVector2D worldCoords = GetWorldCoords();

     UE_LOG(LogTemp, Warning, TEXT("Vertex Coords: %f %f"), worldCoords.X, worldCoords.Y );
}

FSectionLinkInfo*
FOdysseyVectorVertex::GetCycleNextSection( FSectionLinkInfo* iLastSectionLinkInfo
                                         , double iOrientation )
{
    //TArray<FOdysseyVectorVertex*> partnerVertexArray;
    //TArray<FSectionLinkInfo*> candidateSectionArray;

    //partnerVertexArray.Reserve( 4 );
    //candidateSectionArray.Reserve( 4 );

    //GetSurroundingSections( partnerVertexArray, candidateSectionArray );

    if( mSectionLinkInfoList.Num() == 2 )
    {
        return GetOtherSectionLinkInfo( iLastSectionLinkInfo );
    }

    return FindNextSectionLinkInfo( iLastSectionLinkInfo
                                  , mSectionLinkInfoList
                                  , iOrientation );
}


#ifdef unused
FSectionLinkInfo*
FOdysseyVectorVertex::GetCycleNextSection( FOdysseyVectorSection* iLastSection
                                         , uint32 iLastSectionVertexIndex
                                         , double iOrientation )
{
    TArray<FOdysseyVectorVertex*> partnerVertexArray;
    TArray<FSectionLinkInfo> candidateSectionArray;
    FSectionLinkInfo* rightRet = nullptr;
    FSectionLinkInfo* wrongRet = nullptr;
    uint32 sectionCount = mSectionLinkInfoList.Num();

    partnerVertexArray.Reserve( 4 );
    candidateSectionArray.Reserve( 4 );

    GetCandidateSections( iLastSection
                        , iLastSectionVertexIndex
                        , partnerVertexArray
                        , candidateSectionArray );

/*
    if( sectionCount == 2 )
    {
        FOdysseyVectorSection* nextSection = GetOtherSection( iLastSection, false );
        uint32 nextSectionVertexIndex = this->GetIndex( nextSection );

        // note: the vector is unused in the return value
        return FSectionLinkInfo( nextSection, FVector2D( 0.0f, 0.0f ), nextSectionVertexIndex );
    }
*/
//UE_LOG(LogTemp, Warning, TEXT("Hello World %d"), candidateSectionArray.Num() );
    //if( candidateSectionArray.Num() > 2 )
    if( candidateSectionArray.Num() )
    {
        FVector2D lastSectionVector = iLastSection->GetVectorFromVertex( iLastSectionVertexIndex
                                                                       , false
                                                                       , true );
        double minDot =  DBL_MAX;
        double maxDot = -DBL_MAX;
        TArray<FSectionLinkInfo> rightSideSection;
        TArray<FSectionLinkInfo> wrongSideSection;

        rightSideSection.Reserve( sectionCount );
        wrongSideSection.Reserve( sectionCount );

        for( FSectionLinkInfo& cycleSectionInfo : candidateSectionArray )
        {
            if( cycleSectionInfo.sectionVector.SquaredLength() )
            {
                if( ( FOdysseyVector::Cross2D( -lastSectionVector, cycleSectionInfo.sectionVector ) * iOrientation >= 0.0f ) )
                {
                    rightSideSection.Emplace( cycleSectionInfo );
                }

                if( ( FOdysseyVector::Cross2D( -lastSectionVector, cycleSectionInfo.sectionVector ) * iOrientation <= 0.0f ) )
                {
                    wrongSideSection.Emplace( cycleSectionInfo );
                }
            }
        }

        for( int i = 0; i < rightSideSection.Num(); i++ )
        {
            FOdysseyVectorSection* section = rightSideSection[i].section;
            FVector2D sectionVector = rightSideSection[i].sectionVector;
            double dot = FVector2D::DotProduct( lastSectionVector, sectionVector );

            if( dot > maxDot )
            {
                rightRet = &rightSideSection[i];

                maxDot = dot;
            }
        }

        if( rightRet )
        {
            return *rightRet;
        }

        for( int i = 0; i < wrongSideSection.Num(); i++ )
        {
            FOdysseyVectorSection* section = wrongSideSection[i].section;
            FVector2D sectionVector = wrongSideSection[i].sectionVector;
            double dot = FVector2D::DotProduct( lastSectionVector, sectionVector );

            if( dot < minDot )
            {
                wrongRet = &wrongSideSection[i];

                minDot = dot;
            }
        }

        if( wrongRet )
        {
            return *wrongRet;
        }
    }

    return FSectionLinkInfo( nullptr, 0 );
}
#endif

void
FOdysseyVectorVertex::BuildExplorationPairs( TArray<FExplorationPair>& oExplorationPairsArray )
{
    //TArray<FOdysseyVectorVertex*> partnerVertexArray;
    //TArray<FSectionLinkInfo*> candidateSectionArray;
    FSectionLinkInfo* departSectionLinkInfo = nullptr;

    //partnerVertexArray.Reserve( 4 );
    //candidateSectionArray.Reserve( 4 );

    //GetSurroundingSections( partnerVertexArray, candidateSectionArray );

    for( FSectionLinkInfo& returnSectionLinkInfo : mSectionLinkInfoList )
    {
        departSectionLinkInfo = FindNextSectionLinkInfo( &returnSectionLinkInfo
                                                       , mSectionLinkInfoList
                                                       , 1.0f );

        if( departSectionLinkInfo )
        {
            oExplorationPairsArray.Add( FExplorationPair( returnSectionLinkInfo.section
                                                        , this
                                                        , departSectionLinkInfo->sectionVertexIndex
                                                        , departSectionLinkInfo->section ) );
        }
    }
}

FVector2D
FOdysseyVectorVertex::GetAverageVectorOnSegmentHandle( bool iNormalize )
{
    uint32 segmentCount = GetSegmentCount();
    FVector2D averageVector( 0.0f, 0.0f );

    if( segmentCount )
    {
        for( FOdysseyVectorSegment* segment : mSegmentList )
        {
            averageVector += segment->GetHandleVector( this, true );
        }

        averageVector.X /= segmentCount;
        averageVector.Y /= segmentCount;

        if ( iNormalize && averageVector.SquaredLength() )
        {
            averageVector.Normalize();
        }
    }

    return averageVector;
}

FVector2D
FOdysseyVectorVertex::GetAverageStraightVectorOnSegment( bool iNormalize )
{
    uint32 segmentCount = GetSegmentCount();
    FVector2D averageVector( 0.0f, 0.0f );

    if( segmentCount )
    {
        for( FOdysseyVectorSegment* segment : mSegmentList )
        {
            averageVector += segment->GetVector( this, true );
        }

        averageVector.X /= segmentCount;
        averageVector.Y /= segmentCount;

        if ( iNormalize && averageVector.SquaredLength() )
        {
            averageVector.Normalize();
        }
    }

    return averageVector;
}

//static
void
FOdysseyVectorVertex::ArrayToSegmentArray( const TArray<FOdysseyVectorVertex*>& iVertexArray
                                         , TArray<FOdysseyVectorSegment*>& oSegmentArray )
{

    if( iVertexArray.Num() )
    {
        oSegmentArray.Reserve( iVertexArray.Num() );

        for( int i = 0; i < iVertexArray.Num(); i++ )
        {
            FOdysseyVectorVertex* vertex = iVertexArray[i];

            for( FOdysseyVectorSegment* segment : vertex->GetSegmentList() )
            {
                if( oSegmentArray.Contains( segment ) == false )
                {
                    oSegmentArray.Add( segment );
                }
            }
        }
    }
}

FVector2D
FOdysseyVectorVertex::GetAverageVectorOnSegment( bool iNormalize )
{
    uint32 segmentCount = GetSegmentCount();
    FVector2D averageVector( 0.0f, 0.0f );

    if( segmentCount )
    {
        for( FOdysseyVectorSegment* segment : mSegmentList )
        {
            averageVector += GetVectorOnSegment( segment, true );
        }

        averageVector.X /= segmentCount;
        averageVector.Y /= segmentCount;

        if ( iNormalize && averageVector.SquaredLength() )
        {
            averageVector.Normalize();
        }
    }

    return averageVector;
}

FVector2D
FOdysseyVectorVertex::GetVectorOnSegment( FOdysseyVectorSegment* iSegment, bool iNormalize )
{
    FVector2D vec = FVector2D::ZeroVector;

    vec = ( iSegment->GetVertex(0) == this ) ?  iSegment->GetTangentAt( 0.0f, iNormalize )
                                             : -iSegment->GetTangentAt( 1.0f, iNormalize );

    return vec;
}

bool
FOdysseyVectorVertex::IsSmooth()
{
    if( mSegmentList.Num() == 2 )
    {
        FVector2D firstSegmentVector = GetVectorOnSegment( GetFirstSegment(), true );
        FVector2D lastSegmentVector = GetVectorOnSegment( GetLastSegment(), true );
        double dot = FVector2D::DotProduct( firstSegmentVector, lastSegmentVector );

        if( dot < -0.9999f )
        {
            return true;
        }
    }

    return false;
}

uint32
FOdysseyVectorVertex::GetIndex( FOdysseyVectorSegment* iSegment )
{
    return ( this == iSegment->GetVertex(0) ) ? 0 : 1;
}

uint32
FOdysseyVectorVertex::GetIndex( FOdysseyVectorSection* iSection )
{
    return ( this == iSection->GetVertex(0) ) ? 0 : 1;
}

FOdysseyVectorSegment*
FOdysseyVectorVertex::GetNearestSegment()
{
    return mNearestSegment;
}

FVector2D
FOdysseyVectorVertex::GetNearestSegmentIntersectionCoords()
{
    return mNearestSegmentIntersectionCoords;
}

double
FOdysseyVectorVertex::GetDistanceToNearestSegment()
{
    return mDistanceToNearestSegment;
}

double
FOdysseyVectorVertex::GetNearestSegmentT()
{
    return mNearestSegmentT;
}

void
FOdysseyVectorVertex::ResetNearestSegment()
{
    mNearestSegment = nullptr;
    mDistanceToNearestSegment = DBL_MAX;
    mNearestSegmentT = 0.0f;
    mNearestSegmentIntersectionCoords = FVector2D::ZeroVector;
    //mNearestVertex = nullptr;
}

void
FOdysseyVectorVertex::SetNearestSegment( FOdysseyVectorSegment* iNearestSegment
                                       , double iDistanceToNearestSegment
                                       , double iNearestSegmentT
                                       , const FVector2D& iNearestSegmentIntersectionCoords )
{
    mNearestSegment = iNearestSegment;
    mDistanceToNearestSegment = iDistanceToNearestSegment;
    mNearestSegmentT = iNearestSegmentT;
    mNearestSegmentIntersectionCoords = iNearestSegmentIntersectionCoords;
    //mNearestVertex = nullptr;
}

void
FOdysseyVectorVertex::ResetNearestVertex()
{
    mDistanceToNearestVertex = DBL_MAX;
    mNearestVertex = nullptr;
}

void
FOdysseyVectorVertex::SetNearestVertex( FOdysseyVectorVertex* iNearestVertex
                                      , double iDistanceToNearestVertex )
{
    mDistanceToNearestVertex = iDistanceToNearestVertex;
    mNearestVertex = iNearestVertex;
}

FOdysseyVectorVertex*
FOdysseyVectorVertex::GetNearestVertex()
{
    return mNearestVertex;
}

double
FOdysseyVectorVertex::GetDistanceToNearestVertex()
{
    return mDistanceToNearestVertex;
}

void
FOdysseyVectorVertex::InvalidateSegments()
{
    for( FOdysseyVectorSegment* segment : mSegmentList )
    {
        segment->Invalidate();
    }
}

double
FOdysseyVectorVertex::GetRadius()
{
    return mRadius;
}

void
FOdysseyVectorVertex::SetRadius( double iRadius )
{
    if( ( mFlags & LOCKED ) == 0 )
    {
        // quickfix. sometimes intbetweenerTag functions pass a negative radius
        // when the shape is committed but I don't know why.
        mRadius = fabs( iRadius );

        Invalidate();
    }
}

void
FOdysseyVectorVertex::Update( FOdysseyVectorSegment* iPrevSegment
                            , FOdysseyVectorSegment* iSegment
                            , uint32 iUpdateFlags )
{
    FOdysseyVectorCell* cell = mOwner->GetCell();
    FBox2D previousBBox = mJoint.GetBBox( false );

    // update joint
    MakeJoint( iPrevSegment, iSegment );

    mFlags &= (~INVALIDATED);

    if( ( iUpdateFlags & FOdysseyVectorObject::UPDATE_NOINVALIDATERECT ) == 0 )
    {
        // auto invalidation of the region that needs to be redrawn
        if( cell )
        {
            cell->InvalidateRect( FOdysseyVector::MapRect( mOwner->GetWorldMatrix(), ( previousBBox + mJoint.GetBBox( false ) ) ) );
        }
    }
}

void
FOdysseyVectorVertex::Invalidate()
{
    mFlags |= INVALIDATED;

    InvalidateSegments();
}

bool
FOdysseyVectorVertex::IsInvalidated()
{
    return ( mFlags & INVALIDATED ) ? true : false;
}

bool
FOdysseyVectorVertex::IsLocked()
{
    return ( mFlags & LOCKED ) ? true : false;
}

void
FOdysseyVectorVertex::SetLocked( bool iIsLocked )
{
    if( iIsLocked == true )
    {
        mFlags |= LOCKED;
    }
    else
    {
        mFlags &= (~LOCKED);
    }
}

void
FOdysseyVectorVertex::SetPosition_Private( double iX, double iY )
{
    if( ( mFlags & LOCKED ) == 0 )
    {
        FOdysseyVectorPoint::SetPosition_Private( iX, iY );

        // commented-out: untouched former bbox is needed to update the correct region of the screen
        //mJoint.ResetBBox();

        Invalidate();
    }


}

void
FOdysseyVectorVertex::SetOwner( FOdysseyVectorObject* iOwner )
{
    mOwner = iOwner;
}

void
FOdysseyVectorVertex::AddSegment( FOdysseyVectorSegment* iSegment )
{
    mSegmentList.Add( iSegment );
}

void
FOdysseyVectorVertex::RemoveSegment( FOdysseyVectorSegment* iSegment )
{
    mSegmentList.Remove( iSegment );
}

uint32
FOdysseyVectorVertex::GetSegmentCount( )
{
    return mSegmentList.Num();
}

uint32
FOdysseyVectorVertex::GetSectionCount( eVertexSectionTypeQuery iQuery
                                     , FOdysseyVectorObject* iOwner
                                     , FOdysseyVectorSegment* iSegment  )
{
    uint32 sectionCount = 0;

    switch( iQuery )
    {
        case eVertexSectionTypeQuery::Any :
            sectionCount = mSectionLinkInfoList.Num();
        break;

        case eVertexSectionTypeQuery::SameSegment :
            for( FSectionLinkInfo& sectionLinkInfo : mSectionLinkInfoList )
            {
                if( sectionLinkInfo.section->GetSegment() == iSegment )
                {
                    sectionCount++;
                }
            }
        break;

        case eVertexSectionTypeQuery::SameOwner :
            for( FSectionLinkInfo& sectionLinkInfo : mSectionLinkInfoList )
            {
                if( sectionLinkInfo.section->GetSegment()->GetOwner() == iOwner )
                {
                    sectionCount++;
                }
            }
        break;

        default :
        break;
    }

    return sectionCount;
}

TArray<FOdysseyVectorSegment*>&
FOdysseyVectorVertex::GetSegmentList()
{
    return mSegmentList;
}

FOdysseyVectorSegment*
FOdysseyVectorVertex::GetLastSegment()
{
    return mSegmentList.Num() ? mSegmentList.Last() : nullptr;
}

FOdysseyVectorSegment*
FOdysseyVectorVertex::GetFirstSegment()
{
    return mSegmentList.Num() ? mSegmentList[0] : nullptr;
}

FOdysseyVectorSection*
FOdysseyVectorVertex::GetFirstSection()
{
    return mSectionLinkInfoList.Num() ? mSectionLinkInfoList[0].section : nullptr;
}

/*
FVector2D
FOdysseyVectorVertex::GetVectorOnSegment( FOdysseyVectorSegment* iSegment, bool iNormalize )
{
    FVector2D vec = FVector2D::ZeroVector;

    vec = ( iSegment->GetVertex(0) == this ) ? iSegment->GetVertex(1)->GetPosition() -
                                                                       GetPosition()
                                              :                        GetPosition() -
                                               iSegment->GetVertex(0)->GetPosition();

    if( iNormalize && vec.SquaredLength() )
    {
        vec.Normalize();
    }

    return vec;
}
*/
static uintptr_t
GenerateSegmentID( FOdysseyVectorSegment* iSegment, FOdysseyVectorVertex* iP0, FOdysseyVectorVertex* iP1 )
{
    uintptr_t xorVertex = reinterpret_cast<uintptr_t>(iP0) ^ reinterpret_cast<uintptr_t>(iP1);

    return xorVertex ^ reinterpret_cast<uintptr_t>(iSegment);
}

void
FOdysseyVectorVertex::SetSelected( bool iSelected )
{
    if( iSelected == true )
    {
        mFlags |= SELECTED;
    }
    else
    {
        mFlags &= (~SELECTED);
    }
}

bool
FOdysseyVectorVertex::IsSelected()
{
    return ( mFlags & SELECTED ) ? true : false;
}

void
FOdysseyVectorVertex::SetChained( bool iChained )
{
    if( iChained == true )
    {
        mFlags |= CHAINED;
    }
    else
    {
        mFlags &= (~CHAINED);
    }
}

bool
FOdysseyVectorVertex::IsChained()
{
    return ( mFlags & CHAINED ) ? true : false;
}

void
FOdysseyVectorVertex::GetHandlePosition( FVector2D iHandlePosition[2] )
{
    FOdysseyVectorSegment* segment = GetFirstSegment();

    iHandlePosition[0] = iHandlePosition[1] = mCoords;

    if( segment && segment->HasBaseClass( FOdysseyVectorSegmentCubic::StaticClass() ) )
    {
        FOdysseyVectorSegmentCubic* cubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(segment);
        FOdysseyVectorOffsetCurveCubic* offsetCurve[2] = { cubicSegment->GetOffsetCurve( 0 )
                                                         , cubicSegment->GetOffsetCurve( 1 ) };
        TArray<FOdysseyVectorBezierFragment>& offsetCurve0BezierFragmentArray = offsetCurve[0]->GetBezierFragmentArray();
        TArray<FOdysseyVectorBezierFragment>& offsetCurve1BezierFragmentArray = offsetCurve[1]->GetBezierFragmentArray();

        if( offsetCurve0BezierFragmentArray.Num() && offsetCurve1BezierFragmentArray.Num() )
        {
            iHandlePosition[0] = ( segment->GetVertex(0) == this ) ? offsetCurve0BezierFragmentArray[0].bezier[0]
                                                                   : offsetCurve0BezierFragmentArray.Last().bezier[3];
            iHandlePosition[1] = ( segment->GetVertex(0) == this ) ? offsetCurve1BezierFragmentArray[0].bezier[0]
                                                                   : offsetCurve1BezierFragmentArray.Last().bezier[3];
        }
    }
}

void
FOdysseyVectorVertex::EnableHandleAlignment( EHandleAlignmentPolicy iHandleAlignmentPolicy )
{
    AlignHandles( iHandleAlignmentPolicy );

    mFlags |= HANDLE_ALIGNED;

    Invalidate();
}

void
FOdysseyVectorVertex::DisableHandleAlignment()
{
    mFlags &= (~HANDLE_ALIGNED);

    Invalidate();
}

void
FOdysseyVectorVertex::AlignHandles( EHandleAlignmentPolicy iHandleAlignmentPolicy )
{
    uint32 savedFlags = mFlags;

    // a handle moved while the vertex is aligned drags the other one: clear the flag while both are set
    mFlags &= (~HANDLE_ALIGNED);

    if( ( mSegmentList.Num() == 2 ) && ( iHandleAlignmentPolicy != EHandleAlignmentPolicy::None ) )
    {
        FOdysseyVectorSegment* segment0 = mSegmentList[0];
        FOdysseyVectorSegment* segment1 = mSegmentList[1];
        FVector2D segment0Vector = FVector2D::ZeroVector;
        FVector2D segment1Vector = FVector2D::ZeroVector;
        FOdysseyVectorHandleSegment* segment0Handle = nullptr;
        FOdysseyVectorHandleSegment* segment1Handle = nullptr;

        switch( iHandleAlignmentPolicy )
        {
            case EHandleAlignmentPolicy::StraightVector :
            break;

            case EHandleAlignmentPolicy::TangentVector :
                if( segment0->GetClass() == FOdysseyVectorSegmentCubic::StaticClass() )
                {
                    FOdysseyVectorSegmentCubic* cubicSegment0 = static_cast<FOdysseyVectorSegmentCubic*>( segment0 );

                    segment0Handle = cubicSegment0->GetHandle( this );
                    segment0Vector = segment0Handle->GetPosition() - GetPosition();
                }

                if( segment1->GetClass() == FOdysseyVectorSegmentCubic::StaticClass() )
                {
                    FOdysseyVectorSegmentCubic* cubicSegment1 = static_cast<FOdysseyVectorSegmentCubic*>( segment1 );

                    segment1Handle = cubicSegment1->GetHandle( this );
                    segment1Vector = segment1Handle->GetPosition() - GetPosition();
                }
            break;

            default :
            break;
        }

        FVector2D averageVector = ( segment0Vector.GetSafeNormal() - segment1Vector.GetSafeNormal() ).GetSafeNormal();

        if( segment0Handle )
        {
            double length0 = segment0Vector.Length();

            segment0Handle->SetPosition( GetPosition() + ( averageVector * length0 ) );
        }

        if( segment1Handle )
        {
            double length1 = segment1Vector.Length();

            segment1Handle->SetPosition( GetPosition() - ( averageVector * length1 ) );
        }
    }

    mFlags = savedFlags;
}

// TODO: rename as IsSegmentAligned
bool
FOdysseyVectorVertex::IsHandleAligned()
{
    return ( mFlags & HANDLE_ALIGNED ) ? true : false;
}

void
FOdysseyVectorVertex::SetVisited( bool iVisited )
{
    if( iVisited == true )
    {
        mFlags |= VISITED;
    }
    else
    {
        mFlags &= (~VISITED);
    }
}

bool
FOdysseyVectorVertex::IsVisited()
{
    return ( mFlags & VISITED ) ? true : false;
}

uint32
FOdysseyVectorVertex::GetFlags()
{
    return mFlags;
}

void
FOdysseyVectorVertex::SetPositionSilent( FVector2D& iCoords )
{
    mCoords = iCoords;
}

void
FOdysseyVectorVertex::AddSection( FOdysseyVectorSection* iSection
                                , uint32 iSectionVertexIndex )
{
    mSectionLinkInfoList.Emplace( iSection, iSectionVertexIndex );
}

void
FOdysseyVectorVertex::RemoveSection( FOdysseyVectorSection* iSection
                                   , uint32 iSectionVertexIndex )
{
    mSectionLinkInfoList.RemoveAll( [ iSection
                                    , iSectionVertexIndex ]( FSectionLinkInfo& sectionLinkInfo )
                                    {
                                        return ( ( sectionLinkInfo.section            == iSection            )
                                              && ( sectionLinkInfo.sectionVertexIndex == iSectionVertexIndex ) );
                                    } );
}

FBox2D
FOdysseyVectorVertex::GetBoundingBox( bool iWorld )
{
    FBox2D bbox = FBox2D( ForceInit );

    if( iWorld )
    {
        BLPoint pt = mOwner->GetWorldMatrix().map_point( mCoords.X, mCoords.Y );

        bbox = FBox2D( FVector2D( pt.x, pt.y ), FVector2D( pt.x + 1, pt.y + 1 ) );
    }
    else
    {
        bbox = FBox2D( mCoords, mCoords );
    }

    for( FOdysseyVectorSegment* segment : mSegmentList )
    {
        FBox2D rect = segment->GetBoundingBox( iWorld );

        bbox = bbox + rect;
    }

    return bbox;
}

void
FOdysseyVectorVertex::GetSectionLinkInfo( TArray<FSectionLinkInfo>& oSectionLinkInfoArray )
{
    oSectionLinkInfoArray.Reserve( mSectionLinkInfoList.Num() );

    for( FSectionLinkInfo& sectionLinkInfo : mSectionLinkInfoList )
    {
        oSectionLinkInfoArray.Emplace( sectionLinkInfo );
    }
}

TArray<FSectionLinkInfo>&
FOdysseyVectorVertex::GetSectionLinkInfoList()
{
    return mSectionLinkInfoList;
}

FOdysseyVectorSection*
FOdysseyVectorVertex::GetSection( FOdysseyVectorSegment* iSegment )
{
    for( FSectionLinkInfo& sectionLinkInfo : mSectionLinkInfoList )
    {
        if( sectionLinkInfo.section->GetSegment() == iSegment )
        {
            return sectionLinkInfo.section;
        }
    }

    return nullptr;
}

FOdysseyVectorSegment*
FOdysseyVectorVertex::GetSegment( FOdysseyVectorVertex* iOtherVertex )
{
    for( FOdysseyVectorSegment* segment : mSegmentList )
    {
        if ( ( ( segment->GetPoint(0) == this ) && ( segment->GetPoint(1) == iOtherVertex ) )
          || ( ( segment->GetPoint(1) == this ) && ( segment->GetPoint(0) == iOtherVertex ) ) )
        {
            return segment;
        }
    }

    return nullptr;
}

FOdysseyVectorSection*
FOdysseyVectorVertex::GetOtherSection( FOdysseyVectorSection* iSection, bool iSameSegment )
{
    for( FSectionLinkInfo& otherSectionLinkInfo : mSectionLinkInfoList )
    {
        if( otherSectionLinkInfo.section != iSection )
        {
            if( iSameSegment == true )
            {
                if ( otherSectionLinkInfo.section->GetSegment() == iSection->GetSegment() )
                {
                    return otherSectionLinkInfo.section;
                }
            }
            else
            {
                return otherSectionLinkInfo.section;
            }
        }
    }

    return nullptr;
}

FOdysseyVectorSegment*
FOdysseyVectorVertex::GetOtherSegment( FOdysseyVectorSegment* iSegment )
{
    for( FOdysseyVectorSegment* otherSegment : mSegmentList )
    {
        if( otherSegment != iSegment )
        {
            return otherSegment;
        }
    }

    return nullptr;
}

FOdysseyVectorHandleSegment*
FOdysseyVectorVertex::GetOtherSegmentHandle( FOdysseyVectorSegment* iSegment )
{
    FOdysseyVectorSegment* otherSegment = GetOtherSegment( iSegment );

    if( otherSegment )
    {
        if( otherSegment->GetClass() == FOdysseyVectorSegmentCubic::StaticClass() )
        {
            FOdysseyVectorSegmentCubic* otherCubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(otherSegment);

            return otherCubicSegment->GetHandle( this );
        }
    }

    return nullptr;
}

FOdysseyVectorJoint&
FOdysseyVectorVertex::GetJoint()
{
    return mJoint;
}

double
FOdysseyVectorVertex::GetJointLength()
{
    return mJoint.GetLength();
}

void
FOdysseyVectorVertex::DrawJoint( BLContext* iBLContext
                               , FOdysseyVectorEngine* iVectorEngine
                               , double iCombinedOpacity
                               , uint64 iDrawingFlags )
{
    if( mSegmentList.Num() == 2 )
    {
        if( IsHandleAligned() == true )
        {
            const BLMatrix2D worldMatrix = iBLContext->user_transform();
            FVector2D localHandlePosition[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
            BLPoint worldHandlePosition[2];

            GetHandlePosition( localHandlePosition );

            worldHandlePosition[0] = worldMatrix.map_point( localHandlePosition[0].X, localHandlePosition[0].Y );
            worldHandlePosition[1] = worldMatrix.map_point( localHandlePosition[1].X, localHandlePosition[1].Y );

            iBLContext->save();
            iBLContext->reset_transform();
            iBLContext->set_stroke_width( 3.0f ); // 1 pixel is not enough due to antialiasing. Lets go with 3
            iBLContext->stroke_line( worldHandlePosition[0], worldHandlePosition[1] );
            iBLContext->restore();
        }
        else
        {
            mJoint.Draw( iBLContext
                       , iVectorEngine
                       , mJoint.GetTextureStartU()
                       , mJoint.GetTextureEndU()
                       , iCombinedOpacity
                       , iDrawingFlags );
        }
    }
}

void
FOdysseyVectorVertex::MakeJoint( FOdysseyVectorSegment* iPrevSegment
                               , FOdysseyVectorSegment* iNextSegment )
{
    mJoint.Make( iPrevSegment, iNextSegment );
}
