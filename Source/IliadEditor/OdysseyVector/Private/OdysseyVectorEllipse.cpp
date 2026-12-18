// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorEllipse.h"
#include "OdysseyVectorVertex.h"
#include "OdysseyVectorSegmentCubic.h"

// https://stackoverflow.com/a/27863181
// https://stackoverflow.com/questions/1734745/how-to-create-circle-with-b%c3%a9zier-curves

#define MAGICRATIO 0.55191502449 // = 4*(sqrt(2)-1)/3

FOdysseyVectorEllipse::~FOdysseyVectorEllipse()
{
   // vertices ans segments freed in OdysseyVectorPath::~destructor
}

FOdysseyVectorEllipse::FOdysseyVectorEllipse( const FString& iName
                                            , double iRadiusX
                                            , double iRadiusY
                                            , double iStrokeWidth )
    : FOdysseyVectorPrimitive( iName )
    , mStrokeWidth( iStrokeWidth )
    , mRadiusX( iRadiusX )
    , mRadiusY( iRadiusY )
{
    mCubicVertex[0] = new FOdysseyVectorVertex( 0.0f, 0.0f, mStrokeWidth );
    mCubicVertex[1] = new FOdysseyVectorVertex( 0.0f, 0.0f, mStrokeWidth );
    mCubicVertex[2] = new FOdysseyVectorVertex( 0.0f, 0.0f, mStrokeWidth );
    mCubicVertex[3] = new FOdysseyVectorVertex( 0.0f, 0.0f, mStrokeWidth );

    mCubicSegment[0] = new FOdysseyVectorSegmentCubic( this, mCubicVertex[0], mCubicVertex[1], true );
    mCubicSegment[1] = new FOdysseyVectorSegmentCubic( this, mCubicVertex[1], mCubicVertex[2], true );
    mCubicSegment[2] = new FOdysseyVectorSegmentCubic( this, mCubicVertex[2], mCubicVertex[3], true );
    mCubicSegment[3] = new FOdysseyVectorSegmentCubic( this, mCubicVertex[3], mCubicVertex[0], true );

    AddVertex ( mCubicVertex[0] );
    AddVertex ( mCubicVertex[1] );
    AddVertex ( mCubicVertex[2] );
    AddVertex ( mCubicVertex[3] );

    AddSegment ( mCubicSegment[0] );
    AddSegment ( mCubicSegment[1] );
    AddSegment ( mCubicSegment[2] );
    AddSegment ( mCubicSegment[3] );

    mCubicVertex[0]->EnableHandleAlignment( FOdysseyVectorVertex::EHandleAlignmentPolicy::None );
    mCubicVertex[1]->EnableHandleAlignment( FOdysseyVectorVertex::EHandleAlignmentPolicy::None );
    mCubicVertex[2]->EnableHandleAlignment( FOdysseyVectorVertex::EHandleAlignmentPolicy::None );
    mCubicVertex[3]->EnableHandleAlignment( FOdysseyVectorVertex::EHandleAlignmentPolicy::None );

    UpdateShape( 0 );
}

bool
FOdysseyVectorEllipse::HasBaseClass( uint32 iBaseClassID )
{
    if( mStaticClass == iBaseClassID )
    {
        return true;
    }

    return FOdysseyVectorPrimitive::HasBaseClass( iBaseClassID );
}

void
FOdysseyVectorEllipse::UpdateShape( uint32 iUpdateFlags )
{
    double ctlDistX = mRadiusX * MAGICRATIO;
    double ctlDistY = mRadiusY * MAGICRATIO;

    mCubicVertex[0]->SetRadius( mStrokeWidth );
    mCubicVertex[1]->SetRadius( mStrokeWidth );
    mCubicVertex[2]->SetRadius( mStrokeWidth );
    mCubicVertex[3]->SetRadius( mStrokeWidth );

    mCubicVertex[0]->SetPosition(  0.0f    ,  mRadiusY );
    mCubicVertex[1]->SetPosition(  mRadiusX,  0.0f     );
    mCubicVertex[2]->SetPosition(  0.0f    , -mRadiusY );
    mCubicVertex[3]->SetPosition( -mRadiusX,  0.0f     );

    mCubicSegment[0]->GetHandle(0)->SetPosition(  ctlDistX,  mRadiusY );
    mCubicSegment[0]->GetHandle(1)->SetPosition(  mRadiusX,  ctlDistY );

    mCubicSegment[1]->GetHandle(0)->SetPosition(  mRadiusX, -ctlDistY );
    mCubicSegment[1]->GetHandle(1)->SetPosition(  ctlDistX, -mRadiusY );

    mCubicSegment[2]->GetHandle(0)->SetPosition( -ctlDistX, -mRadiusY );
    mCubicSegment[2]->GetHandle(1)->SetPosition( -mRadiusX, -ctlDistY );

    mCubicSegment[3]->GetHandle(0)->SetPosition( -mRadiusX,  ctlDistY );
    mCubicSegment[3]->GetHandle(1)->SetPosition( -ctlDistX,  mRadiusY );

    FOdysseyVectorPath::UpdateShape( iUpdateFlags );
}

FOdysseyVectorObject*
FOdysseyVectorEllipse::CopyShape( uint64 iCopyFlags )
{
    FOdysseyVectorEllipse* circleCopy = new FOdysseyVectorEllipse( mName
                                                                 , mRadiusX
                                                                 , mRadiusY
                                                                 , mStrokeWidth );

    return static_cast<FOdysseyVectorObject*>( circleCopy );
}

void
FOdysseyVectorEllipse::DrawShape( BLContext* iBLContext
                                , FOdysseyVectorEngine* iEngine
                                , const FBox2D& iInvalidationArea
                                , double iCombinedOpacity
                                , uint64 iFlags )
{
    if ( mRadiusX && mRadiusY )
    {
        FOdysseyVectorPath::DrawShape ( iBLContext
                                      , iEngine
                                      , iInvalidationArea
                                      , iCombinedOpacity
                                      , iFlags );
    }
}

void
FOdysseyVectorEllipse::SetRadius( double iRadius )
{
    SetRadius( iRadius, iRadius );
}

void
FOdysseyVectorEllipse::SetRadius( double iRadiusX, double iRadiusY )
{
    mRadiusX = iRadiusX;
    mRadiusY = iRadiusY;

    Invalidate( FOdysseyVectorObjectInvalidationFlags().Set(FOdysseyVectorObjectInvalidationFlags::SHAPE) );
}

double
FOdysseyVectorEllipse::GetRadiusX()
{
    return mRadiusX;
}

double
FOdysseyVectorEllipse::GetRadiusY()
{
    return mRadiusY;
}
