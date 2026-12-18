// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include <blend2d.h>
#include <Core/Core.h>
#include <Image/Block.h>
#include "Undo/OdysseyVectorUndo.h"
#include "OdysseyVectorObject.h"
#include "OdysseyVectorPoint.h"

class FOdysseyVectorHandleSegment;

class ODYSSEYVECTOR_API FOdysseyVectorUndoPointPosition : public FOdysseyVectorUndo
{
    public:
        ~FOdysseyVectorUndoPointPosition();
        FOdysseyVectorUndoPointPosition( FOdysseyVectorGroupPaint* iScene
                                       , TArray<FOdysseyVectorVertex*>& iVertexArray
                                       , TArray<FOdysseyVectorHandleSegment*>& iHandleArray );
        FOdysseyVectorUndoPointPosition( FOdysseyVectorGroupPaint* iScene
                                       , TArray<FOdysseyVectorPoint*>& iPointArray );
        FOdysseyVectorUndoPointPosition( FOdysseyVectorGroupPaint* iScene
                                       , FOdysseyVectorPoint* iPoint );

        /** Called when redoing */
        virtual void Apply( UObject* iIgnored ) override;

        /** called when undoing */
        virtual void Revert( UObject* iIgnored ) override;

        /** Describes this change (for debugging) */
        virtual FString ToString() const override;

    private:
        TArray<FSnapshotPoint> mPointSnapshotBuffer;
};
