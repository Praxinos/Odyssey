// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include <blend2d.h>
#include <Core/Core.h>
#include <Image/Block.h>
#include <mutex>

#include "OdysseyVectorObjectEnums.h"

class FOdysseyVectorObject;
class FOdysseyVectorGroupPaint;
class FOdysseyVectorLayer;
class FOdysseyVectorEngine;
class FOdysseyVectorCell;
struct FOdysseyVectorObjectInvalidationFlags;

/** Invalidation flags of a tag, each type of tag derives its own flags */
struct ODYSSEYVECTOR_API FOdysseyVectorTagInvalidationFlags
{
public:
    static const uint32 StaticClass() { return 0x51d6ff88; }; // value is crc32 FOdysseyVectorTagInvalidationFlags
    virtual uint32 GetClass() { return StaticClass(); };
    virtual bool HasBaseClass( uint32 BaseClass ) const;

public:
    virtual FOdysseyVectorTagInvalidationFlags& AND( const FOdysseyVectorTagInvalidationFlags& RHS );
    virtual FOdysseyVectorTagInvalidationFlags& OR( const FOdysseyVectorTagInvalidationFlags& RHS );
    virtual FOdysseyVectorTagInvalidationFlags& SetAll();
    virtual FOdysseyVectorTagInvalidationFlags& Clear();
    virtual bool HasAny();
};

class ODYSSEYVECTOR_API FOdysseyVectorTag
{
    private:
        static const uint32 mStaticClass = 0xcd382614; // value is crc32 FOdysseyVectorTag

    public:
        static uint32 StaticClass() { return mStaticClass; };
        virtual uint32 GetClass() { return mStaticClass; };

        virtual ~FOdysseyVectorTag();
        FOdysseyVectorTag( FOdysseyVectorObject* iOwnerObject );
        virtual void Draw( BLContext* iBLContext
                         , FOdysseyVectorEngine* iEngine
                         , const FBox2D& iInvalidationArea
                         , double iAncestorsOpacity
                         , uint64 iDrawingFlags ) = 0;
        // when drawn as a shared tag
        virtual void Draw( FOdysseyVectorCell* iCurrentCell
                         , BLContext* iBLContext
                         , FOdysseyVectorEngine* iEngine
                         , const FBox2D& iInvalidationArea
                         , double iAncestorsOpacity
                         , uint64 iDrawingFlags ) = 0;
        virtual void Update( EOdysseyVectorUpdateFlags InUpdateFlags
                           , const FOdysseyVectorObjectInvalidationFlags& iOwnerInvalidationFlags ) = 0;
        virtual void UpdateMatrix() = 0;
        virtual void Share( FOdysseyVectorLayer* iSharedEnv );
        virtual void Unshare( FOdysseyVectorLayer* iSharedEnv );
        virtual void ObjectAdded();
        virtual void ObjectRemoved();
        virtual void Added();
        virtual void Removed();
        virtual FOdysseyVectorTag* Copy( FOdysseyVectorObject* iOwnerObject ) = 0;

        FOdysseyVectorObject* GetOwner( );

        /** Invalidate the tag, and add it to its owner's invalidated tags */
        void Invalidate( const FOdysseyVectorTagInvalidationFlags& InInvalidationFlags );

        virtual FOdysseyVectorTagInvalidationFlags& GetInvalidationFlags() = 0;

        /** Clear the invalidation flags, called by the owner when the update transaction ends */
        void ClearInvalidation();

    protected:
        FOdysseyVectorObject* mOwner;
        uint32 mFlags;
        bool bShared;
};
