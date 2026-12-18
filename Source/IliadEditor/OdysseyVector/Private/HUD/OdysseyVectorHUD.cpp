// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "HUD/OdysseyVectorHUD.h"
#include "OdysseyVector.h"
#include "OdysseyVectorObject.h"
#include "OdysseyVectorPoint.h"
#include "OdysseyVectorSegmentCubic.h"
#include "OdysseyVectorPath.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorTagInbetweener.h"
#include "OdysseyVectorLayer.h"
#include "OdysseyVectorCell.h"

// static
FColor&
FOdysseyVectorHUD::GetForegroundColor()
{
    //static FColor fg = FColor( 0x40, 0xE0, 0xD0, 0xFF ); // teal
    static FColor fg = FColor( 0, 169, 157, 255 ); // Odyssey's teal

    return fg;
}

// static
FColor&
FOdysseyVectorHUD::GetBackgroundColor()
{
    static FColor bg = FColor( 0x00, 0x00, 0x00, 0xFF ); // black

    return bg;
}

// static
FColor&
FOdysseyVectorHUD::GetHighlightColor()
{
    static FColor hc = FColor( 0xFF, 0x00, 0x00, 0xFF ); // red

    return hc;
}

// static
void
FOdysseyVectorHUD::DrawCenteredSquare( BLContext* iBLContext
                                     , double iWorldx
                                     , double iWorldY
                                     , double iRadius
                                     , const BLRgba32& fgColor
                                     , const BLRgba32& bgColor )
{
    double width = iRadius * 2;
    BLRect rect( iWorldx - iRadius, iWorldY - iRadius, width, width );

    // inner
    iBLContext->set_fill_style( fgColor );
    iBLContext->fill_rect( rect );
    iBLContext->set_stroke_width( 1.0f );
    iBLContext->set_stroke_style( bgColor );
    iBLContext->stroke_rect( rect );
}

/*
void
FOdysseyVectorHUD::DrawTargetGrid( BLContext* iBLContext
                                 , FInbetweenerGrid* iGrid )
{
    FOdysseyVectorTagInbetweener* inbetweenerTag = iGrid->GetBreakdown()->GetInbetweenerTag();

    DrawGrid( iBLContext
            , eInbetweenerPointPositionType::TargetPosition
            , inbetweenerTag->GetGridColor() );
}

void
FOdysseyVectorHUD::DrawSourceGrid( BLContext* iBLContext )
{
    DrawGrid( iBLContext
            , eInbetweenerPointPositionType::SourcePosition
            , FColor( 127, 127, 127, 127 ) );
}
*/

// static
FVector2D
FOdysseyVectorHUD::GetBucketPosition( FOdysseyVectorBucket* iBucket, bool iWorld )
{
    FVector2D& bucketCoords = iBucket->GetPosition();

    if( iWorld )
    {
        FOdysseyVectorObject* ownerObject = iBucket->GetOwner();
        BLMatrix2D& worldMatrix = ownerObject->GetWorldMatrix();
        BLPoint worldPosition = worldMatrix.map_point( bucketCoords.X, bucketCoords.Y );

        return FVector2D( worldPosition.x, worldPosition.y );
    }

    return bucketCoords;
}

// static
FVector2D
FOdysseyVectorHUD::GetBucketRadialHandlePosition( FOdysseyVectorBucket* iBucket, bool iWorld )
{
    FVector2D radialHandleCoords = iBucket->GetPosition() + iBucket->GetRadialOffset();

    radialHandleCoords.X += iBucket->GetRadialRadius();

    if( iWorld )
    {
        FOdysseyVectorObject* ownerObject = iBucket->GetOwner();
        BLMatrix2D& worldMatrix = ownerObject->GetWorldMatrix();
        BLPoint worldPosition = worldMatrix.map_point( radialHandleCoords.X, radialHandleCoords.Y );

        return FVector2D( worldPosition.x, worldPosition.y );
    }

    return radialHandleCoords;
}

// static
FVector2D
FOdysseyVectorHUD::GetBucketRadialPosition( FOdysseyVectorBucket* iBucket, bool iWorld )
{
    FVector2D radialCoords = iBucket->GetPosition() + iBucket->GetRadialOffset();

    if( iWorld )
    {
        FOdysseyVectorObject* ownerObject = iBucket->GetOwner();
        BLMatrix2D& worldMatrix = ownerObject->GetWorldMatrix();
        BLPoint worldPosition = worldMatrix.map_point( radialCoords.X, radialCoords.Y );

        return FVector2D( worldPosition.x, worldPosition.y );
    }

    return radialCoords;
}

// static
FVector2D
FOdysseyVectorHUD::GetBucketHandleVector( FOdysseyVectorBucket* iBucket, bool iWorld )
{
    double a = iBucket->GetRotation();
    FVector2D handleVector = FVector2D( cos( a ), sin( a ) );

    if( iWorld )
    {
        FOdysseyVectorObject* ownerObject = iBucket->GetOwner();
        BLMatrix2D& worldMatrix = ownerObject->GetWorldMatrix();
        BLPoint worldVector = worldMatrix.map_vector( handleVector.X, handleVector.Y );
        FVector2D normalizedVector = FVector2D( worldVector.x, worldVector.y );

        normalizedVector.Normalize();

        return normalizedVector;
    }

    return handleVector;
}

// static
bool
FOdysseyVectorHUD::IsPaintedPath( FOdysseyVectorObject* iObject, bool iHasParentSelected )
{
    if( iObject->HasBaseClass( FOdysseyVectorPath::StaticClass() ) )
    {
        FOdysseyVectorPath* path = static_cast<FOdysseyVectorPath*>(iObject);
        FOdysseyVectorObject* parent = path->GetParent();

        if( parent->HasBaseClass( FOdysseyVectorGroupPaint::StaticClass() ) )
        {
            FOdysseyVectorGroupPaint* paintGroup = static_cast<FOdysseyVectorGroupPaint*>(parent);

            if( iHasParentSelected )
            {
                return paintGroup->IsSelected() ? true : false;
            }

            return true;
        }
    }

    return false;
}
