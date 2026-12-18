// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include <ULIS>
#include <blend2d.h>
#include <Core/Core.h>
#include <Image/Block.h>
#include "OdysseyVectorObject.h"

//#include "OdysseyVectorGroup.generated.h"

class ODYSSEYVECTOR_API FOdysseyVectorGroup : public FOdysseyVectorObject
{
    private:
        static const uint32 mStaticClass = 0xd4c8357b; // value is crc32 FOdysseyVectorGroup

    public:
        static uint32 StaticClass() { return mStaticClass; };
        virtual uint32 GetClass() override { return mStaticClass; };
        virtual bool HasBaseClass( uint32 iBaseClassID ) override;

        /**
         * @brief destructor
         */
        virtual ~FOdysseyVectorGroup(){};

        /**
         * @brief constructor
         */
        FOdysseyVectorGroup( const FString& iName );

        /**
         * @brief Init a group
         * @param iName
         */
        void Init( FString& iName );
        virtual void UpdateBBox();

        FColor GetHUDColor();
        void SetHUDColor( const FColor& iHUDColor );

    protected:
       /**
         * @brief Copy this group (for copy-paste operations).
         * @return a newly allocated group.
         */
        virtual FOdysseyVectorObject* CopyShape( ECopyFlags InCopyFlags ) override;

       /**
         * @brief Update this ellipse (update cached data if any).
         * @param iFlags update flags from the engine.
         */
        virtual void UpdateShape( EUpdateFlags InUpdateFlags ) override;


    protected:
        FColor mHUDColor;
};
