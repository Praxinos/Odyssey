// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorLayer.h"
#include "OdysseyVectorTag.h"
#include "OdysseyVectorObject.h"
#include "OdysseyVectorCell.h"
#include "HUD/OdysseyVectorHUD.h"

FOdysseyVectorLayer::~FOdysseyVectorLayer()
{
}

FOdysseyVectorLayer::FOdysseyVectorLayer( IOdysseyVectorLayer* iLayerInterface )
    : FOdysseyVectorObject("Layer")
    , mLayerInterface( iLayerInterface )
{
    bSystem = true;
}

FOdysseyVectorLayer::FOdysseyVectorLayer()
    : FOdysseyVectorObject("Layer")
    , mLayerInterface( nullptr )
{
    bSystem = true;
}

TArray<FOdysseyVectorCell*>&
FOdysseyVectorLayer::GetInvalidateCellList()
{
    return mInvalidatedCellList;
}

void
FOdysseyVectorLayer::InvalidateCell( FOdysseyVectorCell* iCell )
{
    if( mInvalidatedCellList.Contains( iCell ) == false )
    {
        mInvalidatedCellList.Add( iCell );
    }

    iCell->SetPendingRedraw( true );
}

FOdysseyVectorCell*
FOdysseyVectorLayer::GetCellByIndex( uint32 iIndex )
{
    return mLayerInterface->GetCellByIndex( iIndex );
}

FOdysseyVectorCell*
FOdysseyVectorLayer::GetLastCell()
{
    return mLayerInterface->GetLastCell();
}

FOdysseyVectorCell*
FOdysseyVectorLayer::GetFirstCell()
{
    return mLayerInterface->GetFirstCell();
}

FGuid
FOdysseyVectorLayer::GetPaletteSetID( UOdysseyPalette* iPalette )
{
    return mLayerInterface->GetPaletteSetID( iPalette );
}

const TArray<UOdysseyPaletteSet*>
FOdysseyVectorLayer::GetPaletteSets() const
{
    return mLayerInterface->GetPaletteSets();
}

bool
FOdysseyVectorLayer::Contains( FOdysseyVectorCell* iCell )
{
    return mLayerInterface->Contains( iCell );
}

uint32
FOdysseyVectorLayer::GetWidth()
{
    return mLayerInterface->GetWidth();
}

uint32
FOdysseyVectorLayer::GetHeight()
{
    return mLayerInterface->GetHeight();
}

FOdysseyVectorLayer::FUpdateDelegate&
FOdysseyVectorLayer::OnUpdateDelegate()
{
    return mOnUpdateDelegate;
}

TArray<IOdysseyVectorHUD*>&
FOdysseyVectorLayer::GetHUDList()
{
    return mHUDList;
}

void
FOdysseyVectorLayer::AddHUD( IOdysseyVectorHUD* iHUDObject )
{
    LockDrawing();

    GetHUDList().Add( iHUDObject );

    UnlockDrawing();
}

void
FOdysseyVectorLayer::RemoveHUD( IOdysseyVectorHUD* iHUDObject )
{
    LockDrawing();

    GetHUDList().Remove( iHUDObject );

    UnlockDrawing();
}

void
FOdysseyVectorLayer::ClearHUD()
{
    LockDrawing();

    GetHUDList().Empty();

    UnlockDrawing();
}

void
FOdysseyVectorLayer::ResetHUD( FOdysseyVectorGroupPaint* iScene )
{
    LockDrawing();

    for( IOdysseyVectorHUD *hud : GetHUDList() )
    {
        hud->Reset();
    }

    UnlockDrawing();
}

void FOdysseyVectorLayer::Update( EUpdateFlags InUpdateFlags )
{
    Update_Private( InUpdateFlags );

    // the listeners traverse the invalidated tree, the invalidation is cleared afterwards
    mOnUpdateDelegate.Broadcast( InUpdateFlags );

    if( EnumHasAnyFlags( InUpdateFlags, EUpdateFlags::Interactive ) == false )
    {
        ClearInvalidation();
    }
}

void
FOdysseyVectorLayer::RequestRedraw( FOdysseyVectorCell *iCell, uint64 iRedrawFlags )
{
    if( iCell )
    {
        InvalidateCell( iCell );
    }

    // the item will be removed from the list only in non-interactive modes
    mInvalidatedCellList.RemoveAll( [ iRedrawFlags ] ( FOdysseyVectorCell* cell )
    {
        cell->OnRequestRedrawDelegate().Broadcast( cell->GetScene(), iRedrawFlags );

        return ( iRedrawFlags & FOdysseyVectorCell::REDRAW_INTERACTIVE ) ? false : true;
    } );
}

uint32
FOdysseyVectorLayer::RemoveChild( FOdysseyVectorObject* iChild )
{
    if( iChild->GetClass() == FOdysseyVectorCell::StaticClass() )
    {
        mInvalidatedCellList.Remove ( static_cast<FOdysseyVectorCell*>( iChild ) );
    }

    return FOdysseyVectorObject::RemoveChild( iChild );
}

bool
FOdysseyVectorLayer::HasBaseClass( uint32 iBaseClassID )
{
    if( mStaticClass == iBaseClassID )
    {
        return true;
    }

    return FOdysseyVectorObject::HasBaseClass( iBaseClassID );
}

void
FOdysseyVectorLayer::AddSharedObject( FOdysseyVectorObject* iVectorObject )
{
    mSharedObjectList.Add( iVectorObject );
}

void
FOdysseyVectorLayer::RemoveSharedObject( FOdysseyVectorObject* iVectorObject )
{
    mSharedObjectList.Remove( iVectorObject );
}

void
FOdysseyVectorLayer::AddSharedTag( FOdysseyVectorTag* iVectorTag )
{
    // Because the Proxy can run this function at anytime, we must alos protect the access
    // to the list of shared tags
    mSharedTagMutex.lock();

    mSharedTagList.Add( iVectorTag );

    mSharedTagMutex.unlock();
}

void
FOdysseyVectorLayer::RemoveSharedTag( FOdysseyVectorTag* iVectorTag )
{
    // Because the Proxy can run this function at anytime, we must alos protect the access
    // to the list of shared tags
    mSharedTagMutex.lock();

    mSharedTagList.Remove( iVectorTag );

    mSharedTagMutex.unlock();
}

TArray<FOdysseyVectorTag*>&
FOdysseyVectorLayer::GetSharedTagList()
{
    return mSharedTagList;
}

const TArray<FOdysseyVectorTag*>&
FOdysseyVectorLayer::GetSharedTagList() const
{
    return mSharedTagList;
}

std::mutex&
FOdysseyVectorLayer::GetSharedTagMutex()
{
    return mSharedTagMutex;
}

FOdysseyVectorTag*
FOdysseyVectorLayer::GetSelectedTagByClassType( uint32 iClassType )
{
    for( FOdysseyVectorTag* tag : mSharedTagList )
    {
        if( tag->GetClass() == iClassType )
        {
            if( tag->GetOwner()->IsSelected() )
            {
                return tag;
            }
        }
    }

    return nullptr;
}

void
FOdysseyVectorLayer::GetSelectedTagByClassType( uint32 iClassType
                                              , TArray<FOdysseyVectorTag*>& oSelectedTagList )
{
    for( FOdysseyVectorTag* tag : mSharedTagList )
    {
        if( tag->GetClass() == iClassType )
        {
            if( tag->GetOwner()->IsSelected() )
            {
                oSelectedTagList.Add(tag);
            }
        }
    }
}

bool
FOdysseyVectorLayer::HasSharedTag( FOdysseyVectorTag* iTag )
{
    return ( mSharedTagList.Contains( iTag ) == false ) ? false : true;
}
