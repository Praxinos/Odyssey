// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Undo/OdysseyVectorUndoObjectAdd.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorLayer.h"

FOdysseyVectorUndoObjectAdd::~FOdysseyVectorUndoObjectAdd()
{
    if( mApplied )
    {
        // nothing to do
    }
    else
    {
        for( int i = 0; i < mObjectArray.Num(); i++ )
        {
            delete mObjectArray[i];
        }
    }
}

FOdysseyVectorUndoObjectAdd::FOdysseyVectorUndoObjectAdd( FOdysseyVectorGroupPaint* iScene
                                                        , FOdysseyVectorObject* iObject )
    : FOdysseyVectorUndo( iScene->GetLayer() )
    , mScene ( iScene )
{
    mObjectArray.Add( iObject );
}

FOdysseyVectorUndoObjectAdd::FOdysseyVectorUndoObjectAdd( FOdysseyVectorGroupPaint* iScene
                                                        , TArray<FOdysseyVectorObject*>& iObjectList )
    : FOdysseyVectorUndo( iScene->GetLayer() )
    , mScene ( iScene )
{
    for( FOdysseyVectorObject* object : iObjectList )
    {
        mObjectArray.Add( object );
    }
}

void
FOdysseyVectorUndoObjectAdd::Apply( UObject* iIgnored )
{
    // call method from base class
    FOdysseyVectorUndo::Apply( iIgnored );

    for( int i = 0; i < mObjectArray.Num(); i++ )
    {
        mParentArray[i]->AppendChild( mObjectArray[i] );
    }

    // Update vector scenes and call callbacks if any (for refreshing GUI e.g)
    Update();
}

void
FOdysseyVectorUndoObjectAdd::Revert( UObject* iIgnored )
{
    // call method from base class
    FOdysseyVectorUndo::Revert( iIgnored );

    if( mObjectArray.Num() )
    {
        mParentArray.SetNumZeroed( mObjectArray.Num() );

        for( int i = 0; i < mObjectArray.Num(); i++ )
        {
            mParentArray[i] = mObjectArray[i]->GetParent();

            mParentArray[i]->RemoveChild( mObjectArray[i] );
        }
    }

    mScene->GetCell()->ClearObjectSelection();

    // Update vector scenes and call callbacks if any (for refreshing GUI e.g)
    Update();
}

/** Describes this change (for debugging) */
FString
FOdysseyVectorUndoObjectAdd::ToString() const
{
    return FString("FOdysseyVectorUndoObjectAdd");
}
