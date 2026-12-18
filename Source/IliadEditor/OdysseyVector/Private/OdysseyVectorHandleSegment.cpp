// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorHandleSegment.h"
#include "OdysseyVectorSegment.h"
#include "OdysseyVectorSegmentCubic.h"
#include "OdysseyVectorSegmentCubicGap.h"

// static
void
FOdysseyVectorHandleSegment::ArrayToVertexArray( const TArray<FOdysseyVectorHandleSegment*>& iSegmentHandleArray
                                               , TArray<FOdysseyVectorVertex*>& oVertexArray )
{
    for( FOdysseyVectorHandleSegment* segmentHandle : iSegmentHandleArray )
    {
        FOdysseyVectorSegment* segment = segmentHandle->GetOwner();

        if( segment->HasBaseClass( FOdysseyVectorSegmentCubic::StaticClass() ) )
        {
            FOdysseyVectorSegmentCubic* cubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(segment);

            oVertexArray.Add( segmentHandle->GetAttachedVertex() );
        }
    }
}

FOdysseyVectorHandleSegment::~FOdysseyVectorHandleSegment()
{
}

FOdysseyVectorHandleSegment::FOdysseyVectorHandleSegment( FOdysseyVectorSegment* iOwnerSegment
                                                        , FOdysseyVectorVertex* iAttachedVertex
                                                        , double iX
                                                        , double iY )
    : FOdysseyVectorPoint( iX, iY )
    , mOwnerSegment ( iOwnerSegment )
    , mAttachedVertex( iAttachedVertex )
{
}

void
FOdysseyVectorHandleSegment::SetID( uint32 iHandleID )
{
    mID = iHandleID;
}

uint32
FOdysseyVectorHandleSegment::GetID()
{
    return mID;
}

FOdysseyVectorVertex*
FOdysseyVectorHandleSegment::GetAttachedVertex()
{
    return mAttachedVertex;
}

FOdysseyVectorSegment*
FOdysseyVectorHandleSegment::GetOwner()
{
    return mOwnerSegment;
}

void
FOdysseyVectorHandleSegment::SetPositionSilent( FVector2D& iCoords )
{
    mCoords = iCoords;
}

void
FOdysseyVectorHandleSegment::SetPosition_Private( double iX, double iY )
{
    // invalidate the attached vertex in order to update the joint
    mAttachedVertex->Invalidate();

    if( mAttachedVertex->IsLocked() == false )
    {
        FOdysseyVectorPoint::SetPosition_Private( iX, iY );

        if( mOwnerSegment )
        {
            mOwnerSegment->Invalidate();
        }

        if( mAttachedVertex->IsHandleAligned() )
        {
            FVector2D handleVector = mCoords - mAttachedVertex->GetPosition();
            FOdysseyVectorSegment* otherSegment = mAttachedVertex->GetOtherSegment( mOwnerSegment );

            if( otherSegment )
            {
                FOdysseyVectorHandleSegment* otherHandle = otherSegment->GetHandle( mAttachedVertex );
                FVector2D otherHandleVector = otherHandle->GetPosition() - mAttachedVertex->GetPosition();

                if( handleVector.SquaredLength() )
                {
                    handleVector.Normalize();

                    FVector2D alignedCoords = mAttachedVertex->GetPosition() - ( otherHandleVector.Length() * handleVector );

                    otherHandle->FOdysseyVectorPoint::SetPosition_Private( alignedCoords.X, alignedCoords.Y );

                    otherSegment->Invalidate();
                }
            }
        }
    }
}
