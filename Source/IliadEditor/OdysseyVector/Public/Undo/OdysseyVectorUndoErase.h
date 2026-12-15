// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include <blend2d.h>
#include <Core/Core.h>
#include <Image/Block.h>
#include "Undo/OdysseyVectorUndo.h"
#include "OdysseyVectorObject.h"
#include "OdysseyVectorGroupPaint.h"

class ODYSSEYVECTOR_API FOdysseyVectorUndoErase : public FOdysseyVectorUndo
{
    public:
        ~FOdysseyVectorUndoErase();
        FOdysseyVectorUndoErase( FOdysseyVectorGroupPaint* iScene
                               , TArray<FOdysseyVectorObject*>& iAddedObjectArray
                               , TArray<FOdysseyVectorVertex*>& iAddedVertexArray
                               , TArray<FOdysseyVectorSegment*>& iAddedSegmentArray
                               , TArray<FOdysseyVectorObject*>& iRemovedObjectArray
                               , TArray<FOdysseyVectorVertex*>& iRemovedVertexArray
                               , TArray<FOdysseyVectorSegment*>& iRemovedSegmentArray );

        /** Called when redoing */
        virtual void Apply( UObject* iIgnored ) override;

        /** called when undoing */
        virtual void Revert( UObject* iIgnored ) override;

        /** Describes this change (for debugging) */
        virtual FString ToString() const override;

    private:
        TArray<FOdysseyVectorObject*> mAddedObjectArray;
        TArray<FOdysseyVectorVertex*> mAddedVertexArray;
        TArray<FOdysseyVectorSegment*> mAddedSegmentArray;
        TArray<FOdysseyVectorObject*> mRemovedObjectArray;
        TArray<FOdysseyVectorVertex*> mRemovedVertexArray;
        TArray<FOdysseyVectorSegment*> mRemovedSegmentArray;
        FSnapshotCell mCellSnapshot;
};
