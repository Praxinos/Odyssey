// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorChain.h"
#include "OdysseyVector.h"
#include "OdysseyVectorPath.h"
#include "OdysseyVectorVertex.h"
#include "OdysseyVectorVertexIntersection.h"
#include "OdysseyVectorSegment.h"
#include "OdysseyVectorSection.h"
#include "OdysseyVectorSegmentCubic.h"


FOdysseyVectorChain::~FOdysseyVectorChain()
{
}

TArray<FOdysseyVectorVertex*>&
FOdysseyVectorChain::GetVertexArray()
{
    return mVertexArray;
}

TArray<FOdysseyVectorSegment*>&
FOdysseyVectorChain::GetSegmentArray()
{
    return mSegmentArray;
}

FOdysseyVectorPath*
FOdysseyVectorChain::GetPath()
{
    return mPath;
}

FOdysseyVectorChain::FOdysseyVectorChain( FOdysseyVectorPath* iPath
                                        , FOdysseyVectorVertex* iUnchainedVertex )
    : mPath( iPath )
    , mLength( 0.0f )
    , mBBox( ForceInit )
{
    FOdysseyVectorVertex* currentVertex = iUnchainedVertex;
    FOdysseyVectorSegment* currentSegment = currentVertex->GetFirstSegment();

    mVertexArray.Reserve( iPath->GetVertexList().Num() );
    mSegmentArray.Reserve( iPath->GetSegmentList().Num() );

    mVertexArray.Add( currentVertex );
    currentVertex->SetChained( true );

    while( currentSegment )
    {
        FOdysseyVectorVertex* nextVertex = currentSegment->GetOtherVertex( currentVertex );

        mSegmentArray.Add( currentSegment );

        if( nextVertex->IsChained() == false )
        {
            FOdysseyVectorSegment* nextSegment = nextVertex->GetOtherSegment( currentSegment );

            mVertexArray.Add( nextVertex );
            nextVertex->SetChained( true );

            currentVertex = nextVertex;
            currentSegment = nextSegment;
        }
        else
        {
            currentVertex = nextVertex;
            currentSegment = nullptr;
        }
    }
}

static void
GetNextErasableSectionLinkInfo( FOdysseyVectorVertex* iVertex
                              , FOdysseyVectorPath* iPath
                              , FSectionLinkInfo* iLastSectionInfo
                              , TArray<FSectionLinkInfo*>& oSectionLinkInfoArray )
{
    for( FSectionLinkInfo& sectionLinkInfo : iVertex->GetSectionLinkInfoList() )
    {
        if( sectionLinkInfo.section->GetSegment()->GetOwner() == iPath )
        {
            if( sectionLinkInfo.section->IsErased() == false )
            {
                if( sectionLinkInfo.section != iLastSectionInfo->section )
                {
                    oSectionLinkInfoArray.Add( &sectionLinkInfo );
                }
            }
        }
    }
}

// static
void
FOdysseyVectorChain::ExtendErasedSection( FOdysseyVectorPath* iPath
                                        , FSectionLinkInfo* iLastSectionInfo )
{
    TArray<FSectionLinkInfo*> sectionLinkInfoArray;

    sectionLinkInfoArray.Add( iLastSectionInfo );

    while( sectionLinkInfoArray.Num() )
    {
        TArray<FSectionLinkInfo*> nextSectionLinkInfoArray;

        for( FSectionLinkInfo* sectionLinkInfo : sectionLinkInfoArray )
        {
            FOdysseyVectorSection* currentSection =  sectionLinkInfo->section;
            FOdysseyVectorVertex* currentVertex = currentSection->GetVertex( sectionLinkInfo->sectionVertexIndex );
            FOdysseyVectorVertex* nextVertex = currentSection->GetOtherVertex( currentVertex );

            sectionLinkInfo->section->SetErased( true );

            if( ( nextVertex->GetClass() != FOdysseyVectorVertexIntersection::StaticClass() )
                && ( sectionLinkInfo->section->IsGap() == false ) )
            {
                GetNextErasableSectionLinkInfo( nextVertex
                                                , iPath
                                                , sectionLinkInfo
                                                , nextSectionLinkInfoArray );
            }
        }

        sectionLinkInfoArray = nextSectionLinkInfoArray;
    }
}

bool
FOdysseyVectorChain::PickSection( FOdysseyVectorSection* iSection
                                , const BLImageData& iMaskData )
{
    FVector2D* bezier = iSection->GetBezier();
    // Note, section are in paingroup coordinates (path's parent), not in path coordinates.
    BLMatrix2D& worldMatrix = iSection->GetOwner()->GetWorldMatrix();
    BLPoint pt[4] = { worldMatrix.map_point( bezier[0].X, bezier[0].Y )
                    , worldMatrix.map_point( bezier[1].X, bezier[1].Y )
                    , worldMatrix.map_point( bezier[2].X, bezier[2].Y )
                    , worldMatrix.map_point( bezier[3].X, bezier[3].Y ) };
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

void
FOdysseyVectorChain::GetSections( FOdysseyVectorVertexIntersection* iIntersectionVertex
                                , FOdysseyVectorSegment* iSegment
                                , TArray<FOdysseyVectorSection*>& oSectionArray )
{
    for( FSectionLinkInfo& sectionLinkInfo : iIntersectionVertex->GetSectionLinkInfoList() )
    {
        if( sectionLinkInfo.section->GetSegment() == iSegment )
        {
            oSectionArray.Add( sectionLinkInfo.section );
        }
    }
}

void
FOdysseyVectorChain::GetSections( FOdysseyVectorVertex* iVertex
                                , FOdysseyVectorPath* iPath
                                , TArray<FOdysseyVectorSection*>& oSectionArray )
{
    for( FSectionLinkInfo& sectionLinkInfo : iVertex->GetSectionLinkInfoList() )
    {
        if( sectionLinkInfo.section->GetSegment()->GetOwnerAsPath() == iPath )
        {
            oSectionArray.Add( sectionLinkInfo.section );
        }
    }
}

// callback must return false to keep iterating
void
FOdysseyVectorChain::IterateSegments( TFunction<bool( FOdysseyVectorVertex*, FOdysseyVectorSegment*)> iCallback )
{
    FOdysseyVectorVertex* currentVertex = mVertexArray[0];

    for( FOdysseyVectorSegment* segment : mSegmentArray )
    {
        FOdysseyVectorVertex* nextVertex = segment->GetOtherVertex( currentVertex );

        if( iCallback( currentVertex, segment ) == true )
        {
            return;
        }

        currentVertex = nextVertex;
    }
}
