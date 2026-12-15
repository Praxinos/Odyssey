// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Undo/OdysseyVectorUndoPathExtend.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorLayer.h"

FOdysseyVectorUndoPathExtend::~FOdysseyVectorUndoPathExtend()
{
    if( mApplied )
    {
        // nothing to do
    }
    else
    {
        // Free vertices that were undone
        for( int i = 0; i < mAddedVertexArray.Num(); i++ )
        {
            delete mAddedVertexArray[i];
        }

        // Free segments that were undone
        for( int i = 0; i < mAddedSegmentArray.Num(); i++ )
        {
            delete mAddedSegmentArray[i];
        }
    }

    mAddedVertexArray.Empty();
    mAddedSegmentArray.Empty();
}

FOdysseyVectorUndoPathExtend::FOdysseyVectorUndoPathExtend( FOdysseyVectorGroupPaint* iScene
                                                          , FOdysseyVectorPath* iPath )
    : FOdysseyVectorUndo( iScene->GetLayer() )
    , mPath( iPath )
{
}

void
FOdysseyVectorUndoPathExtend::RecordSegment( FOdysseyVectorSegment* iNewSegment
                                           , FOdysseyVectorVertex* iNewVertex )
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyVectorUndoPathExtend::RecordSegment);
    mAddedSegmentArray.Add( iNewSegment );

    if( iNewVertex )
    {
        mAddedVertexArray.Add( iNewVertex );
    }
}

void
FOdysseyVectorUndoPathExtend::Apply( UObject* iIgnored )
{
    // call method from base class
    FOdysseyVectorUndo::Apply( iIgnored );

    for( int i = 0; i < mAddedVertexArray.Num(); i++ )
    {
        mPath->AddVertex( mAddedVertexArray[i] );
    }

    for( int i = 0; i < mAddedSegmentArray.Num(); i++ )
    {
        mPath->AddSegment( mAddedSegmentArray[i] );
    }

    // Update vector scenes and call callbacks if any (for refreshing GUI e.g)
    Update();
}

void
FOdysseyVectorUndoPathExtend::Revert( UObject* iIgnored )
{
    // call method from base class
    FOdysseyVectorUndo::Revert( iIgnored );

    for( int i = 0; i < mAddedSegmentArray.Num(); i++ )
    {
        mPath->RemoveSegment( mAddedSegmentArray[i] );
    }

    for( int i = 0; i < mAddedVertexArray.Num(); i++ )
    {
        mPath->RemoveVertex( mAddedVertexArray[i] );
    }

    // Update vector scenes and call callbacks if any (for refreshing GUI e.g)
    Update();
}

/** Describes this change (for debugging) */
FString
FOdysseyVectorUndoPathExtend::ToString() const
{
    return FString("FOdysseyVectorUndoPathExtend");
}
