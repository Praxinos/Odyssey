// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include <blend2d.h>
#include <Core/Core.h>
#include <Image/Block.h>
#include "Undo/OdysseyVectorUndoPathAlter.h"

class ODYSSEYVECTOR_API FOdysseyVectorUndoPathStitch : public FOdysseyVectorUndoPathAlter
{
    public:
        ~FOdysseyVectorUndoPathStitch();
        FOdysseyVectorUndoPathStitch( FOdysseyVectorGroupPaint* iScene
                                    , TArray<FOdysseyVectorPath*>& iRemovedPathArray
                                    , TArray<FOdysseyVectorVertex*>& iRemovedVertexArray
                                    , TArray<FOdysseyVectorSegment*>& iRemovedSegmentArray
                                    , TArray<FOdysseyVectorPath*>& iAddedPathArray
                                    , TArray<FOdysseyVectorVertex*>& iAddedVertexArray
                                    , TArray<FOdysseyVectorSegment*>& iAddedSegmentArray
                                    , TArray<FOdysseyVectorVertex*>& iMergedVertexArray
                                    , TArray<FOdysseyVectorSegment*>& iMergedSegmentArray );

        /** Called when redoing */
        virtual void Apply( UObject* iIgnored ) override;

        /** called when undoing */
        virtual void Revert( UObject* iIgnored ) override;

        /** Describes this change (for debugging) */
        virtual FString ToString() const override;

    private:
        //FOdysseyVectorPath* mPath;
        //FOdysseyVectorPath* mMergedPath;
        TArray<FOdysseyVectorVertex*> mMergedVertexArray;
        TArray<FOdysseyVectorSegment*> mMergedSegmentArray;
};
