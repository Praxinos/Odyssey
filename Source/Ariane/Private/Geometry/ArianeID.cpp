// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

// Ariane headers
#include "ArianeID.h"
#include "ArianeDrawing.h"
#include "ArianeLayerVector.h"
#include "ArianeVertex.h"
#include "ArianeSegment.h"
#include "ArianeObject.h"
#include "ArianePath.h"
#include "ArianeTag.h"

FArianeObjectID::FArianeObjectID()
    : Guid ( FGuid() )
    , AllocationModel (  EArianeAllocationModel::Unknown  )
    , CachedObjectGenerationGuid( FGuid() )
    , CachedObject( nullptr )
{
}

FArianeObjectID::FArianeObjectID( FArianeObject* Object )
    : Guid ( Object ? Object->GetGuid() : FGuid() )
    , AllocationModel( Object ? Object->GetAllocationModel() : EArianeAllocationModel::InstancedStruct )
    , CachedObjectGenerationGuid( FGuid() )
    , CachedObject( Object )
{
}

FArianeObject*
FArianeObjectID::GetObject( UArianeDrawing* Drawing )
{
    if( AllocationModel == EArianeAllocationModel::InstancedStruct )
    {
        if( Drawing->GetObjectGenerationGuid() != CachedObjectGenerationGuid )
        {
            CachedObject = Drawing->GetObject( Guid );
            CachedObjectGenerationGuid = Drawing->GetObjectGenerationGuid();
        }
    }

    return CachedObject;
}

FGuid
FArianeObjectID::GetGuid() const
{
    return Guid;
}

///////////////////////// VertexID

FArianeVertexID::FArianeVertexID()
    : OwnerID( FArianeObjectID() )
    , Guid ( FGuid() )
    , AllocationModel (  EArianeAllocationModel::Unknown  )
    , CachedElementGenerationGuid ( FGuid() )
    , CachedVertex( nullptr )
{
}

FArianeVertexID::FArianeVertexID( FArianeVertex* Vertex )
    : OwnerID( Vertex->GetOwner() )
    , Guid ( Vertex->GetGuid() )
    , AllocationModel( Vertex->GetAllocationModel() )
    , CachedElementGenerationGuid ( FGuid() )
    , CachedVertex( Vertex )
{
}

FArianeVertex*
FArianeVertexID::GetVertex( UArianeDrawing* Drawing )
{
    if( AllocationModel == EArianeAllocationModel::InstancedStruct )
    {
        FArianeObject* OwnerObject = OwnerID.GetObject( Drawing );

        if( OwnerObject->GetElementGenerationGuid() != CachedElementGenerationGuid )
        {
            if( OwnerObject->HasBaseClass( FArianePath::StaticClass() ) )
            {
                FArianePath* Path = static_cast<FArianePath*>(OwnerObject);

                CachedVertex = Path->GetVertexByGuid( Guid );
                CachedElementGenerationGuid = OwnerObject->GetElementGenerationGuid();
            }
        }
    }

    return CachedVertex;
};

////////////////////// SegmentID

FArianeSegmentID::FArianeSegmentID()
    : OwnerID( FArianeObjectID() )
    , Guid ( FGuid() )
    , AllocationModel (  EArianeAllocationModel::Unknown  )
    , CachedElementGenerationGuid ( FGuid() )
    , CachedSegment( nullptr )
{
}

FArianeSegmentID::FArianeSegmentID( FArianeSegment* Segment )
    : OwnerID( Segment->GetOwner() )
    , Guid ( Segment->GetGuid() )
    , AllocationModel( Segment->GetAllocationModel() )
    , CachedElementGenerationGuid ( FGuid() )
    , CachedSegment( Segment )
{
}

FArianeSegment*
FArianeSegmentID::GetSegment( UArianeDrawing* Drawing )
{
    if( AllocationModel == EArianeAllocationModel::InstancedStruct )
    {
        FArianeObject* OwnerObject = OwnerID.GetObject( Drawing );

        if( OwnerObject->GetElementGenerationGuid() != CachedElementGenerationGuid )
        {
            if( OwnerObject->HasBaseClass( FArianePath::StaticClass() ) )
            {
                FArianePath* Path = static_cast<FArianePath*>(OwnerObject);

                CachedSegment = Path->GetSegmentByGuid( Guid );
                CachedElementGenerationGuid = OwnerObject->GetElementGenerationGuid();
            }
        }
    }

    return CachedSegment;
};

///////////////////////// TagID

FArianeTagID::FArianeTagID()
    : OwnerID( FArianeObjectID() )
    , Guid ( FGuid() )
    , AllocationModel( EArianeAllocationModel::Unknown )
    , CachedElementGenerationGuid ( FGuid() )
    , CachedTag( nullptr )
{
}

FArianeTagID::FArianeTagID( FArianeTag* Tag )
    : OwnerID( Tag->GetOwner() )
    , Guid ( Tag->GetGuid() )
    , AllocationModel( Tag->GetAllocationModel() )
    , CachedElementGenerationGuid ( FGuid() )
    , CachedTag( Tag )
{
}

FArianeTag*
FArianeTagID::GetTag( UArianeDrawing* Drawing )
{
    if( AllocationModel == EArianeAllocationModel::InstancedStruct )
    {
        FArianeObject* OwnerObject = OwnerID.GetObject( Drawing );

        if( OwnerObject->GetElementGenerationGuid() != CachedElementGenerationGuid )
        {
            CachedTag = OwnerObject->GetTagByGuid( Guid );
            CachedElementGenerationGuid = OwnerObject->GetElementGenerationGuid();
        }
    }

    return CachedTag;
};
