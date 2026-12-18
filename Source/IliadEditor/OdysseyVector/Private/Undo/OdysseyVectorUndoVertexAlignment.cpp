// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Undo/OdysseyVectorUndoVertexAlignment.h"
#include "OdysseyVectorSegmentCubic.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorLayer.h"

FOdysseyVectorUndoVertexAlignment::~FOdysseyVectorUndoVertexAlignment()
{
    if( mApplied )
    {
        // nothing to do
    }
    else
    {
        // nothing to do
    }
}

FOdysseyVectorUndoVertexAlignment::FOdysseyVectorUndoVertexAlignment( FOdysseyVectorGroupPaint* iScene
                                                                    , const TArray<FOdysseyVectorVertex*>& iAlignedVertexArray )
    : FOdysseyVectorUndo( iScene->GetLayer() )
{
    TArray<FOdysseyVectorSegment*> segmentArray;

    //------ Backup vertex alignment flag part ---------//

    mVertexSnapshotBuffer.Reserve( iAlignedVertexArray.Num() );

    for( FOdysseyVectorVertex* vertex : iAlignedVertexArray )
    {
        mVertexSnapshotBuffer.Emplace( vertex
                                     , FSnapshotFlags::Point::Vertex::ALIGNMENT
                                     , eSnapshotState::Initial );
    }

    //------ Backup segment handles part ---------//

    FOdysseyVectorVertex::ArrayToSegmentArray( iAlignedVertexArray, segmentArray );

    mCubicSegmentSnapshotBuffer.Reserve( segmentArray.Num() );

    for( FOdysseyVectorSegment* segment : segmentArray )
    {
        if( segment->HasBaseClass( FOdysseyVectorSegmentCubic::StaticClass() ) )
        {
            FOdysseyVectorSegmentCubic* cubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(segment);

            mCubicSegmentSnapshotBuffer.Emplace( cubicSegment
                                               , FSnapshotFlags::Segment::Cubic::HANDLES
                                               , eSnapshotState::Initial );
        }
    }
}

void
FOdysseyVectorUndoVertexAlignment::Apply( UObject* iIgnored )
{
    // call method from base class
    FOdysseyVectorUndo::Apply( iIgnored );

    for( FSnapshotVertex& vertexSnapshot : mVertexSnapshotBuffer )
    {
        vertexSnapshot.LoadState( eSnapshotState::Altered );
    }

    for( FSnapshotSegmentCubic& cubicSegmentsnapshot : mCubicSegmentSnapshotBuffer )
    {
        cubicSegmentsnapshot.LoadState( eSnapshotState::Altered );
    }

    // Update vector scenes and call callbacks if any (for refreshing GUI e.g)
    Update();
}

void
FOdysseyVectorUndoVertexAlignment::Revert( UObject* iIgnored )
{
    // call method from base class
    FOdysseyVectorUndo::Revert( iIgnored );

    // remember altered state
    for( FSnapshotVertex& vertexSnapshot : mVertexSnapshotBuffer )
    {
        vertexSnapshot.RecordState( eSnapshotState::Altered );
    }

    for( FSnapshotSegmentCubic& cubicSegmentSnapshot : mCubicSegmentSnapshotBuffer )
    {
        cubicSegmentSnapshot.RecordState( eSnapshotState::Altered );
    }


    // restore initial state
    for( FSnapshotVertex& vertexSnapshot : mVertexSnapshotBuffer )
    {
        vertexSnapshot.LoadState( eSnapshotState::Initial );
    }

    for( FSnapshotSegmentCubic& cubicSegmentSnapshot : mCubicSegmentSnapshotBuffer )
    {
        cubicSegmentSnapshot.LoadState( eSnapshotState::Initial );
    }

    // Update vector scenes and call callbacks if any (for refreshing GUI e.g)
    Update();
}

/** Describes this change (for debugging) */
FString
FOdysseyVectorUndoVertexAlignment::ToString() const
{
    return FString("FOdysseyVectorUndoVertexAlignment");
}
