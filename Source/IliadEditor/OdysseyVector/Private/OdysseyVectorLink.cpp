// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorLink.h"

FOdysseyVectorLink::~FOdysseyVectorLink()
{
}

FOdysseyVectorLink::FOdysseyVectorLink( FOdysseyVectorPoint* iPoint0, FOdysseyVectorPoint* iPoint1 )
{
    mPoint[0] = iPoint0;
    mPoint[1] = iPoint1;
}

void
FOdysseyVectorLink::SetPoint0( FOdysseyVectorPoint* iPoint )
{
    mPoint[0] = iPoint;
}

void
FOdysseyVectorLink::SetPoint1( FOdysseyVectorPoint* iPoint )
{
    mPoint[1] = iPoint;
}

FOdysseyVectorPoint*
FOdysseyVectorLink::GetPoint( int iPointNum )
{
    return mPoint[iPointNum];
}

double
FOdysseyVectorLink::GetStraightDistance()
{
    FVector2D vec = { mPoint[1]->GetX() - mPoint[0]->GetX(),
                      mPoint[1]->GetY() - mPoint[0]->GetY() };

    return vec.Length();
}

FVector2D
FOdysseyVectorLink::GetVector( FOdysseyVectorPoint* iPoint, bool iNormalize )
{
    FVector2D vec = GetVector( iNormalize );

    return ( iPoint == mPoint[0] ) ? vec : -vec;
}

FVector2D
FOdysseyVectorLink::GetVector( bool iNormalize )
{
    FVector2D vec = FVector2D( mPoint[1]->GetX() - mPoint[0]->GetX()
                             , mPoint[1]->GetY() - mPoint[0]->GetY() );

    if ( iNormalize == true )
    {
        if ( vec.SquaredLength() )
        {
            vec.Normalize();
        }
    }

    return vec;
}

FVector2D
FOdysseyVectorLink::GetPointAt ( double t )
{
    FVector2D vec = FVector2D( mPoint[1]->GetX() - mPoint[0]->GetX()
                             , mPoint[1]->GetY() - mPoint[0]->GetY() );
    FVector2D pointAt = FVector2D( mPoint[0]->GetX() + ( vec.X * t )
                                 , mPoint[0]->GetY() + ( vec.Y * t ) );

    return pointAt;
}
