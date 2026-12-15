// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Undo/OdysseyVectorUndoPathStitch.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorLayer.h"

FOdysseyVectorUndoPathStitch::~FOdysseyVectorUndoPathStitch()
{
    if( mApplied )
    {
        // nothing to do
    }
    else
    {
        for( int i = 0; i < mMergedSegmentArray.Num(); i++ )
        {
            //if(
            delete mMergedSegmentArray[i];
        }

        for( int i = 0; i < mMergedVertexArray.Num(); i++ )
        {
            delete mMergedVertexArray[i];
        }
    }

    mMergedVertexArray.Empty();
    mMergedSegmentArray.Empty();
}

FOdysseyVectorUndoPathStitch::FOdysseyVectorUndoPathStitch( FOdysseyVectorGroupPaint* iScene
                                                          , TArray<FOdysseyVectorPath*>& iRemovedPathArray
                                                          , TArray<FOdysseyVectorVertex*>& iRemovedVertexArray
                                                          , TArray<FOdysseyVectorSegment*>& iRemovedSegmentArray
                                                          , TArray<FOdysseyVectorPath*>& iAddedPathArray
                                                          , TArray<FOdysseyVectorVertex*>& iAddedVertexArray
                                                          , TArray<FOdysseyVectorSegment*>& iAddedSegmentArray
                                                          , TArray<FOdysseyVectorVertex*>& iMergedVertexArray
                                                          , TArray<FOdysseyVectorSegment*>& iMergedSegmentArray )
    : FOdysseyVectorUndoPathAlter( iScene
                                 , iRemovedPathArray
                                 , iRemovedVertexArray
                                 , iRemovedSegmentArray
                                 , iAddedPathArray
                                 , iAddedVertexArray
                                 , iAddedSegmentArray )
{
    mMergedVertexArray = iMergedVertexArray;
    mMergedSegmentArray = iMergedSegmentArray;
}

void
FOdysseyVectorUndoPathStitch::Apply( UObject* iIgnored )
{
    for( int i = 0; i < mMergedVertexArray.Num(); i++ )
    {
        mMergedVertexArray[i]->GetOwnerAsPath()->AddVertex( mMergedVertexArray[i] );
    }

    for( int i = 0; i < mMergedSegmentArray.Num(); i++ )
    {
        mMergedSegmentArray[i]->GetOwnerAsPath()->AddSegment( mMergedSegmentArray[i] );

        //mMergedSegmentArray[i]->Invalidate();
    }

    FOdysseyVectorUndoPathAlter::Apply( iIgnored );

    // Update vector scenes and call callbacks if any (for refreshing GUI e.g)
    Update();
}

void
FOdysseyVectorUndoPathStitch::Revert( UObject* iIgnored )
{
    FOdysseyVectorUndoPathAlter::Revert( iIgnored );

    for( int i = 0; i < mMergedSegmentArray.Num(); i++ )
    {
        mMergedSegmentArray[i]->GetOwnerAsPath()->RemoveSegment( mMergedSegmentArray[i] );
    }

    for( int i = 0; i < mMergedVertexArray.Num(); i++ )
    {
        mMergedVertexArray[i]->GetOwnerAsPath()->RemoveVertex( mMergedVertexArray[i] );
    }

    // Update vector scenes and call callbacks if any (for refreshing GUI e.g)
    Update();
}

/** Describes this change (for debugging) */
FString
FOdysseyVectorUndoPathStitch::ToString() const
{
    return FString("FOdysseyVectorUndoPathStitch");
}
