// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorGroup.h"
#include "OdysseyVectorEngine.h"
#include "HUD/OdysseyVectorHUD.h"

FOdysseyVectorGroup::FOdysseyVectorGroup( const FString& iName )
    : FOdysseyVectorObject( iName )
    , mHUDColor( FOdysseyVectorHUD::GetForegroundColor() )
{
}

void
FOdysseyVectorGroup::Init( FString& iName )
{
    SetName( iName );
}

bool
FOdysseyVectorGroup::HasBaseClass( uint32 iBaseClassID )
{
    if( mStaticClass == iBaseClassID )
    {
        return true;
    }

    return FOdysseyVectorObject::HasBaseClass( iBaseClassID );
}

/*
bool
FOdysseyVectorGroup::PickShape( const FBox2D &iRoi, uint32 iSelectionFlags )
{
    if( iSelectionFlags & PICK_MATH_BASED )
    {
        BLPoint pt = mInverseWorldMatrix.map_point( iRoi.Min.X, iRoi.Min.Y );

        if( mBBox.IsInsideOrOn( FVector2D( pt.x, pt.y ) ) )
        {
            return true;
        }
    }

    return false;
}
*/

FOdysseyVectorObject*
FOdysseyVectorGroup::CopyShape( ECopyFlags InCopyFlags )
{
    FOdysseyVectorGroup* groupCopy = new FOdysseyVectorGroup( mName + "_Copy" );

    groupCopy->SetHUDColor( mHUDColor );

    return groupCopy;
}

void
FOdysseyVectorGroup::UpdateBBox()
{
    mBBox = FBox2D( ForceInit );

/*
    FOdysseyVectorEngine::Traverse( this
                                  , 0
                                  , [ this ] ( FOdysseyVectorObject* object, uint64 iTraverseFlags )
    {
        FBox2D bbox = object->GetBBox( true, true );

        mBBox = mBBox.GetArea() ? ( mBBox + bbox ) : bbox;
                                                                                   // Traverse until depth 1 only
        return ( iTraverseFlags & FOdysseyVectorEngine::TRAVERSE_PARENT_HASFOCUS ) ? FOdysseyVectorEngine::TRAVERSE_OBJECT_IGNORE_CHILDREN
                                                                                   : FOdysseyVectorEngine::TRAVERSE_OBJECT_ACCEPTED;
    } );
*/
}

void
FOdysseyVectorGroup::UpdateShape( EUpdateFlags InUpdateFlags )
{

}

FColor
FOdysseyVectorGroup::GetHUDColor()
{
    return mHUDColor;
}

void
FOdysseyVectorGroup::SetHUDColor( const FColor& iHUDColor )
{
    mHUDColor = iHUDColor;
}
