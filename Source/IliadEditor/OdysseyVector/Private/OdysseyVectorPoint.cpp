// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorPoint.h"
#include "OdysseyVectorVertex.h"

FOdysseyVectorPoint::~FOdysseyVectorPoint()
{
}

FOdysseyVectorPoint::FOdysseyVectorPoint()
{
    SetPosition( 0.0f, 0.0f );
}

FOdysseyVectorPoint::FOdysseyVectorPoint( double iX, double iY )
{
    SetPosition( iX, iY );
}

void
FOdysseyVectorPoint::SetPosition( const FVector2D& iCoords )
{
    SetPosition_Private( iCoords.X, iCoords.Y );
}

void
FOdysseyVectorPoint::SetPosition( double iX, double iY )
{
    SetPosition_Private( iX, iY );
}

void
FOdysseyVectorPoint::SetX( double iX )
{
    SetPosition_Private( iX, mCoords.Y );
}

void
FOdysseyVectorPoint::SetY( double iY )
{
    SetPosition_Private( mCoords.X, iY );
}

void
FOdysseyVectorPoint::SetPosition_Private( double iX, double iY )
{
    mCoords.X = iX;
    mCoords.Y = iY;
}

FVector2D&
FOdysseyVectorPoint::GetPosition()
{
    return mCoords;
}

double
FOdysseyVectorPoint::GetX()
{
    return mCoords.X;
}

double
FOdysseyVectorPoint::GetY()
{
    return mCoords.Y;
}

//static
void
FOdysseyVectorPoint::ArrayToVertexArray( TArray<FOdysseyVectorPoint*>& iPointArray
                                       , TArray<FOdysseyVectorVertex*>& oVertexArray )
{
    if( iPointArray.Num() )
    {
        oVertexArray.Reserve( iPointArray.Num() );

        for( int i = 0; i < iPointArray.Num(); i++ )
        {
            oVertexArray.Add( static_cast<FOdysseyVectorVertex*>(iPointArray[i]) );
        }
    }
}
