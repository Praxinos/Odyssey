// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorSegmentExtended.h"
#include "OdysseyVectorPath.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVector.h"

FOdysseyVectorSegmentExtended::~FOdysseyVectorSegmentExtended()
{

}

FOdysseyVectorSegmentExtended::FOdysseyVectorSegmentExtended( FOdysseyVectorObject* iOwner
                                                            , FOdysseyVectorVertex* iPoint0
                                                            , FOdysseyVectorVertex* iPoint1
                                                            , bool iNeedsWidth )
    : FOdysseyVectorSegment( iOwner, iPoint0, iPoint1, iNeedsWidth )
{
    mIsInvalidated = false;

    mLength = FVector2D( mPoint[1]->GetPosition() - mPoint[0]->GetPosition() ).Length();

    mFractionCache.Empty();
    mFractionCache.Emplace( GetVertex(0), 0.0f, GetVertex(1), 1.0f, mLength );
}

bool
FOdysseyVectorSegmentExtended::HasBaseClass( uint32 iBaseClassID )
{
    if( mStaticClass == iBaseClassID )
    {
        return true;
    }

    return FOdysseyVectorSegment::HasBaseClass( iBaseClassID );
}

void
FOdysseyVectorSegmentExtended::DrawStructure( BLContext* iBLContext
                                            , FOdysseyVectorObject* iParentObject
                                            , bool iWorld )
{
    BLMatrix2D& worldMatrix = iParentObject->GetWorldMatrix();
    FVector2D vertex0Coords = GetVertex(0)->GetPosition();
    FVector2D vertex1Coords = GetVertex(1)->GetPosition();
    BLPoint point0 = iWorld ? worldMatrix.map_point( vertex0Coords.X, vertex0Coords.Y ) : BLPoint( vertex0Coords.X, vertex0Coords.Y );
    BLPoint point1 = iWorld ? worldMatrix.map_point( vertex1Coords.X, vertex1Coords.Y ) : BLPoint( vertex1Coords.X, vertex1Coords.Y );
    BLPath path;

    path.move_to( point0 );
    path.line_to( point1 );

    iBLContext->stroke_path( path );
}
