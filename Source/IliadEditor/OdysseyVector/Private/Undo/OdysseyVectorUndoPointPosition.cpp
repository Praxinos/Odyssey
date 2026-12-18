// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Undo/OdysseyVectorUndoPointPosition.h"
#include "OdysseyVectorHandleSegment.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorLayer.h"

FOdysseyVectorUndoPointPosition::~FOdysseyVectorUndoPointPosition()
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

FOdysseyVectorUndoPointPosition::FOdysseyVectorUndoPointPosition( FOdysseyVectorGroupPaint* iScene
                                                                , TArray<FOdysseyVectorPoint*>& iPointArray )
    : FOdysseyVectorUndo( iScene->GetLayer() )
{
    mPointSnapshotBuffer.Reserve( iPointArray.Num() );

    for( int i = 0; i < iPointArray.Num(); i++ )
    {
        mPointSnapshotBuffer.Emplace( iPointArray[i]
                                    , FSnapshotFlags::ALL
                                    , eSnapshotState::Initial );
    }
}

FOdysseyVectorUndoPointPosition::FOdysseyVectorUndoPointPosition( FOdysseyVectorGroupPaint* iScene
                                                                , TArray<FOdysseyVectorVertex*>& iVertexArray
                                                                , TArray<FOdysseyVectorHandleSegment*>& iHandleArray )
    : FOdysseyVectorUndo( iScene->GetLayer() )
{
    mPointSnapshotBuffer.Reserve( iVertexArray.Num() + iHandleArray.Num() );

    for( int i = 0; i < iVertexArray.Num(); i++ )
    {
        mPointSnapshotBuffer.Emplace( iVertexArray[i]
                                    , FSnapshotFlags::ALL
                                    , eSnapshotState::Initial );
    }

    for( int i = 0; i < iHandleArray.Num(); i++ )
    {
        mPointSnapshotBuffer.Emplace( iHandleArray[i]
                                    , FSnapshotFlags::ALL
                                    , eSnapshotState::Initial );
    }
}

FOdysseyVectorUndoPointPosition::FOdysseyVectorUndoPointPosition( FOdysseyVectorGroupPaint* iScene
                                                                , FOdysseyVectorPoint* iPoint )
    : FOdysseyVectorUndo( iScene->GetLayer() )
{
    mPointSnapshotBuffer.Emplace( iPoint
                                , FSnapshotFlags::ALL
                                , eSnapshotState::Initial );
}

void
FOdysseyVectorUndoPointPosition::Apply( UObject* iIgnored )
{
    // call method from base class
    FOdysseyVectorUndo::Apply( iIgnored );

    for( int i = 0; i < mPointSnapshotBuffer.Num(); i++ )
    {
        mPointSnapshotBuffer[i].LoadState( eSnapshotState::Altered );
    }

    // Update vector scenes and call callbacks if any (for refreshing GUI e.g)
    Update();
}

void
FOdysseyVectorUndoPointPosition::Revert( UObject* iIgnored )
{
    // call method from base class
    FOdysseyVectorUndo::Revert( iIgnored );

    for( int i = 0; i < mPointSnapshotBuffer.Num(); i++ )
    {
        mPointSnapshotBuffer[i].RecordState( eSnapshotState::Altered );
    }

    for( int i = 0; i < mPointSnapshotBuffer.Num(); i++ )
    {
        mPointSnapshotBuffer[i].LoadState( eSnapshotState::Initial );
    }

    // Update vector scenes and call callbacks if any (for refreshing GUI e.g)
    Update();
}

/** Describes this change (for debugging) */
FString
FOdysseyVectorUndoPointPosition::ToString() const
{
    return FString("FOdysseyVectorUndoPointPosition");
}
