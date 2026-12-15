// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Undo/OdysseyVectorUndoSegmentReshape.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorLayer.h"

FOdysseyVectorUndoSegmentReshape::~FOdysseyVectorUndoSegmentReshape()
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

FOdysseyVectorUndoSegmentReshape::FOdysseyVectorUndoSegmentReshape( FOdysseyVectorGroupPaint* iScene )
    : FOdysseyVectorUndo( iScene->GetLayer() )
{
}

FOdysseyVectorUndoSegmentReshape::FOdysseyVectorUndoSegmentReshape( FOdysseyVectorGroupPaint* iScene
                                                                  , const TArray<FOdysseyVectorVertex*>& iVertexArray )
    : FOdysseyVectorUndo( iScene->GetLayer() )
{
    TArray<FOdysseyVectorSegment*> segmentArray;

    FOdysseyVectorVertex::ArrayToSegmentArray( iVertexArray, segmentArray );

    mVertexSnapshotArray.Reserve( iVertexArray.Num() );

    for( int i = 0; i < iVertexArray.Num(); i++ )
    {
        mVertexSnapshotArray.Add( FSnapshotVertex( iVertexArray[i]
                                                        , FSnapshotFlags::ALL
                                                        , eSnapshotState::Initial ) );
    }

    RecordSegment( segmentArray );
}

FOdysseyVectorUndoSegmentReshape::FOdysseyVectorUndoSegmentReshape( FOdysseyVectorGroupPaint* iScene
                                                                  , const TArray<FOdysseyVectorSegment*>& iSegmentArray )
    : FOdysseyVectorUndo( iScene->GetLayer() )
{
    RecordSegment( iSegmentArray );
}


void
FOdysseyVectorUndoSegmentReshape::RecordVertex( FOdysseyVectorVertex* iVertex )
{
    FOdysseyVectorSegment* segment[2] = { iVertex->GetFirstSegment()
                                        , iVertex->GetLastSegment() };

    mVertexSnapshotArray.Add( FSnapshotVertex( iVertex
                                             , FSnapshotFlags::ALL
                                             , eSnapshotState::Initial ) );

    // record segment for undos first
    if( segment[0] && HasSegment( segment[0] ) == false )
    {
        RecordSegment( segment[0] );
    }

    if( segment[1] && HasSegment( segment[1] ) == false )
    {
        RecordSegment( segment[1] );
    }
}

void
FOdysseyVectorUndoSegmentReshape::RecordSegment( const TArray<FOdysseyVectorSegment*>& iSegmentArray )
{
    mCubicSegmentSnapshotArray.Reserve( iSegmentArray.Num() );

    for( int i = 0; i < iSegmentArray.Num(); i++ )
    {
        if( iSegmentArray[i]->GetClass() == FOdysseyVectorSegmentCubic::StaticClass() )
        {
            FOdysseyVectorSegmentCubic* cubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(iSegmentArray[i]);

            mCubicSegmentSnapshotArray.Add( FSnapshotSegmentCubic( cubicSegment
                                                                 , FSnapshotFlags::ALL
                                                                 , eSnapshotState::Initial ) );
        }
    }
}

void
FOdysseyVectorUndoSegmentReshape::RecordSegment( FOdysseyVectorSegment* iSegment )
{
    if( iSegment->GetClass() == FOdysseyVectorSegmentCubic::StaticClass() )
    {
        FOdysseyVectorSegmentCubic* cubicSegment = static_cast<FOdysseyVectorSegmentCubic*>(iSegment);

        mCubicSegmentSnapshotArray.Add( FSnapshotSegmentCubic( cubicSegment
                                                             , FSnapshotFlags::ALL
                                                             , eSnapshotState::Initial ) );
    }
}

bool
FOdysseyVectorUndoSegmentReshape::HasVertex( FOdysseyVectorVertex* iVertex )
{
    for( int i = 0; i < mVertexSnapshotArray.Num(); i++ )
    {
        if( mVertexSnapshotArray[i].GetVertex() == iVertex )
        {
            return true;
        }
    }

    return false;
}

bool
FOdysseyVectorUndoSegmentReshape::HasSegment( FOdysseyVectorSegment* iSegment )
{
    for( int i = 0; i < mCubicSegmentSnapshotArray.Num(); i++ )
    {
        if( mCubicSegmentSnapshotArray[i].GetCubicSegment() == iSegment )
        {
            return true;
        }
    }

    return false;
}

void
FOdysseyVectorUndoSegmentReshape::Apply( UObject* iIgnored )
{
    // call method from base class
    FOdysseyVectorUndo::Apply( iIgnored );

    for( FSnapshotVertex& vertexSnapshot : mVertexSnapshotArray )
    {
        vertexSnapshot.LoadState( eSnapshotState::Altered );
    }

    for( FSnapshotSegmentCubic& cubicSegmentSnapshot : mCubicSegmentSnapshotArray )
    {
        cubicSegmentSnapshot.LoadState( eSnapshotState::Altered );
    }

    // Update vector scenes and call callbacks if any (for refreshing GUI e.g)
    Update();
}

void
FOdysseyVectorUndoSegmentReshape::Revert( UObject* iIgnored )
{
    // call method from base class
    FOdysseyVectorUndo::Revert( iIgnored );

    // remember altered state
    for( FSnapshotVertex& vertexSnapshot : mVertexSnapshotArray )
    {
        vertexSnapshot.RecordState( eSnapshotState::Altered );
    }

    for( FSnapshotSegmentCubic& cubicSegmentSnapshot : mCubicSegmentSnapshotArray )
    {
        cubicSegmentSnapshot.RecordState( eSnapshotState::Altered );
    }


    // restore initial state
    for( int i = 0; i < mVertexSnapshotArray.Num(); i++ )
    {
        mVertexSnapshotArray[i].LoadState( eSnapshotState::Initial );
    }

    for( int i = 0; i < mCubicSegmentSnapshotArray.Num(); i++ )
    {
        mCubicSegmentSnapshotArray[i].LoadState( eSnapshotState::Initial );
    }

    // Update vector scenes and call callbacks if any (for refreshing GUI e.g)
    Update();
}

/** Describes this change (for debugging) */
FString
FOdysseyVectorUndoSegmentReshape::ToString() const
{
    return FString("FOdysseyVectorUndoSegmentReshape");
}
