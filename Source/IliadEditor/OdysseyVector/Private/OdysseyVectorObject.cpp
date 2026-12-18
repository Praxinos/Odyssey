// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorObject.h"
#include "OdysseyVector.h"
#include "OdysseyVectorTag.h"
#include "OdysseyVectorGroup.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorPath.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorLayer.h"
#include "OdysseyVectorCell.h"
#include "HUD/OdysseyVectorHUD.h"
#include "Palette/OdysseyPaletteEntryColor.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846L
#endif

bool
FOdysseyVectorObjectInvalidationFlags::HasBaseClass( uint32 BaseClass ) const
{
    if( StaticClass() == BaseClass )
    {
        return true;
    }

    return false;
}

FOdysseyVectorObjectInvalidationFlags&
FOdysseyVectorObjectInvalidationFlags::AND( const FOdysseyVectorObjectInvalidationFlags& RHS )
{
    if( RHS.HasBaseClass( FOdysseyVectorObjectInvalidationFlags::StaticClass() ) )
    {
        Selected   &= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Selected;
        Altered    &= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Altered;
        Hierarchy  &= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Hierarchy;
        Color      &= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Color;
        Tags       &= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Tags;
        Name       &= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Name;
        Transform  &= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Transform;
        Visibility &= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Visibility;
        Default    &= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Default;
    }

    return *this;
}

FOdysseyVectorObjectInvalidationFlags&
FOdysseyVectorObjectInvalidationFlags::OR( const FOdysseyVectorObjectInvalidationFlags& RHS )
{
    if( RHS.HasBaseClass( FOdysseyVectorObjectInvalidationFlags::StaticClass() ) )
    {
        Selected   |= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Selected;
        Altered    |= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Altered;
        Hierarchy  |= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Hierarchy;
        Color      |= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Color;
        Tags       |= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Tags;
        Name       |= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Name;
        Transform  |= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Transform;
        Visibility |= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Visibility;
        Default    |= ((FOdysseyVectorObjectInvalidationFlags&)RHS).Default;
    }

    return *this;
}

FOdysseyVectorObjectInvalidationFlags&
FOdysseyVectorObjectInvalidationFlags::SetAll()
{
    Selected   = 1;
    Altered    = 1;
    Hierarchy  = 1;
    Color      = 1;
    Tags       = 1;
    Name       = 1;
    Transform  = 1;
    Visibility = 1;
    Default    = 1;

    return *this;
}

FOdysseyVectorObjectInvalidationFlags&
FOdysseyVectorObjectInvalidationFlags::Clear()
{
    Selected   = 0;
    Altered    = 0;
    Hierarchy  = 0;
    Color      = 0;
    Tags       = 0;
    Name       = 0;
    Transform  = 0;
    Visibility = 0;
    Default    = 0;

    return *this;
}

bool
FOdysseyVectorObjectInvalidationFlags::HasAny()
{
    return ( Selected
          || Altered
          || Hierarchy
          || Color
          || Tags
          || Name
          || Transform
          || Visibility
          || Default );
}

FOdysseyVectorObject::~FOdysseyVectorObject()
{
    mTagList.RemoveAll( []( FOdysseyVectorTag *tag ) -> bool
                          {
                              delete tag;

                              return true;
                          } );

    mChildrenList.RemoveAll( []( FOdysseyVectorObject *obj )
                                {
                                    delete obj;

                                    return true;
                                } );

    delete InvalidationFlags;
}

FOdysseyVectorObject::FOdysseyVectorObject( const FString& iName )
    : FOdysseyVectorObject( iName, new FOdysseyVectorObjectInvalidationFlags() )
{
}

FOdysseyVectorObject::FOdysseyVectorObject( const FString& iName, FOdysseyVectorObjectInvalidationFlags* InInvalidationFlags )
    : mParent( nullptr )
    , bSelected( false )
    , bExpanded( false )
    , bSystem( false )
    , bVisible ( true )
    , InvalidationFlags( InInvalidationFlags )
    , bInvalidatedInParent( false )
    , mBackgroundBucket( this, 0.0f, 0.0f, false )
    , mForegroundBucket( this, 0.0f, 0.0f, false )
{
    mLocalMatrix.reset();
    mWorldMatrix.reset();
    mInverseLocalMatrix.reset();
    mInverseWorldMatrix.reset();

    SetName( iName );
    SetOpacity( 1.0f );
    SetExpanded(true);
    SetTransform( 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f );

    mForegroundBucket.SetColorMode( eBucketColorMode::SolidColor );
    mForegroundBucket.SetSolidColor( FOREGROUNDCOLOR_DEFAULT_R
                                   , FOREGROUNDCOLOR_DEFAULT_G
                                   , FOREGROUNDCOLOR_DEFAULT_B
                                   , FOREGROUNDCOLOR_DEFAULT_A );

    mBackgroundBucket.SetColorMode( eBucketColorMode::SolidColor );
    mBackgroundBucket.SetSolidColor( BACKGROUNDCOLOR_DEFAULT_R
                                   , BACKGROUNDCOLOR_DEFAULT_G
                                   , BACKGROUNDCOLOR_DEFAULT_B
                                   , BACKGROUNDCOLOR_DEFAULT_A );
}

FOdysseyVectorBucket&
FOdysseyVectorObject::GetBackgroundBucket()
{
    return mBackgroundBucket;
}

FOdysseyVectorBucket&
FOdysseyVectorObject::GetForegroundBucket()
{
    return mForegroundBucket;
}

double
FOdysseyVectorObject::GetOpacity()
{
    return mOpacity;
}

void
FOdysseyVectorObject::SetOpacity( double iOpacity )
{
    mOpacity = iOpacity;

    Invalidate( FOdysseyVectorObjectInvalidationFlags().SetColor() );
}

void
FOdysseyVectorObject::AddTag( FOdysseyVectorTag* iTag )
{
    mTagList.Add( iTag );

    iTag->Added();

    Invalidate( FOdysseyVectorObjectInvalidationFlags().SetTags() );
}

void
FOdysseyVectorObject::RemoveTag( FOdysseyVectorTag* iTag )
{
    mTagList.Remove( iTag );
    InvalidatedTags.Remove( iTag );

    iTag->Removed();

    Invalidate( FOdysseyVectorObjectInvalidationFlags().SetTags() );
}

void
FOdysseyVectorObject::SetName( const FString& iName )
{
    mName = iName;

    Invalidate( FOdysseyVectorObjectInvalidationFlags().SetName() );
}

FString&
FOdysseyVectorObject::GetName()
{
    return mName;
}

void
FOdysseyVectorObject::SetExpanded( bool iIsExpanded )
{
    bExpanded = iIsExpanded;
}

bool
FOdysseyVectorObject::IsExpanded()
{
    return bExpanded;
}

static uint32
CheckCommonClass( TArray<FOdysseyVectorObject*>& iObjectList, uint32 iCommonClass )
{
    if( iObjectList.Num() )
    {
        for( FOdysseyVectorObject* object : iObjectList )
        {
            if( object->HasBaseClass( iCommonClass ) )
            {
                uint32 objectClass = object->GetClass();

                if( objectClass != iCommonClass )
                {
                    uint32 newCommonClass = CheckCommonClass( iObjectList, objectClass );

                    if( newCommonClass )
                    {
                        return newCommonClass;
                    }
                }
            }
            else
            {
                return 0;
            }
        }

        return iCommonClass;
    }

    return 0;
}

FColor
FOdysseyVectorObject::GetHUDColor()
{
    FOdysseyVectorObject* group = GetAncestorByClass( FOdysseyVectorGroup::StaticClass()
                                                    , true
                                                    , false );

    return group ? group->GetHUDColor() : FOdysseyVectorHUD::GetForegroundColor();
}

uint32
FOdysseyVectorObject::GetCommonClass( TArray<FOdysseyVectorObject*>& iObjectList )
{
    return CheckCommonClass( iObjectList, FOdysseyVectorObject::StaticClass() );
}

bool
FOdysseyVectorObject::HasBaseClass( uint32 iBaseClassID )
{
    if( mStaticClass == iBaseClassID )
    {
        return true;
    }

    return false;
}

void
FOdysseyVectorObject::Added()
{
    for( FOdysseyVectorTag* tag : mTagList )
    {
        tag->ObjectAdded();
    }
}

bool
FOdysseyVectorObject::IsSystem()
{
    return bSystem;
}

void
FOdysseyVectorObject::Removed()
{
    for( FOdysseyVectorTag* tag : mTagList )
    {
        tag->ObjectRemoved();
    }
}

void
FOdysseyVectorObject::UpdateShape( EUpdateFlags InUpdateFlags )
{
/*
    if( ( InUpdateFlags & FOdysseyVectorObject::KEEPINVALIDATED ) == 0 )
    {
        mInvalidationFlags = 0;
    }
*/
}

void
FOdysseyVectorObject::UpdateBBox()
{
    mBBox = FBox2D( ForceInit );
}

void
FOdysseyVectorObject::MakeInDepthBBox()
{
    FBox2D childrenBBox = FBox2D( ForceInit );

    mInDepthBBox = FBox2D( ForceInit );

    for( FOdysseyVectorObject* child : mChildrenList )
    {
        FBox2D bbox = child->GetBBox( true, false );
        FVector2D p0 = FOdysseyVector::MapPoint( child->GetLocalMatrix(), FVector2D( bbox.Min.X         , bbox.Min.Y          ) );
        FVector2D p1 = FOdysseyVector::MapPoint( child->GetLocalMatrix(), FVector2D( bbox.Max.X, bbox.Min.Y          ) );
        FVector2D p2 = FOdysseyVector::MapPoint( child->GetLocalMatrix(), FVector2D( bbox.Max.X, bbox.Max.Y ) );
        FVector2D p3 = FOdysseyVector::MapPoint( child->GetLocalMatrix(), FVector2D( bbox.Min.X         , bbox.Max.Y ) );
        FBox2D relativeBBox = FBox2D( FVector2D( ::ULIS::FMath::Min4( p0.X, p1.X, p2.X, p3.X )
                                               , ::ULIS::FMath::Min4( p0.Y, p1.Y, p2.Y, p3.Y ) )
                                    , FVector2D( ::ULIS::FMath::Max4( p0.X, p1.X, p2.X, p3.X )
                                               , ::ULIS::FMath::Max4( p0.Y, p1.Y, p2.Y, p3.Y ) ) );

        if( relativeBBox.GetArea() )
        {
            childrenBBox = childrenBBox.GetArea() ? ( childrenBBox + relativeBBox ) : relativeBBox;
        }
    }

    if( childrenBBox.GetArea() )
    {
        mInDepthBBox = childrenBBox;
    }

    if( mBBox.GetArea() )
    {
        mInDepthBBox = mInDepthBBox.GetArea() ?  mInDepthBBox + mBBox : mBBox;
    }
}

void
FOdysseyVectorObject::Update( EUpdateFlags InUpdateFlags )
{
    Update_Private( InUpdateFlags );

    if( EnumHasAnyFlags( InUpdateFlags, EUpdateFlags::Interactive ) == false )
    {
        ClearInvalidation();
    }
}

void
FOdysseyVectorObject::Update_Private( EUpdateFlags InUpdateFlags )
{
    LockDrawing();

    if( IsInvalidated() )
    {
        UpdateShape( InUpdateFlags );

        for( FOdysseyVectorObject* Child : mInvalidatedChildrenList )
        {
            Child->Update_Private( InUpdateFlags );
        }

        PostUpdate( InUpdateFlags );
    }

    UnlockDrawing();
}

void
FOdysseyVectorObject::PostUpdate( EUpdateFlags InUpdateFlags )
{
    if( ( GetInvalidationFlags().Altered )
     || ( mInvalidatedChildrenList.Num() ) )
    {
        UpdateBBox();
    }

    if( ( GetInvalidationFlags().Altered     )
     || ( GetInvalidationFlags().Transform    )
     || ( GetInvalidationFlags().Hierarchy )
     || ( mInvalidatedChildrenList.Num() ) )
    {
        MakeInDepthBBox();
    }

    // update tags
    for( FOdysseyVectorTag* tag : mTagList )
    {
        tag->Update( InUpdateFlags, GetInvalidationFlags() );
    }
}

void
FOdysseyVectorObject::ClearInvalidation()
{
    for( FOdysseyVectorObject* Child : mInvalidatedChildrenList )
    {
        Child->ClearInvalidation();
        Child->bInvalidatedInParent = false;
    }

    mInvalidatedChildrenList.Empty();

    for( FOdysseyVectorTag* Tag : InvalidatedTags )
    {
        Tag->ClearInvalidation();
    }

    InvalidatedTags.Empty();
    GetInvalidationFlags().Clear();
}

// static
void
FOdysseyVectorObject::GetBucketsFromPaletteEntryRecursively( FOdysseyVectorObject* iObject
                                                           , UOdysseyPaletteEntry* iPaletteEntry
                                                           , TArray<FOdysseyVectorBucket*>& oBucketList )
{
    if( iObject->GetForegroundBucket().GetPaletteEntry() == iPaletteEntry )
    {
        oBucketList.Add( &iObject->GetForegroundBucket() );
    }

    if( iObject->GetBackgroundBucket().GetPaletteEntry() == iPaletteEntry )
    {
        oBucketList.Add( &iObject->GetBackgroundBucket() );
    }

    if( iObject->HasBaseClass( FOdysseyVectorGroupPaint::StaticClass() ) )
    {
        FOdysseyVectorGroupPaint* paintGroup = static_cast<FOdysseyVectorGroupPaint*>(iObject);

        for( FOdysseyVectorBucket* bucket : paintGroup->GetBucketList() )
        {
            if( bucket->GetPaletteEntry() == iPaletteEntry )
            {
                oBucketList.Add( bucket );
            }
        }
    }

    // recurse
    for( FOdysseyVectorObject* child : iObject->GetChildrenList() )
    {
        GetBucketsFromPaletteEntryRecursively( child, iPaletteEntry, oBucketList );
    }
}

void
FOdysseyVectorObject::SetSelected( bool iIsSelected )
{
    bSelected = iIsSelected;
}

void FOdysseyVectorObject::ApplyMatrix( BLMatrix2D& iMatrix )
{

}

void FOdysseyVectorObject::ApplyTransformations()
{
    for( FOdysseyVectorObject* child : mChildrenList )
    {
        BLMatrix2D& parentInverseWorldMatrix = mParent->GetInverseWorldMatrix();
        BLMatrix2D& childWorldMatrix = child->GetWorldMatrix();
        BLMatrix2D localMatrix;
        double translationX, translationY, rotation, scalingX, scalingY, skewX, skewY;

        FOdysseyVector::MatrixMultiply( parentInverseWorldMatrix, childWorldMatrix, localMatrix );

        FOdysseyVector::ExtractTransformations( localMatrix
                                              , &translationX
                                              , &translationY
                                              , &rotation
                                              , &scalingX
                                              , &scalingY
                                              , &skewX
                                              , &skewY
                                              , true ); // in Degrees

        child->SetTransform( translationX
                           , translationY
                           , rotation
                           , scalingX
                           , scalingY
                           , skewX
                           , skewY );
    }

    SetTransform( 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f );

    UpdateMatrix();
}

void
FOdysseyVectorObject::Transfer( const BLMatrix2D& iMatrix )
{
    BLMatrix2D inverseMatrix = iMatrix;
    BLMatrix2D localMatrix;

    inverseMatrix.invert();

    FOdysseyVector::MatrixMultiply( inverseMatrix, mWorldMatrix, localMatrix );
    FOdysseyVector::ExtractTransformations( localMatrix
                                          , &mTranslationX
                                          , &mTranslationY
                                          , &mRotation
                                          , &mScalingX
                                          , &mScalingY
                                          , &mSkewX
                                          , &mSkewY
                                          , true );

    //UpdateMatrix();
}

void
FOdysseyVectorObject::Translate( double iX, double iY )
{
    mTranslationX = iX;
    mTranslationY = iY;

    Invalidate( FOdysseyVectorObjectInvalidationFlags().SetTransform() );
}

void
FOdysseyVectorObject::Rotate( double iAngle )
{
    mRotation = iAngle;

    Invalidate( FOdysseyVectorObjectInvalidationFlags().SetTransform() );
}

void
FOdysseyVectorObject::Scale( double iX, double iY )
{
    mScalingX = iX;
    mScalingY = iY;

    Invalidate( FOdysseyVectorObjectInvalidationFlags().SetTransform() );
}

void
FOdysseyVectorObject::Skew( double iX, double iY )
{
    mSkewX = iX;
    mSkewY = iY;

    Invalidate( FOdysseyVectorObjectInvalidationFlags().SetTransform() );
}

double
FOdysseyVectorObject::GetScalingX()
{
    return mScalingX;
}

double
FOdysseyVectorObject::GetScalingY()
{
    return mScalingY;
}

double
FOdysseyVectorObject::GetSkewX()
{
    return mSkewX;
}

double
FOdysseyVectorObject::GetSkewY()
{
    return mSkewY;
}

double
FOdysseyVectorObject::GetRotation()
{
    return mRotation;
}

void
FOdysseyVectorObject::GetTransform( double& oTranslationX
                                  , double& oTranslationY
                                  , double& oRotation
                                  , double& oScalingX
                                  , double& oScalingY
                                  , double& oSkewX
                                  , double& oSkewY )
{
    oTranslationX = mTranslationX;
    oTranslationY = mTranslationY;
    oRotation = mRotation;
    oScalingX = mScalingX;
    oScalingY = mScalingY;
    oSkewX = mSkewX;
    oSkewY = mSkewY;
}

void
FOdysseyVectorObject::SetTransform( double iTranslationX
                                  , double iTranslationY
                                  , double iRotation
                                  , double iScalingX
                                  , double iScalingY
                                  , double iSkewX
                                  , double iSkewY )
{
    mTranslationX = iTranslationX;
    mTranslationY = iTranslationY;
    mRotation = iRotation;
    mScalingX = iScalingX;
    mScalingY = iScalingY;
    mSkewX = iSkewX;
    mSkewY = iSkewY;

    Invalidate( FOdysseyVectorObjectInvalidationFlags().SetTransform() );
}

void
FOdysseyVectorObject::ResetTransform()
{
    Translate( 0.0f, 0.0f );
    Scale( 1.0f, 1.0f );
    Rotate( 0.0f );
    Skew( 0.0f, 0.0f );
}

void
FOdysseyVectorObject::RecursiveRemoveTagByType( uint32 iTagType
                                              , TArray<FOdysseyVectorTag*>& oRemovedTagList )
{
    FOdysseyVectorTag* tag = GetTagByType( iTagType );

    if( tag )
    {
        oRemovedTagList.Add( tag );

        RemoveTag( tag );
    }

    for( FOdysseyVectorObject* child : mChildrenList )
    {
        child->RecursiveRemoveTagByType( iTagType, oRemovedTagList );
    }
}

void
FOdysseyVectorObject::InvalidateTree( const FOdysseyVectorObjectInvalidationFlags& iInvalidationFlags  )
{
    Invalidate( iInvalidationFlags );

    for( FOdysseyVectorObject* child : mChildrenList )
    {
        child->InvalidateTree( iInvalidationFlags );
    }
}

void
FOdysseyVectorObject::SetVisible( bool iVisible )
{
    FOdysseyVectorCell* cell = GetCell();

    bVisible = iVisible;

    // visibility has consequences on the whole tree. We then have to invalidate the whole tree.
    InvalidateTree( FOdysseyVectorObjectInvalidationFlags().SetVisibility() );

    // auto invalidation of the whole region that needs to be redrawn
    if( cell )
    {
        cell->InvalidateRect( GetBBox( true, true ) );
    }
}

bool
FOdysseyVectorObject::IsVisible( bool iHierarchical )
{
    if( iHierarchical )
    {
        FOdysseyVectorObject* object = this;

        while( object )
        {
            if( object->IsVisible( false ) == false )
            {
                return false;
            }

            object = object->GetParent();
        }

    }
    else
    {
        return bVisible;
    }

    return true;
}

FOdysseyVectorObject*
FOdysseyVectorObject::CopyShape( ECopyFlags InCopyFlags )
{
    return new FOdysseyVectorObject( mName );
}

FOdysseyVectorObject*
FOdysseyVectorObject::Copy( ECopyFlags InCopyFlags
                          , TFunction<ECopyFlags(FOdysseyVectorObject*,ECopyFlags)> iPreCallback
                          , TFunction<ECopyFlags(FOdysseyVectorObject*
                                               , FOdysseyVectorObject*,ECopyFlags)> iPostCallback )
{
    ECopyFlags copyFlags = iPreCallback( this, InCopyFlags );

    FOdysseyVectorObject* objectCopy = CopyShape( copyFlags );

    if( objectCopy )
    {
        CopySettings( objectCopy, InCopyFlags );

        // recurse
        for( FOdysseyVectorObject *child : mChildrenList )
        {
            FOdysseyVectorObject *childCopy = child->Copy( copyFlags, iPreCallback, iPostCallback );

            objectCopy->AppendChild( childCopy );
        }

        // copy tags
        if( EnumHasAnyFlags( InCopyFlags, ECopyFlags::IgnoreTags ) == false )
        {
            for( FOdysseyVectorTag* tag : mTagList )
            {
                FOdysseyVectorTag* tagCopy = tag->Copy( objectCopy );

                objectCopy->AddTag( tagCopy );
            }
        }
    }

    iPostCallback( this, objectCopy, copyFlags );

    return objectCopy;
}

FOdysseyVectorObject*
FOdysseyVectorObject::Copy()
{
    return Copy( ECopyFlags::None
               , []( FOdysseyVectorObject* object, ECopyFlags ){ return ECopyFlags::None; }
               , []( FOdysseyVectorObject* sourceObject
                   , FOdysseyVectorObject* objectCopy, ECopyFlags ){ return ECopyFlags::None; } );
}

// TODO: export flags
void
FOdysseyVectorObject::ExportParam( FOdysseyVectorObject* iDestinationObject, bool iInvalidate )
{
    iDestinationObject->mForegroundBucket.SetPaletteEntry( mForegroundBucket.GetPaletteEntry() );
    iDestinationObject->mForegroundBucket.SetPaletteSet( mForegroundBucket.GetPaletteSet() );
    iDestinationObject->mForegroundBucket.SetSolidColor( mForegroundBucket.GetSolidColor() );
    iDestinationObject->mForegroundBucket.SetColorMode( mForegroundBucket.GetColorMode() );
    iDestinationObject->mForegroundBucket.SetGradientColor0( mForegroundBucket.GetGradientColor0() );
    iDestinationObject->mForegroundBucket.SetGradientColor1( mForegroundBucket.GetGradientColor1() );

    iDestinationObject->mBackgroundBucket.SetPaletteEntry( mBackgroundBucket.GetPaletteEntry() );
    iDestinationObject->mBackgroundBucket.SetPaletteSet( mBackgroundBucket.GetPaletteSet() );
    iDestinationObject->mBackgroundBucket.SetSolidColor( mBackgroundBucket.GetSolidColor() );
    iDestinationObject->mBackgroundBucket.SetColorMode( mBackgroundBucket.GetColorMode() );
    iDestinationObject->mBackgroundBucket.SetGradientColor0( mBackgroundBucket.GetGradientColor0() );
    iDestinationObject->mBackgroundBucket.SetGradientColor1( mBackgroundBucket.GetGradientColor1() );

    iDestinationObject->SetOpacity( mOpacity );
    iDestinationObject->SetExpanded( IsExpanded() );

    if( iInvalidate )
    {
        iDestinationObject->Invalidate( FOdysseyVectorObjectInvalidationFlags().SetColor()  );
    }
}

void
FOdysseyVectorObject::CopySettings( FOdysseyVectorObject* iDestinationObject, ECopyFlags InCopyFlags )
{
    CopyTransformation( *iDestinationObject );

    iDestinationObject->UpdateMatrix();

    ExportParam( iDestinationObject, false );

    iDestinationObject->mBBox = mBBox;

    iDestinationObject->SetName( mName );
}

double
FOdysseyVectorObject::GetTranslationX()
{
    return mTranslationX;
}

double
FOdysseyVectorObject::GetTranslationY()
{
    return mTranslationY;
}

void
FOdysseyVectorObject::UpdateMatrix()
{
    mLocalMatrix.reset();
    mLocalMatrix.translate( mTranslationX, mTranslationY );
    mLocalMatrix.rotate( mRotation * M_PI / 180.0f );
    mLocalMatrix.scale( mScalingX, mScalingY );
    mLocalMatrix.skew( mSkewX, mSkewY );

    BLMatrix2D::invert( mInverseLocalMatrix, mLocalMatrix );

    if( mParent)
    {
        mWorldMatrix = mParent->mWorldMatrix;
        mWorldMatrix.transform( mLocalMatrix );

        BLMatrix2D::invert( mInverseWorldMatrix, mWorldMatrix );
    }
        else
    {
        memcpy( &mWorldMatrix       , &mLocalMatrix       , sizeof ( mLocalMatrix        ) );
        memcpy( &mInverseWorldMatrix, &mInverseLocalMatrix, sizeof ( mInverseLocalMatrix ) );
    }

    // recurse
    for( FOdysseyVectorObject *child : mChildrenList )
    {
        child->UpdateMatrix();
    }

    //update tags
    for( FOdysseyVectorTag* tag : mTagList )
    {
        tag->UpdateMatrix();
    }

    // Commented-out : flag reset is handle by Update()
    //mInvalidationFlags.Transform = 0;
}

//static
/*
FBox2D
FOdysseyVectorObject::GetBoundingBoxFromList( TArray<FOdysseyVectorObject*>& iObjectList )
{
    FBox2D bbox = FBox2D( ForceInit );
    int init = 0;

    for( FOdysseyVectorObject *obj : iObjectList )
    {
        FBox2D objBBox = obj->GetBBox( true );

        bbox = ( init == 0 ) ? objBBox : bbox + objBBox;

        init = 1;
    }

    return bbox;
}
*/

bool
FOdysseyVectorObject::HasAncestor( FOdysseyVectorObject* iCandidateAncestor )
{
    FOdysseyVectorObject* parent = mParent;

    while ( parent )
    {
        if( parent == iCandidateAncestor )
        {
            return true;
        }

        parent = parent->GetParent();
    }

    return false;
}

void
FOdysseyVectorObject::LockDrawing()
{
    mDrawingMutex.lock();
}

void
FOdysseyVectorObject::UnlockDrawing()
{
    mDrawingMutex.unlock();
}

FOdysseyVectorObject*
FOdysseyVectorObject::GetAncestorByClassAndTag( uint32 iObjectClass
                                              , bool iAsBaseObjectClass
                                              , uint32 iTagClass
                                              , bool iSelf )
{
    FOdysseyVectorObject* parent = iSelf ? this : mParent;

    while ( parent )
    {
        if( ( iAsBaseObjectClass && parent->HasBaseClass( iObjectClass )  ) || parent->GetClass() == iObjectClass )
        {
            if( parent->GetTagByType( iTagClass ) )
            {
                return parent;
            }
        }

        parent = parent->GetParent();
    }

    return nullptr;
}

FOdysseyVectorObject*
FOdysseyVectorObject::GetAncestorByClass( uint32 iClass, bool iAsBaseObjectClass, bool iSelf )
{
    FOdysseyVectorObject* parent = iSelf ? this : mParent;

    while ( parent )
    {
        if( ( iAsBaseObjectClass && parent->HasBaseClass( iClass )  ) || parent->GetClass() == iClass )
        {
            return parent;
        }

        parent = parent->GetParent();
    }

    return nullptr;
}

FBox2D
FOdysseyVectorObject::GetBBox( bool iInDepth, bool iWorld )
{
    FBox2D bbox = iInDepth ? mInDepthBBox : mBBox;

    if ( iWorld == true )
    {
        BLPoint p0 = mWorldMatrix.map_point( bbox.Min.X, bbox.Min.Y );
        BLPoint p1 = mWorldMatrix.map_point( bbox.Max.X, bbox.Min.Y );
        BLPoint p2 = mWorldMatrix.map_point( bbox.Max.X, bbox.Max.Y );
        BLPoint p3 = mWorldMatrix.map_point( bbox.Min.X, bbox.Max.Y );
        FBox2D worldBBox = FBox2D( FVector2D( ::ULIS::FMath::Min4( p0.x, p1.x, p2.x, p3.x )
                                            , ::ULIS::FMath::Min4( p0.y, p1.y, p2.y, p3.y ) )
                                 , FVector2D( ::ULIS::FMath::Max4( p0.x, p1.x, p2.x, p3.x )
                                            , ::ULIS::FMath::Max4( p0.y, p1.y, p2.y, p3.y ) ) );

        return worldBBox;
    }

    return bbox;
}

FOdysseyVectorObject*
FOdysseyVectorObject::GetPreviousChild( FOdysseyVectorObject* iChild )
{
    FOdysseyVectorObject* previousItem = nullptr;

    for( FOdysseyVectorObject* item : mChildrenList )
    {
        if( item == iChild )
        {
            return previousItem;
        }

        previousItem = item;
    }

    return previousItem;
}

FOdysseyVectorObject*
FOdysseyVectorObject::GetLastChild()
{
    return mChildrenList.Num() ? mChildrenList.Last() : nullptr;
}

void
FOdysseyVectorObject::DrawChildren( BLContext* iBLContext
                                  , FOdysseyVectorEngine* iEngine
                                  , const FBox2D& iInvalidationArea
                                  , double iCombinedOpacity
                                  , uint64 iFlags )
{
    for( FOdysseyVectorObject *child : mChildrenList )
    {
        child->Draw( iBLContext, iEngine, iInvalidationArea, iCombinedOpacity, iFlags );
    }
}

void
FOdysseyVectorObject::DrawTags( BLContext* iBLContext
                              , FOdysseyVectorEngine* iEngine
                              , const FBox2D& iInvalidationArea
                              , double iCombinedOpacity
                              , uint64 iFlags )
{
    for( FOdysseyVectorTag *tag : mTagList )
    {
        tag->Draw( iBLContext, iEngine, iInvalidationArea, iCombinedOpacity, iFlags );
    }
}

void
FOdysseyVectorObject::Draw( BLContext* iBLContext
                          , FOdysseyVectorEngine* iEngine
                          , const FBox2D& iInvalidationArea
                          , double iAncestorsOpacity
                          , uint64 iFlags )
{
    double visible = bVisible ? 1.0f : 0.0f;
    double combinedOpacity = ( iAncestorsOpacity *= mOpacity ) * visible;

    LockDrawing();

    iBLContext->save();
    iBLContext->apply_transform( mLocalMatrix );

    iBLContext->set_comp_op( BL_COMP_OP_SRC_OVER );
    //Get sure everything is drawn before we draw in the BLend2D buffer.
    iBLContext->flush( BL_CONTEXT_FLUSH_SYNC  );

    DrawShape( iBLContext, iEngine, iInvalidationArea, combinedOpacity, iFlags );

    // get sure the parent has finished drawing before drawing its children
    iBLContext->flush( BL_CONTEXT_FLUSH_SYNC  );

    DrawChildren( iBLContext, iEngine, iInvalidationArea, combinedOpacity, iFlags );

    DrawTags( iBLContext, iEngine, iInvalidationArea, combinedOpacity, iFlags );

    iBLContext->restore();

    UnlockDrawing();
}

bool
FOdysseyVectorObject::IsInvalidated()
{
    // a descendant or a tag may stay invalidated on purpose, while this object's own flags are clear
    return ( GetInvalidationFlags().HasAny() || mInvalidatedChildrenList.Num() || InvalidatedTags.Num() );
}

bool
FOdysseyVectorObject::IsSelected()
{
    return bSelected;
}

bool
FOdysseyVectorObject::HasSelectedAncestor()
{
    FOdysseyVectorObject* Ancestor = nullptr;

    for( Ancestor = GetParent(); Ancestor; Ancestor = Ancestor->GetParent() )
    {
        if( Ancestor->IsSelected() )
        {
            return true;
        }
    }

    return false;
}

FOdysseyVectorTag*
FOdysseyVectorObject::GetTagByType( uint32 iTagClass )
{
    for( FOdysseyVectorTag* tag : mTagList )
    {
        if( tag->GetClass() == iTagClass )
        {
            return tag;
        }
    }

    return nullptr;
}

FOdysseyVectorObjectInvalidationFlags&
FOdysseyVectorObject::GetInvalidationFlags()
{
    return *InvalidationFlags;
}

void
FOdysseyVectorObject::InvalidateChild( FOdysseyVectorObject* Child )
{
    if( Child->bInvalidatedInParent == false )
    {
        mInvalidatedChildrenList.Add( Child );

        Child->bInvalidatedInParent = true;
    }

    // This must always be called to guarantee child-to-parent propagation
    if( mParent )
    {
        mParent->InvalidateChild( this );
    }
}

void
FOdysseyVectorObject::Invalidate( const FOdysseyVectorObjectInvalidationFlags& iInvalidationFlags )
{
    GetInvalidationFlags().OR( iInvalidationFlags );

    if( mParent )
    {
        mParent->InvalidateChild( this );
    }
}

FOdysseyVectorCell*
FOdysseyVectorObject::GetCell()
{
    FOdysseyVectorObject* candidate = this;

    while ( candidate )
    {
        if( candidate->GetClass() == FOdysseyVectorCell::StaticClass() )
        {
            return static_cast<FOdysseyVectorCell*>(candidate);
        }

        candidate = candidate->GetParent();
    }

    return nullptr;
}

FOdysseyVectorLayer*
FOdysseyVectorObject::GetLayer()
{
    FOdysseyVectorObject* candidate = this;

    while ( candidate )
    {
        if( candidate->GetClass() == FOdysseyVectorLayer::StaticClass() )
        {
            return static_cast<FOdysseyVectorLayer*>(candidate);
        }

        candidate = candidate->GetParent();
    }

    return nullptr;
}

FOdysseyVectorGroupPaint*
FOdysseyVectorObject::GetScene()
{
    FOdysseyVectorCell* cell = GetCell();

    return cell ? cell->GetScene() : nullptr;
}

void
FOdysseyVectorObject::SetParent( FOdysseyVectorObject* iObject )
{
    mParent = iObject;
}

FOdysseyVectorObject*
FOdysseyVectorObject::GetParent()
{
    return mParent;
}

void
FOdysseyVectorObject::SendBackward()
{
    if ( mParent )
    {
        int32 index = mParent->mChildrenList.Find( this );

        // the first child cannot go further backward
        if( index > 0 )
        {
            mParent->mChildrenList.Swap( index, index - 1 );

            Invalidate( FOdysseyVectorObjectInvalidationFlags().SetHierarchy() );
        }
    }
}

void
FOdysseyVectorObject::BringForward()
{
    if ( mParent )
    {
        int32 index = mParent->mChildrenList.Find( this );

        // the last child cannot go further forward
        if( ( index != INDEX_NONE ) && ( index < mParent->mChildrenList.Num() - 1 ) )
        {
            mParent->mChildrenList.Swap( index, index + 1 );

            Invalidate( FOdysseyVectorObjectInvalidationFlags().SetHierarchy() );
        }
    }
}

bool
FOdysseyVectorObject::PickShape( const FBox2D &iRoi
                               , const BLImage& iMaskImage )
{
    return false;
}

FOdysseyVectorObject*
FOdysseyVectorObject::Pick( FOdysseyVectorGroup* iSelectionSpace
                          , const FBox2D &iRoi
                          , const BLImage& iMaskImage )
{
    if( HasAncestor( iSelectionSpace ) )
    {
        bool picked = PickShape( iRoi, iMaskImage );

        // returns parent only if the parent is of Group type and is different from the selection space
        if( picked )
        {
            FOdysseyVectorObject* pickedObject = this;
            FOdysseyVectorObject* pickedObjectParent = pickedObject->GetParent();

            while( pickedObjectParent && ( pickedObjectParent != iSelectionSpace ) )
            {
                if( pickedObjectParent->HasBaseClass( FOdysseyVectorGroup::StaticClass() ) )
                {
                    pickedObject = pickedObjectParent;
                }

                pickedObjectParent = pickedObjectParent->GetParent();
            }

            return pickedObject;
        }
    }

    return nullptr;
}

void
FOdysseyVectorObject::Recurse( void (FOdysseyVectorObject::*Func)() )
{
    (this->*Func)();

    for( FOdysseyVectorObject* child : mChildrenList )
    {
        child->Recurse( Func );
    }
}

uint32
FOdysseyVectorObject::AppendChild( FOdysseyVectorObject* iChild )
{
    FOdysseyVectorObject* lastItem = mChildrenList.Num() ? mChildrenList.Last() : nullptr;

    return AddChild( iChild, lastItem );
}

uint32
FOdysseyVectorObject::PrependChild( FOdysseyVectorObject* iChild )
{
    return AddChild( iChild, nullptr );
}

uint32
FOdysseyVectorObject::AddChild( FOdysseyVectorObject* iChild, FOdysseyVectorObject* iInsertAfter )
{
    FOdysseyVectorCell* cell = GetCell();
    FOdysseyVectorObject* lastItem = GetLastChild();
    uint32 ret = HIERARCHY_CHANGE_ERROR;

    LockDrawing();

    if( HasAncestor( iChild ) == false )
    {
        iChild->mParent = this;

        if( iInsertAfter == nullptr )
        {
            mChildrenList.Insert( iChild, 0 );

            ret = HIERARCHY_CHANGE_SUCCESS;
        }
        else
        if( iInsertAfter == lastItem )
        {
            mChildrenList.Add( iChild );

            ret = HIERARCHY_CHANGE_SUCCESS;
        }
        else
        {
            int32 insertAfterIndex = mChildrenList.Find( iInsertAfter );

            if( insertAfterIndex != INDEX_NONE )
            {
                mChildrenList.Insert( iChild, insertAfterIndex + 1 );

                ret = HIERARCHY_CHANGE_SUCCESS;
            }
        }

        iChild->Invalidate( FOdysseyVectorObjectInvalidationFlags().SetHierarchy() );
    }

    if( ret == HIERARCHY_CHANGE_SUCCESS )
    {
        iChild->Recurse( &FOdysseyVectorObject::Added );
    }

    UnlockDrawing();

    // auto invalidation of the whole region that needs to be redrawn
    if( cell )
    {
        cell->InvalidateRect();
    }

    return ret;
}

FOdysseyVectorObject*
FOdysseyVectorObject::GetOldParent()
{
    return mOldParent;
}

uint32
FOdysseyVectorObject::RemoveChild( FOdysseyVectorObject* iChild )
{
    FOdysseyVectorCell* cell = GetCell();
    uint32 ret = HIERARCHY_CHANGE_ERROR;

    LockDrawing();

    if( iChild->mParent == this )
    {
        mChildrenList.Remove( iChild );
        mInvalidatedChildrenList.Remove( iChild );
        iChild->bInvalidatedInParent = false;

        // the removed child is no longer there to carry the change: the parent keeps it
        Invalidate( FOdysseyVectorObjectInvalidationFlags().SetHierarchy() );
        // needed for undoing
        iChild->mOldParent = this;
        iChild->mParent = nullptr;

        // update now
        iChild->GetInvalidationFlags().SetHierarchy();
        iChild->Update( EUpdateFlags::None );

        ret = HIERARCHY_CHANGE_SUCCESS; // removal succeeded
    }

    if( ret == HIERARCHY_CHANGE_SUCCESS )
    {
        iChild->Recurse( &FOdysseyVectorObject::Removed );
    }

    UnlockDrawing();

    // auto invalidation of the whole region that needs to be redrawn
    if( cell )
    {
        cell->InvalidateRect();
    }

    return ret;
}

uint32
FOdysseyVectorObject::RemoveAllChildren()
{
    FOdysseyVectorCell* cell = GetCell();
    uint32 ret = HIERARCHY_CHANGE_ERROR;

    LockDrawing();

    Invalidate( FOdysseyVectorObjectInvalidationFlags().SetHierarchy() );

    for( FOdysseyVectorObject* child : mChildrenList )
    {
        // needed for undoing
        child->mOldParent = this;
        child->mParent = nullptr;
        child->bInvalidatedInParent = false;

        // update now
        child->GetInvalidationFlags().SetHierarchy();
        child->Update( EUpdateFlags::None );

        child->Recurse( &FOdysseyVectorObject::Removed );
    }

    mChildrenList.Empty();
    mInvalidatedChildrenList.Empty();

    UnlockDrawing();

    // auto invalidation of the whole region that needs to be redrawn
    if( cell )
    {
        cell->InvalidateRect();
    }

    return HIERARCHY_CHANGE_SUCCESS;
}

uint32
FOdysseyVectorObject::TransferChild( FOdysseyVectorObject* iFosterChild
                                   , FOdysseyVectorObject* iInsertAfter )
{
    if( ( iFosterChild != this ) && ( iFosterChild != iInsertAfter ) )
    {
        FOdysseyVectorObject* formerParent = iFosterChild->GetParent();
        FOdysseyVectorObject* previousChild = formerParent->GetPreviousChild( iFosterChild );

        uint32 removalFlags = iFosterChild->GetParent()->RemoveChild( iFosterChild );

        // removal succeeded
        if( removalFlags == HIERARCHY_CHANGE_SUCCESS )
        {
            BLMatrix2D childFormerWorldMatrix = iFosterChild->mWorldMatrix;
            uint32 additionFlags = AddChild( iFosterChild, iInsertAfter );

            if( additionFlags == HIERARCHY_CHANGE_SUCCESS )
            {
                double translationX, translationY, rotation, scalingX, scalingY, skewX, skewY;
                BLMatrix2D localMatrix;

                FOdysseyVector::MatrixMultiply( mInverseWorldMatrix, childFormerWorldMatrix, localMatrix );
                FOdysseyVector::ExtractTransformations( localMatrix
                                                      , &translationX
                                                      , &translationY
                                                      , &rotation
                                                      , &scalingX
                                                      , &scalingY
                                                      , &skewX
                                                      , &skewY
                                                      , true ); // in degrees

                iFosterChild->SetTransform( translationX
                                          , translationY
                                          , rotation
                                          , scalingX
                                          , scalingY
                                          , skewX
                                          , skewY );

                iFosterChild->UpdateMatrix();
            }
            else // add back
            {
                formerParent->AddChild( iFosterChild, previousChild );
            }

            return additionFlags; // transfer succeeded
        }

        return removalFlags;
    }

    return HIERARCHY_CHANGE_ERROR;
}

bool
FOdysseyVectorObject::HasChild( FOdysseyVectorObject* iChild )
{
    if( mChildrenList.Contains( iChild ) == true )
    {
        return true;
    }

    return false;
}

void
FOdysseyVectorObject::SetForegroundSolidColor( FColor& iColor )
{
    mForegroundBucket.SetSolidColor( iColor );
}

void
FOdysseyVectorObject::SetBackgroundSolidColor( FColor& iColor )
{
    mBackgroundBucket.SetSolidColor( iColor );
}

void
FOdysseyVectorObject::SetForegroundSolidColor( uint8 iR, uint8 iG, uint8 iB, uint8 iA )
{
    mForegroundBucket.SetSolidColor( iR, iG, iB, iA );
}

void
FOdysseyVectorObject::SetBackgroundSolidColor( uint8 iR, uint8 iG, uint8 iB, uint8 iA )
{
    mBackgroundBucket.SetSolidColor( iR, iG, iB, iA );
}

void
FOdysseyVectorObject::CopyTransformation( FOdysseyVectorObject& iDestinationObject )
{
    iDestinationObject.SetTransform( mTranslationX
                                   , mTranslationY
                                   , mRotation
                                   , mScalingX
                                   , mScalingY
                                   , mSkewX
                                   , mSkewY );
}

TArray<FOdysseyVectorObject*>&
FOdysseyVectorObject::GetChildrenList()
{
    return mChildrenList;
}

BLMatrix2D&
FOdysseyVectorObject::GetLocalMatrix()
{
    return mLocalMatrix;
}

BLMatrix2D&
FOdysseyVectorObject::GetWorldMatrix()
{
    return mWorldMatrix;
}

BLMatrix2D&
FOdysseyVectorObject::GetInverseLocalMatrix()
{
    return mInverseLocalMatrix;
}

BLMatrix2D&
FOdysseyVectorObject::GetInverseWorldMatrix()
{
    return mInverseWorldMatrix;
}

uint32
FOdysseyVectorObject::TreeToList( FOdysseyVectorObject* iObject, TArray<FOdysseyVectorObject*>& iOutList )
{
    iOutList.Add( iObject );

    for( FOdysseyVectorObject* childObject : iObject->mChildrenList )
    {
        TreeToList( childObject, iOutList );
    }

    return iOutList.Num();
}

TArray<FOdysseyVectorTag*>&
FOdysseyVectorObject::GetTagList()
{
    return mTagList;
}

//static
uint32
FOdysseyVectorObject::TreeToArray( FOdysseyVectorObject* iObject, TArray<FOdysseyVectorObject*>& iOutArray )
{
    uint32 size = iObject->mChildrenList.Num();

    iOutArray.Add( iObject );

    for( FOdysseyVectorObject* childObject : iObject->mChildrenList )
    {
        TreeToArray( childObject, iOutArray );
    }

    return iOutArray.Num();
}

FColor
FOdysseyVectorObject::GetForegroundColor()
{
    return mForegroundBucket.GetColor();
}

FColor
FOdysseyVectorObject::GetBackgroundColor()
{
    return mBackgroundBucket.GetColor();
}

void
FOdysseyVectorObject::SetForegroundBucket( const FOdysseyVectorBucket& iBucket  )
{
    mForegroundBucket = iBucket;
}

void
FOdysseyVectorObject::SetBackgroundBucket( const FOdysseyVectorBucket& iBucket )
{
    mBackgroundBucket = iBucket;
}

uint32
FOdysseyVectorObject::GetID()
{
    return mID;
}

void
FOdysseyVectorObject::SetID( uint32 iID )
{
    mID = iID;
}

// static
void
FOdysseyVectorObject::FlipObjectsHorizontal( const TArray<FOdysseyVectorObject*>& iObjectList )
{
    FlipObjects( iObjectList, -1.0f, 1.0f );
}

// static
void
FOdysseyVectorObject::FlipObjectsVertical( const TArray<FOdysseyVectorObject*>& iObjectList )
{
    FlipObjects( iObjectList, 1.0f, -1.0f );
}

// static
void
FOdysseyVectorObject::FlipObjects( const TArray<FOdysseyVectorObject*>& iObjectList
                                 , double iXFactor
                                 , double iYFactor )
{
    FVector2D axisPosition = GetPositionFromObjects( iObjectList );
    BLMatrix2D inverseAxisMatrix;
    BLMatrix2D axisMatrix;
    BLMatrix2D flippingMatrix;

    axisMatrix.reset();
    axisMatrix.translate( axisPosition.X, axisPosition.Y );

    BLMatrix2D::invert( inverseAxisMatrix, axisMatrix );

    flippingMatrix.reset_to_scaling( iXFactor, iYFactor );

    for( FOdysseyVectorObject *object : iObjectList )
    {
        BLMatrix2D& objectWorldMatrix = object->GetWorldMatrix();
        BLPoint objectWorldCenter = objectWorldMatrix.map_point( 0.0f, 0.0f );
        BLPoint objectLocalCenter = inverseAxisMatrix.map_point( objectWorldCenter );
        BLPoint objectLocalFlippedCenter = flippingMatrix.map_point( objectLocalCenter );
        BLPoint objectWorldFlippedCenter = axisMatrix.map_point( objectLocalFlippedCenter );

        objectLocalCenter = object->GetParent()->GetInverseWorldMatrix().map_point( objectWorldFlippedCenter );

        object->Translate( objectLocalCenter.x, objectLocalCenter.y );
        object->Scale( iXFactor * object->GetScalingX(), iYFactor * object->GetScalingY() );
        object->Rotate( -object->GetRotation() );

        object->UpdateMatrix();
    }
}

// static
FOdysseyVectorGroup*
FOdysseyVectorObject::GroupObjects( FOdysseyVectorObject* iParent
                                  , const TArray<FOdysseyVectorObject*>& iObjectList
                                  , TArray<FOdysseyVectorObject*>& oObjectArray )
{
    FOdysseyVectorGroupPaint* scene = iParent->GetScene();
    BLPoint averageTranslation = { 0.0f, 0.0f };

    if ( iObjectList.Num() )
    {
        FOdysseyVectorGroup* group = new FOdysseyVectorGroup( FString("Group") );

        iParent->AppendChild ( group );

        //group->Translate( averageTranslation.x, averageTranslation.y );
        group->UpdateMatrix();

        oObjectArray.Reserve( iObjectList.Num() );

        for( FOdysseyVectorObject *obj : iObjectList )
        {
            if( obj != scene )
            {
                oObjectArray.Add( obj );

                group->TransferChild( obj, group->GetLastChild() );
            }
        }

        //group->Invalidate();

        return group;
    }

    return nullptr;
}

TArray<FOdysseyVectorObject*>&
FOdysseyVectorObject::GetInvalidatedChildren()
{
    return mInvalidatedChildrenList;
}

void
FOdysseyVectorObject::InvalidateTag( FOdysseyVectorTag* InTag )
{
    InvalidatedTags.AddUnique( InTag );

    if( mParent )
    {
        mParent->InvalidateChild( this );
    }
}

TArray<FOdysseyVectorTag*>&
FOdysseyVectorObject::GetInvalidatedTags()
{
    return InvalidatedTags;
}

// static
FOdysseyVectorObject::ETraversalReturnValue
FOdysseyVectorObject::Traverse_Private( FOdysseyVectorObject* Object
                                      , ETraversalPolicy TraversalPolicy
                                      , TFunctionRef<ETraversalReturnValue(FOdysseyVectorObject*)> Callback )
{
    ETraversalReturnValue Ret = Callback( Object );

    if( Ret == ETraversalReturnValue::Stop )
    {
        return Ret;
    }

    if( ( Ret == ETraversalReturnValue::IgnoreChildren ) == false )
    {
        // No copy: the callbacks must not modify the traversed children
        TArray<FOdysseyVectorObject*>* ChildrenToTraverse = nullptr;

        switch( TraversalPolicy )
        {
            case ETraversalPolicy::AllChildren :
                ChildrenToTraverse = &Object->GetChildrenList();
            break;

            case ETraversalPolicy::InvalidatedChildren :
                ChildrenToTraverse = &Object->GetInvalidatedChildren();
            break;

            default:
            break;
        }

        if( ChildrenToTraverse )
        {
            for( FOdysseyVectorObject* Child : *ChildrenToTraverse )
            {
                ETraversalReturnValue ChildRet = Traverse_Private( Child, TraversalPolicy, Callback );

                if( ChildRet == ETraversalReturnValue::Stop )
                {
                    return ChildRet;
                }
            }
        }
    }

    return Ret;
}

// static
void
FOdysseyVectorObject::Traverse( TArray<FOdysseyVectorObject*>& Objects
                              , ETraversalPolicy TraversalPolicy
                              , TFunctionRef<ETraversalReturnValue(FOdysseyVectorObject*)> Callback )
{
    for( FOdysseyVectorObject* Object : Objects )
    {
        Traverse_Private( Object, TraversalPolicy, Callback );
    }
}

// static
void
FOdysseyVectorObject::Traverse( FOdysseyVectorObject* Object
                              , ETraversalPolicy TraversalPolicy
                              , TFunctionRef<ETraversalReturnValue(FOdysseyVectorObject*)> Callback )
{
    Traverse_Private( Object, TraversalPolicy, Callback );
}

// static
FOdysseyVectorGroupPaint*
FOdysseyVectorObject::MakePaintGroupFromObjects( FOdysseyVectorObject* iParent
                                               , const TArray<FOdysseyVectorObject*>& iObjectList
                                               , TArray<FOdysseyVectorObject*>& oCubicPathArray
                                               , TArray<FOdysseyVectorBucket*>& oRemovedBucketArray )
{
    // this array will help us to transfer buckets as well
    TArray<FOdysseyVectorGroupPaint*> parentPaintGroupArray;

    if( iObjectList.Num() )
    {
        FOdysseyVectorGroupPaint* paintGroup = new FOdysseyVectorGroupPaint( "Paint Group" );

        iParent->AppendChild( paintGroup );

        paintGroup->UpdateMatrix();

        for( FOdysseyVectorObject* selectedObject : iObjectList )
        {
            if( selectedObject->HasBaseClass( FOdysseyVectorPath::StaticClass() ) )
            {
                FOdysseyVectorPath* selectedCubicPath = static_cast<FOdysseyVectorPath*>( selectedObject );

                oCubicPathArray.Add( selectedCubicPath );
            }
        }

        for( int i = 0; i < oCubicPathArray.Num(); i++ )
        {
            FOdysseyVectorObject* parentObject = oCubicPathArray[i]->GetParent();

            paintGroup->TransferChild( oCubicPathArray[i], paintGroup->GetLastChild() );

            // take andvantge of this loop to also extract buckets if over
            if( parentObject->HasBaseClass( FOdysseyVectorGroupPaint::StaticClass() ) )
            {
                FOdysseyVectorGroupPaint* parentPaintGroup = static_cast<FOdysseyVectorGroupPaint*>(parentObject);

                if( parentPaintGroupArray.Contains( parentPaintGroup ) == false )
                {
                    parentPaintGroupArray.Add( parentPaintGroup );
                    // the gap tolerance will be set multiple times
                    // if there are multiples former parent paintgroups
                    // but this does not matter.
                    paintGroup->SetGapTolerance( parentPaintGroup->GetGapTolerance() );
                }
            }
        }

        // update paths and detect cycles for bucket matching
        paintGroup->Update( FOdysseyVectorObject::EUpdateFlags::PaintGroups );

        // extract buckets if over
        for( FOdysseyVectorGroupPaint* parentPaintGroup : parentPaintGroupArray )
        {
            TArray<FOdysseyVectorBucket*>& bucketList = parentPaintGroup->GetBucketList();
            BLMatrix2D& parentWorldMatrix = parentPaintGroup->GetWorldMatrix();

            for( FOdysseyVectorBucket* bucket : bucketList )
            {
                FVector2D& bucketCoords = bucket->GetPosition();
                BLPoint bucketWorldCoords = parentWorldMatrix.map_point( bucketCoords.X, bucketCoords.Y );

                // TODO: that's a lot of conversion, kowing that both PickCycle
                // and FOdysseyVectorBucket() convert to their own space.
                // We can optimize by creating a PickCycle
                // with local coordinates as parameter. Same for FOdysseyVectorBucket()
                if( paintGroup->PickCycle( bucketWorldCoords.x, bucketWorldCoords.y ) )
                {
                    FOdysseyVectorBucket* importedBucket = new FOdysseyVectorBucket( paintGroup, bucket );

                    paintGroup->AddBucket( importedBucket );

                    oRemovedBucketArray.Add( bucket );
                }
            }
        }

        // we can't remove the bucket in the previous loop as it would alter the std:list
        // we are looping into (unless we copy the list, yes I know).
        for( int i = 0; i < oRemovedBucketArray.Num(); i++ )
        {
            FOdysseyVectorObject* ownerObject = oRemovedBucketArray[i]->GetOwner();

            if( ownerObject->HasBaseClass( FOdysseyVectorGroupPaint::StaticClass() ) )
            {
                FOdysseyVectorGroupPaint* parentPaintGroup = static_cast<FOdysseyVectorGroupPaint*>(ownerObject);

                parentPaintGroup->RemoveBucket( oRemovedBucketArray[i] );
            }
        }

        return paintGroup;
    }

    return nullptr;
}

// static
FVector2D
FOdysseyVectorObject::GetPositionFromObjects( const TArray<FOdysseyVectorObject*>& iObjectList )
{
    BLPoint averagePosition = BLPoint( 0.0f, 0.0f );

    if ( iObjectList.Num() )
    {
        for( FOdysseyVectorObject* obj : iObjectList )
        {
            FBox2D bbox = obj->GetBBox( false, true );
            FVector2D center = bbox.GetCenter();
            BLPoint middle = BLPoint( center.X, center.Y );

            averagePosition.x += middle.x;
            averagePosition.y += middle.y;
        }

        averagePosition.x /= iObjectList.Num();
        averagePosition.y /= iObjectList.Num();
    }

    return FVector2D( averagePosition.x, averagePosition.y );
}
