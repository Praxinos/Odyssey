// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorPoint.h"
#include "OdysseyVectorVertex.h"

FOdysseyVectorPoint::~FOdysseyVectorPoint()
{
}

FOdysseyVectorPoint::FOdysseyVectorPoint()
{
    Set( 0.0f, 0.0f );
}

FOdysseyVectorPoint::FOdysseyVectorPoint( double iX, double iY )
{
    Set( iX, iY );
}

void
FOdysseyVectorPoint::Set( const FVector2D& iCoords )
{
    SetCoords( iCoords.X, iCoords.Y );
}

void
FOdysseyVectorPoint::Set( double iX, double iY )
{
    SetCoords( iX, iY );
}

void
FOdysseyVectorPoint::SetX( double iX )
{
    SetCoords( iX, mCoords.Y );
}

void
FOdysseyVectorPoint::SetY( double iY )
{
    SetCoords( mCoords.X, iY );
}

void
FOdysseyVectorPoint::SetCoords( double iX, double iY )
{
    mCoords.X = iX;
    mCoords.Y = iY;
}

FVector2D&
FOdysseyVectorPoint::GetCoords()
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
FOdysseyVectorPoint::ArrayToVertexArray( std::vector<FOdysseyVectorPoint*>& iPointArray
                                       , std::vector<FOdysseyVectorVertex*>& oVertexArray )
{
    if( iPointArray.size() )
    {
        oVertexArray.reserve( iPointArray.size() );

        for( int i = 0; i < iPointArray.size(); i++ )
        {
            oVertexArray.push_back( static_cast<FOdysseyVectorVertex*>(iPointArray[i]) );
        }
    }
}
