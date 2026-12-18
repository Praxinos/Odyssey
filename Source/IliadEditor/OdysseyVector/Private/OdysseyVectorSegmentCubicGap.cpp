// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyVectorSegmentCubicGap.h"
#include "OdysseyVectorPath.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVector.h"

FOdysseyVectorSegmentCubicGap::~FOdysseyVectorSegmentCubicGap()
{

}

FOdysseyVectorSegmentCubicGap::FOdysseyVectorSegmentCubicGap( FOdysseyVectorGroupPaint* iPaintgroup
                                                            , FOdysseyVectorVertex* iPoint0
                                                            , FOdysseyVectorVertex* iPoint1 )
    : FOdysseyVectorSegmentCubic( iPaintgroup, iPoint0, iPoint1, false )
    , mPaintgroup( iPaintgroup )
{
}

bool
FOdysseyVectorSegmentCubicGap::HasBaseClass( uint32 iBaseClassID )
{
    if( mStaticClass == iBaseClassID )
    {
        return true;
    }

    return FOdysseyVectorSegmentCubic::HasBaseClass( iBaseClassID );
}

void
FOdysseyVectorSegmentCubicGap::Update( EOdysseyVectorUpdateFlags InUpdateFlags )
{
    FOdysseyVectorPath* vertex0Path = static_cast<FOdysseyVectorVertex*>(mPoint[0])->GetOwnerAsPath();
    FOdysseyVectorPath* vertex1Path = static_cast<FOdysseyVectorVertex*>(mPoint[1])->GetOwnerAsPath();
    BLMatrix2D& vertex0PathWorldMatrix = vertex0Path->GetWorldMatrix();
    BLMatrix2D& vertex1PathWorldMatrix = vertex1Path->GetWorldMatrix();
    BLMatrix2D& paingroupInverseworldMatrix = mPaintgroup->GetInverseWorldMatrix();
    BLMatrix2D conversionMatrix;
    BLPoint pt;

    // sets mBezier[4]
    FOdysseyVectorSegmentCubic::Update( InUpdateFlags );

    FOdysseyVector::MatrixMultiply( paingroupInverseworldMatrix
                                  , vertex0PathWorldMatrix
                                  , conversionMatrix );

    pt = conversionMatrix.map_point( mBezier[0].X, mBezier[0].Y );

    mBezier[0].X = pt.x;
    mBezier[0].Y = pt.y;

    mBezier[1].X = pt.x;
    mBezier[1].Y = pt.y;

    FOdysseyVector::MatrixMultiply( paingroupInverseworldMatrix
                                  , vertex1PathWorldMatrix
                                  , conversionMatrix );

    pt = conversionMatrix.map_point( mBezier[3].X, mBezier[3].Y );

    mBezier[2].X = pt.x;
    mBezier[2].Y = pt.y;

    mBezier[3].X = pt.x;
    mBezier[3].Y = pt.y;
}
