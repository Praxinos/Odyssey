// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Undo/OdysseyVectorUndoTagRemove.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorTag.h"
#include "OdysseyVectorLayer.h"

FOdysseyVectorUndoTagRemove::~FOdysseyVectorUndoTagRemove()
{
    if( mApplied )
    {
        for( FOdysseyVectorTag* tag : mTagArray )
        {
            delete tag;
        }
    }
    else
    {
        // nothing to do
    }
}

FOdysseyVectorUndoTagRemove::FOdysseyVectorUndoTagRemove( FOdysseyVectorGroupPaint* iScene
                                                        , FOdysseyVectorTag* iTag )
    : FOdysseyVectorUndo( iScene->GetLayer() )
{
    mTagArray.Add( iTag );
}

FOdysseyVectorUndoTagRemove::FOdysseyVectorUndoTagRemove( FOdysseyVectorGroupPaint* iScene
                                                        , const TArray<FOdysseyVectorTag*>& iTagArray )
    : FOdysseyVectorUndo( iScene->GetLayer() )
    , mTagArray( iTagArray )
{
}

void
FOdysseyVectorUndoTagRemove::Apply( UObject* iIgnored )
{
    // call method from base class
    FOdysseyVectorUndo::Apply( iIgnored );

    for( FOdysseyVectorTag* tag : mTagArray )
    {
        tag->GetOwner()->RemoveTag( tag );
    }

    // Update vector scenes and call callbacks if any (for refreshing GUI e.g)
    Update();
}

void
FOdysseyVectorUndoTagRemove::Revert( UObject* iIgnored )
{
    // call method from base class
    FOdysseyVectorUndo::Revert( iIgnored );

    for( FOdysseyVectorTag* tag : mTagArray )
    {
        tag->GetOwner()->AddTag( tag );
    }

    // Update vector scenes and call callbacks if any (for refreshing GUI e.g)
    Update();
}

/** Describes this change (for debugging) */
FString
FOdysseyVectorUndoTagRemove::ToString() const
{
    return FString("FOdysseyVectorUndoTagRemove");
}
