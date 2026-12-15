// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Undo/OdysseyVectorUndoPathAlter.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorLayer.h"

FOdysseyVectorUndoPathAlter::~FOdysseyVectorUndoPathAlter()
{
    if( mApplied )
    {
        // Free paths
        for( int i = 0; i < mRemovedPathArray.Num(); i++ )
        {
            delete mRemovedPathArray[i];
        }

        // Free vertices
        for( int i = 0; i < mRemovedVertexArray.Num(); i++ )
        {
            delete mRemovedVertexArray[i];
        }

        // Free segments
        for( int i = 0; i < mRemovedSegmentArray.Num(); i++ )
        {
            delete mRemovedSegmentArray[i];
        }
    }
    else
    {
        // Free paths that were undone
        for( int i = 0; i < mAddedPathArray.Num(); i++ )
        {
            delete mAddedPathArray[i];
        }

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

    mRemovedPathArray.Empty();
    mRemovedVertexArray.Empty();
    mRemovedSegmentArray.Empty();
    mAddedPathArray.Empty();
    mAddedVertexArray.Empty();
    mAddedSegmentArray.Empty();
}

FOdysseyVectorUndoPathAlter::FOdysseyVectorUndoPathAlter( FOdysseyVectorGroupPaint* iScene
                                                        , FOdysseyVectorVertex* iRemovedVertex
                                                        , FOdysseyVectorSegment* iRemovedSegment
                                                        , FOdysseyVectorVertex* iAddedVertex
                                                        , FOdysseyVectorSegment* iAddedSegment )
    : FOdysseyVectorUndo( iScene->GetLayer() )
{
    if( iRemovedVertex )
        mRemovedVertexArray.Add( iRemovedVertex );

    if( iRemovedSegment )
        mRemovedSegmentArray.Add( iRemovedSegment );

    if( iAddedVertex )
        mAddedVertexArray.Add( iAddedVertex );

    if( iAddedSegment )
        mAddedSegmentArray.Add( iAddedSegment );
}

FOdysseyVectorUndoPathAlter::FOdysseyVectorUndoPathAlter( FOdysseyVectorGroupPaint* iScene
                                                        , TArray<FOdysseyVectorPath*>& iRemovedPathArray
                                                        , TArray<FOdysseyVectorVertex*>& iRemovedVertexArray
                                                        , TArray<FOdysseyVectorSegment*>& iRemovedSegmentArray
                                                        , TArray<FOdysseyVectorPath*>& iAddedPathArray
                                                        , TArray<FOdysseyVectorVertex*>& iAddedVertexArray
                                                        , TArray<FOdysseyVectorSegment*>& iAddedSegmentArray )
    : FOdysseyVectorUndoPathAlter( iScene, iAddedPathArray, iAddedVertexArray, iAddedSegmentArray )
{
    mRemovedPathArray = iRemovedPathArray;
    mRemovedVertexArray = iRemovedVertexArray;
    mRemovedSegmentArray = iRemovedSegmentArray;
}

FOdysseyVectorUndoPathAlter::FOdysseyVectorUndoPathAlter( FOdysseyVectorGroupPaint* iScene
                                                        , TArray<FOdysseyVectorPath*>& iAddedPathArray
                                                        , TArray<FOdysseyVectorVertex*>& iAddedVertexArray
                                                        , TArray<FOdysseyVectorSegment*>& iAddedSegmentArray )
    : FOdysseyVectorUndo( iScene->GetLayer() )
{
    mAddedPathArray = iAddedPathArray;
    mAddedVertexArray = iAddedVertexArray;
    mAddedSegmentArray = iAddedSegmentArray;
}

void
FOdysseyVectorUndoPathAlter::Apply( UObject* iIgnored )
{
    // call method from base class
    FOdysseyVectorUndo::Apply( iIgnored );

    for( int i = 0; i < mRemovedSegmentArray.Num(); i++ )
    {
        mRemovedSegmentArray[i]->GetOwnerAsPath()->RemoveSegment( mRemovedSegmentArray[i] );
    }

    for( int i = 0; i < mRemovedVertexArray.Num(); i++ )
    {
        mRemovedVertexArray[i]->GetOwnerAsPath()->RemoveVertex( mRemovedVertexArray[i] );
    }

    for( int i = 0; i < mRemovedPathArray.Num(); i++ )
    {
        mRemovedPathArray[i]->GetParent()->RemoveChild( mRemovedPathArray[i] );
    }


    for( int i = 0; i < mAddedPathArray.Num(); i++ )
    {
        mAddedPathArray[i]->GetOldParent()->AppendChild( mAddedPathArray[i] );
    }

    for( int i = 0; i < mAddedVertexArray.Num(); i++ )
    {
        mAddedVertexArray[i]->GetOwnerAsPath()->AddVertex( mAddedVertexArray[i] );
    }

    for( int i = 0; i < mAddedSegmentArray.Num(); i++ )
    {
        mAddedSegmentArray[i]->GetOwnerAsPath()->AddSegment( mAddedSegmentArray[i] );
    }

    // Update vector scenes and call callbacks if any (for refreshing GUI e.g)
    Update();
}

void
FOdysseyVectorUndoPathAlter::Revert( UObject* iIgnored )
{
    // call method from base class
    FOdysseyVectorUndo::Revert( iIgnored );

    for( int i = 0; i < mRemovedPathArray.Num(); i++ )
    {
        mRemovedPathArray[i]->GetOldParent()->AppendChild( mRemovedPathArray[i] );
    }

    for( int i = 0; i < mRemovedVertexArray.Num(); i++ )
    {
        mRemovedVertexArray[i]->GetOwnerAsPath()->AddVertex( mRemovedVertexArray[i] );
    }

    for( int i = 0; i < mRemovedSegmentArray.Num(); i++ )
    {
        mRemovedSegmentArray[i]->GetOwnerAsPath()->AddSegment( mRemovedSegmentArray[i] );
    }


    for( int i = 0; i < mAddedSegmentArray.Num(); i++ )
    {
        mAddedSegmentArray[i]->GetOwnerAsPath()->RemoveSegment( mAddedSegmentArray[i] );
    }

    for( int i = 0; i < mAddedVertexArray.Num(); i++ )
    {
        mAddedVertexArray[i]->GetOwnerAsPath()->RemoveVertex( mAddedVertexArray[i] );
    }

    for( int i = 0; i < mAddedPathArray.Num(); i++ )
    {
        mAddedPathArray[i]->GetParent()->RemoveChild( mAddedPathArray[i] );
    }

    // Update vector scenes and call callbacks if any (for refreshing GUI e.g)
    Update();
}

/** Describes this change (for debugging) */
FString
FOdysseyVectorUndoPathAlter::ToString() const
{
    return FString("FOdysseyVectorUndoPathAlter");
}
