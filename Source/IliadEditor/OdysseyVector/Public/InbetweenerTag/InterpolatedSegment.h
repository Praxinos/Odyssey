// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include <ULIS>

class FOdysseyVectorSegment;
class FInterpolatedPoint;

class ODYSSEYVECTOR_API FInterpolatedSegment
{
    public:
        virtual ~FInterpolatedSegment();
        FInterpolatedSegment( FOdysseyVectorSegment* iSegment );
        FInterpolatedSegment( FOdysseyVectorSegment* iSegment
                            , const TArray<FInterpolatedPoint*>& iPolylinePointArray );
        FOdysseyVectorSegment* GetOriginalSegment();
        TArray<FInterpolatedPoint*>& GetInterpolatedPointArray();

        friend class FOdysseyVectorTagInbetweener;

        void Thicken();

    protected:
        FOdysseyVectorSegment* mOriginalSegment;
        TArray<FInterpolatedPoint*> mInterpolatedPointArray;
        //TArray<FOdysseyVectorPoint> mThicknessPointBuffer[2];
};
